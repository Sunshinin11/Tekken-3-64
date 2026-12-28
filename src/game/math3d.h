#ifndef MATH3D_H
#define MATH3D_H
/* Contas 3D do jogo, direto em C: matrizes 4.12, vetores de 16 bits. Sem registradores nem comandos do chip 3D do PS1.
 * Os resultados sao iguais aos do original bit a bit; os avisos de estouro do chip nao existem aqui (o jogo nunca os le). */
#include "psx.h"

typedef struct
{
    sint16 rot[3][3];                    /* camera x objeto atual */
    sint16 light[3][3], color[3][3];
    sint32 t[3], back[3], far_color[3];
    sint32 cx, cy, h;                    /* centro da tela e distancia do plano */
} MATH3D_VIEW;
extern MATH3D_VIEW m3;

static inline sint32 m3_sat(sint32 v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }
static inline sint32 m3_satu(sint32 v) { return v < 0 ? 0 : v > 32767 ? 32767 : v; }
#ifdef _DEBUG
void m3_check(const sint16 *r, sint32 x, sint32 y, sint32 z);
#else
#define m3_check(r, x, y, z) ((void)0)
#endif
/* linha . vetor (4.12): cabe em 32 bits com qualquer vetor de 16 bits enquanto a linha nao passa de 5,3 */
static inline sint32 m3_dot(const sint16 *r, sint32 x, sint32 y, sint32 z)
{
    m3_check(r, x, y, z);
    return (r[0] * x + r[1] * y + r[2] * z) >> 12;
}
/* escalar . vetor (4.12) */
static inline sint32 m3_mul(uint32 s, uint32 a) { return ((sint32)(sint16)s * (sint16)a) >> 12; }

/* out = l x r, com as entradas saturadas em 16 bits; out pode ser l ou r */
static inline void m3_mul_rot(const sint16 l[3][3], const sint16 r[3][3], sint16 out[3][3])
{
    const sint32 a0 = r[0][0], a1 = r[1][0], a2 = r[2][0], b0 = r[0][1], b1 = r[1][1], b2 = r[2][1], c0 = r[0][2], c1 = r[1][2], c2 = r[2][2];
    for (uint32 i = 0; i < 3; ++i)
    {
        const sint32 x = l[i][0], y = l[i][1], z = l[i][2];
        m3_check(l[i], a0, a1, a2), m3_check(l[i], b0, b1, b2), m3_check(l[i], c0, c1, c2);
        out[i][0] = (sint16)m3_sat((x * a0 + y * a1 + z * a2) >> 12);
        out[i][1] = (sint16)m3_sat((x * b0 + y * b1 + z * b2) >> 12);
        out[i][2] = (sint16)m3_sat((x * c0 + y * c1 + z * c2) >> 12);
    }
}
static inline void m3_copy_rot(sint16 d[3][3], const sint16 s[3][3])
{
    for (uint32 i = 0; i < 9; ++i)
        d[0][i] = s[0][i];
}
static inline void m3_transpose(sint16 d[3][3], const sint16 s[3][3])
{
    d[0][0] = s[0][0], d[0][1] = s[1][0], d[0][2] = s[2][0];
    d[1][0] = s[0][1], d[1][1] = s[1][1], d[1][2] = s[2][1];
    d[2][0] = s[0][2], d[2][1] = s[1][2], d[2][2] = s[2][2];
}
/* rotacao . vetor de 32 bits */
static inline void m3_apply_long(const sint16 r[3][3], const uint32 v[3], uint32 out[3])
{
    const sint32 x = (sint32)v[0], y = (sint32)v[1], z = (sint32)v[2];
    if (((uint32)(x + 32768) | (uint32)(y + 32768) | (uint32)(z + 32768)) < 65536u)
    {
        const sint32 a = m3_dot(r[0], x, y, z), b = m3_dot(r[1], x, y, z), c = m3_dot(r[2], x, y, z);
        out[0] = (uint32)a, out[1] = (uint32)b, out[2] = (uint32)c;
        return;
    }
    const uint32 a = (uint32)(((sint64)r[0][0] * x + (sint64)r[0][1] * y + (sint64)r[0][2] * z) >> 12);
    const uint32 b = (uint32)(((sint64)r[1][0] * x + (sint64)r[1][1] * y + (sint64)r[1][2] * z) >> 12);
    const uint32 c = (uint32)(((sint64)r[2][0] * x + (sint64)r[2][1] * y + (sint64)r[2][2] * z) >> 12);
    out[0] = a, out[1] = b, out[2] = c;
}
/* zeros (ou uns, se negativo) a esquerda */
static inline uint32 m3_lead(uint32 v)
{
    uint32 n = 0;
    if ((sint32)v < 0) v = ~v;
    if (!v) return 32;
    if (!(v >> 16)) n = 16, v <<= 16;
    if (!(v >> 24)) n += 8, v <<= 8;
    if (!(v >> 28)) n += 4, v <<= 4;
    if (!(v >> 30)) n += 2, v <<= 2;
    return n + !(v >> 31);
}

void t3_project(const uint32 *v, uint32 *scr, uint16 *depths, uint32 count, uint32 wire, uint32 shift);
void t3_project_grid(const uint32 *v, uint32 *scr, uint16 *depths, uint32 count);
void t3_light(const uint32 *v, uint32 *out, uint32 count, uint32 rgbc);
#endif
