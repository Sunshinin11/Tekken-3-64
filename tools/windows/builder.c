/* builder.c - monta a ROM do Tekken 3 64 no Windows a partir do disco da propria pessoa, sem instalar nada.
 * Faz o mesmo que extract_disc.py + build_media.py + make, com o programa do jogo ja compilado (bin/tekken3.elf). Os trechos do programa
 * que vem do disco estao em branco no pacote e sao preenchidos aqui. */
#define _GNU_SOURCE
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <direct.h>
#include "tabelas.h"

typedef uint8_t u8; typedef uint32_t u32;
#define SETOR 2352
#define FAIXA1 632532768LL
#define FAIXA2 27701856LL
#define NEL(a) ((int)(sizeof(a) / sizeof(a)[0]))
#define SAIDA L"Tekken 3 64.z64"
static int g_cpus; static u8 *BNS, *SLUS; static int n_bns, n_slus;
static wchar_t g_f1[1024], g_f2[1024]; static long long g_pos2;        /* faixa 2: arquivo e onde ela comeca nele */

static void espera(void) { printf("\n%s", "Press Enter to close."); fflush(stdout); getchar(); }
static void morre(const char *f, ...) {
    static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; pthread_mutex_lock(&m);
    va_list a; va_start(a, f); printf("\n\n%s\n", "IT DID NOT WORK"); vprintf(f, a); printf("\n"); va_end(a);
    if (!getenv("T3_SEM_PAUSA")) espera();
    ExitProcess(1);
}
static void *pega(size_t n) { void *p = calloc(1, n ? n : 1); if (!p) morre("%s", "Out of memory. Close other programs and try again."); return p; }
static void grava(const char *p, const void *d, size_t n) {
    FILE *f = fopen(p, "wb"); if (!f || fwrite(d, 1, n, f) != n || fclose(f)) morre("Could not write %s. Check the free space and the folder permissions.", p);
}
static u8 *le(const char *p, int *n) {
    FILE *f = fopen(p, "rb"); if (!f) morre("Missing file %s.", p);
    fseek(f, 0, SEEK_END); *n = ftell(f); rewind(f); u8 *d = pega(*n + 16); if ((int)fread(d, 1, *n, f) != *n) morre("%s", p); fclose(f); return d;
}
static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }

/* ---------------------------------------------------------------- SHA-1 */
typedef struct { u32 h[5]; u8 b[64]; int k; unsigned long long n; } sha_t;
static void sha_bloco(sha_t *s, const u8 *p) {
    u32 w[80], a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4];
#define ROL(x, n) ((x) << (n) | (x) >> (32 - (n)))
    for (int i = 0; i < 16; i++) w[i] = (u32)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 80; i++) w[i] = ROL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (int i = 0; i < 80; i++) {
        u32 f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d;
        u32 t = ROL(a, 5) + f + e + w[i] + (i < 20 ? 0x5A827999 : i < 40 ? 0x6ED9EBA1 : i < 60 ? 0x8F1BBCDC : 0xCA62C1D6);
        e = d; d = c; c = ROL(b, 30); b = a; a = t;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d; s->h[4] += e;
}
static int sha_igual(FILE *f, long long pos, long long n, const char *quer) {
    sha_t s = {{0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0}}; const int L = 1 << 20; u8 *b = pega(L + 128); long long r = n; char o[41];
    _fseeki64(f, pos, SEEK_SET);
    while (r >= L) { if ((int)fread(b, 1, L, f) != L) { free(b); return 0; } for (int i = 0; i < L; i += 64) sha_bloco(&s, b + i); r -= L; }
    if ((long long)fread(b, 1, r, f) != r) { free(b); return 0; }
    int t = (int)r; b[t++] = 0x80; while (t % 64 != 56) b[t++] = 0;
    for (int i = 7; i >= 0; i--) b[t++] = (u8)((unsigned long long)n * 8 >> (i * 8));
    for (int i = 0; i < t; i += 64) sha_bloco(&s, b + i);
    free(b); for (int i = 0; i < 5; i++) sprintf(o + i * 8, "%08x", s.h[i]);
    return !strcmp(o, quer);
}

/* ---------------------------------------------------------------- achar o disco */
static int e_iso(FILE *f) { u8 s[8]; return !_fseeki64(f, 16LL * SETOR + 24, SEEK_SET) && fread(s, 1, 6, f) == 6 && !memcmp(s + 1, "CD001", 5); }
static long long tamanho(FILE *f) { _fseeki64(f, 0, SEEK_END); return _ftelli64(f); }
static int g_errado, g_fechado;                                  /* viu disco de outra versao; viu .zip/.rar/.chd */
static void olha(const wchar_t *p) {
    const wchar_t *e = wcsrchr(p, L'.'); if (!e) return;
    if (!_wcsicmp(e, L".rar") || !_wcsicmp(e, L".zip") || !_wcsicmp(e, L".7z") || !_wcsicmp(e, L".chd") || !_wcsicmp(e, L".ecm") || !_wcsicmp(e, L".pbp")) { g_fechado = 1; return; }
    if (_wcsicmp(e, L".bin") && _wcsicmp(e, L".img") && _wcsicmp(e, L".iso")) return;
    FILE *f = _wfopen(p, L"rb"); if (!f) return;
    const long long t = tamanho(f);
    if (e_iso(f)) {
        if (!g_f1[0] && t >= FAIXA1) {
            printf("%s", "Checking the disc... "); fflush(stdout);
            if (sha_igual(f, 0, FAIXA1, SHA_FAIXA[0])) { wcscpy(g_f1, p); if (!g_f2[0] && t >= FAIXA1 + FAIXA2 && sha_igual(f, FAIXA1, FAIXA2, SHA_FAIXA[1])) { wcscpy(g_f2, p); g_pos2 = FAIXA1; } printf("ok\n"); }
            else { g_errado = 1; printf("%s\n", "not the right version."); }
        } else if (!g_f1[0]) g_errado = 1;
    } else if (t == FAIXA2 && (!g_f2[0] || g_pos2) && sha_igual(f, 0, t, SHA_FAIXA[1])) { wcscpy(g_f2, p); g_pos2 = 0; }
    fclose(f);
}
static void pasta(const wchar_t *p, int fundo) {
    wchar_t q[1024]; WIN32_FIND_DATAW d; if (wcslen(p) > 900) return;
    swprintf(q, 1024, L"%ls\\*", p); HANDLE h = FindFirstFileW(q, &d); if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (d.cFileName[0] == L'.' || (fundo == 2 && !_wcsicmp(d.cFileName, L"bin"))) continue;
        swprintf(q, 1024, L"%ls\\%ls", p, d.cFileName);
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (fundo) pasta(q, fundo - 1); } else olha(q);
    } while (FindNextFileW(h, &d) && !(g_f1[0] && g_f2[0] && !g_pos2));
    FindClose(h);
}
static void de_fora(const wchar_t *a) {                          /* arrastado ou escolhido: o arquivo e os vizinhos dele */
    DWORD at = GetFileAttributesW(a); if (at == INVALID_FILE_ATTRIBUTES) return;
    if (at & FILE_ATTRIBUTE_DIRECTORY) { pasta(a, 1); return; }
    wchar_t p[1024]; wcsncpy(p, a, 1023); p[1023] = 0; olha(p); wchar_t *b = wcsrchr(p, L'\\'); if (b) { *b = 0; pasta(p, 0); }
}
static int disco_ok(void) {
    return g_f1[0] && g_f2[0];
}
static void acha_disco(int n, wchar_t **v) {
    for (int i = 1; i < n; i++) de_fora(v[i]);
    if (!disco_ok()) pasta(L".", 2);
    if (!disco_ok() && !getenv("T3_SEM_PAUSA")) {
        printf("%s\n", "No disc found in this folder. Pick the .cue or .bin (Track 1) file in the window that opened.");
        static wchar_t a[1024], velho[1024]; GetCurrentDirectoryW(1024, velho);
        OPENFILENAMEW o = {sizeof o}; o.lpstrFile = a; o.nMaxFile = 1024; o.lpstrFilter = L"Tekken 3 (*.cue, *.bin, *.img)\0*.cue;*.bin;*.img\0"; o.lpstrTitle = L"Tekken 3 (USA)"; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        const int ok = GetOpenFileNameW(&o); SetCurrentDirectoryW(velho); if (ok) de_fora(a);
    }
    if (disco_ok()) return;
    if (g_f1[0]) morre("%s", "Track 1 was found, but track 2 is missing (it holds one of the songs).\nPut both .bin files in the same folder.");
    if (g_errado) morre("%s", "This is not the version the port uses, or the copy differs from the original.\nIt must be the American Tekken 3 (SLUS-00402).");
    if (g_fechado) morre("%s", "The disc seems to be compressed (.zip, .rar, .7z, .chd...).\nExtract the .bin and .cue files into this folder first.");
    morre("%s", "Disc not found. Put the .bin and .cue files of the American Tekken 3 (SLUS-00402) in this folder.");
}

/* ---------------------------------------------------------------- ler o disco (ISO 9660, setores de 2352) */
static FILE *g_d;
static u8 *do_iso(u32 lba, u32 n) {
    u8 *o = pega(n + 2048); for (u32 k = 0; k < n; k += 2048, lba++) { _fseeki64(g_d, (long long)lba * SETOR + 24, SEEK_SET); fread(o + k, 1, 2048, g_d); } return o;
}
static u8 *procura(u32 lba, u32 n, const char *nome, int *tam, int nivel) {
    u8 *d = do_iso(lba, n), *r = NULL;
    for (u32 o = 0; o < n && !r;) {
        const u32 t = d[o]; if (!t) { o = (o / 2048 + 1) * 2048; continue; }
        const u8 *e = d + o; const int l = e[32], s = (int)strlen(nome);
        if (l >= s && !memcmp(e + 33, nome, s) && (l == s || e[33 + s] == ';')) { *tam = le32(e + 10); r = do_iso(le32(e + 2), *tam); }
        else if (e[25] & 2 && l > 1 && nivel) r = procura(le32(e + 2), le32(e + 10), nome, tam, nivel - 1);
        o += t;
    }
    free(d); return r;
}

/* ---------------------------------------------------------------- programas de fora e tarefas em paralelo */
static int g_serie;
static void roda(const char *f, ...) {
    char c[2048], lg[64], msg[900] = ""; va_list a; va_start(a, f); vsnprintf(c, sizeof c, f, a); va_end(a);
    static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; wchar_t w[2048]; MultiByteToWideChar(CP_UTF8, 0, c, -1, w, 2048);
    pthread_mutex_lock(&m); sprintf(lg, "bin/work/log/%05d.txt", g_serie++);
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE}; HANDLE nulo = CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE, 3, &sa, OPEN_EXISTING, 0, NULL), h = CreateFileA(lg, GENERIC_WRITE, 7, &sa, CREATE_ALWAYS, 0, NULL);
    STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = si.hStdOutput = nulo; si.hStdError = h;
    const BOOL ok = CreateProcessW(NULL, w, NULL, NULL, TRUE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, NULL, NULL, &si, &pi); const DWORD er = GetLastError();
    CloseHandle(nulo); CloseHandle(h); pthread_mutex_unlock(&m);
    DWORD rc = 1; if (ok) { WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &rc); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    if (!ok) sprintf(msg, "Windows: %lu", er);
    if (rc) { FILE *q = fopen(lg, "rb"); if (q) { fseek(q, 0, SEEK_END); long t = ftell(q); fseek(q, t > 700 ? t - 700 : 0, SEEK_SET); if (ok) msg[fread(msg, 1, 700, q)] = 0; fclose(q); }
        morre("One of the programs in the bin folder failed:\n%s\n%s\n\nIf your antivirus removed or blocked something in the bin folder, extract the ZIP again and allow it.", c, msg); }
}
static struct { void (*f)(int); int n, prox, feitos; const char *nome; int et; pthread_mutex_t m; } g_t = { .m = PTHREAD_MUTEX_INITIALIZER };
static void barra(void) { printf("\r[%d/5] %-34s %3d%%", g_t.et, g_t.nome, g_t.n ? g_t.feitos * 100 / g_t.n : 100); fflush(stdout); }
static void *operario(void *x) {
    for (;;) { pthread_mutex_lock(&g_t.m); const int i = g_t.prox++; pthread_mutex_unlock(&g_t.m); if (i >= g_t.n) return x;
        g_t.f(i); pthread_mutex_lock(&g_t.m); g_t.feitos++; barra(); pthread_mutex_unlock(&g_t.m); }
}
static void todos(int et, const char *nome, void (*f)(int), int n) {
    pthread_t t[64]; g_t.f = f; g_t.n = n; g_t.prox = g_t.feitos = 0; g_t.nome = nome; g_t.et = et; barra();
    const int k = g_cpus > 32 ? 32 : g_cpus; for (int i = 0; i < k; i++) if (pthread_create(&t[i], NULL, operario, NULL)) morre("pthread"); for (int i = 0; i < k; i++) pthread_join(t[i], NULL);
    printf("\n");
}
#define FERR "bin\\"
static void wav(const char *p, const void *d, u32 bytes, int canais, u32 hz) {
    FILE *f = fopen(p, "wb"); u32 H[11] = {0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 1u | (u32)canais << 16, hz, hz * canais * 2, (u32)canais * 2 | 16u << 16, 0x61746164, bytes};
    if (!f || fwrite(H, 1, 44, f) != 44 || fwrite(d, 1, bytes, f) != bytes || fclose(f)) morre("Could not write %s. Check the free disk space.", p);
}

/* ---------------------------------------------------------------- 1: texturas, modelos, animacoes e fases */
static u8 *BNS0;                                                 /* com os bancos de som zerados: eles vao convertidos em s/ */
static void recurso(int i) {
    char p[64]; sprintf(p, "bin/work/tmp/%05d", REC[i * 2]); grava(p, BNS0 + REC[i * 2] * 2048LL, REC[i * 2 + 1]);
    roda(FERR "mkasset.exe -c 2 -w 32 -o bin/work/fs/d %s", p); remove(p);
}
static void recursos(void) {
    BNS0 = pega(n_bns + 2048); memcpy(BNS0, BNS, n_bns);
    for (int s = 0; s < 51 && s * 4 + 97 < NEL(RANK); s++) {
        const u32 h = REC[RANK[s * 4 + 96] * 2] * 2048u, a = REC[RANK[s * 4 + 97] * 2] * 2048u, n = REC[RANK[s * 4 + 97] * 2 + 1];
        if (memcmp(BNS0 + h, "pBAV", 4)) continue;
        const u32 o = le32(BNS0 + a + 20), l = le32(BNS0 + a + 24); int z = 1;
        if (o + l > n) continue;
        for (int i = 0; i < 16; i++) z &= !BNS0[a + o + i];
        if (z) memset(BNS0 + a + o, 0, l);
    }
    todos(1, "Textures, models and stages", recurso, NEL(REC) / 2); free(BNS0);
}

/* ---------------------------------------------------------------- 2: efeitos e vozes (SPU-ADPCM -> VADPCM) */
typedef struct { const u8 *d; int n, volta; int16_t *w; int m; } som_t;
static som_t g_s[2048]; static int g_ns;
static int limita(int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }
static void spu(som_t *s) {
    static const int F[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    int h1 = 0, h2 = 0, volta = -1, repete = 0, m = 0; s->w = pega((size_t)(s->n / 16 + 1) * 56);
    for (int i = 0; i < s->n - 15; i += 16) {
        int sh = s->d[i] & 15, f = s->d[i] >> 4, fl = s->d[i + 1]; if (f > 4) f = 4; if (sh > 12) sh = 9;
        if (fl & 4) volta = m;
        for (int k = 0; k < 28; k++) { int x = s->d[i + 2 + k / 2] >> (4 * (k & 1)) & 15; if (x > 7) x -= 16;
            const int v = limita(((x * 4096) >> sh) + ((h1 * F[f][0] + h2 * F[f][1] + 32) >> 6)); h2 = h1; h1 = v; s->w[m++] = (int16_t)v; }
        if (fl & 1) { repete = fl & 2; break; }
    }
    s->volta = repete ? (volta > 0 ? volta : 0) : -1;
    if (s->volta < 0) { int e = m; while (e > 64 && abs(s->w[e - 1]) < 24) e--; if (m > e + 64) m = e + 64; }
    s->m = m;
}
static void efeito(int i) {
    char p[64], l[64] = ""; som_t *s = &g_s[i]; spu(s); sprintf(p, "bin/work/tmp/%03d.wav", i); wav(p, s->w, s->m * 2, 1, 44100); free(s->w);
    if (s->volta >= 0) sprintf(l, "--wav-loop true --wav-loop-offset %d ", s->volta);
    roda(FERR "audioconv64.exe %s-o bin/work/fs/s %s", l, p); remove(p);
}
static struct { u32 ch; int n; uint16_t *id; } g_b[64]; static int g_nb;
static void banco(const u8 *H, const u8 *D) {
    const int ps = H[18] | H[19] << 8, vs = H[22] | H[23] << 8, b = 0x820 + ps * 512, hs = b + 512; u32 ch = 0x811C9DC5; int p = 0;
    for (int i = 0; i < 32; i++) ch = (ch ^ H[i]) * 0x01000193;
    for (int i = 0x820; i < hs; i++) ch = (ch ^ H[i]) * 0x01000193;
    for (int i = 0; i < g_nb; i++) if (g_b[i].ch == ch) return;
    uint16_t *id = pega((vs + 1) * 2); id[0] = 0xFFFF;
    for (int v = 1; v <= vs; v++) {
        const int n = (H[b + v * 2] | H[b + v * 2 + 1] << 8) * 8; const u8 *d = D + p; int k; p += n;
        for (k = 0; k < g_ns; k++) if (g_s[k].n == n && !memcmp(g_s[k].d, d, n)) break;
        if (k == g_ns) { if (g_ns == NEL(g_s)) morre("s"); g_s[g_ns].d = d; g_s[g_ns++].n = n; }
        id[v] = (uint16_t)k;
    }
    g_b[g_nb].ch = ch; g_b[g_nb].n = vs + 1; g_b[g_nb++].id = id;
}
static int cmp_b(const void *a, const void *b) { const u32 x = *(const u32 *)a, y = *(const u32 *)b; return x < y ? -1 : x > y; }
static u8 *be(u8 *p, u32 v, int n) { while (n--) *p++ = (u8)(v >> (n * 8)); return p; }
#define BL(n) ((n##_de ? SLUS : BNS) + n##_pos)
static void efeitos(void) {
    banco(BL(bank0_header), BL(bank0_body)); banco(BL(bank1_header), BL(bank1_body)); banco(BL(credits_vab_header), BL(credits_vab_body));
    for (int s = 0; s < 51 && s * 4 + 97 < NEL(RANK); s++) {
        const u8 *H = BNS + REC[RANK[s * 4 + 96] * 2] * 2048LL, *A = BNS + REC[RANK[s * 4 + 97] * 2] * 2048LL;
        if (!memcmp(H, "pBAV", 4)) banco(H, A + le32(A + 20));
    }
    qsort(g_b, g_nb, sizeof g_b[0], cmp_b); int t = 8; for (int i = 0; i < g_nb; i++) t += 6 + g_b[i].n * 2;
    u8 *o = pega(t), *p = be(be(o, g_nb, 4), g_ns, 4);
    for (int i = 0; i < g_nb; i++) { p = be(be(p, g_b[i].ch, 4), g_b[i].n, 2); for (int k = 0; k < g_b[i].n; k++) p = be(p, g_b[i].id[k], 2); }
    grava("bin/work/fs/sfx.tab", o, t); free(o);
    todos(2, "Sound effects and voices", efeito, g_ns);
}

/* ---------------------------------------------------------------- 3: musicas (XA e CD -> ULC) */
static void ulc(const char *p) { roda(FERR "audioconv64.exe --wav-resample 22050 --wav-compress 2,quality=40 --wav-seek 5 -o bin/work/fs/m %s", p); }
static void musica(int i) {
    char p[64];
    if (i == 47) {                                               /* a de CD, depois dos 2 segundos de silencio */
        FILE *f = _wfopen(g_f2, L"rb"); long long n = tamanho(f) - g_pos2, pula = 150LL * SETOR; if (n > FAIXA2) n = FAIXA2;
        u8 *d = pega((size_t)n); _fseeki64(f, g_pos2 + pula, SEEK_SET); n = (long long)fread(d, 1, (size_t)(n - pula), f); fclose(f);
        strcpy(p, "bin/work/tmp/52.wav"); wav(p, d, (u32)n, 2, 44100); free(d);
    } else {
        static const int P[4] = {0, 60, 115, 98}, N[4] = {0, 0, -52, -55}; const int a = 604 + MUS[i * 4 + 1], b = 604 + MUS[i * 4 + 2] + 7, ch = MUS[i * 4 + 3];
        int16_t *o = pega((size_t)((b - a) / 8 + 2) * 18 * 8 * 28 * 4); size_t n = 0, cabe = (size_t)((b - a) / 8 + 1) * 18 * 8 * 28 * 2; int h[2][2] = {{0}}, hz = 37800; u8 s[SETOR];
        FILE *f = _wfopen(g_f1, L"rb");
        for (int l = a; l <= b; l++) {
            _fseeki64(f, (long long)l * SETOR, SEEK_SET); if (fread(s, 1, SETOR, f) != SETOR) break;
            if (!(s[18] & 4) || s[17] != ch || n >= cabe) continue;
            if (s[19] & 4) hz = 18900;
            const int st = s[19] & 1;
            for (int g = 0; g < 18; g++) {
                const u8 *q = s + 24 + g * 128;
                for (int k = 0; k < 8; k++) {
                    const int c = st ? k & 1 : 0, fl = q[4 + k] >> 4 & 3; int sh = q[4 + k] & 15; if (sh > 12) sh = 9;
                    for (int j = 0; j < 28; j++) {
                        int x = q[16 + j * 4 + k / 2] >> (k & 1) * 4 & 15; if (x > 7) x -= 16;
                        const int y = limita(((x * 4096) >> sh) + ((h[c][0] * P[fl] + h[c][1] * N[fl] + 32) >> 6)); h[c][1] = h[c][0]; h[c][0] = y;
                        if (st) o[n + ((k / 2) * 28 + j) * 2 + c] = (int16_t)y; else o[n + (k * 28 + j) * 2] = o[n + (k * 28 + j) * 2 + 1] = (int16_t)y;
                    }
                }
                n += st ? 4 * 28 * 2 : 8 * 28 * 2;
            }
        }
        fclose(f); sprintf(p, "bin/work/tmp/m%02d", MUS[i * 4]); _mkdir(p); sprintf(p, "bin/work/tmp/m%02d/%02d.wav", MUS[i * 4], MUS[i * 4]); wav(p, o, (u32)n * 2, 2, hz); free(o);
    }
    ulc(p); remove(p);
}

/* ---------------------------------------------------------------- 4: filmes (MDEC -> H.264, som ULC; legendas dos finais gravadas na imagem) */
static void legenda(u8 *im, int o, int f) {
    int k, p0 = 0, c = 0; for (int i = 0; i < 30; i++) if (EV[i * 2] == 0 && c++ == o) { p0 = i; break; }
    for (k = p0; k < 30 && EV[k * 2] < f; k++) {}
    const int n = k > p0 ? EV[k * 2 - 1] : -1; if (n < 0) return;
    const int *L = &LY[n * 8], *cor = &COR[(L[7] == 2 ? 1 : L[7] == 3 ? 2 : 0) * 64]; const u8 *b = BL(gallery_caption_bitmap) + L[0];
    for (int y = 0; y < L[5] && L[2] + y < 224; y++) for (int x = 0; x < 256; x++) {
        const int i = b[y * 128 + x / 2] >> (x & 1) * 4 & 15; if (!i) continue;
        const int *q = &cor[i * 4]; u8 *a = im + ((L[2] + y) * 256 + x) * 3;
        for (int j = 0; j < 3; j++) a[j] = (u8)(q[3] ? ((a[j] >> 1) + q[j]) >> 1 : q[j]);
    }
}
static int g_fila[25], g_nf;
static void filme(int z) {
    const int i = g_fila[z], leg = i == 10 ? 0 : i == 8 ? 1 : i == 11 ? 2 : i == 19 ? 3 : i == 14 ? 4 : -1, fps = i == 1 || i == 10 || i == 14 || i == 18 ? 15 : 20, n = MOV_N[i];
    char x[64], str[80], ent[200], q[40] = "", t[40] = "", p[96]; sprintf(x, "bin/work/tmp/v%02d", i); _mkdir(x); sprintf(x, "bin/work/tmp/v%02d/%02d", i, i); sprintf(str, "%s.str", x);
    {   FILE *f = _wfopen(g_f1, L"rb"), *s = fopen(str, "wb"); long long r = (long long)(MOV_FIM[i] - MOV_INI[i] + 1) * SETOR; u8 *b = pega(1 << 20); _fseeki64(f, (604LL + MOV_INI[i]) * SETOR, SEEK_SET);
        while (r > 0) { const size_t k = fread(b, 1, r > 1 << 20 ? 1 << 20 : (size_t)r, f); if (!k || !s || fwrite(b, 1, k, s) != k) morre("%s", "Could not copy a movie from the disc. Check the free space."); r -= (long long)k; }
        free(b); fclose(f); fclose(s); }
    sprintf(ent, "-f psxstr -i %s -map 0:v:0", str);
    if (leg >= 0) {
        const int H = i == 11 ? 176 : 224, HH = i == 11 ? 208 : 224; char a[80], b[80]; sprintf(a, "%s.raw", x); sprintf(b, "%s.rgb", x);
        roda(FERR "ffmpeg.exe -y -nostdin -v fatal -f psxstr -i %s -map 0:v:0 -fps_mode passthrough -f rawvideo -pix_fmt rgb24 %s", str, a);
        FILE *e = fopen(a, "rb"), *s = fopen(b, "wb"); u8 *im = pega(256 * 224 * 3); if (!e || !s) morre("%s", b);
        for (int k = 1; fread(im, 1, 256 * H * 3, e) == (size_t)(256 * H * 3); k++) { memset(im + 256 * H * 3, 0, 256 * (224 - H) * 3); legenda(im, leg, k); if (fwrite(im, 1, 256 * HH * 3, s) != (size_t)(256 * HH * 3)) morre("%s", "Out of disk space."); }
        fclose(e); fclose(s); free(im); remove(a); sprintf(ent, "-f rawvideo -pix_fmt rgb24 -s 256x%d -i %s", HH, b);
    }
    if (n) { sprintf(q, "-frames:v %d ", n); sprintf(t, "-t %.3f ", (double)n / fps); }
    roda(FERR "ffmpeg.exe -y -nostdin -v fatal %s -vf setpts=N/(%d*TB),setsar=%s%s -r %d %s-c:v libx264 -profile:v baseline -pix_fmt yuv420p -preset veryslow -tune animation -crf %d -threads 1 "
         "-x264-params no-deblock=1:cabac=0:bframes=0:ref=1:weightp=0:keyint=200:vbv-maxrate=900:vbv-bufsize=1400:aq-mode=3:aq-strength=1.0 -f h264 %s.h264", ent, fps, i == 1 ? "1" : "5/4", leg < 0 ? ",scale=in_range=pc:out_range=tv" : "", fps, q, i < 2 ? 24 : 28, x);
    /* a libdragon quer saber o tamanho do maior pedaco: vai numa mensagem SEI no comeco */
    int m; sprintf(p, "%s.h264", x); u8 *d = le(p, &m), c[25] = "LIBDRAGON", o[64] = {0, 0, 0, 1, 6, 5, 25}; int maior = 0, ant = -1, k = 7, zeros = 0;
    for (int j = 0; j + 2 < m; j++) if (!d[j] && !d[j + 1] && d[j + 2] == 1) { if (ant >= 0 && j - ant > maior) maior = j - ant; ant = j; j += 2; }
    if (ant >= 0 && m - ant > maior) maior = m - ant;
    memcpy(c + 16, "LDSZ\1", 5); be(c + 21, maior + 16, 4);
    for (int j = 0; j < 25; j++) { if (zeros >= 2 && c[j] <= 3) { o[k++] = 3; zeros = 0; } o[k++] = c[j]; zeros = c[j] ? 0 : zeros + 1; }
    o[k++] = 0x80; char fim[64]; sprintf(fim, "bin/work/fs/v/%02d.h264", i); FILE *s = fopen(fim, "wb"); if (!s || fwrite(o, 1, k, s) != (size_t)k || fwrite(d, 1, m, s) != (size_t)m || fclose(s)) morre("%s", fim); free(d);
    roda(FERR "ffmpeg.exe -y -nostdin -v fatal -f psxstr -i %s -map 0:a:0 -ar 22050 %s%s.wav", str, t, x);
    roda(FERR "audioconv64.exe --wav-compress ulc,quality=40 -o bin/work/fs/v %s.wav", x);
    static const char *const X[] = {"str", "rgb", "wav", "h264"}; for (int j = 0; j < 4; j++) { sprintf(p, "%s.%s", x, X[j]); remove(p); }
}
static void filmes(void) {
    for (int i = 0; i < 23; i++) if (MOV_INI[i] >= 0) g_fila[g_nf++] = i;
    for (int i = 0; i < g_nf; i++) for (int j = i + 1; j < g_nf; j++) if (MOV_FIM[g_fila[j]] - MOV_INI[g_fila[j]] > MOV_FIM[g_fila[i]] - MOV_INI[g_fila[i]]) { const int t = g_fila[i]; g_fila[i] = g_fila[j]; g_fila[j] = t; }
    todos(4, "Movies (the longest step)", filme, g_nf);
}

/* ---------------------------------------------------------------- 5: a ROM */
static void copia(const char *a, const char *b) { int n; u8 *d = le(a, &n); grava(b, d, n); free(d); }
static void monta(int x) {
    (void)x; int n; u8 *e = le("bin/tekken3.elf", &n); long long t;
    for (int i = 0; i < NEL(EMB); i++) memcpy(e + EMB[i].elf, (EMB[i].slus ? SLUS : BNS) + EMB[i].pos, EMB[i].n);
    grava("bin/work/tekken3.elf", e, n); free(e); _mkdir("bin/work/fs/intro"); _mkdir("bin/work/cz");
    for (int i = 1; i <= 4; i++) { char a[64], b[64]; sprintf(a, "bin/intro/dragon%d.sprite", i); sprintf(b, "bin/work/fs/intro/dragon%d.sprite", i); copia(a, b); }
    roda(FERR "mkdfs.exe bin/work/tekken3.dfs bin/work/fs");
    roda(FERR "n64elfcompress.exe -o bin/work/cz -c 2 bin/work/tekken3.elf");
    roda(FERR "n64tool.exe --title \"Tekken 3\" --toc --output bin/work/rom.z64 --align 256 bin/work/cz/tekken3.elf --align 8 bin/tekken3.sym --align 8 bin/work/tekken3.dfs");
    roda(FERR "ed64romconfig.exe --savetype none --expansionpak required --controller1 n64,pak=controller bin/work/rom.z64");
    FILE *f = fopen("bin/work/rom.z64", "rb"); t = f ? tamanho(f) : 0; if (f) fclose(f);
    if (t < 1 << 20 || t > 67108864) morre("The ROM came out with a wrong size (%lld bytes).", t);
    if (!MoveFileExW(L"bin\\work\\rom.z64", SAIDA, MOVEFILE_REPLACE_EXISTING)) morre("%s", "Could not write \"Tekken 3 64.z64\". If it is open in an emulator, close it and try again.");
}
static void apaga(const wchar_t *p) {
    wchar_t q[600]; WIN32_FIND_DATAW d; swprintf(q, 600, L"%ls\\*", p); HANDLE h = FindFirstFileW(q, &d);
    if (h != INVALID_HANDLE_VALUE) { do { if (!wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..")) continue; swprintf(q, 600, L"%ls\\%ls", p, d.cFileName);
        if (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue; if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) apaga(q); else DeleteFileW(q); } while (FindNextFileW(h, &d)); FindClose(h); }
    RemoveDirectoryW(p);
}

int main(void) {
    SetConsoleOutputCP(CP_UTF8); 
    int na; wchar_t **av = CommandLineToArgvW(GetCommandLineW(), &na), aqui[1024];
    for (int i = 1; i < na; i++) { static wchar_t c[16][1024]; if (i < 16 && GetFullPathNameW(av[i], 1024, c[i], NULL)) av[i] = c[i]; }
    GetModuleFileNameW(NULL, aqui, 1024); *wcsrchr(aqui, L'\\') = 0; wchar_t *b = wcsrchr(aqui, L'\\'); if (b) *b = 0; SetCurrentDirectoryW(aqui);   /* a pasta do BAT; daqui em diante tudo e relativo */
    printf("%s\n\n", "Tekken 3 for Nintendo 64 - ROM builder");
    ULARGE_INTEGER livre; if (GetDiskFreeSpaceExW(NULL, &livre, NULL, NULL) && livre.QuadPart < 2ULL << 30) morre("%s", "2 GB of free space are needed on this drive during the build.");
    acha_disco(na, av);
    SYSTEM_INFO si; GetSystemInfo(&si); g_cpus = (int)si.dwNumberOfProcessors; if (g_cpus < 1) g_cpus = 1;
    apaga(L"bin\\work"); const char *const D[] = {"bin/work", "bin/work/log", "bin/work/tmp", "bin/work/fs", "bin/work/fs/d", "bin/work/fs/s", "bin/work/fs/m", "bin/work/fs/v"};
    for (int i = 0; i < NEL(D); i++) _mkdir(D[i]);
    grava("bin/work/log/teste", "", 0);
    g_d = _wfopen(g_f1, L"rb"); u8 *pvd = do_iso(16, 2048); const u32 lba = le32(pvd + 158), n = le32(pvd + 166);
    if (!(SLUS = procura(lba, n, "SLUS_004.02", &n_slus, 3)) || !(BNS = procura(lba, n, "TEKKEN3.BNS", &n_bns, 3))) morre("SLUS_004.02 / TEKKEN3.BNS");
    fclose(g_d); const ULONGLONG t0 = GetTickCount64();
    printf("%s\n\n", "Right disc. You can leave it working: it takes a few minutes.");
    recursos(); efeitos(); todos(3, "Music", musica, 48); filmes(); todos(5, "Building the ROM", monta, 1);
    apaga(L"bin\\work"); const int s = (int)((GetTickCount64() - t0) / 1000);
    printf("\nDONE! The ROM is in this folder: Tekken 3 64.z64  (%d min %02d s)\nIt needs the Expansion Pak. Saves go to the Controller Pak.\n", s / 60, s % 60);
    if (!getenv("T3_SEM_PAUSA")) { ShellExecuteW(NULL, L"open", L"explorer.exe", L"/select,\"" SAIDA L"\"", NULL, SW_SHOWNORMAL); espera(); }
    return 0;
}
