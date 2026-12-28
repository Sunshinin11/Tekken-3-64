/* xadump FAIXA1.bin inicio fim canal saida.wav : musica do disco (CD-ROM XA ADPCM) -> WAV */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static const int P[4] = {0, 60, 115, 98}, N[4] = {0, 0, -52, -55};
static int corta(int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }
int main(int c, char **v)
{
    if (c != 6) return 1;
    FILE *f = fopen(v[1], "rb");
    long a = atol(v[2]), b = atol(v[3]), n = 0;
    int ch = atoi(v[4]), h[2][2] = {{0}}, rate = 37800;
    int16_t *o = malloc((size_t)(b - a + 1) * 18 * 8 * 28 * 2 * 2);
    uint8_t s[2352];
    if (!f || !o) return 1;
    for (long i = a; i <= b; i++)
    {
        fseek(f, i * 2352, SEEK_SET);
        if (fread(s, 1, 2352, f) != 2352) break;
        if (!(s[18] & 4) || s[17] != ch) continue;
        if (s[19] & 4) rate = 18900;
        int st = s[19] & 1;
        for (int g = 0; g < 18; g++)
        {
            uint8_t *q = s + 24 + g * 128;
            for (int k = 0; k < 8; k++)
            {
                int cc = st ? k & 1 : 0, sh = q[4 + k] & 15, fl = q[4 + k] >> 4 & 3;
                if (sh > 12) sh = 9;
                for (int j = 0; j < 28; j++)
                {
                    int x = q[16 + j * 4 + k / 2] >> (k & 1) * 4 & 15;
                    if (x > 7) x -= 16;
                    int y = corta(((x * 4096) >> sh) + ((h[cc][0] * P[fl] + h[cc][1] * N[fl] + 32) >> 6));
                    h[cc][1] = h[cc][0], h[cc][0] = y;
                    if (st) o[n + ((k / 2) * 28 + j) * 2 + cc] = y;
                    else o[n + (k * 28 + j) * 2] = o[n + (k * 28 + j) * 2 + 1] = y;
                }
            }
            n += st ? 4 * 28 * 2 : 8 * 28 * 2;
        }
    }
    FILE *w = fopen(v[5], "wb");
    uint32_t H[11] = {0x46464952, (uint32_t)(36 + n * 2), 0x45564157, 0x20746d66, 16, 0x00020001, rate, rate * 4, 0x00100004, 0x61746164, (uint32_t)(n * 2)};
    fwrite(H, 1, 44, w), fwrite(o, 2, n, w), fclose(w);
    return 0;
}
