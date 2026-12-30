/* Lutadores: poligonos prontos no carregamento, montados e desenhados pelo RSP com z-buffer (rsp_t3fig.S). Incluido por gfx.c.
 * Por imagem a CPU so entrega as pecas do corpo (tela, z e cor de cada vertice) e confere paletas e texturas. */
typedef struct { uint8_t v[4], c[4]; uint32_t st[4]; uint16_t fl; int16_t bias; uint8_t clip, pad[3]; } FigRec;        /* 32 bytes, lidos pelo RSP */
typedef struct { uint32_t *bind[2]; FigRec *rec; uint16_t *pal[2], fill, clut, gen, n, hx, y, nw, h, line, tp; uint8_t d8, bytes, solid, flat, flat_near, fixed; uint32_t stamp; } FigGrp;     /* [0] poligonos sem furo na textura (os primeiros "solid"), [1] com furo */
typedef struct { uint16_t g0, ng; } FigPart;
/* roteiro dos vertices de uma peca (rsp_t3vp.S, comando 4); o rosto e as maos trocam de lista no meio da luta */
typedef struct { const uint32_t *key, *src, *nrm; uint8_t *prg; uint16_t n, nl; uint8_t len, ok; } FigVtx;
#define FIG_VARS 160
#define FIG_PT 1104
#define FIG_MEM (96 * 1024)
#define FIG_CEN 2                      /* terceira area: objetos do cenario */
#define FIG_GRPS 1000
#define FIG_SLOT (88 * FIG_PT)
static uint8_t *s_fmem[3]; static const uint32_t s_fsize[3] = { FIG_MEM, FIG_MEM, 208 * 1024 };      /* do heap: os filmes usam este espaco */
static FigGrp s_fgrp[3][FIG_GRPS];
static FigPart s_fpart[2][44];
static uint32_t s_fpos[3]; static int s_fngrp[3]; static bool s_fok[3];
static FigVtx s_fvar[2][FIG_VARS]; static int s_nvar[2]; static uint8_t s_fcur[2][44];
typedef struct { uint8_t part; uint16_t k; uint8_t *vtx; } FigDraw;
static uint8_t s_fslot[2][FIG_SLOT] __attribute__((aligned(16)));
static struct { FigDraw d[2][44]; int n[2], used; bool has[2]; rspq_syncpoint_t sp; } s_fig[2];
static int s_fs; uint32_t vp_mode;
static uint32_t s_fmark[2][2][2] __attribute__((aligned(16)));
DEFINE_RSP_UCODE(rsp_t3fig);
static uint32_t s_fovl; static uint64_t s_somz; static surface_t s_zbuf; static bool s_zclean, s_zused;

static void *fig_alloc(int a, uint32_t n) { n = (n + 15) & ~15u; if (s_fpos[a] + n > s_fsize[a]) return NULL; void *p = s_fmem[a] + s_fpos[a]; s_fpos[a] += n; return p; }
static inline uint32_t le(uint32_t v) { return __builtin_bswap32(v); }
void fig_reset(int a) { rspq_wait(); s_fpos[a] = 0; s_fngrp[a] = 0; s_nvar[a] = 0; memset(s_fcur[a], 0, 44); s_fok[a] = true; memset(s_fpart[a], 0, sizeof s_fpart[a]); s_fig[0].has[a] = s_fig[1].has[a] = false; }
void fig_mem(bool on) { rspq_wait(); for (int i = 0; i < 3; i++) { if (on) { s_fmem[i] = memalign(16, s_fsize[i]); assertf(s_fmem[i], "sem memoria para os lutadores"); data_cache_hit_writeback_invalidate(s_fmem[i], s_fsize[i]); } else { free(s_fmem[i]); s_fmem[i] = NULL; } s_fok[i] = false; s_fpos[i] = 0; s_fngrp[i] = 0; } }
static bool fig_fail(int a, const char *m) { s_fok[a] = false; return false; }
/* pk: pacotes prontos (textura e paleta de cada poligono); ps: lista de poligonos do modelo, na mesma ordem */
void fig_part_build(int a, int part, const uint8_t *pk, const uint32_t *ps) {
    if (!s_fok[a]) return;
    static FigRec r[256]; static struct { uint16_t tp, clut; uint8_t u0, v0, u1, v1; int16_t g; } b[256];
    static struct { uint16_t tp, clut; uint8_t u0, v0, u1, v1; int n; } gr[96];
    int n = 0, ng = 0;
    if (!pk || !ps) { fig_fail(a, "sem dados"); return; }
    for (int sh = 0; sh < 4; sh++) {
        int cnt = le(*ps++), q = sh & 1, g = sh >> 1, nv = 3 + q; static const uint8_t stride[4] = { 32, 40, 40, 52 };
        for (int i = 0; i < cnt; i++, pk += stride[sh]) {
            if (n == 256) { fig_fail(a, "peca grande"); return; }
            uint32_t w0 = le(ps[0]), w1 = le(ps[1]), w2 = sh == 3 ? le(ps[2]) : 0, fl = q ? w1 : w0; ps += sh == 3 ? 3 : 2;
            FigRec *o = &r[n]; memset(o, 0, sizeof *o);
            o->v[0] = (w0 & 0x1FC) >> 2; o->v[1] = (w0 >> 7 & 0x1FC) >> 2; o->v[2] = (w0 >> 14 & 0x1FC) >> 2; o->v[3] = o->clip = q ? w0 >> 25 : o->v[2];
            int c[4];
            if (sh == 0) c[0] = c[1] = c[2] = c[3] = w1; else if (sh == 1) c[0] = c[1] = c[2] = c[3] = fl & 0x1FC;
            else if (sh == 2) c[0] = w1 & 0x1FC, c[1] = w1 >> 7 & 0x1FC, c[2] = c[3] = w1 >> 16;
            else c[0] = fl & 0x1FC, c[1] = w2 & 0x1FC, c[2] = w2 >> 7 & 0x1FC, c[3] = w2 >> 16;
            for (int k = 0; k < 4; k++) { int j = (c[k] >> 2) - 1; if (j < 0 || j > 90 || o->v[k] > 109) { fig_fail(a, "indice"); return; } o->c[k] = j; }
            o->fl = q | (fl >> 24 & 1) << 1; o->bias = (int32_t)fl >> 25;
            const uint32_t *w = (const uint32_t *)pk; uint32_t uv[4]; int code = w[1] >> 24;
            for (int k = 0; k < nv; k++) uv[k] = w[g ? 3 + k * 3 : 3 + k * 2];
            if (!q) uv[3] = uv[2];
            if (code & 3) { fig_fail(a, "transparente"); return; }
            int u0 = 255, u1 = 0, v0 = 255, v1 = 0; for (int k = 0; k < 4; k++) { int u = uv[k] & 255, v = uv[k] >> 8 & 255; if (u < u0) u0 = u; if (u > u1) u1 = u; if (v < v0) v0 = v; if (v > v1) v1 = v; }
            b[n].tp = uv[1] >> 16 & 0x19F; b[n].clut = uv[0] >> 16; b[n].u0 = u0; b[n].u1 = u1; b[n].v0 = v0; b[n].v1 = v1; b[n].g = -1;
            if ((b[n].tp >> 7) > 1) { fig_fail(a, "textura de 16 bits"); return; }
            for (int k = 0; k < 4; k++) o->st[k] = uv[k] & 0xFFFF;
            n++;
        }
    }
    /* junta quem usa a mesma pagina e paleta enquanto couber na memoria de texturas (2 KB) */
    for (int i = 0; i < n; i++) {
        int best = -1, bc = 1 << 30;
        for (int j = 0; j <= ng && j < 96; j++) {
            int u0 = b[i].u0, u1 = b[i].u1, v0 = b[i].v0, v1 = b[i].v1, old = 0, m = (b[i].tp >> 7) ? 7 : 15;
            if (j < ng) { if (gr[j].tp != b[i].tp || gr[j].clut != b[i].clut) continue; if (gr[j].u0 < u0) u0 = gr[j].u0; if (gr[j].u1 > u1) u1 = gr[j].u1; if (gr[j].v0 < v0) v0 = gr[j].v0; if (gr[j].v1 > v1) v1 = gr[j].v1; old = ((gr[j].u1 | m) + 1 - (gr[j].u0 & ~m)) * (gr[j].v1 - gr[j].v0 + 1); }
            else if (best >= 0) break;
            int by = (((u1 | m) + 1 - (u0 & ~m)) >> (m == 15)) * (v1 - v0 + 1); if (by > 2048) continue;
            int cost = by - old; if (j == ng) { gr[ng].tp = b[i].tp; gr[ng].clut = b[i].clut; gr[ng].n = 0; gr[ng].u0 = u0; gr[ng].u1 = u1; gr[ng].v0 = v0; gr[ng].v1 = v1; ng++; best = j; break; }
            if (cost < bc) bc = cost, best = j;
        }
        if (best < 0) { fig_fail(a, "textura grande"); return; }
        if (b[i].u0 < gr[best].u0) gr[best].u0 = b[i].u0; if (b[i].u1 > gr[best].u1) gr[best].u1 = b[i].u1; if (b[i].v0 < gr[best].v0) gr[best].v0 = b[i].v0; if (b[i].v1 > gr[best].v1) gr[best].v1 = b[i].v1;
        gr[best].n++; b[i].g = best;
    }
    if (s_fngrp[a] + ng > FIG_GRPS) { fig_fail(a, "grupos demais"); return; }
    FigPart *p = &s_fpart[a][part]; p->g0 = s_fngrp[a];
    for (int j = 0; j < ng; j++) {
        FigGrp *g = &s_fgrp[a][s_fngrp[a]]; int d8 = gr[j].tp >> 7, m = d8 ? 7 : 15, sh = d8 ? 1 : 2, u0 = gr[j].u0 & ~m, u1 = gr[j].u1 | m;
        FigRec *o = fig_alloc(a, gr[j].n * sizeof(FigRec)); for (int k = 0; k < 2; k++) g->pal[k] = fig_alloc(a, d8 ? 512 : 32), g->bind[k] = fig_alloc(a, 128);
        if (!o || !g->bind[1]) { fig_fail(a, "memoria"); return; }
        g->rec = o; g->n = gr[j].n; g->clut = gr[j].clut; g->tp = gr[j].tp; g->d8 = d8; g->gen = 0;
        g->hx = ((gr[j].tp & 15) << 6) + (u0 >> sh); g->y = ((gr[j].tp & 16) << 4) + gr[j].v0; g->nw = (u1 + 1 - u0) >> sh; g->h = gr[j].v1 - gr[j].v0 + 1; g->line = g->nw >> 2;
        for (int i = 0; i < n; i++) if (b[i].g == j) { *o = r[i]; for (int k = 0; k < 4; k++) o->st[k] = (uint32_t)((r[i].st[k] & 255) - u0) << 21 | ((r[i].st[k] >> 8) - gr[j].v0) << 5; o++; }
        data_cache_hit_writeback(g->rec, g->n * sizeof(FigRec)); s_fngrp[a]++;
    }
    p->ng = ng;
}
/* paleta e textura do grupo */
static void fig_bind_make(FigGrp *g, int k, const void *img, int width, int hx, int y) {
    uint32_t *w = g->bind[k]; int nc = g->d8 ? 255 : 15;
#define C2(x, z) (*w++ = (x), *w++ = (z))
    C2(0x27000000, 0); C2(0x28000000, 0); C2(0x26000000, 0);
    C2(0x3D100000 | nc, PhysicalAddr(g->pal[k])); C2(0x35800100, 0x07000000); C2(0x30000000, 0x07000000 | nc << 14); C2(0x27000000, 0); C2(0x26000000, 0);
    C2(0x3D100000 | (width - 1), PhysicalAddr(img)); C2(0x35100000 | g->line << 9, 0x06000000);
    C2(0x34000000 | hx << 14 | y << 2, 0x06000000 | (hx + g->nw - 1) << 14 | (y + g->h - 1) << 2);
    C2((g->d8 ? 0x35480000 : 0x35400000) | g->line << 9, 0);
    if (g->flat) { w = g->bind[k]; C2(0x27000000, 0); C2(0x3C000000 | ((uint32_t)(s_cc[K_SHADE] >> 32) & 0xFFFFFF), (uint32_t)s_cc[K_SHADE]); }
    else if (g->flat_near) C2(0x3C000000 | ((uint32_t)(s_cc[K_TEXSHADE] >> 32) & 0xFFFFFF), (uint32_t)s_cc[K_TEXSHADE]);
    g->bytes = (uint8_t *)w - (uint8_t *)g->bind[k]; data_cache_hit_writeback(g->bind[k], 128);
}
/* Na beirada do poligono o RDP le um ponto de textura fora dele. Se o vizinho for transparente, abre um furo de um pixel. Quem nao
 * tem transparencia dentro do proprio desenho usa a paleta [0], em que o transparente vira a cor media. */
static COLD void fig_split(FigGrp *g, const uint16_t *cl) {
    static uint16_t px[4096]; static uint8_t furo[512]; static struct { uint32_t stamp; uint16_t clut, hx, y, nw, h; uint8_t d8; } tem;      /* cores da regiao; linhas com algum ponto transparente */
    int d8 = g->d8, w = g->nw << (d8 ? 1 : 2), u[4], v[4]; uint32_t sum[3] = {0}, cnt = 0; g->solid = 0;
    if (tem.stamp != s_texstamp || tem.clut != g->clut || tem.hx != g->hx || tem.y != g->y || tem.nw != g->nw || tem.h != g->h || tem.d8 != d8) {
        tem.stamp = s_texstamp; tem.clut = g->clut; tem.hx = g->hx; tem.y = g->y; tem.nw = g->nw; tem.h = g->h; tem.d8 = d8; uint16_t *o = px;
        for (int j = 0; j < g->h; j++) {
            int row = (g->y + j) & 511; const uint16_t *t = texmem[row]; bool z = false;
            for (int i = 0; i < g->nw; i++) {
                int x = (g->hx + i) & 1023, f = s_cfmt[row][x >> CB]; uint32_t c = t[x], a, b; if (f) c = word_raw(row, x);
                if (d8) { o[0] = a = cl[c & 255]; o[1] = b = cl[c >> 8]; z |= !a | !b; o += 2; }
                else { o[0] = a = cl[c & 15]; o[1] = b = cl[c >> 4 & 15]; z |= !a | !b; o[2] = a = cl[c >> 8 & 15]; o[3] = b = cl[c >> 12]; z |= !a | !b; o += 4; }
            }
            furo[j] = z;
        }
    }
    for (int i = 0; i < g->n; i++) {
        FigRec *r = &g->rec[i]; int x0 = 999, x1 = 0, y0 = 999, y1 = 0; bool hole = false;
        for (int k = 0; k < 4; k++) { u[k] = r->st[k] >> 21; v[k] = (r->st[k] & 0xFFFF) >> 5; if (u[k] < x0) x0 = u[k]; if (u[k] > x1) x1 = u[k]; if (v[k] < y0) y0 = v[k]; if (v[k] > y1) y1 = v[k]; }
        static const uint8_t tri[2][3] = { { 0, 1, 2 }, { 1, 3, 2 } };
        for (int t = 0; t < 1 + (r->fl & 1) && !hole; t++) {
            int a = tri[t][0], b = tri[t][1], c = tri[t][2], d0 = v[b] - v[a], d1 = v[c] - v[b], d2 = v[a] - v[c];
            for (int y = y0; y <= y1 && !hole; y++) {
                int e0 = (u[b] - u[a]) * (y - v[a]) - d0 * (x0 - u[a]), e1 = (u[c] - u[b]) * (y - v[b]) - d1 * (x0 - u[b]), e2 = (u[a] - u[c]) * (y - v[c]) - d2 * (x0 - u[c]);
                const uint16_t *q = &px[y * w + x0];
                if (!furo[y]) {                             /* so falta a cor media: um ponto em cada oito basta */
                    if (((y - y0) & 1) && y1 - y0 > 2) continue;
                    for (int x = x0; x <= x1; x += 4, q += 4, e0 -= d0 * 4, e1 -= d1 * 4, e2 -= d2 * 4) {
                        if ((e0 | e1 | e2) < 0 && (e0 > 0 || e1 > 0 || e2 > 0)) continue;
                        uint32_t p = *q; sum[0] += p & 31; sum[1] += p >> 5 & 31; sum[2] += p >> 10 & 31; cnt++;
                    }
                    continue;
                }
                for (int x = x0; x <= x1; x++, q++, e0 -= d0, e1 -= d1, e2 -= d2) {
                    if ((e0 | e1 | e2) < 0 && (e0 > 0 || e1 > 0 || e2 > 0)) continue;
                    uint32_t p = *q; if (!p) { hole = true; break; } sum[0] += p & 31; sum[1] += p >> 5 & 31; sum[2] += p >> 10 & 31; cnt++;
                }
            }
        }
        if (!hole) { FigRec t = g->rec[g->solid]; g->rec[g->solid++] = *r; *r = t; }
    }
    if (!cnt) cnt = 1; g->pal[0][0] = 1 | sum[0] / cnt << 11 | sum[1] / cnt << 6 | sum[2] / cnt << 1;
    data_cache_hit_writeback(g->rec, g->n * sizeof(FigRec));
}
static COLD void fig_pal(FigGrp *g, uint16_t gen) {
    int x = (g->clut & 0x3F) * 16, y = (g->clut >> 6) & 0x1FF, n = g->d8 ? 256 : 16; static uint16_t cl[256];
    for (int i = 0; i < n; i++) cl[i] = word_raw(y, (x + i) & 1023);
    if (g->gen) rspq_wait(); else if (!g->fixed) fig_split(g, cl);          /* o RDP pode estar lendo a paleta antiga */
    uint16_t fill = g->fill = g->gen || g->fixed ? g->fill : g->pal[0][0];
    for (int i = 0; i < n; i++) { uint16_t c = cl[i] ? col5551(cl[i]) : 0; if (g->pal[1]) g->pal[1][i] = c; if (g->pal[0]) g->pal[0][i] = c ? c : fill; }
    for (int k = 0; k < 2; k++) if (g->pal[k]) data_cache_hit_writeback(g->pal[k], n * 2); g->gen = gen;
}
static void cpu_reset(void) {
    s_st_mode = s_st_comb = s_st_line = s_st_fog = -1; s_st_prim = 0; s_img = -1; s_tm.w = 0; s_tlut256 = NULL;
    for (int i = 0; i < 16; i++) s_tlut[i].mem = NULL;
    room(); W2(OP(C_SYNC_PIPE), 0); W2(OP(C_SYNC_TILE), 0); W2(OP(C_SYNC_LOAD), 0); W2(OP(C_BLEND), 1);
}
static HOT void fig_groups(FigGrp *g, int ng) {
    for (FigGrp *e = g + ng; g < e; g++) {
            if (g->flat) { rspq_write(s_fovl, 1, g->n, PhysicalAddr(g->rec), PhysicalAddr(g->bind[0]), g->bytes); continue; }
            /* nenhuma textura mudou desde a ultima conferencia (refeita a cada 4 quadros, para marcar o uso) */
            if (__builtin_expect(g->stamp == s_texstamp && (((uintptr_t)g >> 6 ^ s_frame) & 3), 1)) {
                int a = g->solid, b = g->n - a;
                if (a) rspq_write(s_fovl, 1, a, PhysicalAddr(g->rec), PhysicalAddr(g->bind[0]), g->bytes);
                if (b) rspq_write(s_fovl, 1, b, PhysicalAddr(g->rec + a), PhysicalAddr(g->bind[1]), g->bytes);
                continue;
            }
            int x = (g->clut & 0x3F) * 16, y = (g->clut >> 6) & 0x1FF; uint16_t gen = s_cgen[y][x >> 6]; if (g->d8) for (int c = (x >> 6) + 1; c <= (x + 255) >> 6; c++) gen += s_cgen[y][c & 15] * (c + 1);
            if (__builtin_expect(g->gen != gen, 0)) { fig_pal(g, gen); for (int k = 0; k < 2; k++) if (g->bind[k]) fig_bind_make(g, k, texmem, 1024, g->hx, g->y); }
            bool direct = tex_direct(g->d8 ? F_CI8 : F_CI4, g->hx, g->nw, g->y, g->h);
            g->stamp = direct ? s_texstamp : 0;
            for (int k = 0; k < 2; k++) {
                int n = k ? g->n - g->solid : g->solid; if (!n) continue;
                uint32_t *bind = g->bind[k];
                if (__builtin_expect(!direct, 0)) {          /* acabou de mudar (olhos, boca): copia deste quadro */
                    if (s_arena_pos + g->nw * 2 * g->h + 160 > ARENA_SIZE) frame_overflow();      /* copia e comandos na mesma leva */
                    const uint8_t *c = stage_copy(g->d8, g->tp, g->hx, g->nw, g->y, g->h, g->nw * 2, g->hx & 63, g->y & 255, g->nw << 2);
                    g->bind[k] = (uint32_t *)arena_alloc(128); fig_bind_make(g, k, c, g->nw, 0, 0); uint32_t *t = g->bind[k]; g->bind[k] = bind; bind = t;
                }
                rspq_write(s_fovl, 1, n, PhysicalAddr(g->rec + (k ? g->solid : 0)), PhysicalAddr(bind), g->bytes);
            }
        }
}
static HOT void fig_draw(int sl, int a) {
    if (!s_fig[sl].has[a]) return;
    list_submit();
    s_zused = true; if (!s_zclean) { s_zclean = true; rdpq_clear_z(ZBUF_MAX); }
    rdpq_set_other_modes_raw(s_somz); rdpq_set_combiner_raw(s_cc[K_TEXSHADE]); rdpq_set_tile_size(TILE0, 0, 0, 256, 256);
    uint32_t ofs = (uint32_t)(s_ofx * 1280 / 368) << 16 | (s_ofy * 2 & 0xFFFF);
    for (int i = 0; i < s_fig[sl].n[a]; i++) {
        FigDraw *d = &s_fig[sl].d[a][i]; FigPart *p = &s_fpart[a][d->part];
        rspq_write(s_fovl, 0, 0, PhysicalAddr(d->vtx), ofs, d->k);
        fig_groups(&s_fgrp[a][p->g0], p->ng);
    }
    rspq_write(s_fovl, 2); s_fig[sl].sp = rspq_syncpoint_new();
    cpu_reset();
}
/* ---- montagem (actor_render.c) */
void fig_done(int a) {}
bool fig_ready(int a) { return s_fok[a] && s_fngrp[a]; }
void fig_begin(int a) {
    if (s_fig[s_fs].has[a]) { s_fs ^= 1; if (s_fig[s_fs].sp) rspq_syncpoint_wait(s_fig[s_fs].sp); s_fig[s_fs].has[0] = s_fig[s_fs].has[1] = false; s_fig[s_fs].used = 0; }
    s_fig[s_fs].has[a] = true; s_fig[s_fs].n[a] = 0; if (!s_fig[s_fs].has[a ^ 1]) s_fig[s_fs].used = 0;
}
/* (nas listas compactadas a palavra seguinte entra quando o resto da atual zera, como no jogo) */
/* traduz as listas do modelo (copias, metades e somas entre pecas vizinhas) para o roteiro do RSP */
static bool fig_vtx_make(int a, FigVtx *o, const uint32_t *v, const uint32_t *l) {
    static uint8_t b[512] __attribute__((aligned(16))); uint16_t *h = (uint16_t *)b, *op = h + 10; int n, no = 0, tot, nb = 0, cache = 0; static uint8_t by[300];
    memset(b, 0, sizeof b); o->key = v; o->ok = 0;
#define BYTES(cnt, sub, mx) do { uint32_t k = 0; for (int i = 0; i < (cnt); i++) { if (!k) k = le(*p++); int x = ((k & 255) >> 1) - (sub); k >>= 8; if (x < 0 || x >= (mx) || nb == 300) return false; by[nb++] = x; } } while (0)
    const uint32_t *p = v; int st = le(*p++);
    n = le(*p++); if (n > 110) return false; h[0] = n; BYTES(n, 1, 110); tot = n;
    n = le(*p++); if (n > 110) return false; h[1] = n; BYTES(n, 0, 88); tot += n;
    n = le(*p++); o->src = p; o->n = n; p += n * 2; tot += n; if (n > 110 || tot > 110) return false; if (!n) { o->ok = 2; return true; }
    h[3] = st / 2 - 1;
    for (int s = 0; s < 6; s++) {
        n = le(*p++); int bw = s == 5 ? 2 : 9; uint32_t k = 0; static const uint16_t fl[6] = { 0xE00, 0x600, 0x200, 0xC00, 0x800, 0 };
        for (int i = 0; i < n; i++) {
            if (!k) k = le(*p++); int w = k, x = 0, f = fl[s]; if (no == 160) return false;
            if (s == 5) f = (w & 3) != 1 ? 0x100 : 0; else { f |= w & 0x100; x = ((w & 255) >> 1) - !(f & 0x400); if (x < 0 || x >= ((f & 0x400) ? 88 : 110)) return false; }
            op[no++] = f | x; k >>= bw;
        }
    }
    if (no && h[3] + no > 110) return false; h[2] = no;
    h[9] = 20 + no * 2 + nb;
    if (l) {
        p = l; st = le(*p++); h[6] = st >= 4 ? st / 4 - 1 : 0;
        n = le(*p++); if (n > 91) return false; h[4] = n; BYTES(n, 1, 91); tot = n;
        n = le(*p++); if (n > 91) return false; h[5] = n; BYTES(n, 0, 48); tot += n;
        n = le(*p++); o->nrm = p; o->nl = n; p += n * 2; tot += n; if (n > 91 || tot > 91) return false;
        n = le(*p++); if (n > 91) return false; h[7] = n; BYTES(n, 0, 48);
        n = le(*p++); if (n > 91 || h[6] + h[7] + n > 91) return false; h[8] = n; BYTES(n, 1, 91);
    } else o->nl = 0, o->nrm = v;
    int len = (20 + no * 2 + nb + 7) & ~7; if (len > 512) return false;
    memcpy((uint8_t *)(op + no), by, nb);
    if (!(o->prg = fig_alloc(a, len))) return false;
    memcpy(o->prg, b, len); data_cache_hit_writeback(o->prg, len); o->len = len >> 3; o->ok = 1;
    data_cache_hit_writeback((void *)((uintptr_t)o->src & ~15), o->n * 8 + 16); if (o->nl) data_cache_hit_writeback((void *)((uintptr_t)o->nrm & ~15), o->nl * 8 + 16);
    return true;
}
static FigVtx *fig_vtx(int a, int part, const uint32_t *v, const uint32_t *l) {
    FigVtx *o = &s_fvar[a][s_fcur[a][part]]; if (__builtin_expect(s_nvar[a] && o->key == v, 1)) return o;
    for (int i = 0; i < s_nvar[a]; i++) if (s_fvar[a][i].key == v) { s_fcur[a][part] = i; return &s_fvar[a][i]; }
    if (s_nvar[a] == FIG_VARS) return NULL;
    o = &s_fvar[a][s_nvar[a]]; if (!fig_vtx_make(a, o, v, l)) { return NULL; }
    s_fcur[a][part] = s_nvar[a]++; return o;
}
void fig_vtx_build(int a, int part, const uint32_t *v, const uint32_t *l) { if (s_fok[a] && !fig_vtx(a, part, v, l)) fig_fail(a, "vertices"); }
void vp_part_send(const FigVtx *f, uint8_t *out, uint32_t rgb); int vp_info(int *h);
/* uma peca do corpo: matrizes atuais + roteiro. O RSP projeta, ilumina, junta com as vizinhas e guarda para o desenho */
void fig_part(int a, int part, const uint32_t *v, const uint32_t *l, uint32_t rgb) {
    const FigPart *p = &s_fpart[a][part]; FigVtx *f = fig_vtx(a, part, v, l); if (!f || f->ok != 1) return;
    if (s_fig[s_fs].used + FIG_PT > FIG_SLOT || s_fig[s_fs].n[a] == 44) return;
    uint8_t *o = s_fslot[s_fs] + s_fig[s_fs].used; s_fig[s_fs].used += FIG_PT;
    vp_part_send(f, o, rgb);
    if (!p->ng) { return; }
    int h, sz = vp_info(&h); FigDraw *d = &s_fig[s_fs].d[a][s_fig[s_fs].n[a]++]; d->part = part; d->vtx = o;
    float zq = sz > 0 ? (float)h * 16384.0f / sz : 0; if (zq > 32767) zq = 32767; float k = sz > 0 ? 16 * zq / sz : 0; d->k = k > 200 ? 200 : (int)(k + 0.5f);
}
uint32_t *fig_mark(int a) { uint32_t *m = s_fmark[s_fs][a]; m[1] = 0xB0000000u | s_fs << 8 | a; return m; }
#define CEN_MEM (16 * 1024)
static uint8_t s_cenvtx[2][CEN_MEM] __attribute__((aligned(16))), s_cendep[512] __attribute__((aligned(16)));
static void fig_init(void) {
    fig_mem(true);
    data_cache_hit_writeback_invalidate(s_fslot, sizeof s_fslot); data_cache_hit_writeback_invalidate(s_cenvtx, sizeof s_cenvtx); data_cache_hit_writeback_invalidate(s_cendep, sizeof s_cendep);
    s_fovl = rspq_overlay_register(&rsp_t3fig); s_zbuf = surface_alloc(FMT_RGBA16, 320, 240); assertf(s_zbuf.buffer, "sem memoria para o z-buffer");
    surface_t tmp = surface_alloc(FMT_RGBA16, 32, 32), tz = surface_alloc(FMT_RGBA16, 32, 32); rdpq_attach(&tmp, &tz);
    rdpq_set_mode_standard(); rdpq_mode_antialias(AA_NONE); rdpq_mode_dithering(DITHER_NONE_NONE); rdpq_mode_filter(FILTER_POINT); rdpq_mode_alphacompare(1);
    rdpq_mode_tlut(TLUT_RGBA16); rdpq_mode_combiner(RDPQ_COMBINER_TEX_SHADE); rdpq_mode_zbuf(true, true); s_somz = rdpq_get_other_modes_raw();
    rdpq_detach_wait(); surface_free(&tmp); surface_free(&tz);
}

/* ------------------------------------------------------------------ objetos do cenario
 * Muros, predios, grades: nao se mexem e usam uma matriz so. Os poligonos ficam prontos na primeira imagem; depois, por objeto visivel, a CPU manda
 * uma ordem de projecao e as texturas. Na ordem do jogo: o ultimo poligono e desenhado primeiro. */
typedef struct { uint16_t g0, ng, nv; const void *src; } CenObj;
#define CEN_OBJ 36
static CenObj s_cen[CEN_OBJ]; static bool s_bg;
static struct { uint8_t o[CEN_OBJ]; uint32_t *v[CEN_OBJ]; int n, used; rspq_syncpoint_t sp; } s_cend[2]; static int s_cs; static uint32_t s_cmark[2][2] __attribute__((aligned(16)));
static struct { FigRec r; uint16_t tp, clut; uint8_t u0, v0, u1, v1, flat, hole; uint16_t fill; } s_cp[256]; static int s_ncp;
void cen_reset(void) { rspq_wait(); s_fpos[FIG_CEN] = 0; s_fngrp[FIG_CEN] = 0; s_fok[FIG_CEN] = false; memset(s_cen, 0, sizeof s_cen); s_bg = false; }
/* empresta a area do cenario (a galeria monta as listas dela aqui); o cenario se refaz na proxima luta, porque fica vazio */
static bool s_lent;
void *cen_lend(uint32_t n) { assertf(n <= s_fsize[FIG_CEN], "emprestimo grande"); if (!s_lent || s_fpos[FIG_CEN]) { cen_reset(); memset(s_fmem[FIG_CEN], 0, n); s_lent = true; } return s_fmem[FIG_CEN]; }
bool cen_ready(void) { return s_fok[FIG_CEN]; }
bool cen_new(void) { return !s_fok[FIG_CEN] && !s_fpos[FIG_CEN]; }
void cen_poly(int n, const uint8_t *v, uint32_t rgb, int tex, const uint16_t *uv, uint16_t clut, uint16_t tp) {
    if (s_ncp >= 256) { s_ncp = 999; return; }
    typeof(s_cp[0]) *p = &s_cp[s_ncp++]; memset(p, 0, sizeof *p); for (int k = 0; k < 4; k++) p->r.v[k] = v[k < n ? k : 2];
    p->r.fl = n == 4; uint32_t c = tex ? mod2w(rgb) << 8 | 0xFF : (rgb & 0xFF) << 24 | (rgb & 0xFF00) << 8 | (rgb >> 8 & 0xFF00) | 0xFF; memcpy(p->r.c, &c, 4);
    if (!tex) { p->flat = 1; return; }
    p->tp = tp & 0x19F; p->clut = clut; p->u0 = p->v0 = 255;
    for (int k = 0; k < 4; k++) { uint16_t t = uv[k < n ? k : 2]; int a = t & 255, b = t >> 8; p->r.st[k] = t; if (a < p->u0) p->u0 = a; if (a > p->u1) p->u1 = a; if (b < p->v0) p->v0 = b; if (b > p->v1) p->v1 = b; }
    if (p->tp >> 7 > 1) { s_ncp = 999; return; }
}
static void cen_rect(FigGrp *g, int tp, int u0, int u1, int v0, int v1) {
    int d8 = tp >> 7, m = d8 ? 7 : 15, sh = d8 ? 1 : 2; u0 &= ~m; u1 |= m;
    g->tp = tp; g->d8 = d8; g->hx = ((tp & 15) << 6) + (u0 >> sh); g->y = ((tp & 16) << 4) + v0; g->nw = (u1 + 1 - u0) >> sh; g->h = v1 - v0 + 1; g->line = g->nw >> 2;
}
void cen_object(int o, const void *src, int nv) {
    s_lent = false; CenObj *c = &s_cen[o]; bool ok = s_ncp < 999 && nv <= 256; int a = FIG_CEN; s_fok[a] = true; if (!ok) { fig_fail(a, "cenario fora do limite"); s_ncp = 0; return; }
    c->g0 = s_fngrp[a]; c->nv = nv; c->src = src; static uint16_t cl[256], pl[256];
    for (int i = 0; i < s_ncp; i++) if (!s_cp[i].flat) {     /* tem ponto transparente dentro do desenho? */
        typeof(s_cp[0]) *p = &s_cp[i]; FigGrp t; FigRec r = p->r; memset(&t, 0, sizeof t); cen_rect(&t, p->tp, p->u0, p->u1, p->v0, p->v1); t.clut = p->clut; int m = t.d8 ? 7 : 15;
        int x = (p->clut & 0x3F) * 16, y = p->clut >> 6 & 0x1FF; for (int k = 0; k < (t.d8 ? 256 : 16); k++) cl[k] = word_raw(y, (x + k) & 1023);
        for (int k = 0; k < 4; k++) r.st[k] = (uint32_t)((r.st[k] & 255) - (p->u0 & ~m)) << 21 | ((r.st[k] >> 8) - p->v0) << 5;
        t.rec = &r; t.n = 1; t.pal[0] = pl; fig_split(&t, cl); p->hole = !t.solid; p->fill = pl[0];
    }
    for (int i = s_ncp - 1; i >= 0; ) {                      /* seguidos com a mesma textura vao juntos */
        typeof(s_cp[0]) *p = &s_cp[i]; int u0 = p->u0, u1 = p->u1, v0 = p->v0, v1 = p->v1, m = p->tp >> 7 ? 7 : 15, j = i - 1;
        if (!p->flat && (((u1 | m) + 1 - (u0 & ~m)) >> (m == 15)) * (v1 - v0 + 1) > 2048) { fig_fail(a, "textura grande no cenario"); break; }
        for (; j >= 0; j--) {
            typeof(s_cp[0]) *q = &s_cp[j]; if (q->flat != p->flat) break; if (p->flat) continue; if (q->tp != p->tp || q->clut != p->clut || q->hole != p->hole) break;
            int a0 = q->u0 < u0 ? q->u0 : u0, a1 = q->u1 > u1 ? q->u1 : u1, b0 = q->v0 < v0 ? q->v0 : v0, b1 = q->v1 > v1 ? q->v1 : v1;
            if ((((a1 | m) + 1 - (a0 & ~m)) >> (m == 15)) * (b1 - b0 + 1) > 2048) break; u0 = a0; u1 = a1; v0 = b0; v1 = b1;
        }
        if (s_fngrp[a] == FIG_GRPS) { fig_fail(a, "grupos demais no cenario"); break; }
        FigGrp *g = &s_fgrp[a][s_fngrp[a]]; memset(g, 0, sizeof *g); int k = p->hole, n = i - j; g->n = n; g->solid = k ? 0 : n; g->flat = p->flat; g->fixed = g->flat_near = 1; g->fill = p->fill; g->clut = p->clut;
        FigRec *r = g->rec = fig_alloc(a, n * sizeof(FigRec)); g->bind[k] = fig_alloc(a, 128); if (!p->flat) { cen_rect(g, p->tp, u0, u1, v0, v1); g->pal[k] = fig_alloc(a, g->d8 ? 512 : 32); }
        if (!r || !g->bind[k] || (!p->flat && !g->pal[k])) { fig_fail(a, "memoria do cenario"); break; }
        for (int q = i; q > j; q--, r++) { *r = s_cp[q].r; if (!p->flat) for (int z = 0; z < 4; z++) r->st[z] = (uint32_t)((r->st[z] & 255) - (u0 & ~m)) << 21 | ((r->st[z] >> 8) - v0) << 5; }
        data_cache_hit_writeback(g->rec, n * sizeof(FigRec)); if (p->flat) fig_bind_make(g, 0, texmem, 1024, 0, 0); s_fngrp[a]++; i = j;
    }
    c->ng = s_fngrp[a] - c->g0; s_ncp = 0; data_cache_hit_writeback((void *)((uintptr_t)src & ~15), nv * 8 + 16);
}
/* fundo do Tekken Ball: mapa de 32 x 8 pecas de 32 x 32, cada uma com a sua paleta. Fica pronto uma vez, no formato do N64, na area do cenario;
 * por quadro sao cargas de quatro pecas com as quatro paletas */
typedef struct { uint8_t tex[256][512]; uint16_t pal[256][16]; } BgMem;
void bg_reset(void) { s_bg = false; }
bool bg_make(const uint16_t *tiles, const uint16_t *pals) {
    if (s_bg) return true; cen_reset(); s_lent = false; BgMem *m = (BgMem *)s_fmem[FIG_CEN]; assertf(sizeof *m <= s_fsize[FIG_CEN], "fundo grande");
    for (int k = 0; k < 256; k++) {
        int t = tiles[k], tp = t >> 8 & 31, hx = ((tp & 15) << 6) + ((t & 7) << 3), y = ((tp & 16) << 4) + (t << 2 & 0xE0), px = (pals[k] & 63) * 16, py = pals[k] >> 6 & 511; if (t >> 8 & 0x60 || hx + 8 > 1024) return false;
        uint16_t *d = (uint16_t *)m->tex[k]; for (int j = 0; j < 32; j++) for (int i = 0; i < 8; i++) { uint16_t c = word_raw((y + j) & 511, hx + i); *d++ = (uint16_t)(c << 12 | (c & 0xF0) << 4 | (c >> 4 & 0xF0) | c >> 12); }
        for (int i = 0; i < 16; i++) { uint16_t c = word_raw(py, (px + i) & 1023); m->pal[k][i] = c ? col5551(c) : 0; }
    }
    data_cache_hit_writeback(m, sizeof *m); s_bg = true; return true;
}
static COLD void bg_draw(int col, int x, int y) {
    if (!s_bg) return; BgMem *m = (BgMem *)s_fmem[FIG_CEN]; set_blend(0, 0, 1); set_comb(K_TEX); room();
    W2(OP(C_SYNC_TILE), 0); for (int k = 0; k < 4; k++) { W2(OP(C_SET_TILE) | (2 << 21) | (2 << 9) | k * 64, ((k + 1) << 24) | (k << 20)); W2(OP(C_TILE_SIZE), ((k + 1) << 24) | (31 << 14) | (31 << 2)); }
    for (int r = 0; r < 8; r++) {
        int Y0 = (int)((y + r * 32) * KY * 4 + 0.5f), Y1 = (int)((y + r * 32 + 32) * KY * 4 + 0.5f), cur = -1, t = 0; if (Y1 <= 0 || Y0 >= 960) continue; if (Y0 < 0) { t = (int)(-Y0 * 8 / KY); Y0 = 0; }
        for (int c = 0; c < 15; c++) {
            int X0 = (int)((x + c * 32) * KX * 4 + 0.5f), X1 = (int)((x + c * 32 + 32) * KX * 4 + 0.5f), s = 0; if (X1 <= 0 || X0 >= 1280) continue; if (X0 < 0) { s = (int)(-X0 * 8 / KX); X0 = 0; }
            int k = ((col + c) & 31) + r * 32;
            if (k >> 2 != cur) {
                cur = k >> 2; room(); W2(OP(C_SYNC_LOAD), 0); W2(OP(C_SYNC_TILE), 0);
                set_image(1, m->tex[cur * 4], 4); W2(OP(C_SET_TILE) | (2 << 19), T_LOAD << 24); W2(OP(0x33), (T_LOAD << 24) | (1023 << 12) | 1024);
                set_image(1, m->pal[cur * 4], 16); W2(OP(C_SET_TILE) | 256, T_TLUT << 24); W2(OP(C_LOAD_TLUT), (T_TLUT << 24) | (63 << 14)); room();
            }
            W2(OP(C_TEXRECT) | (X1 << 12) | Y1, (((k & 3) + 1) << 24) | (X0 << 12) | Y0); W2((uint32_t)s << 16 | t, ((uint32_t)(1024 / KX) << 16) | (uint32_t)(1024 / KY));
        }
    }
    s_tm.w = 0; for (int i = 0; i < 16; i++) s_tlut[i].mem = NULL; s_tlut256 = NULL;
}
void cen_done(void) { if (!s_fpos[FIG_CEN]) s_fpos[FIG_CEN] = 16; }
void cen_begin(void) { s_cs ^= 1; if (s_cend[s_cs].sp) { rspq_syncpoint_wait(s_cend[s_cs].sp); s_cend[s_cs].sp = 0; } s_cend[s_cs].n = s_cend[s_cs].used = 0; }
void vp_proj_to(const void *src, int n, void *scr, void *dep);
void cen_visible(int o) {
    CenObj *c = &s_cen[o]; int b = (c->nv * 4 + 47) & ~15, i = s_cend[s_cs].n; if (!c->ng || s_cend[s_cs].used + b > CEN_MEM) return;
    uint32_t *v = (uint32_t *)(s_cenvtx[s_cs] + s_cend[s_cs].used); s_cend[s_cs].used += b;
    vp_proj_to(c->src, c->nv, v, s_cendep); s_cend[s_cs].o[i] = o; s_cend[s_cs].v[i] = v; s_cend[s_cs].n = i + 1;
}
uint32_t *cen_mark(void) { uint32_t *m = s_cmark[s_cs]; m[1] = 0xB1000000u | s_cs; return m; }
static HOT void cen_draw(int sl) {
    list_submit();
    rdpq_set_other_modes_raw(s_som[B_OPAQUE][1]); rdpq_set_combiner_raw(s_cc[K_TEXSHADE]); rdpq_set_tile_size(TILE0, 0, 0, 256, 256);
    uint32_t ofs = (uint32_t)(s_ofx * 1280 / 368) << 16 | (s_ofy * 2 & 0xFFFF);
    for (int i = s_cend[sl].n - 1; i >= 0; i--) { CenObj *c = &s_cen[s_cend[sl].o[i]]; rspq_write(s_fovl, 3, c->nv, PhysicalAddr(s_cend[sl].v[i]), ofs, 0); fig_groups(&s_fgrp[FIG_CEN][c->g0], c->ng); }
    rspq_write(s_fovl, 2); s_cend[sl].sp = rspq_syncpoint_new(); cpu_reset();
}
