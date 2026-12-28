/* Entrada do programa e o que o jogo pede direto a maquina: relogio, controles, arquivos da ROM, save e avisos. */
#include <libdragon.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "pak.h"
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef int32_t sint32;
typedef uint32_t uint32;
typedef uint64_t uint64;
/* botoes do PS1, na ordem em que o jogo os le */
enum { PADRup = 1 << 4, PADRright = 1 << 5, PADRdown = 1 << 6, PADRleft = 1 << 7, PADL1 = 1 << 2, PADR1 = 1 << 3, PADstart = 1 << 11, PADLup = 1 << 12, PADLright = 1 << 13, PADLdown = 1 << 14, PADLleft = 1 << 15 };

int xport_hd = 0;
void gfx_start(void);
void snd_init(void);
void n64_play_logo(void);
void xport_main(void);

/* ---- relogio */
uint64 xport_timer_get(void) { return get_ticks_us(); }
static uint64 field(void) { return get_ticks_us() * 60 / 1000000; }
void xport_timer_wait_frame(uint64 f) { while (field() < f) {} }

/* ---- controles */
void n64_pads_poll(void) { joypad_poll(); }
uint32 xport_input_read(sint32 c) {
    if (c > 1) return 0;
    uint32 b = 0;
    joypad_inputs_t in = joypad_get_inputs(JOYPAD_PORT_1 + c);
    if (in.btn.d_up || in.stick_y > 40) b |= PADLup;
    if (in.btn.d_down || in.stick_y < -40) b |= PADLdown;
    if (in.btn.d_left || in.stick_x < -40) b |= PADLleft;
    if (in.btn.d_right || in.stick_x > 40) b |= PADLright;
    if (in.btn.b) b |= PADRleft;                          /* soco esquerdo */
    if (in.btn.c_up || in.btn.c_left) b |= PADRup;        /* soco direito */
    if (in.btn.a) b |= PADRdown;                          /* chute esquerdo */
    if (in.btn.c_right || in.btn.c_down) b |= PADRright;  /* chute direito */
    if (in.btn.l) b |= PADL1;
    if (in.btn.r) b |= PADR1;
    if (in.btn.start) b |= PADstart;
    return b;
}
sint32 xport_input_analog(sint32 c, uint8 a[4]) { memset(a, 128, 4); return 0; }
void xport_input_rumble(sint32 c, uint16 low, uint16 high) {}

/* ---- save: os 512 bytes do jogo viram uma nota no Controller Pak (codigo NTTE, editora 01) */
#define NOTA "NTTE.01-TEKKEN 3"
sint32 xport_save(const void *d, sint32 s) { return pak_save(NOTA, d, s) == PAK_OK; }
sint32 xport_load(void *d, sint32 c) { return pak_load(NOTA, d, c); }

/* ---- arquivos e saida */
void xport_message_error(const char *t, const char *m) { assertf(0, "%s: %s", t, m); }
static void (*s_cleanup)(void);
void xport_set_cleanup(void (*c)(void)) { s_cleanup = c; }
void (*xport_get_cleanup(void))(void) { return s_cleanup; }

int main(void) {
    debug_init_isviewer(); debug_init_usblog();           /* so para mensagens de erro */
    joypad_init(); timer_init();
    assertf(get_memory_size() >= 8 << 20, "Precisa do Expansion Pak");
    assertf(dfs_init(DFS_DEFAULT_LOCATION) == DFS_ESUCCESS, "sem dados na ROM");
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE);
    rdpq_init(); gfx_start(); asset_init_compression(2);
    n64_play_logo(); snd_init(); xport_main();
    while (1) {}
}
