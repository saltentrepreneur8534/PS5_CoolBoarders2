#ifndef PS5_XBRZ_CACHE_H
#define PS5_XBRZ_CACHE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define PS5_XBRZ_ATLAS_SIZE 4096

typedef struct {
    uint32_t entry_idx;
    uint32_t serial;
    int      atlas_x;
    int      atlas_y;
    int      dst_w;
    int      dst_h;
    int      uniform_stp;
    uint32_t *pixels; /* caller frees via ps5_xbrz_cache_finish_upload */
} Ps5XbrzUpload;

void ps5_xbrz_cache_init(void);
void ps5_xbrz_cache_shutdown(void);

/* Mark VRAM rect updated. gpu_write=0 for CPU transfer/fill, gpu_write=1 for GPU draw/copy. */
void ps5_xbrz_cache_invalidate(int x, int y, int w, int h, int gpu_write);

/* Fast lock-free check whether completed 4x tiles are ready for GPU atlas upload. */
int  ps5_xbrz_cache_has_pending_uploads(void);

/* Pop one completed tile for upload (assigns atlas coords; sets *atlas_reset=1 if atlas wrapped). */
int  ps5_xbrz_cache_pop_upload(Ps5XbrzUpload *out, int *atlas_reset);

/* Commit upload after vkCmdCopyBufferToImage is recorded (marks slot READY and frees pixels). */
void ps5_xbrz_cache_finish_upload(const Ps5XbrzUpload *up);

/* Query/enqueue a 2D rect [lim[0..3]] on texpage (base_x,base_y), depth (0/1/2), CLUT (clut_x,clut_y).
 * Returns 1 on READY atlas hit (fills out_ax, out_ay, out_stp), 0 on miss/pending/bypass. */
int  ps5_xbrz_cache_lookup(const uint16_t *vram,
                           int base_x, int base_y, int depth,
                           int clut_x, int clut_y, const int lim[4],
                           int *out_ax, int *out_ay, int *out_stp);

/* Periodic telemetry hook (safe to call once per present). */
void ps5_xbrz_cache_on_present(void);

#ifdef __cplusplus
}
#endif
#endif
