#!/usr/bin/env python3
"""build_media.py - converte assets_raw/ (feito por extract_disc.py) para os formatos do N64, em build/fs/. Demora alguns minutos.

    d/  texturas, modelos, animacoes e fases do TEKKEN3.BNS, um arquivo comprimido por recurso
    s/  efeitos e vozes: SPU-ADPCM -> VADPCM          sfx.tab  de qual banco e cada amostra
    m/  musicas: XA e CD -> ULC, 22050 Hz
    v/  filmes: MDEC -> H.264 com som ULC; as legendas dos finais vao gravadas na imagem
"""
import hashlib, os, re, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW, FS, TMP, JOGO = (os.path.join(RAIZ, *p) for p in (('assets_raw',), ('build', 'fs'), ('build', 'tmp'), ('src', 'game')))
SDK = os.path.join(os.environ.get('N64_INST', '/opt/libdragon'), 'bin')
CPUS = os.cpu_count() or 2
fonte = lambda n: open(os.path.join(JOGO, n)).read()
raw = lambda n: open(os.path.join(RAW, n), 'rb').read()


def roda(*c):
    r = subprocess.run(c, capture_output=True)
    if r.returncode:
        sys.exit(' '.join(c) + '\n' + r.stderr.decode(errors='ignore')[-800:])


def em_paralelo(f, itens):
    with ThreadPoolExecutor(CPUS) as x:
        list(x.map(f, itens))


def tabela(s, nome, sinal=False):
    b = s.index('{', s.index(nome))
    return [int(x, 0) for x in re.findall(r'-?\d+' if sinal else r'0x[0-9A-Fa-f]+|\d+', s[b:s.index('\n};', b)])]


# ---------------------------------------------------------------- TEKKEN3.BNS
fila = fonte('resource_queue.c')
REC = tabela(fila, 'resource_archive_entries[')
REC = list(zip(REC[::2], REC[1::2]))                    # setor, bytes
RANK = tabela(fila, 'resource_file_ranks[303]')


def recursos():
    d, vazio = bytearray(raw('TEKKEN3.BNS')), 0
    for slot in range(51):                              # os bancos de som vao convertidos em s/: aqui ficam zerados
        if slot * 4 + 97 >= len(RANK):
            break
        h = REC[RANK[slot * 4 + 96]][0] * 2048
        a, n = REC[RANK[slot * 4 + 97]]
        a *= 2048
        if d[h:h + 4] != b'pBAV':
            continue
        o, l = struct.unpack_from('<II', d, a + 20)
        if o + l <= n and not any(d[a + o:a + o + 16]):
            d[a + o:a + o + l] = bytes(l)
            vazio += l
    os.makedirs(TMP + '/d', exist_ok=True)
    for s, n in REC:
        open(TMP + '/d/%05d' % s, 'wb').write(d[s * 2048:s * 2048 + n])
    em_paralelo(lambda q: roda(SDK + '/mkasset', '-c', '2', '-w', '32', '-o', FS + '/d', TMP + '/d/%05d' % q[0]), REC)


# ---------------------------------------------------------------- efeitos e vozes
def spu(d):
    """SPU-ADPCM -> amostras e ponto de repeticao (-1: nao repete)"""
    F = (0, 0), (60, 0), (115, -52), (98, -55), (122, -60)
    out, h1, h2, volta, repete = [], 0, 0, -1, 0
    for i in range(0, len(d) - 15, 16):
        s, f, fl = d[i] & 15, min(d[i] >> 4, 4), d[i + 1]
        if s > 12:
            s = 9
        if fl & 4:
            volta = len(out)
        a, b = F[f]
        for k in range(28):
            x = d[i + 2 + k // 2] >> (4 * (k & 1)) & 15
            x = (x - 16 if x > 7 else x) << 12
            v = max(-32768, min(32767, (x >> s) + ((h1 * a + h2 * b + 32) >> 6)))
            h1, h2 = v, h1
            out.append(v)
        if fl & 1:
            repete = fl & 2
            break
    return out, (max(volta, 0) if repete else -1)


def efeitos():
    bns, bancos = raw('TEKKEN3.BNS'), []
    for h, c in ('bank0_header', 'bank0_body'), ('bank1_header', 'bank1_body'), ('credits_vab_header', 'credits_vab_body'):
        bancos.append((raw(f'embed/{h}.bin'), raw(f'embed/{c}.bin')))
    pega = lambda i: bns[REC[RANK[i]][0] * 2048:][:REC[RANK[i]][1]]
    for slot in range(51):
        if slot * 4 + 97 >= len(RANK):
            break
        H, A = pega(slot * 4 + 96), pega(slot * 4 + 97)
        if H[:4] == b'pBAV':
            o, l = struct.unpack_from('<II', A, 20)
            bancos.append((H, A[o:o + l]))
    os.makedirs(TMP + '/s', exist_ok=True)
    S, T, voltas = {}, {}, []
    for H, D in bancos:
        ps, vs = struct.unpack_from('<H', H, 18)[0], struct.unpack_from('<H', H, 22)[0]
        hs, vt = 0x820 + ps * 512 + 512, struct.unpack_from('<256H', H, 0x820 + ps * 512)
        chave = 0x811C9DC5
        for x in H[:32] + H[0x820:hs]:
            chave = (chave ^ x) * 0x01000193 & 0xFFFFFFFF
        if chave in T:
            continue
        ids, p = [0xFFFF] * (vs + 1), 0
        for v in range(1, vs + 1):
            d = D[p:p + vt[v] * 8]
            p += vt[v] * 8
            m = hashlib.md5(d).digest()
            if m not in S:
                w, volta = spu(d)
                S[m] = len(S)
                voltas.append(volta)
                if volta < 0:                           # tira o silencio do fim
                    e = len(w)
                    while e > 64 and abs(w[e - 1]) < 24:
                        e -= 1
                    w = w[:min(len(w), e + 64)]
                open(TMP + '/s/%03d.wav' % S[m], 'wb').write(struct.pack('<4sI4s4sIHHIIHH4sI', b'RIFF', 36 + len(w) * 2, b'WAVE', b'fmt ', 16, 1, 1, 44100, 88200, 2, 16, b'data', len(w) * 2) + struct.pack('<%dh' % len(w), *w))
            ids[v] = S[m]
        T[chave] = ids
    o = struct.pack('>II', len(T), len(S))
    for k in sorted(T):
        o += struct.pack('>IH', k, len(T[k])) + struct.pack('>%dH' % len(T[k]), *T[k])
    open(FS + '/sfx.tab', 'wb').write(o)
    em_paralelo(lambda i: roda(SDK + '/audioconv64', *(['--wav-loop', 'true', '--wav-loop-offset', str(voltas[i])] if voltas[i] >= 0 else []), '-o', FS + '/s', TMP + '/s/%03d.wav' % i), range(len(voltas)))


# ---------------------------------------------------------------- musicas
def musicas():
    os.makedirs(TMP + '/m', exist_ok=True)
    xa, faixa1 = TMP + '/xadump', raw('track1.txt').decode()
    roda(os.environ.get('HOSTCC', 'cc'), '-O2', '-o', xa, RAIZ + '/tools/xadump.c')
    L = [list(map(int, l.split())) for l in open(RAIZ + '/tools/tracks.txt') if l.strip()]

    def uma(t):
        n, ini, fim, canal = t                          # fim: comeco do ultimo grupo de 8 setores (8 musicas intercaladas)
        w = TMP + '/m/%02d.wav' % n
        roda(xa, faixa1, str(604 + ini), str(604 + fim + 7), str(canal), w)
        ulc(w)
        os.remove(w)

    ulc = lambda w: roda(SDK + '/audioconv64', '--wav-resample', '22050', '--wav-compress', '2,quality=40', '--wav-seek', '5', '-o', FS + '/m', w)
    em_paralelo(uma, [t for t in L if t[0] < 47])       # 47 a 49 repetem 00 e 43
    ulc(RAW + '/music/52.wav')


# ---------------------------------------------------------------- filmes
def filmes():
    s, g = fonte('movies.c'), fonte('gallery.c')
    N = [int(x) if x else 0 for x in re.findall(r'"DATA/TEKKEN3/MOVIE/(?:CLIPS/)?XAS_0\d+(?:_F(\d+))?\.STR"', s)]
    N[14], N[19] = max(N[14], N[23]), max(N[19], N[24])
    # legendas dos finais, com as cores e misturas do jogo
    def tab(n):
        a = g.index('= {', g.index(n))
        return [int(x) for x in re.findall(r'-?\d+', g[a:g.index('\n};', a)])]
    EV, LY = np.array(tab('gallery_caption_events[30]')).reshape(-1, 2), np.array(tab('gallery_caption_layouts[9]')).reshape(-1, 8)
    COR = np.array(tab('gallery_caption_colors[3][16] = {')).reshape(3, 16, 4)
    BMP = np.frombuffer(raw('embed/gallery_caption_bitmap.bin'), np.uint8).astype(np.int64)
    LEG = {10: 0, 8: 1, 11: 2, 19: 3, 14: 4}

    def legenda(im, o, f):
        k = p0 = [i for i in range(30) if EV[i][0] == 0][o]
        while EV[k][0] < f:
            k += 1
        n = EV[k - 1][1] if k > p0 else -1
        if n < 0:
            return
        L = LY[n]
        h, b = L[5], BMP[L[0]:L[0] + L[5] * 128].reshape(L[5], 128)
        ix, p = np.stack([b & 15, b >> 4], 2).reshape(h, 256), COR[{0: 0, 2: 1, 3: 2}[L[7]]]
        a = im[L[2]:L[2] + h]
        ix = ix[:a.shape[0]]
        q = p[ix]
        mistura, m = ((a.astype(int) >> 1) + q[..., :3]) >> 1, (q[..., 3] != 0)[..., None]
        a[:] = np.where((ix != 0)[..., None], np.where(m, mistura, q[..., :3]), a)

    os.makedirs(TMP + '/v', exist_ok=True)

    def um(i):
        b, src = '%02d' % i, RAW + '/movie/%02d.str' % i
        if not os.path.exists(src):
            return
        fps, n, x = 15 if i in (1, 10, 14, 18) else 20, N[i], TMP + '/v/' + b
        ent = ['-f', 'psxstr', '-i', src, '-map', '0:v:0']
        if i in LEG:
            H, HH = (176, 208) if i == 11 else (224, 224)
            r = subprocess.run(['ffmpeg', '-nostdin', '-v', 'fatal'] + ent + ['-fps_mode', 'passthrough', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], capture_output=True).stdout
            fr = np.frombuffer(r, np.uint8).reshape(-1, H, 256, 3)
            o = np.zeros((len(fr), HH, 256, 3), np.uint8)
            o[:, :H] = fr
            for k in range(len(o)):
                legenda(o[k], LEG[i], k + 1)
            open(x + '.rgb', 'wb').write(o.tobytes())
            ent = ['-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'256x{HH}', '-i', x + '.rgb']
        roda('ffmpeg', '-y', '-nostdin', '-v', 'fatal', *ent, '-vf', f'setpts=N/({fps}*TB),setsar=' + ('1' if i == 1 else '5/4') + ('' if i in LEG else ',scale=in_range=pc:out_range=tv'),   # o ffmpeg novo nao converte a faixa de cores sozinho
             '-r', str(fps), *(['-frames:v', str(n)] if n else []),
             '-c:v', 'libx264', '-profile:v', 'baseline', '-pix_fmt', 'yuv420p', '-preset', 'veryslow', '-tune', 'animation', '-crf', '24' if i < 2 else '28', '-threads', '1',
             '-x264-params', 'no-deblock=1:cabac=0:bframes=0:ref=1:weightp=0:keyint=200:vbv-maxrate=900:vbv-bufsize=1400:aq-mode=3:aq-strength=1.0', '-f', 'h264', x + '.h264')
        # a libdragon quer saber o tamanho do maior pedaco: vai numa mensagem SEI no comeco
        d = open(x + '.h264', 'rb').read()
        pos = [m.start() for m in re.finditer(b'\0\0\1', d)] + [len(d)]
        corpo = b'LIBDRAGON' + bytes(7) + b'LDSZ' + b'\1' + struct.pack('>I', max(q - p for p, q in zip(pos, pos[1:])) + 16)
        nal, z = bytearray([6, 5, len(corpo)]), 0
        for c in corpo:
            if z >= 2 and c <= 3:
                nal.append(3)
                z = 0
            nal.append(c)
            z = z + 1 if c == 0 else 0
        os.makedirs(FS + '/v', exist_ok=True)
        open(FS + '/v/' + b + '.h264', 'wb').write(b'\0\0\0\1' + bytes(nal) + b'\x80' + d)
        roda('ffmpeg', '-y', '-nostdin', '-v', 'fatal', '-f', 'psxstr', '-i', src, '-map', '0:a:0', '-ar', '22050', *(['-t', '%.3f' % (n / fps)] if n else []), x + '.wav')
        roda(SDK + '/audioconv64', '--wav-compress', 'ulc,quality=40', '-o', FS + '/v', x + '.wav')
        for e in '.rgb', '.wav', '.h264':
            if os.path.exists(x + e):
                os.remove(x + e)

    em_paralelo(um, range(23))


PASSOS = {'recursos': recursos, 'efeitos': efeitos, 'musicas': musicas, 'filmes': filmes}
for p in 'd', 's', 'm', 'v':
    os.makedirs(os.path.join(FS, p), exist_ok=True)
for p in sys.argv[1:] or PASSOS:
    print(p, '...', flush=True)
    PASSOS[p]()
print('pronto: build/fs/')
