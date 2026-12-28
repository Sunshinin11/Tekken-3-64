/* Vertices dos lutadores no RSP (rsp_t3vp.S). A CPU pede todas as partes de uma vez, segue trabalhando e colhe na mesma ordem. */
#include <libdragon.h>
#include <rspq_constants.h>
#include <string.h>
typedef struct { int16_t rot[3][3], light[3][3], color[3][3]; int32_t t[3], back[3], far_color[3], cx, cy, h; } VIEW;
extern VIEW m3;
DEFINE_RSP_UCODE(rsp_t3vp);
static uint32_t s_ovl; static rspq_syncpoint_t s_sp; static bool s_pend;
#define MAXV 4096
static uint32_t s_scr[MAXV] __attribute__((aligned(16))); static uint16_t s_dep[MAXV] __attribute__((aligned(16)));
static struct { const void *src; uint16_t n, at; } s_job[128]; static int s_nj, s_take, s_at;

static inline void row(uint16_t *o, const int16_t *r, int32_t t) {
    o[0] = t; o[1] = ((t - (int16_t)t) >> 16) * 4;
    for (int i = 0; i < 3; i++) o[2 + i * 2] = r[i] << 4, o[3 + i * 2] = r[i] >> 12;
}
static bool job(const void *src, int n) {
    int a = (n + 7) & ~7;
    if (s_nj == 128 || s_at + a > MAXV || n <= 0 || n > 511) return false;
    uintptr_t p = (uintptr_t)src & ~15, e = ((uintptr_t)src + n * 8 + 15) & ~15; data_cache_hit_writeback((void *)p, e - p);
    s_job[s_nj].src = src; s_job[s_nj].n = n; s_job[s_nj++].at = s_at; return true;
}
void vp_begin(void) {
    if (!s_ovl) s_ovl = rspq_overlay_register(&rsp_t3vp);
    s_nj = s_take = s_at = 0; s_pend = false;
    rspq_write(s_ovl, 0, 0, (uint32_t)m3.h << 16 | ((m3.h / 2 + 1) ^ 0x8000), (uint32_t)m3.cx << 16, (uint32_t)m3.cy << 16);
    uint16_t r[24] __attribute__((aligned(4))); for (int i = 0; i < 3; i++) row(r + i * 8, m3.color[i], m3.back[i]);
    const uint32_t *w = (const uint32_t *)r;
    rspq_write(s_ovl, 2, 0, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]);
}
extern uint32_t vp_mode;                 /* 0x8000: lutadores com z-buffer (z linear na tela e cor pronta para o RDP) */
static void send(int cmd, const void *src, int n, uint32_t *o, uint32_t a3, const int16_t (*m)[3], const int32_t *t) {
    uint16_t r[24] __attribute__((aligned(4))); for (int i = 0; i < 3; i++) row(r + i * 8, m[i], t ? t[i] : 0);
    const uint32_t *w = (const uint32_t *)r;
    rspq_write(s_ovl, cmd, n | vp_mode, PhysicalAddr(src), PhysicalAddr(o), a3, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]);
    s_at += ((n & 511) + 7) & ~7;
}
void vp_proj(const void *src, int n) {
    int at = s_at; if (!job(src, n)) return; int a = (n + 7) & ~7;
    data_cache_hit_invalidate(s_scr + at, a * 4); data_cache_hit_invalidate(s_dep + at, a * 2);
    send(1, src, n, s_scr + at, PhysicalAddr(s_dep + at), m3.rot, m3.t);
}
void vp_light(const void *src, int n, uint32_t rgbc) {
    int at = s_at; if (!job(src, n)) return; int a = (n + 7) & ~7;
    data_cache_hit_invalidate(s_scr + at, a * 4);
    send(3, src, n, s_scr + at, rgbc, m3.light, NULL);
}
void vp_proj_to(const void *src, int n, void *scr, void *dep) { uint32_t m = vp_mode; vp_mode = 0; int at = s_at; send(1, src, n | 0x4000, scr, PhysicalAddr(dep), m3.rot, m3.t); s_at = at; vp_mode = m; }
/* peca inteira (fig.inc): a CPU nao le nada de volta */
typedef struct { const uint32_t *key, *src, *nrm; uint8_t *prg; uint16_t n, nl; uint8_t len, ok; } FigVtx;
int vp_info(int *h) { *h = m3.h; return m3.t[2]; }
static inline void rows(rspq_write_t *w, const int16_t (*m)[3], const int32_t *t) {
    for (int i = 0; i < 3; i++) {
        int32_t x = t ? t[i] : 0; rspq_write_arg(w, (uint32_t)x << 16 | (uint16_t)(((x - (int16_t)x) >> 16) * 4));
        for (int k = 0; k < 3; k++) { int r = m[i][k]; rspq_write_arg(w, (uint32_t)r << 20 | (uint16_t)(r >> 12)); }
    }
}
void vp_part_send(const FigVtx *f, uint8_t *out, uint32_t rgb) {
    rspq_write_t w = rspq_write_begin(s_ovl, 4, 16);
    rspq_write_arg(&w, f->n | 0x8000 | f->len << 16); rspq_write_arg(&w, PhysicalAddr(f->prg)); rspq_write_arg(&w, PhysicalAddr(out)); rspq_write_arg(&w, PhysicalAddr(f->src));
    rows(&w, m3.rot, m3.t); rspq_write_end(&w);
    w = rspq_write_begin(s_ovl, 5, 16);
    rspq_write_arg(&w, f->nl | 0x8000); rspq_write_arg(&w, PhysicalAddr(f->nrm)); rspq_write_arg(&w, 0); rspq_write_arg(&w, rgb);
    rows(&w, m3.light, NULL); rspq_write_end(&w);
}
void vp_end(void) { s_sp = rspq_syncpoint_new(); rspq_flush(); s_pend = true; }
static int take(const void *src, int n) {
    if (s_take == s_nj || s_job[s_take].src != src || s_job[s_take].n != n) return -1;
    if (s_pend) { rspq_syncpoint_wait(s_sp); s_pend = false; }
    return s_job[s_take++].at;
}
int vp_take_proj(const void *src, uint32_t *scr, uint16_t *dep, int n) {
    int a = take(src, n); if (a < 0) return 0;
    const uint32_t *s = s_scr + a; const uint16_t *d = s_dep + a;
    for (int i = 0; i < n; i++) scr[i] = s[i], dep[i] = d[i];
    return 1;
}
int vp_take_light(const void *src, uint32_t *out, int n) {
    int a = take(src, n); if (a < 0) return 0;
    const uint32_t *s = s_scr + a; for (int i = 0; i < n; i++) out[i] = s[i];
    return 1;
}
