#include <string.h>
#include "math3d.h"
#include "xport.h"

MATH3D_VIEW m3;

#ifdef _DEBUG
#include <stdio.h>
void m3_check(const sint16 *r, sint32 x, sint32 y, sint32 z)
{
    sint64 s = (sint64)r[0] * x + (sint64)r[1] * y + (sint64)r[2] * z;
    static uint32 n;
    if (s != (sint32)s && n++ < 20)
        fprintf(stderr, "M3 ESTOURO %d %d %d . %d %d %d\n", r[0], r[1], r[2], x, y, z);
}
#endif

/* ---------------- projecao e luz em lote */
static uint16 t3_recip[257];
static uint32 t3_recip_ready;
static void t3_recip_make(void)
{
    for (uint32 i = 0; i < 257; ++i)
    {
        sint32 v = (sint32)((0x40000u / (i + 0x100u) + 1u) / 2u) - 0x101;
        t3_recip[i] = (uint16)(0x101 + (v < 0 ? 0 : v));
    }
    t3_recip_ready = 1;
}
static inline uint32 t3_divide(uint32 h, uint32 depth)
{
    uint32 n = 0, div = depth, r;
    sint32 x;
    if (div < 0x100u) div <<= 8, n = 8;
    if (div < 0x1000u) div <<= 4, n += 4;
    if (div < 0x4000u) div <<= 2, n += 2;
    if (div < 0x8000u) div <<= 1, n += 1;
    h <<= n;
    x = t3_recip[((div & 0x7fffu) + 0x40u) >> 7];
    r = (uint32)((x * (0x20000 + (((sint32)div * -x + 0x80) >> 8)) + 0x80) >> 8);
    r = (uint32)(((uint64)h * r + 0x8000u) >> 16);
    return r > 0x1FFFFu ? 0x1FFFFu : r;
}
static inline sint32 t3_sxy(sint32 v) { return v < -1024 ? -1024 : v > 1023 ? 1023 : v; }
static inline uint32 t3_point(sint32 x, sint32 y, sint32 z, uint32 *depth)
{
    const sint32 a = m3_sat(m3_dot(m3.rot[0], x, y, z) + m3.t[0]);
    const sint32 b = m3_sat(m3_dot(m3.rot[1], x, y, z) + m3.t[1]);
    const sint32 c = m3_dot(m3.rot[2], x, y, z) + m3.t[2];
    const uint32 d = c < 0 ? 0 : c > 65535 ? 65535 : (uint32)c, h = (uint32)m3.h;
    const sint32 q = d == 0 || h >= d * 2u ? 0x1FFFF : (sint32)t3_divide(h, d);
    const sint32 sx = t3_sxy(m3.cx + (sint32)(((sint64)a * q) >> 16));
    const sint32 sy = t3_sxy(m3.cy + (sint32)(((sint64)b * q) >> 16));
    *depth = d;
    return (uint16)sx | ((uint32)(uint16)sy << 16);
}
/* wire = 1: vertices como estao no disco (byte menor primeiro). shift: deslocamento da profundidade guardada */
void t3_project(const uint32 *v, uint32 *scr, uint16 *depths, uint32 count, uint32 wire, uint32 shift)
{
    if (!t3_recip_ready)
        t3_recip_make();
    for (; count; --count, v += 2)
    {
        uint32 a = v[0], b = v[1], d;
        sint32 x, y, z;
#if XP_BIG_ENDIAN
        if (wire)
            a = (a & 0xFF00FF) << 8 | (a >> 8 & 0xFF00FF), b = (b & 0xFF00FF) << 8 | (b >> 8 & 0xFF00FF);
        x = (sint32)a >> 16, y = (sint16)a, z = (sint32)b >> 16;
#else
        (void)wire;
        x = (sint16)a, y = (sint32)a >> 16, z = (sint16)b;
#endif
        *scr++ = t3_point(x, y, z, &d);
        if (depths)
            *depths++ = (uint16)(d >> shift);
    }
}
/* vertices do chao: z e x, sem altura */
void t3_project_grid(const uint32 *v, uint32 *scr, uint16 *depths, uint32 count)
{
    if (!t3_recip_ready)
        t3_recip_make();
    for (; count; --count, ++v)
    {
        uint32 d;
        *scr++ = t3_point((sint16)(*v >> 16), 0, (sint16)*v, &d);
        *depths++ = (uint16)d;
    }
}
/* luz por vertice (normais do disco) */
void t3_light(const uint32 *v, uint32 *out, uint32 count, uint32 rgbc)
{
    const sint32 br = (sint32)(rgbc & 255), bg = (sint32)(rgbc >> 8 & 255), bb = (sint32)(rgbc >> 16 & 255);
    for (; count; --count, v += 2)
    {
        const uint32 a = xp_le32(v[0]), b = xp_le32(v[1]);
        const sint32 x = (sint16)a, y = (sint32)a >> 16, z = (sint16)b;
        const sint32 p = m3_satu(m3_dot(m3.light[0], x, y, z)), q = m3_satu(m3_dot(m3.light[1], x, y, z)), r = m3_satu(m3_dot(m3.light[2], x, y, z));
        sint32 e = (br * m3_satu(m3_dot(m3.color[0], p, q, r) + m3.back[0])) >> 12, f = (bg * m3_satu(m3_dot(m3.color[1], p, q, r) + m3.back[1])) >> 12, g = (bb * m3_satu(m3_dot(m3.color[2], p, q, r) + m3.back[2])) >> 12;
        if (e > 255) e = 255;
        if (f > 255) f = 255;
        if (g > 255) g = 255;
        *out++ = (rgbc & 0xFF000000u) | (uint32)e | (uint32)f << 8 | (uint32)g << 16;
    }
}

/* ---------------- estado da vista */
void InitGeom(void) { m3.h = 1000, m3.cx = m3.cy = 0; }
void SetGeomOffset(sint32 x, sint32 y) { m3.cx = (sint16)x, m3.cy = (sint16)y; }
void SetGeomScreen(sint32 h) { m3.h = (uint16)h; }
void ReadGeomOffset(sint32 *x, sint32 *y)
{
    if (x) *x = m3.cx;
    if (y) *y = m3.cy;
}
sint32 ReadGeomScreen(void) { return m3.h; }
void SetRotMatrix(MATRIX *m) { m3_copy_rot(m3.rot, m->m); }
void SetTransMatrix(MATRIX *m) { m3.t[0] = m->t[0], m3.t[1] = m->t[1], m3.t[2] = m->t[2]; }
void SetLightMatrix(MATRIX *m)
{
    if (m) m3_copy_rot(m3.light, m->m);
}
void SetColorMatrix(MATRIX *m) { m3_copy_rot(m3.color, m->m); }
void SetBackColor(sint32 r, sint32 g, sint32 b) { m3.back[0] = r * 16, m3.back[1] = g * 16, m3.back[2] = b * 16; }
void SetFarColor(sint32 r, sint32 g, sint32 b) { m3.far_color[0] = r * 16, m3.far_color[1] = g * 16, m3.far_color[2] = b * 16; }
void ReadLightMatrix(MATRIX *m) { m3_copy_rot(m->m, m3.light), memcpy(m->t, m3.back, 12); }
void ReadColorMatrix(MATRIX *m) { m3_copy_rot(m->m, m3.color), memcpy(m->t, m3.far_color, 12); }

/* ---------------- matrizes; como no original, a da esquerda fica sendo a rotacao atual */
MATRIX *MulMatrix0(MATRIX *l, MATRIX *r, MATRIX *out)
{
    m3_copy_rot(m3.rot, l->m);
    m3_mul_rot(m3.rot, r->m, out->m);
    return out;
}
MATRIX *MulMatrix(MATRIX *l, MATRIX *r) { return l && r ? MulMatrix0(l, r, l) : l; }
MATRIX *MulMatrix2(MATRIX *l, MATRIX *r) { return l && r ? MulMatrix0(l, r, r) : r; }
MATRIX *MulRotMatrix0(const MATRIX *r, MATRIX *out)
{
    m3_mul_rot(m3.rot, r->m, out->m);
    return out;
}
VECTOR *ApplyRotMatrix(SVECTOR *v, VECTOR *out)
{
    if (v && out)
    {
        const sint32 x = v->vx, y = v->vy, z = v->vz;
        out->vx = m3_dot(m3.rot[0], x, y, z), out->vy = m3_dot(m3.rot[1], x, y, z), out->vz = m3_dot(m3.rot[2], x, y, z), out->pad = 0;
    }
    return out;
}
VECTOR *ApplyMatrix(MATRIX *m, SVECTOR *v, VECTOR *out)
{
    if (m && v && out)
    {
        const sint32 x = v->vx, y = v->vy, z = v->vz;
        m3_copy_rot(m3.rot, m->m);
        out->vx = m3_dot(m3.rot[0], x, y, z), out->vy = m3_dot(m3.rot[1], x, y, z), out->vz = m3_dot(m3.rot[2], x, y, z);
    }
    return out;
}
VECTOR *ApplyRotMatrixLV(const VECTOR *v, VECTOR *out)
{
    uint32 a[3] = {(uint32)v->vx, (uint32)v->vy, (uint32)v->vz};
    m3_apply_long(m3.rot, a, a);
    out->vx = (sint32)a[0], out->vy = (sint32)a[1], out->vz = (sint32)a[2];
    return out;
}
VECTOR *ApplyMatrixLV(MATRIX *m, VECTOR *v, VECTOR *out)
{
    if (!m || !v || !out)
        return out;
    m3_copy_rot(m3.rot, m->m);
    ApplyRotMatrixLV(v, out);
    out->pad = 0;
    return out;
}
VECTOR *OuterProduct12(VECTOR *l, VECTOR *r, VECTOR *out)
{
    const sint32 lx = (sint16)l->vx, ly = (sint16)l->vy, lz = (sint16)l->vz, rx = (sint16)r->vx, ry = (sint16)r->vy, rz = (sint16)r->vz;
    out->vx = (sint32)(((sint64)ly * rz - (sint64)lz * ry) >> 12);
    out->vy = (sint32)(((sint64)lz * rx - (sint64)lx * rz) >> 12);
    out->vz = (sint32)(((sint64)lx * ry - (sint64)ly * rx) >> 12);
    return out;
}

/* ---------------- pontos soltos */
sint32 gte_project_full_depth(const SVECTOR *v, sint32 *sxy, sint32 *flag)
{
    uint32 d;
    if (!t3_recip_ready)
        t3_recip_make();
    sint32 p = (sint32)t3_point(v->vx, v->vy, v->vz, &d);
    if (sxy) *sxy = p;
    if (flag) *flag = 0;
    return (sint32)d;
}
sint32 RotTransPers(SVECTOR *v, sint32 *sxy, sint32 *p, sint32 *flag)
{
    if (p) *p = 0;
    return gte_project_full_depth(v, sxy, flag) >> 2;
}
sint32 NormalClip(sint32 a, sint32 b, sint32 c)
{
    const sint32 x0 = (sint16)a, y0 = a >> 16;
    return (sint32)((uint32)(((sint16)b - x0) * ((c >> 16) - y0)) - (uint32)(((sint16)c - x0) * ((b >> 16) - y0)));
}
void ColorMatCol(SVECTOR *n, CVECTOR *color, CVECTOR *out, sint32 matc)
{
    sint32 l[3];
    const uint8 *in = (const uint8 *)color;
    uint8 *o = (uint8 *)out;
    for (uint32 i = 0; i < 3; ++i)
        l[i] = m3_satu(m3_dot(m3.light[i], n->vx, n->vy, n->vz));
    do
        for (uint32 i = 0; i < 3; ++i)
            l[i] = m3_satu((l[i] * l[i]) >> 12);
    while (--matc > 0);
    uint32 rgb = 0, c;
    memcpy(&c, in, 4);
    for (uint32 i = 0; i < 3; ++i)
    {
        sint32 e = ((sint32)(c >> (i * 8) & 255) * m3_satu(m3_dot(m3.color[i], l[0], l[1], l[2]) + m3.back[i])) >> 12;
        rgb |= (uint32)(e > 255 ? 255 : e) << (i * 8);
    }
    rgb |= c & 0xFF000000u;
    memcpy(o, &rgb, 4);
}

/* ---------------- raiz quadrada por tabela */
static const sint16 m3_sqrt_table[192] = {
    4096, 4127, 4159, 4190, 4222, 4252, 4283, 4314, 4344, 4374, 4404, 4434, 4463, 4492, 4521, 4550, 4579, 4608, 4636, 4664, 4692, 4720, 4748, 4775, 4802, 4830, 4857, 4884, 4910, 4937, 4964, 4990, 5016, 5042, 5068, 5094, 5120, 5145, 5170, 5196, 5221, 5246, 5271, 5296, 5320, 5345, 5369, 5394, 5418, 5442, 5466, 5490, 5514, 5538, 5561, 5585, 5608, 5632, 5655, 5678, 5701, 5724, 5747, 5769, 5792, 5815, 5837, 5860, 5882, 5904, 5926, 5948, 5970, 5992, 6014, 6036, 6058, 6079, 6101, 6122, 6144, 6165, 6186, 6207, 6228, 6249, 6270, 6291, 6312, 6333, 6353, 6374, 6394, 6415, 6435, 6456,
    6476, 6496, 6516, 6536, 6556, 6576, 6596, 6616, 6636, 6656, 6675, 6695, 6714, 6734, 6753, 6773, 6792, 6811, 6830, 6850, 6869, 6888, 6907, 6926, 6945, 6963, 6982, 7001, 7020, 7038, 7057, 7075, 7094, 7112, 7131, 7149, 7168, 7186, 7204, 7222, 7240, 7258, 7276, 7294, 7312, 7330, 7348, 7366, 7384, 7401, 7419, 7437, 7454, 7472, 7489, 7507, 7524, 7542, 7559, 7576, 7594, 7611, 7628, 7645, 7662, 7680, 7697, 7714, 7731, 7747, 7764, 7781, 7798, 7815, 7832, 7848, 7865, 7882, 7898, 7915, 7931, 7948, 7964, 7981, 7997, 8014, 8030, 8046, 8062, 8079, 8095, 8111, 8127, 8143, 8159, 8175,
};
uint32 SquareRoot0WithNegativeTable(uint32 v, const sint16 negative[192])
{
    if (!v)
        return 0;
    const uint32 even = m3_lead(v) & ~1u;
    const uint32 n = even <= 24 ? (uint32)((sint32)v >> (24 - even)) : v << (even - 24);
    const uint32 k = (sint32)v < 0 ? (uint32)(sint32)negative[(sint32)n + 256] : (uint32)(sint32)m3_sqrt_table[n - 64u];
    return (k << ((sint32)(31u - even) >> 1 & 31)) >> 12;
}
uint32 SquareRoot0(sint32 v)
{
    if (v <= 0)
        return 0;
    const uint32 even = m3_lead((uint32)v) & ~1u, n = even <= 24 ? (uint32)v >> (24 - even) : (uint32)v << (even - 24);
    return ((uint32)(sint32)m3_sqrt_table[n - 64u] << ((31u - even) >> 1)) >> 12;
}
