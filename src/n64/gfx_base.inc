/* do port do Diablo (Diablo-64): texturas, paletas e triangulos direto no RDP */
/* ------------------------------------------------------------------ memoria de texturas */
uint16_t texmem[512][1024] __attribute__((aligned(64)));

enum { F_RAW = 0, F_CI4 = 1, F_CI8 = 2, F_MIX = 3 };
#define CB 4                         /* celula = 16 palavras (32 bytes) de uma linha: texturas de 4 e 8 bits vizinhas nao dividem celula */
#define CM 63
static uint8_t  s_cfmt[512][64];     /* formato de cada celula */
static uint16_t s_cgen[512][16];     /* muda a cada gravacao da celula (valida paletas e copias) */
static uint32_t s_ready[2][16][64];  /* por bloco de 32 linhas: linhas ja em CI4 [0] / CI8 [1] (bit 31 = primeira) */
static uint32_t s_bser[16][64];       /* numero de ordem da ultima gravacao no bloco (valida as copias guardadas) */
static uint32_t s_bwrite[16][64];    /* quadro da ultima gravacao no bloco */
static uint32_t s_frame = 16;        /* quadros desenhados (comeca alto: nada e "recente" no inicio) */
static uint16_t s_gen = 1;
static uint32_t s_texstamp = 1;      /* muda quando qualquer textura e gravada ou troca de formato */
#define USE_FRAMES 6                 /* textura usada ha menos quadros que isto nao muda de formato no lugar */
#define DYN_FRAMES 6                 /* bloco gravado ha menos quadros que isto usa a copia de quadro */

static inline uint64_t rev4(uint64_t v) {     /* 4 palavras: inverte a ordem dos 4 texels de cada uma */
    v = ((v >> 8) & 0x00FF00FF00FF00FFull) | ((v & 0x00FF00FF00FF00FFull) << 8);
    return ((v >> 4) & 0x0F0F0F0F0F0F0F0Full) | ((v & 0x0F0F0F0F0F0F0F0Full) << 4);
}
static inline uint64_t rev8(uint64_t v) {
    return ((v >> 8) & 0x00FF00FF00FF00FFull) | ((v & 0x00FF00FF00FF00FFull) << 8);
}

static void cell_convert(int row, int col, int to) {
    s_texstamp++;
    uint64_t *p = (uint64_t *)&texmem[row][col << CB];
    int from = s_cfmt[row][col];
    if (from == to) return;
    /* as duas trocas sao involucoes: desfaz a atual, faz a nova */
    for (int i = 0; i < 4; i++) {
        uint64_t v = p[i];
        if (from == F_CI4) v = rev4(v); else if (from == F_CI8) v = rev8(v);
        if (to == F_CI4) v = rev4(v); else if (to == F_CI8) v = rev8(v);
        p[i] = v;
    }
    data_cache_hit_writeback(p, 32);
    s_cfmt[row][col] = (uint8_t)to;
    uint32_t bit = 0x80000000u >> (row & 31), *a = &s_ready[0][row >> 5][col], *b = &s_ready[1][row >> 5][col];
    *a &= ~bit; *b &= ~bit;
    if (to == F_CI4) *a |= bit; else if (to == F_CI8) *b |= bit;
}


static void list_flush(void);
static bool s_bulk;                   /* carga grande (tela nova): fica parada, pode ser lida direto */
static void cells_to_raw(int x, int y, int w, int h, bool write) {
    if (w <= 0 || h <= 0) return;
    int c0 = x >> CB, c1 = (x + w - 1) >> CB;
    bool waited = false;
    if (write) s_gen++, s_texstamp++;
    for (int c = c0; c <= c1; c++) {
        for (int r = y; r < y + h; r++) {
            int row = r & 511, col = c & CM;
            if (s_cfmt[row][col] != F_RAW) {
                if (!waited) { list_flush(); rspq_wait(); waited = true; }     /* o RDP pode estar lendo esta celula */
                cell_convert(row, col, F_RAW);
            }
            if (write) s_cgen[row][col >> 2] = s_gen;
        }
        if (write) for (int b = y >> 5; b <= (y + h - 1) >> 5; b++) { s_bwrite[b & 15][c & CM] = s_frame - (s_bulk ? 32 : 0); s_bser[b & 15][c & CM] = s_texstamp; }
    }
}
void gfx_tex_write_begin(int x, int y, int w, int h) { cells_to_raw(x, y, w, h, true); }
void gfx_tex_read_begin(int x, int y, int w, int h) { cells_to_raw(x, y, w, h, false); }

void gfx_texmem_reset(void) {
    rspq_wait();
    memset(texmem, 0, sizeof(texmem));
    data_cache_hit_writeback(texmem, sizeof(texmem));
    memset(s_cfmt, 0, sizeof(s_cfmt)); memset(s_ready, 0, sizeof(s_ready));
    s_gen++;
    for (int r = 0; r < 512; r++) for (int c = 0; c < 16; c++) s_cgen[r][c] = s_gen;
}

/* linhas y..y+h-1 que caem no bloco b */
static inline uint32_t row_mask(int b, int y, int h) {
    int r0 = y - b * 32, r1 = r0 + h - 1;
    if (r0 < 0) r0 = 0;
    if (r1 > 31) r1 = 31;
    return (0xFFFFFFFFu >> r0) & (0xFFFFFFFFu << (31 - r1));
}
/* Quem usou cada bloco ha pouco, por formato: texturas de 4 e de 8 bits dividem celulas (letras em volta dos retratos do
 * menu) e o RDP so le a memoria depois; converter no lugar estragaria a outra. Nesse caso a segunda vai por copia. */
typedef struct { uint32_t frame, rows; } Use;
static Use s_use[2][16][64];
static inline void mark_use(int want, int b, int c, uint32_t m) {
    Use *u = &s_use[want - 1][b & 15][c & CM];
    if (s_frame - u->frame > USE_FRAMES) u->rows = 0;
    u->frame = s_frame; u->rows |= m;
}
static inline bool in_use(int fmt, int b, int c, uint32_t m) {
    const Use *u = &s_use[fmt - 1][b & 15][c & CM];
    return (u->rows & m) && s_frame - u->frame <= USE_FRAMES;
}
/* A area pode ser lida direto pelo RDP no formato "want"? (converte o que faltar) */
static bool __attribute__((noinline)) tex_convert(int want, int c0, int c1, int y, int h) {
    for (int b = y >> 5; b <= (y + h - 1) >> 5; b++) for (int c = c0; c <= c1; c++)
    {
        uint32_t m = row_mask(b, y, h) & ~s_ready[want - 1][b & 15][c & CM];
        if (m && (s_frame - s_bwrite[b & 15][c & CM] < DYN_FRAMES || in_use(want == F_CI4 ? F_CI8 : F_CI4, b, c, m))) return false;
    }
    for (int c = c0; c <= c1; c++) for (int r = y; r < y + h; r++) if (s_cfmt[r & 511][c & CM] != want) cell_convert(r & 511, c & CM, want);
    for (int b = y >> 5; b <= (y + h - 1) >> 5; b++) for (int c = c0; c <= c1; c++) mark_use(want, b, c, row_mask(b, y, h));
    return true;
}
static inline bool tex_direct(int want, int hx, int n, int y, int h) {
    int c0 = hx >> CB, c1 = (hx + n - 1) >> CB, b0 = y >> 5, b1 = (y + h - 1) >> 5;
    for (int b = b0; b <= b1; b++) {
        uint32_t m = row_mask(b, y, h);
        for (int c = c0; c <= c1; c++) if (__builtin_expect(m & ~s_ready[want - 1][b & 15][c & CM], 0)) return tex_convert(want, c0, c1, y, h);
    }
    for (int b = b0; b <= b1; b++) { uint32_t m = row_mask(b, y, h); for (int c = c0; c <= c1; c++) mark_use(want, b, c, m); }
    return true;
}

/* ------------------------------------------------------------------ quadro: lista de comandos + copias do quadro */
#define NFRAMES   2
#define LIST_SIZE (72 * 1024 + 2688)      /* as tres listas caem em partes diferentes do cache de dados (8 KB): a copia nao se atropela */
#define ARENA_SIZE (64 * 1024)
static uint8_t s_list[NFRAMES][LIST_SIZE] __attribute__((aligned(64)));
static uint8_t s_arena[NFRAMES][ARENA_SIZE] __attribute__((aligned(64)));
static rspq_syncpoint_t s_sync[NFRAMES];
static int s_fi = 0;
static uint32_t s_arena_pos = 0;
static uint32_t *s_w, *s_wstart, *s_wend;      /* cursor da lista */
static surface_t *s_fb = NULL;

/* A lista so e escrita: cria as linhas do cache de dados sem buscar da RAM (16 bytes por linha) */
static uint8_t *s_wready;
static inline void list_reserve(int bytes) {
    uint8_t *end = (uint8_t *)s_w + bytes, *p = s_wready;
    for (; p < end; p += 16) asm volatile("cache 0x0D, 0(%0)" :: "r"(p));
    s_wready = p;
}
#define W2(a, b) do { s_w[0] = (uint32_t)(a); s_w[1] = (uint32_t)(b); s_w += 2; } while (0)

/* comandos do RDP */
#define OP(c) ((uint32_t)(0xC0 | (c)) << 24)
enum { C_TEXRECT = 0x24, C_TEXRECT_FLIP = 0x25, C_SYNC_LOAD = 0x26, C_SYNC_PIPE = 0x27, C_SYNC_TILE = 0x28, C_SCISSOR = 0x2D,
       C_OTHER = 0x2F, C_LOAD_TLUT = 0x30, C_TILE_SIZE = 0x32, C_LOAD_TILE = 0x34, C_SET_TILE = 0x35, C_FILL = 0x36,
       C_FOG = 0x38, C_BLEND = 0x39, C_PRIM = 0x3A, C_COMBINE = 0x3C, C_TEXIMG = 0x3D };
enum { T_DRAW = 0, T_LOAD = 6, T_TLUT = 7 };

/* modos prontos (lidos do rdpq uma vez, no inicio) */
enum { B_OPAQUE, B_CONST, B_SUB, B_SHADE, B_ADD, B_N };
enum { K_TEX, K_TEXFLAT, K_TEXSHADE, K_SHADE, K_FLAT, K_ADD, K_N };
static uint64_t s_som[B_N][2];     /* [mistura][sem paleta / com paleta] */
static uint64_t s_cc[K_N], s_som_plain;
#define BLEND_SUBTRACT RDPQ_BLENDER((FOG_RGB, FOG_ALPHA, MEMORY_RGB, INV_MUX_ALPHA))

void gfx_init(void) {
    surface_t tmp = surface_alloc(FMT_RGBA16, 32, 32);
    rdpq_attach(&tmp, NULL);
    static const rdpq_combiner_t cc[K_N] = { RDPQ_COMBINER_TEX, RDPQ_COMBINER_TEX_FLAT, RDPQ_COMBINER_TEX_SHADE, RDPQ_COMBINER_SHADE, RDPQ_COMBINER_FLAT, RDPQ_COMBINER1((PRIM, ENV, TEX0, ENV), (TEX0, 0, PRIM, 0)) };
    for (int b = 0; b < B_N; b++) for (int t = 0; t < 2; t++) {
        rdpq_set_mode_standard();
        rdpq_mode_antialias(AA_NONE); rdpq_mode_dithering(DITHER_NONE_NONE); rdpq_mode_filter(FILTER_POINT);
        rdpq_mode_alphacompare(1);
        rdpq_mode_tlut(t ? TLUT_RGBA16 : TLUT_NONE);
        rdpq_mode_combiner(RDPQ_COMBINER_TEX_FLAT);
        if (b == B_CONST) rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY_CONST);
        if (b == B_SUB)   rdpq_mode_blender(BLEND_SUBTRACT);
        if (b == B_SHADE) rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
        if (b == B_ADD)   { rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); if (t) rdpq_mode_tlut(TLUT_IA16); }
        s_som[b][t] = rdpq_get_other_modes_raw();
    }
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER_TEX); s_som_plain = rdpq_get_other_modes_raw();
    for (int k = 0; k < K_N; k++) { rdpq_mode_combiner(cc[k]); s_cc[k] = rdpq_get_combiner_raw(); }
    rdpq_detach_wait();
    surface_free(&tmp);
}

/* estado corrente do RDP dentro da lista */
static int s_st_mode, s_st_comb, s_st_line, s_st_fog; static uint32_t s_st_prim;
static int s_img;                         /* 0 = texmem, 1 = outra */
typedef struct { uint16_t tp, w, h; uint8_t u, v; int fmt; } TKey;
static TKey s_tm;                         /* o que esta na TMEM */
static int s_scx0, s_scy0, s_scx1, s_scy1;

static void list_submit(void) {
    if (s_w == s_wstart) return;
    W2(OP(C_SYNC_PIPE), 0); W2(OP(C_SYNC_TILE), 0); W2(OP(C_SYNC_LOAD), 0);
    data_cache_hit_writeback(s_wstart, (uint32_t)((uint8_t *)s_w - (uint8_t *)s_wstart));
    rdpq_exec(s_wstart, (int)((uint8_t *)s_w - (uint8_t *)s_wstart));
    s_wstart = s_w;
}
/* textura regravada no meio do quadro: o que ja foi desenhado com ela precisa sair antes (e o quadro nao pode ser repetido) */
static void list_flush(void) { if (s_w) list_submit(); }
static void rdp_state_begin(void) {
    s_st_mode = s_st_comb = s_st_line = s_st_fog = -1; s_st_prim = 0; s_img = -1; s_tm.w = 0;
    W2(OP(C_SYNC_PIPE), 0); W2(OP(C_SYNC_TILE), 0); W2(OP(C_SYNC_LOAD), 0);
    W2(OP(C_BLEND), 0x01);                /* limiar do alpha compare */
    W2(OP(C_SCISSOR) | (s_scx0 << 14) | (s_scy0 << 2), (s_scx1 << 14) | (s_scy1 << 2));
}
/* sem espaco na lista ou na area de copias: manda o que ha, espera e recomeca */
static uint32_t s_arena_ep;           /* a area de copias recomecou: as copias anteriores do quadro nao valem mais */
static COLD void frame_overflow(void) {
    s_arena_ep++;
    list_submit(); rspq_wait();
    s_w = s_wstart = (uint32_t *)s_list[s_fi]; s_wready = (uint8_t *)s_w; s_arena_pos = 0;
    list_reserve(512); rdp_state_begin();
    if (s_fb) W2(OP(0x3F) | (2 << 19) | 319, PhysicalAddr(s_fb->buffer));      /* esperar no meio do quadro encerra o trabalho do RDP: diz de novo onde desenhar */
}
static inline void room(void) { if (__builtin_expect(s_w > s_wend, 0)) frame_overflow(); list_reserve(512); }
static uint8_t *arena_alloc(uint32_t size) {
    size = (size + 15) & ~15u;
    if (s_arena_pos + size > ARENA_SIZE) frame_overflow();
    uint8_t *p = &s_arena[s_fi][s_arena_pos]; s_arena_pos += size;
    return p;
}

static inline void set_mode(int blend, int tlut) {
    int m = blend * 2 + tlut;
    if (m != s_st_mode) {
        s_st_mode = m; uint64_t v = s_som[blend][tlut];
        W2(OP(C_SYNC_PIPE), 0);
        W2(OP(C_OTHER) | ((uint32_t)(v >> 32) & 0xFFFFFF), (uint32_t)v);
    }
}
static inline void set_comb(int k) {
    if (k != s_st_comb) {
        s_st_comb = k; uint64_t v = s_cc[k];
        W2(OP(C_SYNC_PIPE), 0);
        W2(OP(C_COMBINE) | ((uint32_t)(v >> 32) & 0xFFFFFF), (uint32_t)v);
    }
}
static inline void set_prim(uint32_t rgb) {
    rgb = (rgb << 8) | 0xFF;
    if (rgb != s_st_prim) { s_st_prim = rgb; W2(OP(C_PRIM), rgb); }
}
static inline void set_fog(int a) {
    if (a != s_st_fog) { s_st_fog = a; W2(OP(C_SYNC_PIPE), 0); W2(OP(C_FOG), a); }
}
static inline void set_image(int which, const void *addr, int width) {
    if (which == 0 && s_img == 0) return;
    s_img = which;
    W2(OP(C_SYNC_PIPE), 0);               /* no console a troca de imagem atropela o desenho em curso; os emuladores nao mostram */
    W2(OP(C_TEXIMG) | (2 << 19) | (width - 1), PhysicalAddr(addr));
}

/* ------------------------------------------------------------------ paletas */
/* Bit 15 da cor do jogo: num desenho semitransparente so as cores com o bit misturam; as outras saem opacas.
 * variante 0 = todas as cores, 1 = so as opacas, 2 = so as que misturam,
 * 3 = as que misturam, para a transparencia que soma: em vez da cor, o brilho (vira a transparencia) e a posicao entre dois tons (ca..cb) */
typedef struct { uint16_t clut, gen; uint8_t var, has_stp, has_opq, slot; uint16_t *mem; uint8_t ca[3], cb[3]; } PalEnt;
#define PAL_HASH 512
#define PAL_MEM  1024
static PalEnt s_pal[PAL_HASH];
static uint16_t s_palmem[PAL_MEM][16] __attribute__((aligned(64)));
static int s_palnext = 0;
static struct { uint16_t *mem; } s_tlut[16];      /* o que esta em cada faixa de 16 cores da TMEM */
static int s_tlut_next = 0;
static uint16_t *s_tlut256 = NULL;

static inline uint16_t col5551(uint16_t c) {
    return (uint16_t)(((c & 0x001F) << 11) | ((c & 0x03E0) << 1) | ((c & 0x7C00) >> 9) | 1);
}
/* palavra como o jogo a gravou, sem mexer no formato da celula (a paleta pode dividir a celula com uma textura em uso) */
static inline uint16_t word_raw(int y, int x) {
    uint16_t c = texmem[y][x]; int f = s_cfmt[y][x >> CB];
    if (f == F_CI8) return __builtin_bswap16(c);
    if (f == F_CI4) return (uint16_t)((c << 12) | ((c & 0x00F0) << 4) | ((c & 0x0F00) >> 4) | (c >> 12));
    return c;
}
static COLD void pal_add(PalEnt *e, uint16_t *d, int y, int x) {
    int c[16][3], m[16], lo = -1, hi = -1;
    for (int i = 0; i < 16; i++) {
        uint16_t v = word_raw(y, x + i); m[i] = 0; if (!(v & 0x8000)) continue;
        c[i][0] = v & 31; c[i][1] = v >> 5 & 31; c[i][2] = v >> 10 & 31;
        m[i] = c[i][0] > c[i][1] ? c[i][0] : c[i][1]; if (c[i][2] > m[i]) m[i] = c[i][2];
        if (!m[i]) continue; for (int k = 0; k < 3; k++) c[i][k] = c[i][k] * 255 / m[i];
        if (hi < 0 || m[i] > m[hi]) hi = i; if (m[i] >= 4 && (lo < 0 || m[i] < m[lo])) lo = i;
    }
    if (hi < 0) { memset(d, 0, 32); return; } if (lo < 0) lo = hi;
    int v[3], len = 0; for (int k = 0; k < 3; k++) { e->ca[k] = c[lo][k]; e->cb[k] = c[hi][k]; v[k] = c[hi][k] - c[lo][k]; len += v[k] * v[k]; }
    for (int i = 0; i < 16; i++) {
        if (!m[i]) { d[i] = 0; continue; }
        int p = 0; for (int k = 0; k < 3; k++) p += (c[i][k] - c[lo][k]) * v[k]; p = len ? p * 255 / len : 255; if (p < 0) p = 0; if (p > 255) p = 255;
        d[i] = (uint16_t)(p << 8 | m[i] * 255 / 31);
    }
}
static HOT PalEnt *pal_get(uint16_t clut, int var) {
    int x = (clut & 0x3F) * 16, y = (clut >> 6) & 0x1FF;
    PalEnt *e = &s_pal[(clut ^ (clut >> 6) ^ (var * 171)) & (PAL_HASH - 1)];
    uint16_t gen = s_cgen[y][x >> 6];
    if (__builtin_expect(e->mem && e->clut == clut && e->gen == gen && e->var == var, 1)) return e;
    if (s_palnext == PAL_MEM) { s_palnext = 0; memset(s_pal, 0, sizeof(s_pal)); frame_overflow(); for (int i = 0; i < 16; i++) s_tlut[i].mem = NULL; s_tlut256 = NULL; }
    uint16_t *d = s_palmem[s_palnext++];
    int stp = 0, opq = 0;
    for (int i = 0; i < 16; i++) {
        uint16_t c = word_raw(y, x + i);
        if (!c) { d[i] = 0; continue; }
        bool t = c & 0x8000;
        if (t) stp = 1; else opq = 1;
        d[i] = (var == 0 || (var == 1) != t) ? col5551(c) : 0;
    }
    if (var == 3) pal_add(e, d, y, x);
    data_cache_hit_writeback(d, 32);
    e->clut = clut; e->gen = gen; e->var = (uint8_t)var; e->has_stp = (uint8_t)stp; e->has_opq = (uint8_t)opq; e->mem = d;
    return e;
}
static HOT int tlut4_bind(PalEnt *e) {
    int s = e->slot;
    if (s_tlut[s].mem == e->mem) return s;
    s = s_tlut_next; s_tlut_next = (s + 1) & 15;
    s_tlut[s].mem = e->mem; e->slot = (uint8_t)s; s_tlut256 = NULL;
    set_image(1, e->mem, 16);
    W2(OP(C_SYNC_LOAD), 0); W2(OP(C_SYNC_TILE), 0);
    W2(OP(C_SET_TILE) | (256 + s * 16), T_TLUT << 24);
    W2(OP(C_LOAD_TLUT), (T_TLUT << 24) | (15 << 14));
    s_tm.w = s_tm.w;                        /* texels ficam na outra metade da TMEM */
    return s;
}
/* paletas de 256 cores: ficam prontas de um quadro para o outro */
#define PAL256 32
static uint16_t s_p256[PAL256][256] __attribute__((aligned(64))); static struct { uint16_t clut, gen; bool ok; uint32_t used; } s_p256k[PAL256];
static uint32_t s_frame;
/* bit 15 de clut: em vez da cor, o brilho dela (branco com transparencia), para as misturas que somam ou subtraem */
static HOT uint16_t *pal256_get(uint16_t clut) {
    int x = (clut & 0x3F) * 16, y = (clut >> 6) & 0x1FF, lum = clut >> 15; static int last;
    uint16_t g = 0; for (int c = x >> 6; c <= (x + 255) >> 6; c++) g += s_cgen[y][c & 15] * (c + 1);
    if (s_p256k[last].ok && s_p256k[last].clut == clut && s_p256k[last].gen == g) { s_p256k[last].used = s_frame; return s_p256[last]; }
    for (int i = 0; i < PAL256; i++) if (s_p256k[i].ok && s_p256k[i].clut == clut && s_p256k[i].gen == g) { last = i; s_p256k[i].used = s_frame; return s_p256[i]; }
    int k = 0; for (int i = 1; i < PAL256; i++) if (s_p256k[i].used < s_p256k[k].used) k = i;      /* a mais antiga: as deste quadro e do anterior o RDP ainda pode estar lendo */
    if (s_frame - s_p256k[k].used < 2 && s_p256k[k].ok) frame_overflow(); s_p256k[k].used = s_frame; last = k; uint16_t *d = s_p256[k];
    for (int i = 0; i < 256; i++) { uint16_t c = word_raw(y, (x + i) & 1023); if (lum) { int m = c & 31; if ((c >> 5 & 31) > m) m = c >> 5 & 31; if ((c >> 10 & 31) > m) m = c >> 10 & 31; d[i] = m ? 0xFF00 | (m * 255 / 31) : 0; } else d[i] = c ? col5551(c) : 0; }
    data_cache_hit_writeback(d, 512); s_p256k[k].clut = clut; s_p256k[k].gen = g; s_p256k[k].ok = true;
    return d;
}
static COLD void tlut8_bind(uint16_t clut) {
    uint16_t *s_pal256_mem = pal256_get(clut);
    if (s_tlut256 == s_pal256_mem) return;
    s_tlut256 = s_pal256_mem;
    for (int i = 0; i < 16; i++) s_tlut[i].mem = NULL;
    set_image(1, s_pal256_mem, 256);
    W2(OP(C_SYNC_LOAD), 0); W2(OP(C_SYNC_TILE), 0);
    W2(OP(C_SET_TILE) | 256, T_TLUT << 24);
    W2(OP(C_LOAD_TLUT), (T_TLUT << 24) | (255 << 14));
}

/* ------------------------------------------------------------------ textura na TMEM */
static inline int tex_bytes(int depth, int w, int su) {       /* bytes por linha na TMEM */
    return depth == 0 ? ((w + su + 15) & ~15) >> 1 : depth == 1 ? (w + su + 7) & ~7 : ((w + 3) & ~3) * 2;
}
static inline bool tex_fits(int depth, int w, int h, int su) { return tex_bytes(depth, w, su) * h <= (depth < 2 ? 2048 : 4096); }
static void tex_pick(int depth, int w, int h, int *tw, int *th) {
    int worst = depth == 0 ? 3 : depth == 1 ? 1 : 0, hh = h > 64 ? 64 : h, ww = w;
    while (ww > 8 && !tex_fits(depth, ww, hh, worst)) ww -= 4;
    while (hh > 1 && !tex_fits(depth, ww, hh, worst)) hh--;
    *tw = ww; *th = hh;
}

/* Copias dentro do quadro: so para o que acabou de ser gravado (sprites descomprimidos, telas em carga) */
typedef struct { uint16_t tp; uint8_t u, v; uint16_t w, h; uint32_t frame; uint16_t gen; uint8_t *p; uint32_t ep; } StageEnt;
static StageEnt s_stage[64];

static COLD uint8_t *stage_copy(int depth, int tp, int hx, int n, int y, int h, int rb, int u, int v, int w) {
    uint16_t gen = s_cgen[y & 511][(hx >> 6) & 15] + s_cgen[(y + h - 1) & 511][((hx + n - 1) >> 6) & 15] * 3;
    StageEnt *e = &s_stage[(u + v * 7 + tp * 13) & 63];
    if (e->frame == s_frame && e->ep == s_arena_ep && e->tp == tp && e->u == u && e->v == v && e->w == w && e->h == h && e->gen == gen) return e->p;
    /* textura parada que divide celula com outra de formato diferente: a copia fica pronta de um quadro para o outro */
    static struct { uint16_t tp, hx, n, y, h, rb; uint8_t depth; uint32_t made, used, ser; } keep[16]; static uint8_t kmem[16][2048] __attribute__((aligned(16)));
    uint32_t wr = 0, sr = 0; for (int b = y >> 5; b <= (y + h - 1) >> 5; b++) for (int c = hx >> CB; c <= (hx + n - 1) >> CB; c++) { if (s_bwrite[b & 15][c & CM] > wr) wr = s_bwrite[b & 15][c & CM]; if (s_bser[b & 15][c & CM] > sr) sr = s_bser[b & 15][c & CM]; }
    int ks = -1;
    if (s_frame - wr > DYN_FRAMES && rb * h <= 2048) {
        for (int i = 0; i < 16; i++) {
            if (keep[i].made && keep[i].ser >= sr && keep[i].tp == tp && keep[i].hx == hx && keep[i].n == n && keep[i].y == y && keep[i].h == h && keep[i].rb == rb && keep[i].depth == depth) { keep[i].used = s_frame; return kmem[i]; }
            if (s_frame - keep[i].used > 3 && (ks < 0 || keep[i].used < keep[ks].used)) ks = i;
        }
    }
    uint8_t *buf;
    if (ks >= 0) { buf = kmem[ks]; keep[ks].tp = tp; keep[ks].hx = hx; keep[ks].n = n; keep[ks].y = y; keep[ks].h = h; keep[ks].rb = rb; keep[ks].depth = depth; keep[ks].made = keep[ks].used = s_frame; keep[ks].ser = s_texstamp; }
    else buf = arena_alloc(rb * h);
    int want = depth == 0 ? F_CI4 : depth == 1 ? F_CI8 : F_RAW, dn = rb / 2;
    for (int r = 0; r < h; r++) {
        int row = (y + r) & 511; const uint16_t *s = texmem[row]; uint16_t *d = (uint16_t *)(buf + r * rb);
        for (int i = 0; i < dn; i++) {
            int x = (hx + i) & 1023; uint16_t c = s[x]; int f = s_cfmt[row][x >> CB];
            if (depth >= 2) { c = word_raw(row, x); d[i] = c ? col5551(c) : 0; continue; }
            if (f != want) {
                if (f == F_CI4 || want == F_CI4) { if (f != F_CI8) c = (uint16_t)(((c & 0x000F) << 12) | ((c & 0x00F0) << 4) | ((c & 0x0F00) >> 4) | (c >> 12)); else { c = __builtin_bswap16(c); c = (uint16_t)(((c & 0x000F) << 12) | ((c & 0x00F0) << 4) | ((c & 0x0F00) >> 4) | (c >> 12)); } if (f == F_CI4 && want == F_CI8) c = __builtin_bswap16(c); }
                else c = __builtin_bswap16(c);
            }
            d[i] = c;
        }
    }
    data_cache_hit_writeback(buf, rb * h);
    e->frame = s_frame; e->tp = (uint16_t)tp; e->u = (uint8_t)u; e->v = (uint8_t)v; e->w = (uint16_t)w; e->h = (uint16_t)h; e->gen = gen; e->p = buf; e->ep = s_arena_ep;
    return buf;
}

/* O RDP de verdade pode travar ao carregar linhas de 58 bytes ou mais de um endereco que caia nos bytes 1 a 7 de cada 16
 * (os emuladores nao mostram). hx e n em palavras de 16 bits; folga: a partir de 50 bytes. */
static inline bool carga_perigosa(int hx, int n) { return n > 24 && (hx & 7) >= 1 && (hx & 7) <= 3; }
/* Deixa a regiao (u,v,w,h) da pagina em T_DRAW. Devolve o deslocamento em S. pal: faixa de paleta (CI4). */
static HOT int tex_bind(int tpage, int u, int v, int w, int h, int pal) {
    int depth = (tpage >> 7) & 3; if (depth == 3) depth = 2;
    int tp = tpage & 0x19F;
    int sh = depth == 0 ? 2 : depth == 1 ? 1 : 0, su = u & ((1 << sh) - 1);
    int rb = tex_bytes(depth, w, su), line = rb >> 3;
    int fmt = depth < 2 ? 2 : 0, siz = depth == 0 ? 0 : depth == 1 ? 1 : 2;
    int cfg = (depth << 16) | (line << 4) | pal;
    if (!(s_tm.w == w && s_tm.h == h && s_tm.tp == tp && s_tm.u == u && s_tm.v == v)) {
        int hx = ((tpage & 15) << 6) + (u >> sh), y = ((tpage & 16) << 4) + v;
        int n = (w + su + (1 << sh) - 1) >> sh;             /* palavras por linha */
        int want = depth == 0 ? F_CI4 : F_CI8;
        W2(OP(C_SYNC_LOAD), 0); W2(OP(C_SYNC_TILE), 0);
        if (depth < 2 && hx + n <= 1024 && tex_direct(want, hx, n, y, h)) {
            set_image(0, texmem, 1024);
            int passo = carga_perigosa(hx, n) ? 24 : n;     /* em faixas de 48 bytes, lado a lado na TMEM */
            for (int i = 0; i < n; i += passo) {
                int m = n - i < passo ? n - i : passo; if (i) { W2(OP(C_SYNC_LOAD), 0); W2(OP(C_SYNC_TILE), 0); }
                W2(OP(C_SET_TILE) | (2 << 19) | (line << 9) | i >> 2, T_LOAD << 24);
                W2(OP(C_LOAD_TILE) | ((hx + i) << 14) | (y << 2), (T_LOAD << 24) | ((hx + i + m - 1) << 14) | ((y + h - 1) << 2));
            }
        } else {
            uint32_t *before = s_wstart;
            const uint8_t *b = stage_copy(depth, tp, hx, n, y, h, rb, u, v, w);
            if (s_wstart != before) { W2(OP(C_SYNC_LOAD), 0); }   /* a lista recomecou no meio */
            set_image(1, b, rb / 2);
            W2(OP(C_SET_TILE) | (2 << 19) | (line << 9), T_LOAD << 24);
            W2(OP(C_LOAD_TILE), (T_LOAD << 24) | ((rb / 2 - 1) << 14) | ((h - 1) << 2));
        }
        s_tm.w = (uint16_t)w; s_tm.h = (uint16_t)h; s_tm.tp = (uint16_t)tp; s_tm.u = (uint8_t)u; s_tm.v = (uint8_t)v;
        W2(OP(C_SET_TILE) | (fmt << 21) | (siz << 19) | (line << 9), (T_DRAW << 24) | (pal << 20));
        W2(OP(C_TILE_SIZE), (T_DRAW << 24) | ((su + w - 1) << 14) | ((h - 1) << 2));
        s_tm.fmt = cfg;
    } else if (s_tm.fmt != cfg) {                            /* mesma textura, outra paleta (sombra, destaque) */
        W2(OP(C_SYNC_TILE), 0);
        W2(OP(C_SET_TILE) | (fmt << 21) | (siz << 19) | (line << 9), (T_DRAW << 24) | (pal << 20));
        s_tm.fmt = cfg;
    }
    return su;
}

/* ------------------------------------------------------------------ primitivas */
/* Recorta na janela e escreve; fora dela escreve comandos vazios do mesmo tamanho (o registro reaproveita o lugar) */
static inline uint32_t *put_fill(uint32_t *o, int x0, int y0, int x1, int y1, int cx0, int cy0, int cx1, int cy1) {
    if (x0 < cx0) x0 = cx0;
    if (y0 < cy0) y0 = cy0;
    if (x1 > cx1) x1 = cx1;
    if (y1 > cy1) y1 = cy1;
    if (x1 <= x0 || y1 <= y0) { o[0] = o[1] = 0; return o + 2; }
    o[0] = OP(C_FILL) | (x1 << 14) | (y1 << 2); o[1] = (x0 << 14) | (y0 << 2);
    return o + 2;
}
/* S corre em X e T em Y; sx/sy = +1/-1; s0/t0 = texel do pixel de cima a esquerda. flip = S em Y (passo sx) e T em X (passo sy) */
static inline uint32_t *put_rect(uint32_t *o, int flip, int x0, int y0, int x1, int y1, int s0, int t0, int sx, int sy, int cx0, int cy0, int cx1, int cy1) {
    if (x0 < cx0) { if (flip) t0 += sy * (cx0 - x0); else s0 += sx * (cx0 - x0); x0 = cx0; }
    if (y0 < cy0) { if (flip) s0 += sx * (cy0 - y0); else t0 += sy * (cy0 - y0); y0 = cy0; }
    if (x1 > cx1) x1 = cx1;
    if (y1 > cy1) y1 = cy1;
    if (x1 <= x0 || y1 <= y0) { o[0] = o[1] = o[2] = o[3] = 0; return o + 4; }
    o[0] = OP(C_TEXRECT + flip) | (x1 << 14) | (y1 << 2); o[1] = (T_DRAW << 24) | (x0 << 14) | (y0 << 2);
    o[2] = (s0 << 21) | ((t0 << 5) & 0xFFFF); o[3] = ((uint32_t)(sx * 1024) << 16) | ((sy * 1024) & 0xFFFF);
    return o + 4;
}
static inline __attribute__((always_inline)) bool off_window(int x0, int y0, int x1, int y1) {
    int e = 0;
    return x0 >= s_scx1 + e || y0 >= s_scy1 + e || x1 <= s_scx0 - e || y1 <= s_scy0 - e;
}
static inline void emit_fill(int x0, int y0, int x1, int y1) {
    if (off_window(x0, y0, x1, y1)) return;

    s_w = put_fill(s_w, x0, y0, x1, y1, s_scx0, s_scy0, s_scx1, s_scy1);
}
static HOT void emit_rect_any(int flip, int x0, int y0, int x1, int y1, int s0, int t0, int sx, int sy) {
    if (off_window(x0, y0, x1, y1)) return;

    s_w = put_rect(s_w, flip, x0, y0, x1, y1, s0, t0, sx, sy, s_scx0, s_scy0, s_scx1, s_scy1);
}
static inline void emit_rect(int x0, int y0, int x1, int y1, int s0, int t0, int sx, int sy) { emit_rect_any(0, x0, y0, x1, y1, s0, t0, sx, sy); }
static inline void emit_rect_flip(int x0, int y0, int x1, int y1, int s0, int t0, int sy, int tx) { emit_rect_any(1, x0, y0, x1, y1, s0, t0, sy, tx); }

typedef struct { float x, y, u, v, r, g, b, a; } TVtx;      /* cor em 0..255 */
static inline int32_t fx16(float f) { return (int32_t)(fminf(fmaxf(f, -32767.0f), 32767.0f) * 65536.0f); }
static inline void coefs(const float a[4], const float dx[4], const float de[4], const float dy[4]) {
    int32_t A[4], X[4], E[4], Y[4];
    for (int i = 0; i < 4; i++) { A[i] = fx16(a[i]); X[i] = fx16(dx[i]); E[i] = fx16(de[i]); Y[i] = fx16(dy[i]); }
    #define HI(p, q) (((uint32_t)(p) & 0xFFFF0000u) | ((uint32_t)(q) >> 16))
    #define LO(p, q) (((uint32_t)(p) << 16) | ((uint32_t)(q) & 0xFFFF))
    W2(HI(A[0], A[1]), HI(A[2], A[3])); W2(HI(X[0], X[1]), HI(X[2], X[3]));
    W2(LO(A[0], A[1]), LO(A[2], A[3])); W2(LO(X[0], X[1]), LO(X[2], X[3]));
    W2(HI(E[0], E[1]), HI(E[2], E[3])); W2(HI(Y[0], Y[1]), HI(Y[2], Y[3]));
    W2(LO(E[0], E[1]), LO(E[2], E[3])); W2(LO(Y[0], Y[1]), LO(Y[2], Y[3]));
}
/* triangulo qualquer. kind: bit0 = textura, bit1 = cor por vertice */
static void emit_tri(const TVtx *a, const TVtx *b, const TVtx *c, int kind, float su, float sv) {
    if (a->y > b->y) { const TVtx *t = a; a = b; b = t; }
    if (b->y > c->y) { const TVtx *t = b; b = c; c = t; }
    if (a->y > b->y) { const TVtx *t = a; a = b; b = t; }
    float y1 = floorf(a->y * 4) * 0.25f, y2 = floorf(b->y * 4) * 0.25f, y3 = floorf(c->y * 4) * 0.25f;
    float hx = c->x - a->x, hy = y3 - y1, mx = b->x - a->x, my = y2 - y1, lx = c->x - b->x, ly = y3 - y2;
    float nz = hx * my - hy * mx;
    if (fabsf(nz) < 0.05f || hy <= 0) return;
    float af = -1.0f / nz, ish = hx / hy, ism = my > 0 ? mx / my : 0, isl = ly > 0 ? lx / ly : 0;
    float fy = floorf(y1) - y1;
    room();
    int op = 0x08 | ((kind & 1) ? 2 : 0) | ((kind & 2) ? 4 : 0);
    W2(OP(op) | ((nz < 0) << 23) | ((int)(y3 * 4) & 0x3FFF), (((int)(y2 * 4) & 0x3FFF) << 16) | ((int)(y1 * 4) & 0x3FFF));
    W2(fx16(b->x), fx16(isl)); W2(fx16(a->x + fy * ish), fx16(ish)); W2(fx16(a->x + fy * ism), fx16(ism));
    for (int pass = 0; pass < 2; pass++) {
        float A[4], M[4], H[4], n = pass ? 2 : 4;
        if (pass == 0) {
            if (!(kind & 2)) continue;
            A[0] = a->r; A[1] = a->g; A[2] = a->b; A[3] = a->a; M[0] = b->r - a->r; M[1] = b->g - a->g; M[2] = b->b - a->b; M[3] = b->a - a->a;
            H[0] = c->r - a->r; H[1] = c->g - a->g; H[2] = c->b - a->b; H[3] = c->a - a->a;
        } else {
            if (!(kind & 1)) continue;
            A[0] = (a->u - su) * 32; A[1] = (a->v - sv) * 32; M[0] = (b->u - a->u) * 32; M[1] = (b->v - a->v) * 32; H[0] = (c->u - a->u) * 32; H[1] = (c->v - a->v) * 32;
            A[2] = 32767; A[3] = 0;
        }
        float X[4] = {0}, E[4] = {0}, Y[4] = {0};
        for (int i = 0; i < n; i++) {
            X[i] = (hy * M[i] - my * H[i]) * af; Y[i] = (mx * H[i] - hx * M[i]) * af; E[i] = Y[i] + X[i] * ish; A[i] += fy * E[i];
        }
        coefs(A, X, E, Y);
    }
}

/* Retangulo alinhado a tela com luz nos cantos: dois triangulos de contas diretas (nenhuma divisao por aresta).
 * s0,t0 = texel no canto; dsdx.. = passo do texel (+1/-1/0); c[4][3] = luz 0..255 em TL,TR,BL,BR */
static float s_inv[257];
static inline void grad(uint32_t *o, int a, int b, int c, int d, int xa, int xb, int xc, int xd, int ya, int yb, int yc, int yd) {
    #define P(h, l) (((uint32_t)(h) & 0xFFFF0000u) | (((uint32_t)(l) >> 16) & 0xFFFF))
    #define Q(h, l) (((uint32_t)(h) << 16) | ((uint32_t)(l) & 0xFFFF))
    o[0] = P(a, b); o[1] = P(c, d); o[2] = P(xa, xb); o[3] = P(xc, xd);
    o[4] = Q(a, b); o[5] = Q(c, d); o[6] = Q(xa, xb); o[7] = Q(xc, xd);
    o[8] = o[10] = P(ya, yb); o[9] = o[11] = P(yc, yd);
    o[12] = o[14] = Q(ya, yb); o[13] = o[15] = Q(yc, yd);
}

/* --- poligono generico, dividido em pedacos que cabem na TMEM --- */
static inline TVtx tv_lerp(const TVtx *a, const TVtx *b, float t) {
    TVtx o; const float *p = &a->x, *q = &b->x; float *d = &o.x;
    for (int i = 0; i < 8; i++) d[i] = p[i] + (q[i] - p[i]) * t;
    return o;
}
static int tv_clip(const TVtx *in, int n, TVtx *out, int axis_v, float bound, int keep_ge) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        const TVtx *a = &in[i], *b = &in[(i + 1) % n];
        float da = (axis_v ? a->v : a->u) - bound, db = (axis_v ? b->v : b->u) - bound;
        if (!keep_ge) { da = -da; db = -db; }
        if (da >= 0) out[m++] = *a;
        if ((da >= 0) != (db >= 0)) out[m++] = tv_lerp(a, b, da / (da - db));
    }
    return m;
}
static void tv_fan(const TVtx *p, int n, int kind, float su, float sv) {
    for (int i = 1; i + 1 < n; i++) emit_tri(&p[0], &p[i], &p[i + 1], kind, su, sv);
}
static COLD void draw_tex_tri(const TVtx *a, const TVtx *b, const TVtx *c, int tpage, int pal, int kind) {
    int depth = (tpage >> 7) & 3; if (depth == 3) depth = 2;
    float minu = fminf(a->u, fminf(b->u, c->u)), maxu = fmaxf(a->u, fmaxf(b->u, c->u));
    float minv = fminf(a->v, fminf(b->v, c->v)), maxv = fmaxf(a->v, fmaxf(b->v, c->v));
    int tu = (int)minu, tv = (int)minv, w = (int)maxu - tu + 1, h = (int)maxv - tv + 1, mw, mh;
    tex_pick(depth, w, h, &mw, &mh);
    if (w <= mw && h <= mh) {
        room(); int su = tex_bind(tpage, tu, tv, w, h, pal);
        emit_tri(a, b, c, kind, (float)(tu - su), (float)tv);
        return;
    }
    int nu = (w + mw - 1) / mw, nv = (h + mh - 1) / mh;
    for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
        int x0 = tu + i * mw, y0 = tv + j * mh, ww = w - i * mw < mw ? w - i * mw : mw, hh = h - j * mh < mh ? h - j * mh : mh;
        TVtx p[12] = { *a, *b, *c }, q[12];
        int n = tv_clip(p, 3, q, 0, x0, 1);
        if (n >= 3) n = tv_clip(q, n, p, 0, x0 + mw, 0);
        if (n >= 3) n = tv_clip(p, n, q, 1, y0, 1);
        if (n >= 3) n = tv_clip(q, n, p, 1, y0 + mh, 0);
        if (n < 3) continue;
        room(); int su = tex_bind(tpage, x0, y0, ww, hh, pal);
        tv_fan(p, n, kind, (float)(x0 - su), (float)y0);
    }
}

/* cor do jogo: 0x80 = intensidade cheia */
static inline int mod2(int v) { return v < 128 ? v * 2 : 255; }

/* abr1 (soma) sem estourar: transparente onde a luz e zero */
static void additive_shade(TVtx q[4]) {
    int best = 0;
    for (int i = 0; i < 4; i++) { q[i].a = fmaxf(q[i].r, fmaxf(q[i].g, q[i].b)); if (q[i].a > q[best].a) best = i; }
    for (int i = 0; i < 4; i++) if (q[i].a > 0) { float k = 255.0f / q[i].a; q[i].r *= k; q[i].g *= k; q[i].b *= k; }
    for (int i = 0; i < 4; i++) if (q[i].a <= 0) { q[i].r = q[best].r; q[i].g = q[best].g; q[i].b = q[best].b; }
}

static inline void set_blend(int semi, int abr, int tlut) {
    if (!semi) { set_mode(B_OPAQUE, tlut); return; }
    static const uint8_t f[4] = { 128, 217, 64, 51 };
    set_mode(abr == 2 ? B_SUB : B_CONST, tlut); set_fog(f[abr]);
}

/* prepara a paleta; devolve a faixa. var: ver PalEnt */
static inline int pal_bind(int tpage, uint16_t clut, PalEnt *e) {
    int depth = (tpage >> 7) & 3;
    if (depth == 0) return tlut4_bind(e);
    if (depth == 1) tlut8_bind(clut);
    return 0;
}

