/* Som nativo do N64. O jogo so diz "toque o tom T do programa P do banco B na voz V" e "toque a musica N"; as amostras e as musicas ja vem
 * convertidas na ROM (snd/) e quem toca e o mixer da libdragon, no RSP. Nada do chip de som do PS1 roda aqui: ficam so as contas de volume e
 * de tom, que fazem parte de como o jogo escolhe o som. */
#include <libdragon.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#define NV 24                       /* vozes do jogo */
#define NC 10                       /* canais do mixer para elas: menos canais, menos conta por quadro */
#define CHM NC                      /* musica: os dois canais seguintes */
#define FMAX 32000.0f
#define GERAL 0.8f                  /* folga para nao estourar quando tudo toca junto */
static bool s_on; static uint32_t s_nk; int snd_is_mono(void);
/* bancos: tabela feita por snd/banks.py. Cada banco e reconhecido pelo proprio cabecalho */
static uint8_t *s_tab; static int s_nb, s_ns; static wav64_t **s_wav;
typedef struct { uint8_t *vh; int ps; const uint8_t *ids; int nid; uint8_t vol; } Bank;
static Bank s_bk[5]; static int16_t s_vs[NV]; static int8_t s_vc[NV], s_cv[NC]; static uint32_t s_ct[NC];      /* amostra e canal de cada voz; voz e hora de cada canal */
static inline uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static inline int rd16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static wav64_t *s_mus; static int s_mn = -1; static double s_mlen; static bool s_mloop, s_mrun; static float s_ml, s_mr; static bool s_mmono;
static const struct { int b, e; } s_trk[50] = {
#include "tracks.inc"
};

void snd_init(void) {
    audio_init(22050, 3); mixer_init(NC + 2); wav64_init_compression(2);
    for (int i = 0; i < NC; i++) mixer_ch_set_limits(i, 16, FMAX, 0); for (int i = 0; i < NV; i++) s_vs[i] = s_vc[i] = -1;
    mixer_ch_set_limits(CHM, 16, 24000, 0); mixer_ch_set_limits(CHM + 1, 16, 24000, 0);
    int n; s_tab = asset_load("rom:/sfx.tab", &n); s_nb = rd32(s_tab); s_ns = rd32(s_tab + 4); s_wav = calloc(s_ns, sizeof *s_wav); s_on = true;
}
void snd_poll(void) { if (!s_on) return; mixer_try_play(); }
static wav64_t *wav_get(int id) {
    if (id < 0 || id >= s_ns) return NULL;
    if (!s_wav[id]) { char f[24]; sprintf(f, "rom:/s/%03d.wav64", id); s_wav[id] = wav64_load(f, NULL); }
    return s_wav[id];
}
static bool voice_on(int v) { return s_vc[v] >= 0 && s_cv[s_vc[v]] == v && mixer_ch_playing(s_vc[v]); }
static void voice_stop(int v) { if (voice_on(v)) mixer_ch_stop(s_vc[v]); s_vs[v] = s_vc[v] = -1; }
/* canal livre; se nao ha, o que toca ha mais tempo */
static int voice_ch(int v) {
    int c = 0; voice_stop(v);
    for (int i = 0; i < NC; i++) { if (!mixer_ch_playing(i)) { c = i; break; } if (s_ct[i] < s_ct[c]) c = i; }
    mixer_ch_stop(c); s_cv[c] = v; s_vc[v] = c; s_ct[c] = ++s_nk; return c;
}
/* so ficam abertas as amostras dos bancos carregados */
static void trim(void) {
    static uint8_t use[64]; memset(use, 0, sizeof use);
    for (int b = 0; b < 5; b++) if (s_bk[b].vh) for (int k = 0; k < s_bk[b].nid; k++) { int i = rd16(s_bk[b].ids + k * 2); if (i < 512) use[i >> 3] |= 1 << (i & 7); }
    for (int i = 0; i < s_ns; i++) if (s_wav[i] && !(use[i >> 3] >> (i & 7) & 1)) { for (int v = 0; v < NV; v++) if (s_vs[v] == i) voice_stop(v); wav64_close(s_wav[i]); s_wav[i] = NULL; }
}
int SsVabClose(int b) { if (!s_on || b < 0 || b > 4 || !s_bk[b].vh) return 0; for (int v = 0; v < NV; v++) if (s_vs[v] >= 0 && !voice_on(v)) s_vs[v] = -1; free(s_bk[b].vh); s_bk[b].vh = NULL; return 0; }
int spu_vab_open_head_sticky(const uint8_t *h, uint32_t size, int b, uint32_t addr) {
    if (!s_on || b < 0 || b > 4) return -1; SsVabClose(b);
    int ps = h[18] | h[19] << 8, hs = 0x820 + ps * 512 + 512; Bank *k = &s_bk[b];
    if (memcmp(h, "pBAV", 4) || hs > (int)size) return -1;
    uint32_t key = 0x811C9DC5; for (int i = 0; i < 32; i++) key = (key ^ h[i]) * 0x01000193; for (int i = 0x820; i < hs; i++) key = (key ^ h[i]) * 0x01000193;
    const uint8_t *p = s_tab + 8, *ids = NULL; int nid = 0; for (int i = 0; i < s_nb; i++) { int c = rd16(p + 4); if (rd32(p) == key) { ids = p + 6; nid = c; } p += 6 + c * 2; }
    if (!ids) return -1;
    k->vh = malloc(hs); memcpy(k->vh, h, hs); k->ps = ps; k->ids = ids; k->nid = nid; k->vol = h[24];
    trim(); for (int i = 1; i < nid; i++) wav_get(rd16(ids + i * 2));
    return b;
}
int SsUtKeyOnV(int v, int b, int prog, int tone, int note, int fine, int left, int right) {
    if (!s_on || v < 0 || v >= NV || b < 0 || b > 4 || !s_bk[b].vh || prog < 0 || prog > 127 || tone < 0 || tone > 15) return -1;
    Bank *k = &s_bk[b]; int pi = 0; const uint8_t *pr = k->vh + 32 + prog * 16; if (tone >= pr[0]) return -1;
    for (int i = 0; i < prog; i++) if (k->vh[32 + i * 16]) pi++;
    if (pi >= k->ps) return -1;
    const uint8_t *t = k->vh + 0x820 + pi * 512 + tone * 32; int vag = t[22] | t[23] << 8; if (vag <= 0 || vag >= k->nid) return -1;
    int id = rd16(k->ids + vag * 2); wav64_t *w = wav_get(id); if (!w) return -1;
    if (left < 0) left = 0; if (right < 0) right = 0;
    int mx = left > right ? left : right, pan = left == right ? 64 : right > left ? 127 - (left << 6) / right : (right << 6) / left;
    float vol = (float)mx * k->vol / 16129.0f * pr[1] * t[2] / 16129.0f, L = vol, R = vol; int pp[3] = { t[3], pr[4], pan };
    for (int i = 0; i < 3; i++) if (pp[i] < 64) R = R * pp[i] / 63; else L = L * (127 - pp[i]) / 63;
    if (snd_is_mono()) L = R = L > R ? L : R;
    L = L * L * GERAL; R = R * R * GERAL; if (L > 1) L = 1; if (R > 1) R = 1;
    int fi = (fine + t[5]) / 8, st = note + 60 - t[4]; if (fi >= 16) { st++; fi -= 16; } 
    float hz = 44100.0f / 4096 * 4096 * exp2f((st * 16 + fi) / 192.0f - 5); if (hz > FMAX) hz = FMAX;
    w->wave.frequency = hz; int c = voice_ch(v); mixer_ch_set_vol(c, L, R); wav64_play(w, c); s_vs[v] = id;
    return v;
}
void snd_key_off(int v) { if (s_on && v >= 0 && v < NV) voice_stop(v); }
int SpuGetKeyStatus(uint32_t bit) { if (!s_on) return 0; int v = __builtin_ctz(bit | 0x80000000u); return v < NV && voice_on(v); }

/* ---- musica */
static void (*s_ready)(uint8_t, uint8_t *);
int CdReadyCallback(void *cb) { s_ready = cb; return 0; }
static void mus_vol(void) { if (s_mrun) { mixer_ch_set_force_mono(CHM, s_mmono); mixer_ch_set_vol(CHM, s_ml, s_mr); } }
static void mus_stop(void) { if (s_mus) { mixer_ch_stop(CHM); wav64_close(s_mus); s_mus = NULL; } s_mrun = false; s_mn = -1; }
/* ini: por onde comecar, de 0 a 1 */
static int mus_play(int n, bool loop, double ini) {
    if (!s_on) return 1; mus_stop(); char f[24]; int k = n == 47 || n == 48 ? 0 : n == 49 ? 43 : n; sprintf(f, "rom:/m/%02d.wav64", k); int h = dfs_open(f + 5); if (h < 0) return 0; dfs_close(h);
    s_mus = wav64_load(f, NULL); s_mn = n; s_mloop = loop; s_mlen = (double)s_mus->wave.len / s_mus->wave.frequency; wav64_set_loop(s_mus, loop); s_mrun = true;
    double sec = ini * s_mlen; wav64_play(s_mus, CHM); if (sec > 0.1 && sec < s_mlen) wav64_seek(s_mus, CHM, sec); mus_vol(); return 1;
}
static int trk(const char *p) { const char *u = strstr(p, "XA_"); return u ? (u[3] - '0') * 10 + u[4] - '0' : 0; }
int xport_xa_play_file_at(const char *p, int loop, int lba) { int n = trk(p); return mus_play(n, loop, n < 50 ? (double)(lba - 604 - s_trk[n].b) / (s_trk[n].e - s_trk[n].b) : 0); }
int xport_xa_play_file(const char *p, int loop) { return mus_play(trk(p), loop, 0); }
int CdPlay(int mode, const int32_t *tr, int ofs) { return mus_play(50 + tr[0], mode != 0, 0); }
/* onde a musica esta, como setor do disco (o jogo guarda para retomar depois) */
static int s_lba;
int xport_xa_file_position(uint8_t *loc, uint32_t *fr) {
    if (!s_mrun || s_mn < 0 || s_mn >= 50) return 0; double t = mixer_ch_get_pos(CHM) / s_mus->wave.frequency; if (s_mloop) t = fmod(t, s_mlen);
    s_lba = 604 + s_trk[s_mn].b + (int)((s_trk[s_mn].e - s_trk[s_mn].b) * t / s_mlen); return 1;
}
int CdPosToInt(const void *l) { return s_lba; }
int CdControl(int c, void *a, void *b) { if (s_on && c == 8) mus_stop(); return 1; }
int CD_vol(const uint8_t *v) { if (!s_on) return 1; s_mmono = v[1] || v[3]; float a = GERAL / 128 * (s_mmono ? 2 : 1); s_ml = v[0] * a; s_mr = v[2] * a; if (s_ml > 1) s_ml = 1; if (s_mr > 1) s_mr = 1; mus_vol(); return 1; }
void snd_step(void) {
    if (!s_on) return; snd_poll();
    if (s_mrun && !s_mloop && !mixer_ch_playing(CHM)) { s_mrun = false; if (s_ready) s_ready(4, NULL); }
}
/* filme: o canal 0 e 1 ficam para o som dele */
void snd_movie(bool on) { if (!s_on) return; if (on) { mus_stop(); for (int v = 0; v < NV; v++) voice_stop(v); for (int i = 0; i < NC; i++) mixer_ch_stop(i); mixer_ch_set_vol(0, GERAL, GERAL); } else mixer_ch_stop(0); }
