/*
 * gpu_gl_stub.c - No-op OpenGL backend stub for PS5 (RADV Vulkan only).
 */
#include "gpu_gl_renderer.h"
#include "gpu_render.h"
#include <string.h>

int  gl_renderer_init_context(struct SDL_Window *win) { (void)win; return 0; }
int  gl_renderer_select_texture_bank(uint16_t id) { (void)id; return 0; }
int  gl_renderer_select_texture_bank_live_clut(uint16_t id) { (void)id; return 0; }
int  gl_renderer_texture_banks_supported(void) { return 0; }
void gl_renderer_forget_texture_bank_range(uint16_t first, uint32_t count) { (void)first; (void)count; }
void gl_renderer_set_hd_texture_mode(int enabled) { (void)enabled; }
void gl_renderer_clear_hd_texture_cache(void) {}
int  gl_renderer_fmv_hd_debug_json(char *out, size_t capacity) { if (out && capacity) out[0] = '\0'; return 0; }
int  gl_renderer_hd_texture_cached(uint64_t key, uint64_t generation, uint32_t *w, uint32_t *h) {
    (void)key; (void)generation; (void)w; (void)h; return 0;
}

void gl_renderer_set_swap_interval(int interval) { (void)interval; }
int  gl_renderer_get_swap_interval(void) { return -2; }
void gl_renderer_swap_timing_json(char *out, int cap) { if (out && cap > 0) out[0] = '\0'; }

void gl_renderer_set_interpolation(int e, double hh, double th, double sh, int bm) {
    (void)e; (void)hh; (void)th; (void)sh; (void)bm;
}
void gl_renderer_set_interpolation_suspended(int s) { (void)s; }
void gl_renderer_set_interpolation_blend(int bm) { (void)bm; }
void gl_renderer_set_interpolation_source(int src) { (void)src; }
void gl_renderer_interpolation_source_diag(int *src, uint32_t *fp, uint64_t *cap, uint64_t *dup) {
    if (src) *src = 0;
    if (fp) *fp = 0;
    if (cap) *cap = 0;
    if (dup) *dup = 0;
}

int      gl_renderer_pass_ready(void) { return 0; }
uint32_t gl_renderer_pass_unavailable(void) { return 2u; }
void     gl_renderer_pass_force_refuse(int on) { (void)on; }
uint32_t gl_renderer_pass_plan(uint32_t p, uint32_t s, uint32_t *a, uint32_t m, uint32_t *w) {
    (void)p; (void)s; (void)a; (void)m; if (w) *w = 0; return 0;
}
int gl_renderer_pass_begin(int x, int y, int w, int h, int og, uint32_t pv, int rb) {
    (void)x; (void)y; (void)w; (void)h; (void)og; (void)pv; (void)rb; return 0;
}
void     gl_renderer_pass_begin_diag(GLRenderPassBeginDiag *out) { if (out) memset(out, 0, sizeof(*out)); }
void     gl_renderer_pass_set_flip_shown(int shown) { (void)shown; }
void     gl_renderer_pass_end(uint32_t alpha_q16, int keep) { (void)alpha_q16; (void)keep; }
uint32_t gl_renderer_pass_leaks(void) { return 0; }
int      gl_renderer_pass_verify_vram(void) { return 1; }
void     gl_renderer_pass_note_cost(uint64_t ticks) { (void)ticks; }
void     gl_renderer_pass_service_presents(void) {}
void     gl_renderer_pass_diag(uint64_t out[10]) { if (out) memset(out, 0, 10 * sizeof(uint64_t)); }
void     gl_renderer_pass_plan_diag(GLRenderPassPlanDiag *out) { if (out) memset(out, 0, sizeof(*out)); }
uint64_t gl_renderer_pass_journaled(void) { return 0; }
uint64_t gl_renderer_pass_backups_reused(void) { return 0; }
uint32_t gl_renderer_pass_image_textures(uint64_t *bytes) { if (bytes) *bytes = 0; return 0; }
void     gl_renderer_pass_dump_arm(const char *dir, int gens) { (void)dir; (void)gens; }

uint32_t gl_renderer_local_view_unavailable(void) { return 2u; }
int      gl_renderer_local_view_begin(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; return 0; }
int      gl_renderer_local_view_end(int keep) { (void)keep; return 0; }

uint32_t gl_renderer_stereo_unavailable(void) { return 2u; }
int      gl_renderer_stereo_begin(int x, int y, int w, int h, int rb) { (void)x; (void)y; (void)w; (void)h; (void)rb; return 0; }
int      gl_renderer_local_pair_begin(int x, int y, int w, int h, int rb) { (void)x; (void)y; (void)w; (void)h; (void)rb; return 0; }
uint32_t gl_renderer_local_pair_unavailable(void) { return 2u; }
int      gl_renderer_stereo_end(uint32_t eye, int keep) { (void)eye; (void)keep; return 0; }
void     gl_renderer_stereo_stage_reset(void) {}
int      gl_renderer_stereo_stage_readback_pair(uint32_t w, uint32_t h, uint8_t *rgba) { (void)w; (void)h; (void)rgba; return 0; }
int      gl_renderer_stereo_publish(uint64_t pid, uint64_t cyc, const int32_t ev[2][3]) { (void)pid; (void)cyc; (void)ev; return 0; }
void     gl_renderer_stereo_reset(void) {}
int      gl_renderer_stereo_set_presentation(uint32_t mode) { (void)mode; return 0; }
int      gl_renderer_local_pair_set_presentation(int en) { (void)en; return 0; }
void     gl_renderer_stereo_dump_arm(const char *dir, int pairs) { (void)dir; (void)pairs; }
uint32_t gl_renderer_stereo_capture_records(GLRenderStereoCapture *out, uint32_t cap) { (void)out; (void)cap; return 0; }
void     gl_renderer_stereo_diag(GLRenderStereoDiag *out) { if (out) memset(out, 0, sizeof(*out)); }

uint64_t gl_renderer_perf_ticks(void) { return 0; }
uint64_t gl_renderer_perf_frequency(void) { return 1000000ull; }
int      gl_renderer_interpolation_owns_cadence(void) { return 0; }
void     gl_renderer_interpolation_diag(int *e, int *s, int *hf, double *hh, double *th, uint64_t *sw) {
    if (e) *e = 0;
    if (s) *s = 0;
    if (hf) *hf = 0;
    if (hh) *hh = 0.0;
    if (th) *th = 0.0;
    if (sw) *sw = 0;
}
void gl_renderer_runtime_diag(uint64_t out[6]) { if (out) memset(out, 0, 6 * sizeof(uint64_t)); }
void gl_renderer_scene_prim_counts(uint64_t *p, uint64_t *t) { if (p) *p = 0; if (t) *t = 0; }

void gl_renderer_present(const uint32_t *px, int sw, int sh, int lin, int f43, int cw,
                         uint64_t gc, uint64_t gf, uint64_t ge, uint64_t sg,
                         int slba, int dlba, uint32_t ds) {
    (void)px; (void)sw; (void)sh; (void)lin; (void)f43; (void)cw;
    (void)gc; (void)gf; (void)ge; (void)sg; (void)slba; (void)dlba; (void)ds;
}
int      gl_renderer_set_bezel(const void *rgba, int w, int h) { (void)rgba; (void)w; (void)h; return 0; }
int      gl_renderer_has_bezel(void) { return 0; }
void     gl_renderer_set_bloom(float s) { (void)s; }
float    gl_renderer_get_bloom(void) { return 0.0f; }
void     gl_renderer_set_post_shader(const char *path) { (void)path; }
int      gl_renderer_post_shader_loaded(void) { return 0; }
int      gl_renderer_post_shader_debug(char *out, int cap) { if (out && cap > 0) out[0] = '\0'; return 0; }
void     gl_renderer_bloom_debug(float s, float t, int tm, GlBloomInfo *out) {
    (void)s; (void)t; (void)tm; if (out) memset(out, 0, sizeof(*out));
}
int      gl_renderer_set_post_aa(int mode) { (void)mode; return 0; }
int      gl_renderer_post_aa(void) { return 0; }
uint64_t gl_renderer_post_aa_passes(void) { return 0; }
double   gl_renderer_post_aa_gpu_us(void) { return 0.0; }

void gl_renderer_present_blank(void) {}
int  gl_renderer_present_hold_last(void) { return 0; }
void gl_renderer_sync_cpu(void) {}
void gl_renderer_flush_cpu_uploads(void) {}
void gl_renderer_invalidate_present(void) {}
void gl_renderer_restage_vram_after_savestate(void) {}
void gl_renderer_set_cpu_auth_dual(int on) { (void)on; }
void gl_renderer_set_fmv_filter(int cfg) { (void)cfg; }
void gl_renderer_set_fmv_chroma_smoothing(int on) { (void)on; }
int  gl_renderer_fmv_chroma_smoothing(void) { return 0; }
uint64_t gl_renderer_fmv_chroma_frames(void) { return 0; }
void gl_renderer_note_present_depth24(int d24) { (void)d24; }
int  gl_renderer_cpu_auth_dual(void) { return 0; }

void gl_renderer_present_probe_reset(void) {}
void gl_renderer_present_probe_take(uint64_t *sd, uint64_t *swd, uint64_t *dmd, int *fr) {
    if (sd) *sd = 0;
    if (swd) *swd = 0;
    if (dmd) *dmd = 0;
    if (fr) *fr = 0;
}
int  gl_renderer_present_rect_dirty(int dx, int dy, int w, int h) { (void)dx; (void)dy; (void)w; (void)h; return 0; }
void gl_renderer_present_vram(int dx, int dy, int w, int h, int lin, int f43) {
    (void)dx; (void)dy; (void)w; (void)h; (void)lin; (void)f43;
}
int   gl_renderer_present_wide_fbo(int dx, int dy, int dh, int lin) { (void)dx; (void)dy; (void)dh; (void)lin; return 0; }
void  gl_renderer_set_display_aspect(int num, int den) { (void)num; (void)den; }
void  gl_renderer_set_scanlines(int on, float strength) { (void)on; (void)strength; }
int   gl_renderer_get_scanlines(float *strength) { if (strength) *strength = 0.0f; return 0; }
void  gl_renderer_set_post_gamma(float gamma) { (void)gamma; }
float gl_renderer_get_post_gamma(void) { return 1.0f; }
void  gl_renderer_set_wide_fast(int on) { (void)on; }

int  gl_renderer_pgxp_render_wanted(void) { return 0; }
void gl_renderer_set_pgxp_depth(int on) { (void)on; }
void gl_renderer_set_texture_lod(int mode, int aniso) { (void)mode; (void)aniso; }
int  gl_renderer_texture_lod(void) { return 0; }
int  gl_renderer_anisotropy(void) { return 0; }
void gl_renderer_set_accurate_blending(int on) { (void)on; }
int  gl_renderer_accurate_blending(void) { return 1; }
void gl_renderer_set_dithering(int mode) { (void)mode; }
int  gl_renderer_dithering(void) { return 1; }
int  gl_renderer_get_pgxp_depth(void) { return 0; }
void gl_renderer_set_pgxp_color_perspective(int on) { (void)on; }
int  gl_renderer_get_pgxp_color_perspective(void) { return 0; }
void gl_renderer_set_pgxp_seam(int mode) { (void)mode; }
int  gl_renderer_get_pgxp_seam(void) { return 0; }
void gl_renderer_set_pgxp_depth_threshold(float sz) { (void)sz; }
void gl_renderer_pgxp_depth_clear_reasons(uint64_t out[5]) { if (out) memset(out, 0, 5 * sizeof(uint64_t)); }
void gl_renderer_pgxp_render_stats(uint64_t *dt, uint64_t *dc, uint64_t *st) {
    if (dt) *dt = 0;
    if (dc) *dc = 0;
    if (st) *st = 0;
}

int  gl_renderer_scale_info(GlScaleInfo *out) { if (out) memset(out, 0, sizeof(*out)); return 0; }
void gl_renderer_set_dynamic_resolution(int on) { (void)on; }
int  gl_renderer_dynamic_resolution_ceiling(void) { return 0; }
int  gl_renderer_request_internal_scale(int scale) { (void)scale; return 0; }
int  gl_renderer_step_internal_scale_now(int scale) { (void)scale; return 0; }
int  gl_renderer_set_internal_scale_live(int scale) { (void)scale; return 0; }
int  gl_renderer_internal_scale_live_capable(void) { return 0; }
void gl_renderer_dynres_stats(GlDynresStats *out) { if (out) memset(out, 0, sizeof(*out)); }

void   gl_renderer_set_frame_generation(int on) { (void)on; }
void   gl_renderer_fg_source(const uint32_t id[3], const int32_t pc[9], const int32_t h[3],
                             const int32_t x[3], const int32_t y[3]) {
    (void)id; (void)pc; (void)h; (void)x; (void)y;
}
int    gl_renderer_frame_generation(void) { return 0; }
void   gl_renderer_frame_gen_configure(double rh, double gh) { (void)rh; (void)gh; }
double gl_renderer_frame_gen_real_share(void) { return 1.0; }
void   gl_renderer_set_frame_generation_method(int m) { (void)m; }
int    gl_renderer_frame_generation_method(void) { return 0; }
void   gl_renderer_frame_gen_hold(GlFgHold kind, double secs) { (void)kind; (void)secs; }
int    gl_renderer_frame_gen_json(char *out, int cap) { if (out && cap > 0) out[0] = '\0'; return 0; }
void   gl_renderer_frame_gen_counts(uint64_t *g, uint64_t *rp) { if (g) *g = 0; if (rp) *rp = 0; }
void   gl_renderer_frame_gen_costs(uint64_t *g, uint64_t *m, uint64_t *c) {
    if (g) *g = 0;
    if (m) *m = 0;
    if (c) *c = 0;
}
void gl_renderer_host_ledger(GlHostLedger *out) { if (out) memset(out, 0, sizeof(*out)); }
void gl_renderer_render_thread_measure(int on) { (void)on; }
void gl_renderer_render_thread_costs(GlRthCosts *out) { if (out) memset(out, 0, sizeof(*out)); }

int  gl_renderer_fit_wide_aspect(int dw, int *num, int *den) { (void)dw; (void)num; (void)den; return 0; }
int  gl_renderer_read_display_hires(int x, int y, int w, int h, uint32_t *out, int cap, int *ow, int *oh) {
    (void)x; (void)y; (void)w; (void)h; (void)out; (void)cap;
    if (ow) *ow = 0;
    if (oh) *oh = 0;
    return 0;
}
int  gl_renderer_capture_display_hires(uint32_t *out, int pitch, int x, int y, int w, int h) {
    (void)out; (void)pitch; (void)x; (void)y; (void)w; (void)h; return 0;
}
void gl_renderer_shutdown(void) {}

int      gl_renderer_fbo_peek(int x, int y, int w, int h, uint16_t *out) { (void)x; (void)y; (void)w; (void)h; (void)out; return 0; }
void     gl_renderer_diag(int *gd, int pending[5], int pack[5]) {
    if (gd) *gd = 0;
    if (pending) memset(pending, 0, 5 * sizeof(int));
    if (pack) memset(pack, 0, 5 * sizeof(int));
}
uint64_t gl_renderer_coh_total(void) { return 0; }
int      gl_renderer_coh_get(uint64_t seq, GlCohEvent *out) { (void)seq; (void)out; return 0; }
uint64_t gl_renderer_pres_total(void) { return 0; }
int      gl_renderer_pres_get(uint64_t seq, GlPresEvent *out) { (void)seq; (void)out; return 0; }

int      gl_renderer_perf_aggregate(int wf, double out[18]) { (void)wf; if (out) memset(out, 0, 18 * sizeof(double)); return 0; }
int      gl_renderer_perf_latest_gpu(double *sm, double *pm, uint32_t *af) { (void)sm; (void)pm; (void)af; return 0; }
void     gl_renderer_set_ws_ablate(int mode) { (void)mode; }
int      gl_renderer_get_ws_ablate(void) { return 0; }
uint64_t gl_renderer_perf_prim_split(double *tf) { if (tf) *tf = 0.0; return 0; }
void     gl_renderer_note_wide_triangle_recovery(int en) { (void)en; }
uint64_t gl_renderer_wide_triangle_recovery_count(void) { return 0; }
int      gl_renderer_projective_supported(void) { return 0; }
void     gl_renderer_draw_projected_triangle(const PSXProjectedVertex v[3], uint16_t tp,
                                             uint16_t cx, uint16_t cy, int raw, int semi, int persp) {
    (void)v; (void)tp; (void)cx; (void)cy; (void)raw; (void)semi; (void)persp;
}
void gl_renderer_batch_diag(uint64_t out[9]) { if (out) memset(out, 0, 9 * sizeof(uint64_t)); }
int  gl_renderer_batch_sites(int kind, int *lines, uint64_t *counts, int cap) {
    (void)kind; (void)lines; (void)counts; (void)cap; return 0;
}
void gl_renderer_set_texture_window_batching(int on) { (void)on; }
int  gl_renderer_get_texture_window_batching(void) { return 0; }

int  gl_renderer_render_thread_start(int mf) { (void)mf; return 0; }
void gl_renderer_render_thread_stop(void) {}
int  gl_renderer_render_thread_active(void) { return 0; }
int  gl_renderer_vendor_is_nvidia(void) { return 0; }
void gl_renderer_render_thread_frame_boundary(void) {}
void gl_renderer_render_thread_sync(const char *reason) { (void)reason; }
int  gl_renderer_render_thread_json(char *out, size_t cap) { if (out && cap) out[0] = '\0'; return 0; }
void gl_renderer_set_present_thread(int on, int slots) { (void)on; (void)slots; }
int  gl_renderer_present_thread_active(void) { return 0; }
int  gl_renderer_present_thread_json(char *out, size_t cap) { if (out && cap) out[0] = '\0'; return 0; }
int  gl_renderer_fbo_peek_deferred(int x, int y, int w, int h, uint16_t *out) {
    (void)x; (void)y; (void)w; (void)h; (void)out; return 0;
}
void gl_renderer_ring_capture(uint32_t frame, int wide, int bx, int dy, int dh,
                              int cx, int cy, int cw, int ch) {
    (void)frame; (void)wide; (void)bx; (void)dy; (void)dh; (void)cx; (void)cy; (void)cw; (void)ch;
}

const GpuRenderBackend *gl_backend_get(void) { return NULL; }

/* Non-header globals & helpers referenced by gpu_sw_renderer.c / debug_server.c */
int g_ws_bd_stretch_on   = 1;
int g_ws_bd_stretch_pct  = 0;
int g_ws_bd_phase_thresh = 24;
int g_ws_bd_phase_mode   = 1;
int g_bdg_applied = 0, g_bdg_prims = 0, g_bdg_clearx = -999999;
int g_bdg_cur = 0, g_bdg_base = 0, g_bdg_w = 0, g_bdg_off = 0;

int gl_renderer_get_wide_fast(void) { return 0; }
int gl_renderer_vram_diff(uint32_t *count, int bbox[4], int samples[8][2], uint16_t samples_px[8][2]) { (void)count; (void)bbox; return 0; }

int  psx_mod_openxr_enable(int enabled) { (void)enabled; return 0; }
void psx_mod_openxr_recenter(void) {}
