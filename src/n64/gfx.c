/* Desenho nativo do Tekken 3 no N64. O jogo entrega a lista de poligonos em 368x480; aqui ela vira comandos do RDP em 320x240. */
#include <libdragon.h>
#include <math.h>
#include <string.h>
#include <malloc.h>
#define HOT __attribute__((noinline))
#define COLD __attribute__((noinline))
#include "gfx_base.inc"

#define SCR_W 368
#define SCR_H 480
static const float KX = 320.0f / SCR_W, KY = 240.0f / SCR_H;
static int s_tpage, s_ofx, s_ofy;

static void sc_apply(int x0, int y0, int x1, int y1) {
    s_scx0 = (int)(x0 * KX); s_scy0 = (int)(y0 * KY); s_scx1 = (int)ceilf(x1 * KX); s_scy1 = (int)ceilf(y1 * KY);
    if (s_scx0 < 0) s_scx0 = 0; if (s_scy0 < 0) s_scy0 = 0; if (s_scx1 > 320) s_scx1 = 320; if (s_scy1 > 240) s_scy1 = 240;
    if (s_scx1 <= s_scx0) s_scx1 = s_scx0 + 1; if (s_scy1 <= s_scy0) s_scy1 = s_scy0 + 1;
    W2(OP(C_SCISSOR) | (s_scx0 << 14) | (s_scy0 << 2), (s_scx1 << 14) | (s_scy1 << 2));
}
static int s_cx0, s_cy0;

static HOT void poly_pass(const TVtx *t, int n, int tp, int semi, int raw, int lit, int pal, int depth) {
    set_blend(semi, (tp >> 5) & 3, depth < 2);
    if (lit) set_comb(K_TEXSHADE); else if (raw) set_comb(K_TEX);
    else { set_comb(K_TEXFLAT); set_prim(((int)t[0].r << 16) | ((int)t[0].g << 8) | (int)t[0].b); }
    draw_tex_tri(&t[0], &t[1], &t[2], tp, pal, lit ? 3 : 1);
    if (n == 4) draw_tex_tri(&t[1], &t[3], &t[2], tp, pal, lit ? 3 : 1);
}
/* transparencia que soma (tons luminosos: golpes, faiscas). O RDP nao soma sem estourar; aqui o brilho do ponto e a propria transparencia */
static COLD void add_setup(PalEnt *e, int abr, int r, int g, int b) {
    int mx = r > g ? r : g; if (b > mx) mx = b; if (mx < 1) mx = 1;
    int a = mx * 2; if (abr == 3) a >>= 2; if (a > 255) a = 255;
    uint32_t hi = 0, lo = 0; int m[3] = { r, g, b };
    for (int k = 0; k < 3; k++) hi = hi << 8 | e->cb[k] * m[k] / mx, lo = lo << 8 | e->ca[k] * m[k] / mx;
    set_mode(B_ADD, 1); set_comb(K_ADD); s_st_prim = hi << 8 | a;
    W2(OP(C_SYNC_PIPE), 0); W2(OP(C_PRIM), s_st_prim); W2(OP(0x3B), lo << 8 | 0xFF);
}
/* mistura pelo brilho de cada canto. abr 1/3 soma (cor do tom, transparencia = brilho), 2 subtrai (preto) */
static void shade_alpha(TVtx *d, const TVtx *s, int n, int abr) {
    TVtx q[4]; for (int i = 0; i < 4; i++) q[i] = s[i < n ? i : n - 1];
    additive_shade(q);
    for (int i = 0; i < n; i++) { d[i] = q[i]; if (abr == 2) d[i].r = d[i].g = d[i].b = 0; else if (abr == 3) d[i].a *= 0.25f; }
}
/* 256 cores transparente (tela de escolha). O jogo faz o retrato sumir com duas camadas: uma mascara branca que subtrai do fundo e o
 * retrato somado por cima. As duas juntas sao uma mistura comum entre retrato e fundo, e e assim que sai aqui */
static uint32_t s_mask[3];
static COLD void poly_tex8s(const TVtx *t, int n, int tp, uint16_t clut) {
    int abr = tp >> 5 & 3; TVtx d[4];
    if (abr == 0) { tlut8_bind(clut); poly_pass(t, n, tp, 1, 0, 1, 0, 1); return; }
    uint32_t k0 = (uint32_t)(int)(t[0].x * 4) << 16 | ((int)(t[0].y * 4) & 0xFFFF), k1 = (uint32_t)(int)(t[n - 1].x * 4) << 16 | ((int)(t[n - 1].y * 4) & 0xFFFF);
    if (abr == 2) {
        int x = (clut & 0x3F) * 16, y = (clut >> 6) & 0x1FF; bool white = true; for (int i = 1; i < 256 && white; i++) if (word_raw(y, (x + i) & 1023) != 0xFFFF) white = false;
        if (white) { s_mask[0] = k0; s_mask[1] = k1; s_mask[2] = s_frame; return; }
    }
    shade_alpha(d, t, n, abr);
    if (abr == 1 && s_mask[0] == k0 && s_mask[1] == k1 && s_mask[2] == s_frame) { s_mask[2] = 0; tlut8_bind(clut); set_mode(B_SHADE, 1); }
    else { tlut8_bind(clut | 0x8000); set_mode(B_ADD, 1); }
    set_comb(K_TEXSHADE);
    draw_tex_tri(&d[0], &d[1], &d[2], tp, 0, 3); if (n == 4) draw_tex_tri(&d[1], &d[3], &d[2], tp, 0, 3);
}
static HOT void poly_tex(const TVtx *t, int n, int tp, uint16_t clut, int semi, int raw, int lit) {
    int depth = (tp >> 7) & 3; if (depth == 3) depth = 2;
    if (depth == 1 && semi) { poly_tex8s(t, n, tp, clut); return; }
    if (depth) { if (depth == 1) tlut8_bind(clut); poly_pass(t, n, tp, semi, raw, lit, 0, depth); return; }
    PalEnt *e = pal_get(clut, 0);
    int abr = tp >> 5 & 3;
    if (semi && (abr & 1) && e->has_stp) {
        if (e->has_opq) { poly_pass(t, n, tp, 0, raw, lit, tlut4_bind(pal_get(clut, 1)), 0); room(); }
        e = pal_get(clut, 3); int p = tlut4_bind(e);
        if (raw) add_setup(e, abr, 128, 128, 128);
        else { int r = 0, g = 0, b = 0; for (int i = 0; i < n; i++) r += (int)t[i].r, g += (int)t[i].g, b += (int)t[i].b; add_setup(e, abr, r / n >> 1, g / n >> 1, b / n >> 1); }
        draw_tex_tri(&t[0], &t[1], &t[2], tp, p, 1); if (n == 4) draw_tex_tri(&t[1], &t[3], &t[2], tp, p, 1);
        return;
    }
    if (!semi || !e->has_stp) poly_pass(t, n, tp, 0, raw, lit, tlut4_bind(e), 0);
    else if (!e->has_opq) poly_pass(t, n, tp, 1, raw, lit, tlut4_bind(e), 0);
    else { poly_pass(t, n, tp, 0, raw, lit, tlut4_bind(pal_get(clut, 1)), 0); room(); poly_pass(t, n, tp, 1, raw, lit, tlut4_bind(pal_get(clut, 2)), 0); }
}
static HOT void rect_tex(int x, int y, int w, int h, int u, int v, int tp, uint16_t clut, int semi, int raw, uint32_t rgb) {
    int depth = (tp >> 7) & 3, pw, ph; if (depth == 3) depth = 2;
    for (int pass = 0; pass < 2; pass++) {
        int pal = 0, sm = semi;
        if (depth == 0) {
            PalEnt *e = pal_get(clut, 0);
            if (semi && e->has_stp && e->has_opq) { sm = pass; e = pal_get(clut, 1 + pass); } else { if (pass) break; if (!e->has_stp) sm = 0; }
            pal = tlut4_bind(e);
        } else { if (pass) break; if (depth == 1) tlut8_bind(clut); }
        set_blend(sm, (tp >> 5) & 3, depth < 2);
        if (raw) set_comb(K_TEX); else { set_comb(K_TEXFLAT); set_prim(rgb); }
        tex_pick(depth, w, h, &pw, &ph);
        for (int b = 0; b < h; b += ph) for (int a = 0; a < w; a += pw) {
            int ww = w - a < pw ? w - a : pw, hh = h - b < ph ? h - b : ph;
            float fx0 = (x + a) * KX, fy0 = (y + b) * KY, fx1 = (x + a + ww) * KX, fy1 = (y + b + hh) * KY;
            int X0 = (int)(fx0 * 4 + 0.5f), Y0 = (int)(fy0 * 4 + 0.5f), X1 = (int)(fx1 * 4 + 0.5f), Y1 = (int)(fy1 * 4 + 0.5f);
            if (X1 <= s_scx0 * 4 || Y1 <= s_scy0 * 4 || X0 >= s_scx1 * 4 || Y0 >= s_scy1 * 4) continue;
            room(); int su = tex_bind(tp, (u + a) & 255, (v + b) & 255, ww, hh, pal);
            int s = su * 32, t = 0;
            if (X0 < 0) { s += (int)(-X0 * 8 / KX); X0 = 0; } if (Y0 < 0) { t += (int)(-Y0 * 8 / KY); Y0 = 0; }
            W2(OP(C_TEXRECT) | (X1 << 12) | Y1, (T_DRAW << 24) | (X0 << 12) | Y0);
            W2(((uint32_t)(s & 0xFFFF) << 16) | (t & 0xFFFF), ((uint32_t)(1024 / KX) << 16) | (uint32_t)(1024 / KY));
        }
    }
}
static inline void rect_fill(int x, int y, int w, int h) {
    int X0 = (int)(x * KX + 0.5f), Y0 = (int)(y * KY + 0.5f), X1 = (int)((x + w) * KX + 0.5f), Y1 = (int)((y + h) * KY + 0.5f);
    if (X1 == X0) X1++; if (Y1 == Y0) Y1++;
    s_w = put_fill(s_w, X0, Y0, X1, Y1, s_scx0, s_scy0, s_scx1, s_scy1);
}
static inline int s11(uint32_t v) { return ((int32_t)(v << 21)) >> 21; }
static inline int m2(int v) { return v < 128 ? v * 2 : 255; }
static inline void vtx_xy(TVtx *t, uint32_t w) { t->x = (s11(w) + s_ofx) * KX; t->y = (s11(w >> 16) + s_ofy) * KY; }
static inline void vtx_rgb(TVtx *t, uint32_t c, int tex) { int r = c & 255, g = c >> 8 & 255, b = c >> 16 & 255; if (tex) { r = m2(r); g = m2(g); b = m2(b); } t->r = r; t->g = g; t->b = b; t->a = 255; }


/* ------------------------------------------------------------------ poligonos pelo RSP (rsp_t3gpu.S, vindo do Driver 2) */
DEFINE_RSP_UCODE(rsp_t3gpu);
static uint32_t s_ovl; static bool s_inrsp;
enum { T3_OFFSET = 0, T3_ALPHA = 1, T3_RESYNC = 4, T3_END = 6, T3_FT4 = 7, T3_GT3 = 8, T3_GT4 = 9, T3_TEX8 = 10, T3_F3 = 2, T3_F4 = 3 };
static struct { uint32_t tp, uv, sz; uint16_t *pal; } s_t8;      /* textura de 8 bits presa no RSP */
static int s_rflat;
static int s_rofx, s_rofy;
static int s_rmix;                                               /* mistura ativa no trecho do RSP: 0 = opaco */
/* troca o modo do RDP no meio do trecho do RSP. k: B_OPAQUE, B_CONST, B_SUB, B_ADD */
static COLD void rsp_mix(int k, int fog) {
    rdpq_sync_pipe(); s_rmix = k | fog << 4; s_rflat = 0;
    rdpq_set_other_modes_raw(s_som[k][1]); rdpq_set_combiner_raw(s_cc[k == B_ADD ? K_ADD : K_TEXSHADE]);
    if (k == B_CONST || k == B_SUB) rdpq_set_fog_color(RGBA32(0, 0, 0, fog));
}
static COLD void to_rsp(void) {
    list_submit();
    rdpq_set_other_modes_raw(s_som[B_OPAQUE][1]); rdpq_set_combiner_raw(s_cc[K_TEXSHADE]);
    rdpq_set_tile(TILE6, FMT_RGBA16, 0, 32, NULL); rdpq_set_tile(TILE0, FMT_CI4, 0, 32, NULL); rdpq_set_tile_size(TILE0, 0, 0, 64, 64);
    rspq_write(s_ovl, T3_RESYNC, 1, PhysicalAddr(s_palmem), PhysicalAddr(texmem), 0);
    s_rofx = 0x7FFF; s_inrsp = true; s_t8.pal = NULL; s_rflat = 0; s_rmix = 0;
}
static COLD void to_cpu(void) {
    rspq_write(s_ovl, T3_END); s_inrsp = false;
    s_st_mode = s_st_comb = s_st_line = s_st_fog = -1; s_st_prim = 0; s_img = -1; s_tm.w = 0; s_tlut256 = NULL;
    for (int i = 0; i < 16; i++) s_tlut[i].mem = NULL;
    room(); W2(OP(C_SYNC_PIPE), 0); W2(OP(C_SYNC_TILE), 0); W2(OP(C_SYNC_LOAD), 0); W2(OP(C_BLEND), 1);
}
static inline uint32_t mod2w(uint32_t c) { uint32_t t = c & 0x808080; c = ((c & 0x7F7F7F) << 1) | (t - (t >> 7)) | t; return (c & 0xFF) << 16 | (c & 0xFF00) | (c >> 16 & 0xFF); }
#define ROT(v) ((v) << 16 | (v) >> 16)
#define UVS(v) (((v) & 0xFF) << 24 | ((v) & 0xFF00) << 8)
/* soma: ver add_setup */
static COLD void rsp_add(PalEnt *e, int abr, int r, int g, int b) {
    int mx = r > g ? r : g; if (b > mx) mx = b; if (mx < 1) mx = 1;
    int a = mx * 2; if (abr == 3) a >>= 2; if (a > 255) a = 255;
    int m[3] = { r, g, b }; uint8_t hi[3], lo[3]; for (int k = 0; k < 3; k++) hi[k] = e->cb[k] * m[k] / mx, lo[k] = e->ca[k] * m[k] / mx;
    rdpq_sync_pipe(); rdpq_set_prim_color(RGBA32(hi[0], hi[1], hi[2], a)); rdpq_set_env_color(RGBA32(lo[0], lo[1], lo[2], 255));
}
/* poligono de 4 bits opaco, textura ate 64x64: vai como esta na RAM. false = o caminho da CPU desenha */
static HOT bool rsp_poly(const uint32_t *w, uint32_t c) {
    int g = c >> 4 & 1, q = c >> 3 & 1, n = 3 + q, st = 2 + g;
    const uint32_t *x = w + 1; uint32_t t0 = x[1], t1 = x[1 + st], t2 = x[1 + 2 * st], t3 = q ? x[1 + 3 * st] : t2;
    uint32_t tp = t1 >> 16; int d8 = (tp >> 7) & 3; if (d8 > 1 || (d8 && (c & 2))) return false;
    int minx = 9999, maxx = -9999, miny = 9999, maxy = -9999;
    for (int k = 0; k < n; k++) { uint32_t v = x[k * st]; int a = s11(v), b = s11(v >> 16); if (a < minx) minx = a; if (a > maxx) maxx = a; if (b < miny) miny = b; if (b > maxy) maxy = b; }
    if ((maxx + s_ofx) * 320 <= s_scx0 * SCR_W || (minx + s_ofx) * 320 >= s_scx1 * SCR_W || maxy + s_ofy <= s_scy0 * 2 || miny + s_ofy >= s_scy1 * 2) { s_tpage = (s_tpage & 0x600) | (tp & 0x1FF); return true; }
    int u0 = t0 & 255, u1 = u0, v0 = t0 >> 8 & 255, v1 = v0;
    #define MM(t) { int a = (t) & 255, b = (t) >> 8 & 255; if (a < u0) u0 = a; if (a > u1) u1 = a; if (b < v0) v0 = b; if (b > v1) v1 = b; }
    MM(t1) MM(t2) MM(t3)
    int uw = u1 - u0, vh = v1 - v0; if (uw > 63 || vh > 63) return false;
    int hx = ((tp & 15) << 6) + (u0 >> (2 - d8)), nw = (u1 >> (2 - d8)) - (u0 >> (2 - d8)) + 1, y = ((tp & 16) << 4) + v0;
    if (hx + nw > 1024 || !tex_direct(d8 ? F_CI8 : F_CI4, hx, nw, y, vh + 1)) return false;
    PalEnt *se = NULL; uint32_t key = 0, mn = (uint32_t)u0 << 8 | v0, sz = (uint32_t)(uw ? uw : 1) << 8 | (vh ? vh : 1), pg = tp; uint16_t *p8 = NULL; int su = u0 & 1, line = (uw + 1 + su + 7) >> 3;
    if (d8) { if (line * 8 * (vh + 1) > 2048 || carga_perigosa(hx, nw)) return false; p8 = pal256_get(t0 >> 16); }
    else { if (s_palnext >= PAL_MEM - 1 && s_inrsp) to_cpu(); PalEnt *e = pal_get(t0 >> 16, 0); if ((c & 2) && e->has_stp) { if (s_palnext >= PAL_MEM - 3) return false; se = e; } key = (uint32_t)(e->mem - s_palmem[0]) / 16 + 1; }
    if (!s_inrsp) to_rsp();
    if (s_rflat) { rdpq_set_combiner_raw(s_cc[K_TEXSHADE]); s_rflat = 0; }
    if (s_rofx != s_ofx || s_rofy != s_ofy) { s_rofx = s_ofx; s_rofy = s_ofy; rspq_write(s_ovl, T3_OFFSET, 0, (uint32_t)s_ofx << 16 | (s_ofy & 0xFFFF)); }
    if (d8) {
        pg = tp | 0x8000;
        if (s_t8.pal != p8 || s_t8.uv != mn || s_t8.sz != sz || s_t8.tp != tp) {
            s_t8.pal = p8; s_t8.uv = mn; s_t8.sz = sz; s_t8.tp = tp;
            rspq_write(s_ovl, T3_TEX8, 0, PhysicalAddr(p8), (uint32_t)(u0 - su) << 16 | v0, 0x35100000u | line << 9,
                       0x34000000u | hx << 14 | y << 2, 0x06000000u | (hx + nw - 1) << 14 | (y + vh) << 2, 0x35480000u | line << 9);
        }
    } else s_t8.pal = NULL;
    s_tpage = (s_tpage & 0x600) | (tp & 0x1FF);
    uint32_t c0 = (c & 1) ? 0xFFFFFF : mod2w(w[0]);
    int np = 1, pv[2], pm[2], abr = tp >> 5 & 3;
    if (se) {                                                    /* transparente: a parte opaca da paleta primeiro, depois a que mistura */
        static const uint8_t fg[4] = { 128, 217, 64, 51 }; int k = abr & 1 ? B_ADD : abr == 2 ? B_SUB | fg[2] << 4 : B_CONST | fg[0] << 4;
        np = 0; if (se->has_opq) pv[np] = 1, pm[np++] = 0; pv[np] = abr & 1 ? 3 : se->has_opq ? 2 : 0; pm[np++] = k;
    }
    for (int ps = 0; ps < np; ps++) {
    if (se) { PalEnt *e = pal_get(t0 >> 16, pv[ps]); key = (uint32_t)(e->mem - s_palmem[0]) / 16 + 1; se = e; }
    int mx = se ? pm[ps] : 0; if (__builtin_expect(s_rmix != mx, 0)) rsp_mix(mx & 15, mx >> 4);
    if (mx == B_ADD) {
        int r = 128, gg = 128, bb = 128; if (!(c & 1)) { if (g) { r = gg = bb = 0; for (int k = 0; k < n; k++) { uint32_t v = w[k * 3]; r += v & 255; gg += v >> 8 & 255; bb += v >> 16 & 255; } r /= n; gg /= n; bb /= n; } else r = w[0] & 255, gg = w[0] >> 8 & 255, bb = w[0] >> 16 & 255; }
        rsp_add(se, abr, r, gg, bb);
    }
    if (!g) {
        if (q) rspq_write(s_ovl, T3_FT4, c0, ROT(x[0]), UVS(t0) | key, ROT(x[2]), UVS(t1) | pg, ROT(x[4]), UVS(t2) | mn, ROT(x[6]), UVS(t3) | sz);
        else rspq_write(s_ovl, T3_GT3, c0, ROT(x[0]), UVS(t0) | key, (sz >> 8) << 24 | c0, ROT(x[2]), UVS(t1) | pg, sz << 24 | c0, ROT(x[4]), UVS(t2) | mn);
    } else {
        uint32_t c1 = (c & 1) ? c0 : mod2w(w[3]), c2 = (c & 1) ? c0 : mod2w(w[6]);
        if (q) rspq_write(s_ovl, T3_GT4, c0, ROT(x[0]), UVS(t0) | key, c1, ROT(x[3]), UVS(t1) | pg, c2, ROT(x[6]), UVS(t2) | mn, (c & 1) ? c0 : mod2w(w[9]), ROT(x[9]), UVS(t3) | sz);
        else rspq_write(s_ovl, T3_GT3, c0, ROT(x[0]), UVS(t0) | key, (sz >> 8) << 24 | c1, ROT(x[3]), UVS(t1) | pg, sz << 24 | c2, ROT(x[6]), UVS(t2) | mn);
    }
    }
    return true;
}
/* poligono liso opaco */
static HOT bool rsp_flat(const uint32_t *w, uint32_t c) {
    if (c & 0x12) return false;                              /* degrade e transparente: pela CPU */
    int q = c >> 3 & 1; if (!s_inrsp) to_rsp();
    if (s_rmix) rsp_mix(0, 0);
    if (!s_rflat) { rdpq_set_combiner_raw(s_cc[K_SHADE]); s_rflat = 1; }
    if (s_rofx != s_ofx || s_rofy != s_ofy) { s_rofx = s_ofx; s_rofy = s_ofy; rspq_write(s_ovl, T3_OFFSET, 0, (uint32_t)s_ofx << 16 | (s_ofy & 0xFFFF)); }
    uint32_t col = (w[0] & 0xFF) << 16 | (w[0] & 0xFF00) | (w[0] >> 16 & 0xFF);
    if (q) rspq_write(s_ovl, T3_F4, col, ROT(w[1]), ROT(w[2]), ROT(w[3]), ROT(w[4])); else rspq_write(s_ovl, T3_F4, col, ROT(w[1]), ROT(w[2]), ROT(w[3]), ROT(w[3]));
    return true;
}
#define CPUSEG() do { if (__builtin_expect(s_inrsp, 0)) to_cpu(); } while (0)
#include "fig.inc"
static int state_word(uint32_t w) {
    switch (w >> 24) {
        case 0xE1: s_tpage = w & 0x9FF; return 1;
        case 0xE2: case 0xE6: return 1;
        case 0xE3: s_cx0 = w & 1023; s_cy0 = w >> 10 & 511; return 1;
        case 0xE4: { CPUSEG(); sc_apply(s_cx0, s_cy0, (w & 1023) + 1, (w >> 10 & 511) + 1); return 1; }
        case 0xE5: s_ofx = s11(w); s_ofy = s11(w >> 11); return 1;
    }
    return 0;
}
/* telas que o jogo desenha uma vez e deixa na tela (faixa dos lutadores na escolha). Marca 0xB2 na lista: bit 16 = guarda da linha y
 * para baixo quando o quadro acabar, sem ele = repoe. Fica no z-buffer, que so a luta usa */
static int s_keep;
/* guarda: a CPU copia, com a imagem ja pronta. Uma vez por tela */
static COLD void keep_save(const surface_t *fb, int y) {
    rspq_wait(); const uint64_t *s = (const uint64_t *)((uint8_t *)UncachedAddr(fb->buffer) + y * 640); uint64_t *d = (uint64_t *)((uint8_t *)UncachedAddr(s_zbuf.buffer) + y * 640);
    for (int n = (240 - y) * 80; n > 0; n--) *d++ = *s++;
}
/* repoe: retangulos com textura de 64 x 32, na lista, como o resto da tela. A copia do RDP (modo COPY, logo depois de um SYNC_FULL no meio do
 * quadro) travava o console na primeira tira; nos emuladores funcionava */
static COLD void keep_word(uint32_t w) {
    int y0 = (w & 0x3FF) / 2; if (w & 0x10000) { s_keep = y0; return; }
    CPUSEG(); room(); W2(OP(C_SYNC_PIPE), 0);
    W2(OP(C_OTHER) | ((uint32_t)(s_som_plain >> 32) & 0xFFFFFF), (uint32_t)s_som_plain); s_st_mode = s_st_comb = -1; set_comb(K_TEX);
    W2(OP(C_SCISSOR), (320 << 14) | (240 << 2)); set_image(1, s_zbuf.buffer, 320);
    for (int y = y0; y < 240; y += 32) for (int x = 0; x < 320; x += 64) {
        int h = 240 - y < 32 ? 240 - y : 32; room(); W2(OP(C_SYNC_LOAD), 0); W2(OP(C_SYNC_TILE), 0);
        W2(OP(C_SET_TILE) | (2 << 19) | (16 << 9), T_LOAD << 24);
        W2(OP(C_LOAD_TILE) | (x << 14) | (y << 2), (T_LOAD << 24) | ((x + 63) << 14) | ((y + h - 1) << 2));
        W2(OP(C_SET_TILE) | (2 << 19) | (16 << 9), T_DRAW << 24); W2(OP(C_TILE_SIZE), (T_DRAW << 24) | (63 << 14) | ((h - 1) << 2));
        W2(OP(C_TEXRECT) | ((x + 64) << 14) | ((y + h) << 2), (T_DRAW << 24) | (x << 14) | (y << 2)); W2(0, (1024 << 16) | 1024);
    }
    room(); W2(OP(C_SYNC_PIPE), 0); W2(OP(C_SCISSOR) | (s_scx0 << 14) | (s_scy0 << 2), (s_scx1 << 14) | (s_scy1 << 2)); s_tm.w = 0;
}
static HOT void packet(const uint32_t *w, int len) {
    int i = 0;
    while (i < len) {
        uint32_t c0 = w[i], c = c0 >> 24;
        if (c >= 0xE1 && c <= 0xE6) { state_word(c0); i++; continue; }
        if (c < 2) { i++; continue; }
        if ((c >> 5) == 1) {
#ifndef NORSP
            if ((c & 4) && rsp_poly(w + i, c)) { int q = c >> 3 & 1, g = c >> 4 & 1; i += (3 + q) * (2 + g) + !g; continue; }
            if (!(c & 4) && rsp_flat(w + i, c)) { i += 4 + (c >> 3 & 1); continue; }
#endif
            CPUSEG(); room();
            int g = c >> 4 & 1, q = c >> 3 & 1, tx = c >> 2 & 1, semi = c >> 1 & 1, raw = c & 1, n = 3 + q, tp = s_tpage, lit = g && !(tx && raw); uint16_t clut = 0; TVtx t[4]; uint32_t cc = c0, same = 1;
            i++;
            for (int k = 0; k < n; k++) {
                if (g && k) { cc = w[i++]; if ((cc ^ c0) & 0xFFFFFF) same = 0; }
                vtx_rgb(&t[k], cc, tx); vtx_xy(&t[k], w[i++]);
                if (tx) { uint32_t a = w[i++]; t[k].u = a & 255; t[k].v = a >> 8 & 255; if (k == 0) clut = a >> 16; else if (k == 1) tp = a >> 16; }
            }
            float mnx = 1e9f, mxx = -1e9f, mny = 1e9f, mxy = -1e9f; for (int k = 0; k < n; k++) { mnx = fminf(mnx, t[k].x); mxx = fmaxf(mxx, t[k].x); mny = fminf(mny, t[k].y); mxy = fmaxf(mxy, t[k].y); }
            if (tx) s_tpage = (s_tpage & 0x600) | (tp & 0x1FF);
            if (mxx <= s_scx0 || mnx >= s_scx1 || mxy <= s_scy0 || mny >= s_scy1) continue;
            if (lit && same) lit = 0;
            if (tx) poly_tex(t, n, tp, clut, semi, raw, lit);
            else if (semi && (s_tpage >> 5 & 3)) {
                TVtx d[4]; shade_alpha(d, t, n, s_tpage >> 5 & 3); set_mode(B_SHADE, 0); set_comb(K_SHADE);
                emit_tri(&d[0], &d[1], &d[2], 2, 0, 0); if (q) { room(); emit_tri(&d[1], &d[3], &d[2], 2, 0, 0); }
            }
            else {
                set_blend(semi, (s_tpage >> 5) & 3, 0);
                if (lit) set_comb(K_SHADE); else { set_comb(K_FLAT); set_prim((c0 & 255) << 16 | (c0 & 0xFF00) | (c0 >> 16 & 255)); }
                emit_tri(&t[0], &t[1], &t[2], lit ? 2 : 0, 0, 0); if (q) { room(); emit_tri(&t[1], &t[3], &t[2], lit ? 2 : 0, 0, 0); }
            }
            continue;
        }
        CPUSEG(); room();
        if ((c >> 5) == 3) {
            int tx = c >> 2 & 1, k = c >> 3 & 3, x = s11(w[i + 1]) + s_ofx, y = s11(w[i + 1] >> 16) + s_ofy, ww, hh; uint32_t uv = 0; int j = i + 2;
            if (tx) uv = w[j++];
            if (k == 0) { ww = w[j] & 1023; hh = w[j] >> 16 & 511; j++; } else ww = hh = k == 1 ? 1 : k == 2 ? 8 : 16;
            i = j;
            uint32_t rgb = (c0 & 255) << 16 | (c0 & 0xFF00) | (c0 >> 16 & 255);
            if (tx) rect_tex(x, y, ww, hh, uv & 255, uv >> 8 & 255, s_tpage, uv >> 16, c >> 1 & 1, c & 1, (uint32_t)m2(c0 & 255) << 16 | m2(c0 >> 8 & 255) << 8 | m2(c0 >> 16 & 255));
            else if ((c & 2) && (s_tpage >> 5 & 3)) {
                int abr = s_tpage >> 5 & 3; TVtx t[4]; vtx_rgb(&t[0], c0, 0); t[1] = t[2] = t[3] = t[0]; shade_alpha(t, t, 1, abr);
                set_mode(B_SHADE, 0); set_comb(K_FLAT); s_st_prim = (uint32_t)t[0].r << 24 | (uint32_t)t[0].g << 16 | (uint32_t)t[0].b << 8 | (uint32_t)t[0].a; W2(OP(C_SYNC_PIPE), 0); W2(OP(C_PRIM), s_st_prim); rect_fill(x, y, ww, hh);
            }
            else { set_blend(c >> 1 & 1, (s_tpage >> 5) & 3, 0); set_comb(K_FLAT); set_prim(rgb); rect_fill(x, y, ww, hh); }
            continue;
        }
        if ((c >> 5) == 2) {                                 /* linhas */
            if (!(c & 0x18)) {                               /* reta deitada ou em pe de uma cor so: retangulo (os fundos em degrade sao centenas delas) */
                int x0 = s11(w[i + 1]), y0 = s11(w[i + 1] >> 16), x1 = s11(w[i + 2]), y1 = s11(w[i + 2] >> 16);
                if (x0 == x1 || y0 == y1) {
                    set_blend(c >> 1 & 1, (s_tpage >> 5) & 3, 0); set_comb(K_FLAT); set_prim((c0 & 255) << 16 | (c0 & 0xFF00) | (c0 >> 16 & 255));
                    rect_fill((x0 < x1 ? x0 : x1) + s_ofx, (y0 < y1 ? y0 : y1) + s_ofy, abs(x1 - x0) + 1, abs(y1 - y0) + 1); i += 3; continue;
                }
            }
            int g = c >> 4 & 1, poly = c >> 3 & 1; TVtx a, b; uint32_t cc = c0; i++; vtx_rgb(&a, cc, 0); vtx_xy(&a, w[i++]);
            set_blend(c >> 1 & 1, (s_tpage >> 5) & 3, 0); set_comb(K_SHADE);
            for (int k = 0; i < len; k++) {
                if (poly && (w[i] & 0xF000F000u) == 0x50005000u) { i++; break; }
                if (!poly && k) break;
                if (g) cc = w[i++]; vtx_rgb(&b, cc, 0); vtx_xy(&b, w[i++]);
                float dx = fabsf(b.x - a.x), dy = fabsf(b.y - a.y); TVtx c2 = a, d2 = b; if (dx > dy) { c2.y += 1; d2.y += 1; } else { c2.x += 1; d2.x += 1; }
                room(); emit_tri(&a, &b, &c2, 2, 0, 0); room(); emit_tri(&b, &d2, &c2, 2, 0, 0); a = b;
            }
            continue;
        }
        if (c == 2) { uint32_t p = w[i + 1], d = w[i + 2]; set_blend(0, 0, 0); set_comb(K_FLAT); set_prim((c0 & 255) << 16 | (c0 & 0xFF00) | (c0 >> 16 & 255)); rect_fill(p & 1023, p >> 16 & 511, ((d & 1023) + 15) & ~15, d >> 16 & 511); i += 3; continue; }
        if (c == 0xB2) { keep_word(c0); i++; continue; }
        if (c == 0xB3) { bg_draw(c0 & 31, s11(w[i + 1] >> 16) + s_ofx, s11(w[i + 1]) + s_ofy); i += 2; continue; }
        if (c == 0xB1) { cen_draw(c0 & 1); i++; continue; }
        if (c == 0xB0) { fig_draw(c0 >> 8 & 1, c0 & 1); i++; continue; }
        return;                                  /* copia/carga dentro da lista: nao usado pelo jogo na luta */
    }
}
extern uint32_t gfx_lk[8], gfx_ld[8], gfx_ln;
static inline const uint32_t *lptr(uint32_t n) {
    if (n >= 0x200000) return (const uint32_t *)(0x80000000u | n);
    int b = 0; for (uint32_t i = 1; i < gfx_ln; i++) if (n >= gfx_lk[i] && gfx_lk[i] >= gfx_lk[b]) b = i;
    return (const uint32_t *)(n + gfx_ld[b]);
}
static HOT void walk(const uint32_t *ot) {
    int left = 20000; const uint32_t *p = ot;
    while (--left) {
        uint32_t tag = *p, next = tag & 0xFFFFFF; int len = tag >> 24;
        if (len) packet(p + 1, len);
        if (next == 0xFFFFFF) break;
        p = lptr(next);
    }
}
/* Cor atras do cenario: a do ceu num quadro anterior (o que ainda esta neste buffer), a 3/4. As frestas de um pixel entre as pecas somem no ceu;
 * onde nao ha nada desenhado a cor cai a preto sozinha */
int gfx_scene_back;
static COLD uint32_t scene_back(void) {
    static int run; if (!gfx_scene_back) { run = 0; return 0; }
    gfx_scene_back = 0; if (++run < 4) return 0;
    const uint16_t *l = (const uint16_t *)((const uint8_t *)UncachedAddr(s_fb->buffer) + 44 * s_fb->stride); uint32_t best = 0, bl = 0;
    static const uint16_t at[2] = { 10, 309 };
    for (int i = 0; i < 2; i++) { uint32_t c = l[at[i]], r = c >> 11, g = c >> 6 & 31, b = c >> 1 & 31, m = r + g + b; if (m > bl) { bl = m; r = r * 3 / 4 * 8; g = g * 3 / 4 * 8; b = b * 3 / 4 * 8; best = r << 16 | g << 8 | b; } }
    return best;
}
void gfx_draw(const uint32_t *ot, int show) {
    s_fb = display_get();
    if (s_sync[s_fi]) rspq_syncpoint_wait(s_sync[s_fi]);
    /* depois de uma carga o que foi gravado esta parado: sem isto, seis quadros seguidos copiavam todas as texturas da tela */
    static uint32_t antes; uint32_t agora = TICKS_READ(); if (agora - antes > TICKS_FROM_MS(250)) s_frame += DYN_FRAMES + 2; antes = agora;
    s_arena_pos = 0; s_frame++;
    s_w = s_wstart = (uint32_t *)s_list[s_fi]; s_wend = (uint32_t *)(s_list[s_fi] + LIST_SIZE - 1024); s_wready = (uint8_t *)s_w; list_reserve(512);
    bool uz = s_zused; s_zused = false; rdpq_attach(s_fb, &s_zbuf); s_zclean = false;
    if (uz) { s_zclean = true; rdpq_clear_z(ZBUF_MAX); }      /* no comeco do quadro o RDP ja terminou o anterior: ninguem espera */
    uint32_t back = scene_back();
    s_scx0 = 0; s_scy0 = 0; s_scx1 = 320; s_scy1 = 240; rdp_state_begin();
    for (int i = 0; i < 16; i++) s_tlut[i].mem = NULL; s_tlut256 = NULL;      /* logo e filmes usam a memoria de paletas entre um quadro e outro */
    set_blend(0, 0, 0); set_comb(K_FLAT); set_prim(0); s_st_prim = 1; set_prim(back); rect_fill(0, 0, SCR_W, SCR_H);
    if (ot && show) walk(ot);
    CPUSEG(); room(); W2(OP(C_SYNC_PIPE), 0);
    list_submit();
    rdpq_detach_show();
    if (s_keep) keep_save(s_fb, s_keep), s_keep = 0;
    s_sync[s_fi] = rspq_syncpoint_new(); s_fi = (s_fi + 1) % NFRAMES; s_w = NULL;
}

/* memoria de texturas: mesma organizacao que o jogo espera (1024x512) */
void tm_load(int x, int y, int w, int h, const uint8_t *s) {        /* dados do disco: 16 bits, byte menor primeiro */
    x &= 1023; s_bulk = w * h >= 1024; gfx_tex_write_begin(x, y, w, h); s_bulk = false;
    for (int j = 0; j < h; j++, s += w * 2) { uint16_t *d = texmem[(y + j) & 511]; for (int i = 0; i < w; i++) d[(x + i) & 1023] = s[i * 2] | s[i * 2 + 1] << 8; if (x + w <= 1024) data_cache_hit_writeback(d + x, w * 2); }
}
void tm_store(int x, int y, int w, int h, uint8_t *o) { gfx_tex_read_begin(x & 1023, y, w, h); for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { uint16_t c = texmem[(y + j) & 511][(x + i) & 1023]; *o++ = c; *o++ = c >> 8; } }
void tm_move(int sx, int sy, int w, int h, int x, int y) {
    gfx_tex_read_begin(sx & 1023, sy, w, h); gfx_tex_write_begin(x & 1023, y, w, h);
    for (int j = 0; j < h; j++) { uint16_t *d = texmem[(y + j) & 511], *s = texmem[(sy + j) & 511]; for (int i = 0; i < w; i++) d[(x + i) & 1023] = s[(sx + i) & 1023]; data_cache_hit_writeback(d, 2048); }
}
void tm_fill(int x, int y, int w, int h, uint16_t c) { gfx_tex_write_begin(x & 1023, y, w, h); for (int j = 0; j < h; j++) { uint16_t *d = texmem[(y + j) & 511]; for (int i = 0; i < w; i++) d[(x + i) & 1023] = c; data_cache_hit_writeback(d, 2048); } }
void gfx_start(void) { gfx_init(); s_ovl = rspq_overlay_register(&rsp_t3gpu); gfx_texmem_reset(); fig_init(); }
surface_t *gfx_scratch(void) { return &s_zbuf; }
