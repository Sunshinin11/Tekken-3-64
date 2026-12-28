/* v precisa vir do heap: a varredura so olha dados fixos e pilha.
 * Fichas do jogo (atalhos para os campos de modelos e animacoes): a base cria uma por endereco e nunca devolve. Aqui, na carga de uma arena, as que
 * ninguem mais aponta voltam para o heap. "Ninguem aponta" e visto na memoria: qualquer palavra com um endereco dentro da ficha a mantem viva. */
#include <libdragon.h>
#include <setjmp.h>
#include "varre.h"
extern char __data_start[], __bss_end[]; extern uint8_t DRAM[]; extern uint16_t texmem[]; void *n64_work_area(uint32_t *z);
static Ficha *s_v; static int s_n; 
static void olha(const uint32_t *p, const uint32_t *e) {
    uint32_t lo = s_v[0].ini, hi = s_v[s_n - 1].fim; for (; p < e; p++) {
        uint32_t v = *p; if (v < lo || v >= hi) continue; int a = 0, b = s_n - 1;
        while (a < b) { int m = (a + b + 1) >> 1; if (s_v[m].ini <= v) a = m; else b = m - 1; }
        if (v >= s_v[a].ini && v < s_v[a].fim) s_v[a].viva = 1;
    }
}
static int cmp(const void *a, const void *b) { uint32_t x = ((const Ficha *)a)->ini, y = ((const Ficha *)b)->ini; return x < y ? -1 : x > y; }
void varre(Ficha *v, int n) {
    if (!n) return; qsort(v, n, sizeof *v, cmp); s_v = v; s_n = n;
    jmp_buf j; setjmp(j); olha((uint32_t *)&j, (uint32_t *)(0x80000000u + get_memory_size()));
    uint32_t z, w = (uint32_t)n64_work_area(&z), x = (uint32_t)texmem; uint32_t c[2][2] = { { w, w + z }, { x, x + 0x100000 } }; if (c[0][0] > c[1][0]) { uint32_t k0 = c[0][0], k1 = c[0][1]; c[0][0] = c[1][0]; c[0][1] = c[1][1]; c[1][0] = k0; c[1][1] = k1; }
    olha((uint32_t *)__data_start, (uint32_t *)c[0][0]); olha((uint32_t *)((c[0][1] + 3) & ~3), (uint32_t *)c[1][0]); olha((uint32_t *)((c[1][1] + 3) & ~3), (uint32_t *)__bss_end);
}
