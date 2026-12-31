#!/usr/bin/env python3
"""tabelas.py ELF_COMPLETO ELF_EM_BRANCO : escreve tabelas.h para o builder.c, com as listas que extract_disc.py e build_media.py usam e
o lugar de cada bloco do disco dentro do programa. Confere que o programa em branco, preenchido, fica igual ao completo."""
import os, re, struct, sys
AQUI = os.path.dirname(os.path.abspath(__file__)); RAIZ = os.path.dirname(os.path.dirname(AQUI))
le = lambda *p: open(os.path.join(RAIZ, *p)).read()
ext = le('tools', 'extract_disc.py'); ns = {}
exec(ext[ext.index('BLOCOS = ['):ext.index(']\n', ext.index('BLOCOS = [')) + 2], ns); B = ns['BLOCOS']
SHA = re.search(r"SHA1 = '(\w+)', '(\w+)'", ext).groups()


def nums(s, nome, sinal=False):
    b = s.index('= {', s.index(nome)) if sinal else s.index('{', s.index(nome))
    return [int(x, 0) for x in re.findall(r'-?\d+' if sinal else r'0x[0-9A-Fa-f]+|\d+', s[b:s.index('\n};', b)])]


o = ['/* feito por tabelas.py */']
def arr(tipo, nome, v): o.append('static const %s %s[%d] = {%s};' % (tipo, nome, len(v), ','.join(map(str, v))))
f = le('src', 'game', 'resource_queue.c')
arr('int', 'REC', nums(f, 'resource_archive_entries[')); arr('int', 'RANK', nums(f, 'resource_file_ranks[303]'))
m = le('src', 'game', 'movies.c'); a = m.index('{', m.index('movie_profiles_tekken3[25]'))
P = [(int(x[4]), int(x[5])) for x in re.findall(r'\{(\d+), (\d+), (\d+),\s+(\d+),\s*(\d+), (\d+)\}', m[a:m.index('};', a)])]
ini = [p[0] if p[0] not in [q[0] for q in P[:i]] else -1 for i, p in enumerate(P)]
arr('int', 'MOV_INI', ini); arr('int', 'MOV_FIM', [p[1] for p in P])
N = [int(x) if x else 0 for x in re.findall(r'"DATA/TEKKEN3/MOVIE/(?:CLIPS/)?XAS_0\d+(?:_F(\d+))?\.STR"', m)]
N[14], N[19] = max(N[14], N[23]), max(N[19], N[24]); arr('int', 'MOV_N', N)
g = le('src', 'game', 'gallery.c')
for n, k in ('EV', 'gallery_caption_events[30]'), ('LY', 'gallery_caption_layouts[9]'), ('COR', 'gallery_caption_colors[3][16] = {'):
    b = g.index('= {', g.index(k)); arr('int', n, [int(x) for x in re.findall(r'-?\d+', g[b:g.index('\n};', b)])])
arr('int', 'MUS', [int(x) for l in le('tools', 'tracks.txt').splitlines() if l.strip() for x in l.split()])
o.append('static const char SHA_FAIXA[2][41] = {"%s","%s"};' % SHA)
T, V = open(sys.argv[1], 'rb').read(), bytearray(open(sys.argv[2], 'rb').read()); E = []
for nome, de, pos, n, tipo in B:
    x = open(os.path.join(RAIZ, 'assets_raw', 'embed', nome + '.bin'), 'rb').read(); k = T.count(x)
    if tipo == 0:
        assert k == 1 and V[T.index(x):][:n] == b'\x5a' * n, nome
        V[T.index(x):T.index(x) + n] = x; E.append((de[0] == 'S', pos, n, T.index(x)))
    if nome in ('bank0_header', 'bank0_body', 'bank1_header', 'bank1_body', 'credits_vab_header', 'credits_vab_body', 'gallery_caption_bitmap'):
        o.append('enum { %s_de = %d, %s_pos = %d, %s_n = %d };' % (nome, de[0] == 'S', nome, pos, nome, n))
assert bytes(V) == T, 'o programa preenchido ficou diferente'
o.append('static const struct { int slus, pos, n, elf; } EMB[%d] = {%s};' % (len(E), ','.join('{%d,%d,%d,%d}' % e for e in E)))
open(sys.argv[3], 'w').write('\n'.join(o) + '\n'); print('tabelas ok:', len(E), 'blocos,', len(P), 'filmes')
