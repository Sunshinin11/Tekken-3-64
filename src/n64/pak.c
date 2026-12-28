/* Save no Controller Pak (memory card do N64), pelo sistema de arquivos da libdragon: aparece como uma nota comum no gerenciador de qualquer jogo.
 * Nada fica no cartucho. Modulo independente do jogo: pak_save / pak_load com o nome da nota. */
#include <libdragon.h>
#include <errno.h>
#include <string.h>
#include "pak.h"
#define MNT "cpak1:/"
static int s_port;
/* so formata um cartao virgem (memoria toda com o mesmo valor); cartao com qualquer dado nunca e apagado */
static bool blank(int port) {
    uint8_t b[256]; int v = -1;
    for (int a = 0; a < 0x500; a += 256) { if (cpak_read(port, 0, a, b, 256) != 256) return false; for (int i = 0; i < 256; i++) { if (v < 0) v = b[i]; if (b[i] != v) return false; } }
    return v == 0 || v == 0xFF;
}
static int mount(void) {
    for (s_port = 0; s_port < 4; s_port++) {
        if (joypad_get_accessory_type(s_port) != JOYPAD_ACCESSORY_TYPE_CONTROLLER_PAK) continue;
        errno = 0; if (cpakfs_mount(s_port, MNT) >= 0) return 0;
        int e = errno;
        if (e == ENODEV && blank(s_port) && cpakfs_format(s_port, false) >= 0 && cpakfs_mount(s_port, MNT) >= 0) return 0;
        return PAK_BAD;
    }
    return PAK_NONE;
}
int pak_save(const char *note, const void *d, int n) {
    int r = mount(); if (r) return r;
    char p[64]; snprintf(p, 64, MNT "%s", note); r = PAK_BAD; FILE *f = fopen(p, "wb");
    if (f) { setvbuf(f, NULL, _IONBF, 0); r = (int)fwrite(d, 1, n, f) == n ? PAK_OK : PAK_FULL; if (fclose(f)) r = PAK_FULL; } else r = PAK_FULL;
    if (r) remove(p);
    if (cpakfs_unmount(s_port) < 0 && !r) r = PAK_BAD;
    return r;
}
/* bytes lidos; 0 = cartao ou nota ausente; negativo = erro */
int pak_load(const char *note, void *d, int n) {
    int r = mount(); if (r) return r == PAK_NONE ? 0 : r;
    char p[64]; snprintf(p, 64, MNT "%s", note); FILE *f = fopen(p, "rb"); r = 0;
    if (f) { setvbuf(f, NULL, _IONBF, 0); r = fread(d, 1, n, f); if (ferror(f)) r = PAK_BAD; fclose(f); }
    cpakfs_unmount(s_port); return r;
}
