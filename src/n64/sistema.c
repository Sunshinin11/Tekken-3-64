/* Servicos que o jogo pede ao "sistema": tempo, controles, tela e leitura de imagens. No PS1 isto era a BIOS e a biblioteca da Sony; aqui sao so
 * estas funcoes, sobre a libdragon. As que o jogo chama e no N64 nao tem o que fazer ficam vazias, no fim do arquivo. */
#include <stdlib.h>
#include <string.h>
#include "psx.h"
#include "psx_gpu.h"
#include "game_functions.h"

/* ---- memoria */
uint8 *n64_work_area(uint32 *size)
{
    ACTOR_RESOURCE_INPUT s = work_resource_storage_input();
    *size = s.size;
    return (uint8 *)s.data;
}

/* ---- controles: o jogo le pacotes de 8 bytes; botoes em nivel baixo, byte alto primeiro */
void n64_pads_poll(void);
static uint8 *s_pad[2];
static sint32 s_pad_on;
void PadInitDirect(uint8 *a, uint8 *b)
{
    s_pad[0] = a, s_pad[1] = b;
    for (int i = 0; i < 2; i++)
        if (s_pad[i])
            s_pad[i][0] = 0xFF, s_pad[i][1] = 0;
}
void PadStartCom(void) { s_pad_on = 1; }
void PadSetAct(sint32 port, uint8 *data, sint32 length) {}
sint32 PadSetActAlign(sint32 port, uint8 *data) { return 0; }
sint32 PadGetState(sint32 port)
{
    const uint8 *p = s_pad[port >> 4 & 1];
    return s_pad_on && p && !p[0] ? 6 : 0;
}
/* controle digital comum */
sint32 PadInfoMode(sint32 port, sint32 term, sint32 offset) { return s_pad_on && s_pad[port >> 4 & 1] ? term == 1 ? 4 : term == 4 ? offset == -1 ? 1 : offset == 0 ? 4 : 0 : 0 : 0; }
static void pads(void)
{
    n64_pads_poll();
    if (!s_pad_on)
        return;
    for (int i = 0; i < 2; i++)
        if (s_pad[i])
        {
            uint32 b = ~xport_input_read(i);
            uint8 *p = s_pad[i];
            p[0] = 0, p[1] = 0x41, p[2] = (uint8)(b >> 8), p[3] = (uint8)b;
            memset(p + 4, 128, 4);
        }
}

/* ---- tempo */
void psx_native_poll_events(void)
{
    static uint64 last;
    uint64 f = xport_frame();
    if (f != last)
        last = f, pads();
}
sint32 VSync(sint32 mode)
{
    if (mode < 0)
        return (sint32)xport_frame();
    if (mode != 1)
        xport_timer_wait_frame(xport_frame() + (mode ? mode : 1));
    psx_native_poll_events();
    return mode == 1 ? 0 : 1;
}

/* ---- tela: a troca de imagem e com a libdragon (gfx.c); o jogo so pergunta qual das duas esta ativa */
static struct
{
    uint32 active;
    sint16 y[2];
    MATRIX screen;
    DISPENV disp;
} s_scr;
void GsInitGraph(uint32 w, uint32 h, uint32 mode, uint32 dither, uint32 rgb24)
{
    memset(&s_scr, 0, sizeof s_scr);
    s_scr.screen = psx_identity_matrix;
    s_scr.screen.m[1][1] = (sint16)((h << 14) / w / 3);
    s_scr.disp.disp.w = (sint16)w, s_scr.disp.disp.h = (sint16)h;
    InitGeom();
    SetFarColor(0, 0, 0);
    SetGeomOffset(0, 0);
}
void GsDefDispBuff(uint32 x0, uint32 y0, uint32 x1, uint32 y1) { s_scr.y[0] = (sint16)y0, s_scr.y[1] = (sint16)y1; }
uint32 GsGetActiveBuff(void) { return s_scr.active; }
uint32 GsSwapDispBuff(void)
{
    s_scr.disp.disp.y = s_scr.y[s_scr.active];
    s_scr.active ^= 1;
    return 0;
}
void gs_get_screen_matrix(MATRIX *m) { *m = s_scr.screen; }
void gs_set_display_screen(const PSX_RECT *r) { s_scr.disp.screen = *r; }
sint32 gpu_get_display_env(DISPENV *e)
{
    *e = s_scr.disp;
    return 1;
}
DISPENV *SetDefDispEnv(DISPENV *e, sint32 x, sint32 y, sint32 w, sint32 h)
{
    memset(e, 0, sizeof *e);
    e->disp.x = (sint16)x, e->disp.y = (sint16)y, e->disp.w = (sint16)w, e->disp.h = (sint16)h;
    return e;
}
uint16 GetTPage(sint32 depth, sint32 abr, sint32 x, sint32 y) { return (uint16)((depth & 3) << 7 | (abr & 3) << 5 | (y & 0x100) >> 4 | (x & 0x3FF) >> 6 | (y & 0x200) << 2); }
static uint32 canto(uint32 op, sint32 x, sint32 y) { return op | (uint32)(x < 0 ? 0 : x > 1023 ? 1023 : x) | (uint32)(y < 0 ? 0 : y > 511 ? 511 : y) << 10; }
uint32 SetDrawArea(DR_AREA *packet, const PSX_RECT *r)
{
    uint32 *w = (uint32 *)packet;
    setlen(packet, 2);
    w[1] = canto(0xE3000000, r->x, r->y);
    return w[2] = canto(0xE4000000, (sint16)(r->x + r->w - 1), (sint16)(r->y + r->h - 1));
}

/* ---- lista de desenho: cada pedido aponta para o seguinte com 24 bits. Areas que o jogo numera com o endereco antigo (abaixo de 2 MB) sao
 * resolvidas por uma conta; as outras usam o endereco do proprio N64 */
void gfx_draw(const uint32 *ot, int show);
void tm_load(int x, int y, int w, int h, const uint8 *s), tm_store(int x, int y, int w, int h, uint8 *o), tm_move(int sx, int sy, int w, int h, int x, int y), tm_fill(int x, int y, int w, int h, uint16 c);
uint32 gfx_lk[8], gfx_ld[8], gfx_ln; /* inicio na numeracao, diferenca ate o endereco real */
static uint32 s_lb[8], s_le[8];
static inline uint32 lk(uint32 v)
{
    for (uint32 i = 0; i < gfx_ln; i++)
        if (v >= s_lb[i] && v < s_le[i])
            return v - gfx_ld[i];
    return v & 0xFFFFFF;
}
uint32 gpu_packet_link(uintptr_t v) { return lk((uint32)v); }
sint32 gpu_register_packet_range(void *b, uint32 s) { return 1; }
sint32 gpu_register_packet_range_at(void *b, uint32 s, uint32 l)
{
    for (uint32 i = 0; i < gfx_ln; i++)
        if (s_lb[i] == (uint32)b)
            return 1;
    if (gfx_ln == 8)
        return 0;
    gfx_lk[gfx_ln] = l, gfx_ld[gfx_ln] = (uint32)b - l, s_lb[gfx_ln] = (uint32)b, s_le[gfx_ln++] = (uint32)b + s;
    return 1;
}
void AddPrim(void *ot, void *p) { AddPrims(ot, p, p); }
void AddPrims(void *ot, void *a, void *b)
{
    uint32 *o = ot, *q = b;
    *q = (*q & 0xFF000000) | (*o & 0xFFFFFF);
    *o = (*o & 0xFF000000) | lk((uint32)a);
}
uint32 *ClearOTagR(uint32 *ot, sint32 n)
{
    sint32 i = 1;
    uint32 l = lk((uint32)ot);
    ot[0] = 0xFFFFFF;
    if (lk((uint32)&ot[n - 1]) - l != (uint32)(n - 1) * 4)
    {
        for (; i < n; i++)
            ot[i] = lk((uint32)&ot[i - 1]);
        return ot;
    }
    for (; i < n && ((uint32)&ot[i] & 15); i++, l += 4)
        ot[i] = l;
    for (; i + 4 <= n; i += 4, l += 16)
    {
        /* linha inteira nova: cria no cache sem buscar da RAM */
        __asm__ volatile("cache 0x0D, 0(%0)" ::"r"(&ot[i]));
        ot[i] = l, ot[i + 1] = l + 4, ot[i + 2] = l + 8, ot[i + 3] = l + 12;
    }
    for (; i < n; i++, l += 4)
        ot[i] = l;
    return ot;
}
uint32 *ClearOTag(uint32 *ot, sint32 n)
{
    for (sint32 i = 0; i < n - 1; i++)
        ot[i] = lk((uint32)&ot[i + 1]);
    ot[n - 1] = 0xFFFFFF;
    return ot;
}
/* cada passo de logica entrega a lista; so a ultima e desenhada */
static uint32 *s_tail;
static int s_new;
void DrawOTag(uint32 *t) { s_tail = t, s_new = 1; }
void hd_submit_ordering(uint32 *t) { DrawOTag(t); }
void snd_step(void);
sint32 gpu_present(void)
{
    extern uint32 t3_list_empty;
    if (s_new && !t3_list_empty)
        s_new = 0, gfx_draw(s_tail, 1);
    snd_step();
    return 1;
}

/* ---- imagens para a memoria de texturas */
sint32 LoadImagePSX(PSX_RECT *r, uint32 *p)
{
    if (r->w > 0 && r->h > 0)
        tm_load(r->x, r->y, r->w, r->h, (const uint8 *)p);
    return 0;
}
sint32 MoveImage(PSX_RECT *r, sint32 x, sint32 y)
{
    tm_move(r->x, r->y, r->w, r->h, x, y);
    return 0;
}
sint32 ClearImage(PSX_RECT *r, uint8 a, uint8 b, uint8 c)
{
    tm_fill(r->x, r->y, r->w, r->h, a >> 3 | b >> 3 << 5 | c >> 3 << 10);
    return 0;
}
sint32 ClearImage2(PSX_RECT *r, uint8 a, uint8 b, uint8 c) { return ClearImage(r, a, b, c); }
/* bloco de um TIM: tamanho (32 bits), x, y, largura, altura (16 bits), menor byte primeiro */
static sint32 bloco(const uint8 *s, size_t size, PSX_RECT *r, size_t *n)
{
    if (size < 12)
        return 0;
    *n = s[0] | s[1] << 8 | s[2] << 16 | (size_t)s[3] << 24;
    r->x = (sint16)(s[4] | s[5] << 8), r->y = (sint16)(s[6] | s[7] << 8), r->w = (sint16)(s[8] | s[9] << 8), r->h = (sint16)(s[10] | s[11] << 8);
    return 1;
}
static sint32 tim(const uint8 *s, size_t size, GpuTimImage *image, int strict)
{
    GpuTimImage t = {0};
    size_t o = 4, n;
    if (!s || !image || size < 4)
        return 0;
    t.mode = s[0] | s[1] << 8 | s[2] << 16 | (uint32)s[3] << 24;
    if (strict && (t.mode & ~0x0Bu))
        return 0;
    if (t.mode & 8)
    {
        if (!bloco(s + o, size - o, &t.clut, &n))
            return 0;
        if (strict && (t.clut.w < 0 || t.clut.h < 0 || n < 12 || (n & 3) || (size_t)t.clut.w * t.clut.h * 2 > n - 12))
            return 0;
        t.clut_data = s + o + 12;
        n &= ~(size_t)3;
        if (n > size - o)
            return 0;
        o += n;
    }
    if (!bloco(s + o, size - o, &t.pixels, &n))
        return 0;
    if (strict && (t.pixels.w < 0 || t.pixels.h < 0 || (size_t)t.pixels.w * t.pixels.h * 2 > size - o - 12))
        return 0;
    t.pixel_data = s + o + 12;
    *image = t;
    return 1;
}
sint32 gpu_read_tim_body(const void *src, size_t size, GpuTimImage *image) { return tim(src, size, image, 0); }
sint32 gpu_decode_tim_body(const void *src, size_t size, GpuTimImage *image) { return tim(src, size, image, 1); }

/* ---- sem equivalente ou sem trabalho no N64 */
void xport_mips_overflow_exception(uint32 pc) { abort(); }
sint32 gpu_bind_soft_reset(uint32 head, uint32 tail) { return 1; }
void gpu_frame_begin(void) {}
void gpu_frame_end(void) {}
void psx_native_set_vblank_present(sint32 on) {}
PsxVsyncCallbacks psx_bios_vsync_exchange(PsxVsyncCallbacks c) { return c; }
sint32 DrawSync(sint32 mode) { return 0; }
sint32 ResetGraph(sint32 mode) { return 0; }
sint32 SetGraphDebug(sint32 level) { return 0; }
sint32 ResetCallback(void) { return 0; }
sint32 EnterCriticalSectionPSX(void) { return 0; }
void ExitCriticalSection(void) {}
void FlushCache(void) {}
sint32 SetRCnt(uint32 counter, uint16 target, sint32 mode) { return 1; }
sint32 StartRCnt(uint32 counter) { return 1; }
void SetDispMask(sint32 on) {}
DISPENV *PutDispEnv(DISPENV *e) { return e; }
sint32 GsInit3D(void) { return 0; }
void GsSetClip2D(const PSX_RECT *r) {}
void GsSetFarClip(uint32 distance) {}
void GsSetOrign(sint16 x, sint16 y) {}
void GsSetWorkBase(uint32 *work) {}
void GsSortClearNative(uint8 r, uint8 g, uint8 b, uint32 *tail) {} /* gfx_draw ja limpa a tela */
void gs_set_clip_distance(sint32 distance) {}
