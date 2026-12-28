#pragma once
#include <stdint.h>
typedef struct { uint32_t ini, fim; int viva; } Ficha;
void varre(Ficha *v, int n);      /* devolve ordenado por endereco, com viva = 1 nas que alguem aponta */
