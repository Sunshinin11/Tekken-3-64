#pragma once
enum { PAK_OK = 0, PAK_NONE = -1, PAK_BAD = -2, PAK_FULL = -3 };   /* sem cartao, cartao com defeito, cartao cheio */
int pak_save(const char *note, const void *data, int size);        /* note: "JOGO.PU-NOME" (4 + 2 letras, nome de ate 16) */
int pak_load(const char *note, void *data, int size);
