/* Filmes e leitura dos dados do jogo, nativos do N64.
 * Filmes: convertidos do disco para H.264 (snd/filmes.py), com as legendas ja na imagem; quem decodifica e a libdragon (CPU + RSP).
 * Dados: cada recurso do TEKKEN3.BNS e um arquivo comprimido (snd/dados.py) que o jogo le do comeco ao fim. */
#include <libdragon.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
void snd_poll(void), snd_movie(bool on), *n64_work_area(uint32_t *size);
/* Durante um filme o jogo larga a area de recursos (movie_prepare invalida tudo, porque no PS1 o filme usa essa memoria). O decodificador de
 * video recebe os blocos de la, e nada do que a luta guarda precisa sair do lugar. */
/* na partida so estes dois trechos tem alguma coisa; o resto da area o jogo espera encontrar zerado */
static const uint32_t s_ofs[2] = { 0x8700, 0x51A00 }; static uint8_t s_sav[2][1024], *s_base;
static uint8_t *s_ar, *s_arp, *s_are; static bool s_aron;
void *__real_malloc(size_t n), *__real_realloc(void *p, size_t n); void __real_free(void *p);
static void *ar_get(size_t a, size_t n) { uint8_t *p = (uint8_t *)(((uintptr_t)s_arp + a - 1) & ~(uintptr_t)(a - 1)); if (p + n > s_are) return NULL; s_arp = p + n; return p; }
static inline bool ar_has(void *p) { uintptr_t q = ((uintptr_t)p & 0x1FFFFFFF) | 0x80000000; return s_ar && q >= (uintptr_t)s_ar && q < (uintptr_t)s_are; }
static int s_vivos;
void *__wrap_malloc(size_t n) { void *p; return s_aron && n >= 2048 && (p = ar_get(64, n)) ? s_vivos++, p : __real_malloc(n); }
/* os quadros de video (os blocos grandes): mixer e conversor de cor guardam os deles, menores, depois do filme */
void *__real_memalign(size_t a, size_t n);
/* A tela de erro da libdragon precisa de dois quadros de 640x240. Sem memoria para eles ela mesma falha e esconde o erro de verdade: nesse caso
 * (o jogo so usa quadros de 320) ela fica com a memoria de texturas, que ninguem mais vai usar */
extern uint16_t texmem[512][1024];
static void *socorro(void *p, size_t n) { static int k; return p || n < 640 * 240 * 2 || n > 640 * 240 * 2 + 64 || k == 3 ? p : (uint8_t *)texmem + k++ * (640 * 240 * 2 + 64); }
void *__wrap_memalign(size_t a, size_t n) { void *p; return s_aron && n >= 50000 && (p = ar_get(a < 64 ? 64 : a, (n + 15) & ~15)) ? s_vivos++, p : socorro(__real_memalign(a, n), n); }
void __wrap_free(void *p) { uintptr_t q = ((uintptr_t)p & 0x1FFFFFFF) | 0x80000000; if (q >= (uintptr_t)texmem && q < (uintptr_t)(texmem + 512)) return; if (ar_has(p)) s_vivos--; else __real_free(p); }
void *__wrap_realloc(void *p, size_t n) { assertf(!ar_has(p), "realloc na area do filme"); return __real_realloc(p, n); }

static FILE *s_f; static uint32_t s_sec, s_pos;
void n64_res_close(void) { if (s_f) fclose(s_f); s_f = NULL; }
int n64_res_read(uint32_t sec, uint32_t ofs, void *dst, uint32_t n) {
    if (!s_f || s_sec != sec || ofs < s_pos) {
        char p[24]; n64_res_close(); sprintf(p, "rom:/d/%05lu", sec); s_f = asset_fopen(p, NULL); s_sec = sec; s_pos = 0; if (!s_f) return 0;
    }
    while (s_pos < ofs) { char b[256]; uint32_t k = ofs - s_pos; if (k > sizeof b) k = sizeof b; if (fread(b, 1, k, s_f) != k) return 0; s_pos += k; }
    uint32_t r = fread(dst, 1, n, s_f); s_pos += r; snd_poll(); return r == n;
}

/* O PS1 mostra os filmes em 256 colunas, esticadas para a tela toda. O desenho do YUV sai riscado quando estica, entao sao dois passos: tamanho
 * original no meio da tela, copia para um rascunho (o z-buffer, que so a luta usa) e de la para a tela com filtro */
static int s_w, s_h;
static yuv_blitter_t blit_new(void *x, video_info_t *i) {
    s_w = i->width; s_h = i->height;
    return yuv_blitter_new_fmv(s_w, s_h, 320, 240, &(yuv_fmv_parms_t){ .cs = &i->colorspace, .zoom = YUV_ZOOM_NONE, .enable_dithering = true });
}
extern surface_t *gfx_scratch(void);
static void stretch(void) {
    if (s_w == 320 || !gfx_scratch()->buffer) return;
    surface_t *d = (surface_t *)rdpq_get_attached(), *z = gfx_scratch(), a = surface_make_sub(d, (320 - s_w) / 2, (240 - s_h) / 2, s_w, s_h), b = surface_make_sub(z, 0, 0, s_w, s_h);
    rdpq_sync_full(NULL, NULL); rdpq_attach(&b, NULL); rdpq_set_mode_copy(false); rdpq_tex_blit(&a, 0, 0, NULL); rdpq_detach();
    rdpq_sync_full(NULL, NULL); rdpq_set_mode_standard(); rdpq_mode_filter(FILTER_BILINEAR); rdpq_tex_blit(&b, 0, (240 - s_h) / 2, &(rdpq_blitparms_t){ .scale_x = 320.0f / s_w, .filtering = true });
}
static int s_skip, s_armed, s_end;
static void osd(void *x, int f, float t, fmv_control_t *c) {
    if (rdpq_is_attached()) stretch();
    joypad_poll(); bool st = joypad_get_buttons(JOYPAD_PORT_1).start || joypad_get_buttons(JOYPAD_PORT_2).start;
    if (!st) s_armed = 1; else if (s_armed && !s_skip) { s_skip = 1; c->stop(c); }        /* botao que ja vinha apertado nao pula */
    if (s_end && f >= s_end && !s_skip) { s_skip = -1; c->stop(c); }
}
/* devolve 1 = ate o fim, 2 = pulado com Start, -1 = sem filme */
int n64_movie(int n, int end, int loop) {
    char v[24], a[24]; sprintf(v, "rom:/v/%02d.h264", n); sprintf(a, "rom:/v/%02d.wav64", n);
    int h = dfs_open(v + 5); if (h < 0) return -1; dfs_close(h);
    n64_res_close(); rspq_wait(); snd_movie(true); { uint32_t z; s_ar = n64_work_area(&z); data_cache_hit_writeback_invalidate(s_ar, z); s_are = s_ar + z; s_base = s_ar; for (int k = 0; k < 2; k++) memcpy(s_sav[k], s_base + s_ofs[k], 1024); s_ar = s_arp = (uint8_t *)(((uintptr_t)s_ar + 63) & ~63); s_aron = true; } video_register_codec(&h264_codec); s_skip = s_armed = 0; s_end = end;
    for (int i = 0; i < 3; i++) { surface_t *s = display_get(); rdpq_attach_clear(s, NULL); rdpq_detach_show(); }
    rdpq_set_mode_standard(); rdpq_mode_tlut(TLUT_NONE); rdpq_mode_alphacompare(0); for (int t = 0; t < 8; t++) rdpq_set_tile_size(t, 0, 0, 1024, 1024);
    fmv_parms_t p = { .disable_display_init = true, .audio_fn = a, .audio_mixer_channel = 0, .osd_callback = osd, .create_yuv_blitter = blit_new, .decode_ahead_pics = 4, .loop = loop };
    fmv_play(v, &p); rspq_wait(); display_set_fps_limit(0);
    for (int i = 0; i < 3; i++) { surface_t *s = display_get(); rdpq_attach_clear(s, NULL); rdpq_detach_show(); }
    rspq_wait(); s_aron = false; assertf(!s_vivos, "%d blocos do filme sem devolver", s_vivos); memset(s_base, 0, s_are - s_base); for (int k = 0; k < 2; k++) memcpy(s_base + s_ofs[k], s_sav[k], 1024); data_cache_hit_writeback_invalidate(s_ar, s_are - s_ar); snd_movie(false);
    return s_skip == 1 ? 2 : 1;
}
