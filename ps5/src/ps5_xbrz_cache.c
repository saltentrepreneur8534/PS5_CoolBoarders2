#include "ps5_xbrz_cache.h"
#include "ps5_xbrz.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

extern void ps5_diag_note(const char *fmt, ...);

#define VRAM_W 1024
#define VRAM_H 512
#define BLK_W  (VRAM_W / 16) /* 64 */
#define BLK_H  (VRAM_H / 16) /* 32 */
#define BLK_N  (BLK_W * BLK_H)

#define CACHE_CAP   1024
#define CACHE_MASK  (CACHE_CAP - 1)
#define JOB_Q_CAP   64
#define DONE_Q_CAP  64
#define CHURN_LIMIT 4
#define ATLAS_PAD   2

enum {
    ST_EMPTY   = 0,
    ST_PENDING = 1,
    ST_READY   = 2,
    ST_BYPASS  = 3
};

typedef struct {
    uint64_t geom_key;
    uint64_t content_hash;
    uint32_t checked_gen;
    uint32_t serial;
    uint16_t atlas_x;
    uint16_t atlas_y;
    uint16_t src_w;
    uint16_t src_h;
    uint8_t  state;
    uint8_t  mutations;
    uint8_t  uniform_stp;
    uint8_t  has_trans;
} CacheEntry;

typedef struct {
    uint32_t  entry_idx;
    uint32_t  serial;
    uint64_t  content_hash;
    int       src_w;
    int       src_h;
    int       has_trans;
    int       uniform_stp;
    uint32_t *src_rgba;
} WorkJob;

typedef struct {
    uint32_t  entry_idx;
    uint32_t  serial;
    uint64_t  content_hash;
    int       dst_w;
    int       dst_h;
    int       uniform_stp;
    uint32_t *dst_rgba;
} DoneJob;

static uint32_t g_blk_gen[BLK_N];
static uint8_t  g_blk_gpu_dirty[BLK_N];
static uint32_t g_gen_clock = 1;

static CacheEntry g_cache[CACHE_CAP];
static uint32_t   g_serial_clock = 1;
static uint32_t  *g_decode_scratch = NULL;

/* Shelf packer state (main thread only) */
static int g_shelf_x = ATLAS_PAD;
static int g_shelf_y = ATLAS_PAD;
static int g_shelf_h = 0;

/* Worker sync */
static pthread_mutex_t g_mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_cv  = PTHREAD_COND_INITIALIZER;
static pthread_t       g_worker;
static int             g_started = 0;
static int             g_stop    = 0;

static WorkJob g_jobs[JOB_Q_CAP];
static int     g_job_head = 0, g_job_tail = 0, g_job_cnt = 0;

static DoneJob g_done[DONE_Q_CAP];
static int     g_done_head = 0, g_done_tail = 0, g_done_cnt = 0;
static _Atomic int g_done_atomic = 0;

/* Telemetry */
static uint64_t g_hits = 0, g_misses = 0, g_uploaded = 0, g_bypass = 0;
static uint64_t g_present_frames = 0, g_last_log_up = 0, g_last_log_hits = 0;

static inline uint32_t decode_1555_abgr(uint16_t raw) {
    if (raw == 0) return 0x00000000u;
    uint32_t r5 = (uint32_t)(raw & 31u);
    uint32_t g5 = (uint32_t)((raw >> 5) & 31u);
    uint32_t b5 = (uint32_t)((raw >> 10) & 31u);
    uint32_t r = (r5 << 3) | (r5 >> 2);
    uint32_t g = (g5 << 3) | (g5 >> 2);
    uint32_t b = (b5 << 3) | (b5 >> 2);
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}

static uint64_t fnv1a_64(const void *data, size_t len, uint64_t seed) {
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h = seed;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

/* Dilate valid RGB into adjacent alpha==0 texels so linear atlas sampling never creates dark halos. */
static void dilate_transparent_border(uint32_t *px, int w, int h) {
    const int n = w * h;
    uint32_t *copy = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    if (!copy) return;
    memcpy(copy, px, (size_t)n * sizeof(uint32_t));
    for (int y = 0; y < h; y++) {
        const int y0 = y > 0 ? y - 1 : 0;
        const int y1 = y + 1 < h ? y + 1 : h - 1;
        for (int x = 0; x < w; x++) {
            uint32_t c = copy[y * w + x];
            if ((c >> 24) != 0) continue;
            const int x0 = x > 0 ? x - 1 : 0;
            const int x1 = x + 1 < w ? x + 1 : w - 1;
            uint32_t sr = 0, sg = 0, sb = 0, cnt = 0;
            for (int ny = y0; ny <= y1; ny++) {
                for (int nx = x0; nx <= x1; nx++) {
                    uint32_t nc = copy[ny * w + nx];
                    if ((nc >> 24) >= 128u) {
                        sr += (nc & 0xFFu);
                        sg += ((nc >> 8) & 0xFFu);
                        sb += ((nc >> 16) & 0xFFu);
                        cnt++;
                    }
                }
            }
            if (cnt > 0) {
                uint32_t r = sr / cnt, g = sg / cnt, b = sb / cnt;
                px[y * w + x] = (b << 16) | (g << 8) | r; /* alpha stays 0 */
            }
        }
    }
    free(copy);
}

static void *xbrz_worker_main(void *arg) {
    (void)arg;
    for (;;) {
        WorkJob job;
        pthread_mutex_lock(&g_mtx);
        while (!g_stop && g_job_cnt == 0) {
            pthread_cond_wait(&g_cv, &g_mtx);
        }
        if (g_stop) {
            pthread_mutex_unlock(&g_mtx);
            break;
        }
        job = g_jobs[g_job_head];
        g_job_head = (g_job_head + 1) % JOB_Q_CAP;
        g_job_cnt--;
        pthread_mutex_unlock(&g_mtx);

        int dw = job.src_w * 4;
        int dh = job.src_h * 4;
        uint32_t *dst = (uint32_t *)malloc((size_t)dw * (size_t)dh * sizeof(uint32_t));
        if (dst) {
            ps5_xbrz_scale4(job.src_rgba, job.src_w, job.src_h, dst, job.has_trans);
            if (job.has_trans) {
                dilate_transparent_border(dst, dw, dh);
            }
        }
        free(job.src_rgba);

        if (dst) {
            pthread_mutex_lock(&g_mtx);
            if (g_done_cnt < DONE_Q_CAP) {
                DoneJob *d = &g_done[g_done_tail];
                d->entry_idx    = job.entry_idx;
                d->serial       = job.serial;
                d->content_hash = job.content_hash;
                d->dst_w        = dw;
                d->dst_h        = dh;
                d->uniform_stp  = job.uniform_stp;
                d->dst_rgba     = dst;
                g_done_tail = (g_done_tail + 1) % DONE_Q_CAP;
                g_done_cnt++;
                atomic_store_explicit(&g_done_atomic, g_done_cnt, memory_order_release);
            } else {
                free(dst);
            }
            pthread_mutex_unlock(&g_mtx);
        }
    }
    return NULL;
}

void ps5_xbrz_cache_init(void) {
    if (g_started) return;
    memset(g_blk_gen, 0, sizeof g_blk_gen);
    memset(g_blk_gpu_dirty, 0, sizeof g_blk_gpu_dirty);
    memset(g_cache, 0, sizeof g_cache);
    g_gen_clock = 1;
    g_serial_clock = 1;
    g_shelf_x = ATLAS_PAD;
    g_shelf_y = ATLAS_PAD;
    g_shelf_h = 0;
    g_hits = g_misses = g_uploaded = g_bypass = 0;
    g_present_frames = g_last_log_up = g_last_log_hits = 0;
    if (!g_decode_scratch) {
        g_decode_scratch = (uint32_t *)malloc(256u * 256u * sizeof(uint32_t));
    }
    g_stop = 0;
    g_job_head = g_job_tail = g_job_cnt = 0;
    g_done_head = g_done_tail = g_done_cnt = 0;
    atomic_store_explicit(&g_done_atomic, 0, memory_order_release);
    if (pthread_create(&g_worker, NULL, xbrz_worker_main, NULL) == 0) {
        g_started = 1;
        ps5_diag_note("[xbrz] cache init: atlas=%dx%d workers=4 (Zen2 xBRZ 1.9)",
                      PS5_XBRZ_ATLAS_SIZE, PS5_XBRZ_ATLAS_SIZE);
    }
}

void ps5_xbrz_cache_shutdown(void) {
    if (!g_started) return;
    pthread_mutex_lock(&g_mtx);
    g_stop = 1;
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mtx);
    pthread_join(g_worker, NULL);

    while (g_job_cnt > 0) {
        free(g_jobs[g_job_head].src_rgba);
        g_job_head = (g_job_head + 1) % JOB_Q_CAP;
        g_job_cnt--;
    }
    while (g_done_cnt > 0) {
        free(g_done[g_done_head].dst_rgba);
        g_done_head = (g_done_head + 1) % DONE_Q_CAP;
        g_done_cnt--;
    }
    atomic_store_explicit(&g_done_atomic, 0, memory_order_release);
    free(g_decode_scratch);
    g_decode_scratch = NULL;
    g_started = 0;
}

void ps5_xbrz_cache_invalidate(int x, int y, int w, int h, int gpu_write) {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > VRAM_W) w = VRAM_W - x;
    if (y + h > VRAM_H) h = VRAM_H - y;
    if (w <= 0 || h <= 0) return;

    uint32_t gen = ++g_gen_clock;
    int bx0 = x >> 4, bx1 = (x + w - 1) >> 4;
    int by0 = y >> 4, by1 = (y + h - 1) >> 4;
    if (bx1 >= BLK_W) bx1 = BLK_W - 1;
    if (by1 >= BLK_H) by1 = BLK_H - 1;
    uint8_t dirty_val = gpu_write ? 1 : 0;
    for (int by = by0; by <= by1; by++) {
        int row = by * BLK_W;
        for (int bx = bx0; bx <= bx1; bx++) {
            g_blk_gen[row + bx] = gen;
            g_blk_gpu_dirty[row + bx] = dirty_val;
        }
    }
}

int ps5_xbrz_cache_has_pending_uploads(void) {
    return atomic_load_explicit(&g_done_atomic, memory_order_acquire) > 0;
}

static void reset_atlas_locked_main(void) {
    g_shelf_x = ATLAS_PAD;
    g_shelf_y = ATLAS_PAD;
    g_shelf_h = 0;
    for (int i = 0; i < CACHE_CAP; i++) {
        if (g_cache[i].state == ST_READY) {
            g_cache[i].state = ST_EMPTY;
            g_cache[i].checked_gen = 0;
        }
    }
}

static int alloc_atlas_slot(int w, int h, int *ox, int *oy, int *did_reset) {
    *did_reset = 0;
    if (w + ATLAS_PAD * 2 > PS5_XBRZ_ATLAS_SIZE || h + ATLAS_PAD * 2 > PS5_XBRZ_ATLAS_SIZE)
        return 0;
    if (g_shelf_x + w + ATLAS_PAD > PS5_XBRZ_ATLAS_SIZE) {
        g_shelf_x = ATLAS_PAD;
        g_shelf_y += g_shelf_h + ATLAS_PAD;
        g_shelf_h = 0;
    }
    if (g_shelf_y + h + ATLAS_PAD > PS5_XBRZ_ATLAS_SIZE) {
        reset_atlas_locked_main();
        *did_reset = 1;
    }
    *ox = g_shelf_x;
    *oy = g_shelf_y;
    g_shelf_x += w + ATLAS_PAD;
    if (h > g_shelf_h) g_shelf_h = h;
    return 1;
}

int ps5_xbrz_cache_pop_upload(Ps5XbrzUpload *out, int *atlas_reset) {
    if (!g_started || !out) return 0;
    *atlas_reset = 0;
    for (;;) {
        DoneJob d;
        int got = 0;
        pthread_mutex_lock(&g_mtx);
        if (g_done_cnt > 0) {
            d = g_done[g_done_head];
            g_done_head = (g_done_head + 1) % DONE_Q_CAP;
            g_done_cnt--;
            atomic_store_explicit(&g_done_atomic, g_done_cnt, memory_order_release);
            got = 1;
        }
        pthread_mutex_unlock(&g_mtx);
        if (!got) return 0;

        CacheEntry *e = &g_cache[d.entry_idx & CACHE_MASK];
        if (e->state != ST_PENDING || e->serial != d.serial) {
            free(d.dst_rgba);
            continue;
        }
        int ax = 0, ay = 0, rst = 0;
        if (!alloc_atlas_slot(d.dst_w, d.dst_h, &ax, &ay, &rst)) {
            e->state = ST_BYPASS;
            free(d.dst_rgba);
            continue;
        }
        out->entry_idx   = d.entry_idx;
        out->serial      = d.serial;
        out->atlas_x     = ax;
        out->atlas_y     = ay;
        out->dst_w       = d.dst_w;
        out->dst_h       = d.dst_h;
        out->uniform_stp = d.uniform_stp;
        out->pixels      = d.dst_rgba;
        *atlas_reset     = rst;
        return 1;
    }
}

void ps5_xbrz_cache_finish_upload(const Ps5XbrzUpload *up) {
    if (!up) return;
    CacheEntry *e = &g_cache[up->entry_idx & CACHE_MASK];
    if (e->state == ST_PENDING && e->serial == up->serial) {
        e->atlas_x     = (uint16_t)up->atlas_x;
        e->atlas_y     = (uint16_t)up->atlas_y;
        e->uniform_stp = (uint8_t)up->uniform_stp;
        e->state       = ST_READY;
        g_uploaded++;
    }
    free(up->pixels);
}

static int region_gen_and_clean(int x0, int y0, int x1, int y1, uint32_t *max_gen) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= VRAM_W) x1 = VRAM_W - 1;
    if (y1 >= VRAM_H) y1 = VRAM_H - 1;
    int bx0 = x0 >> 4, bx1 = x1 >> 4;
    int by0 = y0 >> 4, by1 = y1 >> 4;
    uint32_t mg = *max_gen;
    for (int by = by0; by <= by1; by++) {
        int row = by * BLK_W;
        for (int bx = bx0; bx <= bx1; bx++) {
            if (g_blk_gpu_dirty[row + bx]) return 0;
            uint32_t g = g_blk_gen[row + bx];
            if (g > mg) mg = g;
        }
    }
    *max_gen = mg;
    return 1;
}

int ps5_xbrz_cache_lookup(const uint16_t *vram,
                          int base_x, int base_y, int depth,
                          int clut_x, int clut_y, const int lim[4],
                          int *out_ax, int *out_ay, int *out_stp) {
    if (!g_started || !vram || !g_decode_scratch) return 0;
    const int u0 = lim[0], v0 = lim[1], u1 = lim[2], v1 = lim[3];
    const int sw = u1 - u0 + 1;
    const int sh = v1 - v0 + 1;
    if (sw < 4 || sh < 4 || sw > 256 || sh > 256) return 0;

    /* Compute VRAM bounding box of texels + CLUT and verify CPU-authoritative (no GPU-dirty). */
    int tx0, tx1;
    if (depth == 0)      { tx0 = base_x + (u0 >> 2); tx1 = base_x + (u1 >> 2); }
    else if (depth == 1) { tx0 = base_x + (u0 >> 1); tx1 = base_x + (u1 >> 1); }
    else                 { tx0 = base_x + u0;        tx1 = base_x + u1; }
    int ty0 = base_y + v0, ty1 = base_y + v1;

    uint32_t cur_gen = 1;
    if (!region_gen_and_clean(tx0, ty0, tx1, ty1, &cur_gen)) return 0;
    if (depth == 0) {
        if (!region_gen_and_clean(clut_x, clut_y, clut_x + 15, clut_y, &cur_gen)) return 0;
    } else if (depth == 1) {
        if (!region_gen_and_clean(clut_x, clut_y, clut_x + 255, clut_y, &cur_gen)) return 0;
    }

    uint64_t gkey = ((uint64_t)(base_x >> 6) & 0xFu)
                  | (((uint64_t)(base_y >> 8) & 1u) << 4)
                  | (((uint64_t)depth & 3u) << 5)
                  | (((uint64_t)(clut_x >> 4) & 0x3Fu) << 7)
                  | (((uint64_t)clut_y & 0x1FFu) << 13)
                  | (((uint64_t)u0 & 0xFFu) << 22)
                  | (((uint64_t)v0 & 0xFFu) << 30)
                  | (((uint64_t)u1 & 0xFFu) << 38)
                  | (((uint64_t)v1 & 0xFFu) << 46);

    uint32_t slot = (uint32_t)((gkey ^ (gkey >> 33)) * 0xff51afd7ed558ccdULL) & CACHE_MASK;
    CacheEntry *e = NULL;
    uint32_t chosen_idx = slot;
    for (int probe = 0; probe < 8; probe++) {
        uint32_t idx = (slot + (uint32_t)probe) & CACHE_MASK;
        if (g_cache[idx].state == ST_EMPTY || g_cache[idx].geom_key == gkey) {
            e = &g_cache[idx];
            chosen_idx = idx;
            break;
        }
    }
    if (!e) {
        /* Evict primary slot if not currently in flight */
        if (g_cache[slot].state == ST_PENDING) return 0;
        e = &g_cache[slot];
        chosen_idx = slot;
        memset(e, 0, sizeof *e);
    }

    /* O(1) fast path when VRAM generation is unchanged */
    if (e->geom_key == gkey && e->checked_gen == cur_gen) {
        if (e->state == ST_READY) {
            g_hits++;
            *out_ax  = e->atlas_x;
            *out_ay  = e->atlas_y;
            *out_stp = e->uniform_stp;
            return 1;
        }
        return 0; /* ST_PENDING or ST_BYPASS */
    }
    if (e->geom_key == gkey && e->state == ST_BYPASS) {
        e->checked_gen = cur_gen;
        return 0;
    }
    if (e->geom_key == gkey && e->state == ST_PENDING) {
        return 0; /* wait for in-flight job */
    }

    /* Decode native CLUT/1555 texels to ABGR8888 and inspect STP/transparency. */
    uint32_t *buf = g_decode_scratch;
    int has_trans = 0, seen_stp0 = 0, seen_stp1 = 0;
    for (int j = 0; j < sh; j++) {
        int vy = (base_y + v0 + j) & 511;
        const uint16_t *vrow = vram + vy * VRAM_W;
        uint32_t *drow = buf + (size_t)j * (size_t)sw;
        if (depth == 0) {
            const uint16_t *clut = vram + (clut_y & 511) * VRAM_W;
            for (int i = 0; i < sw; i++) {
                int u = (u0 + i) & 255;
                uint16_t px = vrow[(base_x + (u >> 2)) & 1023];
                uint16_t raw = clut[(clut_x + ((px >> ((u & 3) * 4)) & 0xF)) & 1023];
                if (raw == 0) { has_trans = 1; drow[i] = 0u; }
                else {
                    if (raw & 0x8000u) seen_stp1 = 1; else seen_stp0 = 1;
                    drow[i] = decode_1555_abgr(raw);
                }
            }
        } else if (depth == 1) {
            const uint16_t *clut = vram + (clut_y & 511) * VRAM_W;
            for (int i = 0; i < sw; i++) {
                int u = (u0 + i) & 255;
                uint16_t px = vrow[(base_x + (u >> 1)) & 1023];
                uint16_t raw = clut[(clut_x + ((px >> ((u & 1) * 8)) & 0xFF)) & 1023];
                if (raw == 0) { has_trans = 1; drow[i] = 0u; }
                else {
                    if (raw & 0x8000u) seen_stp1 = 1; else seen_stp0 = 1;
                    drow[i] = decode_1555_abgr(raw);
                }
            }
        } else {
            for (int i = 0; i < sw; i++) {
                int u = (u0 + i) & 255;
                uint16_t raw = vrow[(base_x + u) & 1023];
                if (raw == 0) { has_trans = 1; drow[i] = 0u; }
                else {
                    if (raw & 0x8000u) seen_stp1 = 1; else seen_stp0 = 1;
                    drow[i] = decode_1555_abgr(raw);
                }
            }
        }
    }

    /* Mixed STP inside a single sprite stays on GPU u_vram for exact PS1 two-pass blending. */
    if (seen_stp0 && seen_stp1) {
        e->geom_key    = gkey;
        e->checked_gen = cur_gen;
        e->state       = ST_BYPASS;
        g_bypass++;
        return 0;
    }
    int uniform_stp = seen_stp1 ? 1 : 0;

    uint64_t chash = fnv1a_64(buf, (size_t)sw * (size_t)sh * sizeof(uint32_t), 14695981039346656037ULL);
    chash ^= ((uint64_t)sw << 48) ^ ((uint64_t)sh << 32) ^ ((uint64_t)uniform_stp << 16);

    /* Unchanged content despite unrelated write in same 16x16 block */
    if (e->geom_key == gkey && e->state == ST_READY && e->content_hash == chash) {
        e->checked_gen = cur_gen;
        g_hits++;
        *out_ax  = e->atlas_x;
        *out_ay  = e->atlas_y;
        *out_stp = e->uniform_stp;
        return 1;
    }

    /* Churn guard: bypass animated / palette-cycled VRAM regions */
    if (e->geom_key == gkey && e->content_hash != 0 && e->content_hash != chash) {
        e->mutations++;
        if (e->mutations >= CHURN_LIMIT) {
            e->checked_gen = cur_gen;
            e->state       = ST_BYPASS;
            g_bypass++;
            return 0;
        }
    } else if (e->geom_key != gkey) {
        e->mutations = 0;
    }

    /* Content-hash dedup across already-ready atlas slots */
    for (int i = 0; i < CACHE_CAP; i++) {
        if (g_cache[i].state == ST_READY &&
            g_cache[i].content_hash == chash &&
            g_cache[i].src_w == (uint16_t)sw &&
            g_cache[i].src_h == (uint16_t)sh &&
            g_cache[i].has_trans == (uint8_t)has_trans) {
            e->geom_key     = gkey;
            e->content_hash = chash;
            e->checked_gen  = cur_gen;
            e->atlas_x      = g_cache[i].atlas_x;
            e->atlas_y      = g_cache[i].atlas_y;
            e->src_w        = (uint16_t)sw;
            e->src_h        = (uint16_t)sh;
            e->uniform_stp  = (uint8_t)uniform_stp;
            e->has_trans    = (uint8_t)has_trans;
            e->state        = ST_READY;
            g_hits++;
            *out_ax  = e->atlas_x;
            *out_ay  = e->atlas_y;
            *out_stp = e->uniform_stp;
            return 1;
        }
    }

    /* Queue async Zen 2 4x xBRZ job; draw this frame immediately with GPU xbr_sample fallback */
    g_misses++;
    size_t bytes = (size_t)sw * (size_t)sh * sizeof(uint32_t);
    uint32_t *copy = (uint32_t *)malloc(bytes);
    if (!copy) return 0;
    memcpy(copy, buf, bytes);

    uint32_t serial = ++g_serial_clock;
    int queued = 0;
    pthread_mutex_lock(&g_mtx);
    if (g_job_cnt < JOB_Q_CAP) {
        WorkJob *j = &g_jobs[g_job_tail];
        j->entry_idx    = chosen_idx;
        j->serial       = serial;
        j->content_hash = chash;
        j->src_w        = sw;
        j->src_h        = sh;
        j->has_trans    = has_trans;
        j->uniform_stp  = uniform_stp;
        j->src_rgba     = copy;
        g_job_tail = (g_job_tail + 1) % JOB_Q_CAP;
        g_job_cnt++;
        pthread_cond_signal(&g_cv);
        queued = 1;
    }
    pthread_mutex_unlock(&g_mtx);

    if (!queued) {
        free(copy);
        return 0;
    }

    e->geom_key     = gkey;
    e->content_hash = chash;
    e->checked_gen  = cur_gen;
    e->serial       = serial;
    e->src_w        = (uint16_t)sw;
    e->src_h        = (uint16_t)sh;
    e->uniform_stp  = (uint8_t)uniform_stp;
    e->has_trans    = (uint8_t)has_trans;
    e->state        = ST_PENDING;
    return 0;
}

void ps5_xbrz_cache_on_present(void) {
    if (!g_started) return;
    g_present_frames++;
    if ((g_present_frames % 300u) == 0u &&
        (g_uploaded != g_last_log_up || g_hits != g_last_log_hits)) {
        g_last_log_up   = g_uploaded;
        g_last_log_hits = g_hits;
        ps5_diag_note("[xbrz] hits=%llu misses=%llu uploaded=%llu bypass=%llu atlas_y=%d/%d",
                      (unsigned long long)g_hits, (unsigned long long)g_misses,
                      (unsigned long long)g_uploaded, (unsigned long long)g_bypass,
                      g_shelf_y + g_shelf_h, PS5_XBRZ_ATLAS_SIZE);
    }
}
