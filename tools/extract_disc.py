#!/usr/bin/env python3
"""extract_disc.py - tira do SEU disco (Tekken 3 USA, SLUS-00402) tudo o que a ROM precisa e grava em assets_raw/.

    python3 tools/extract_disc.py "Tekken 3 (USA) (Track 1).bin" "Tekken 3 (USA) (Track 2).bin"

Nada disso faz parte do repositorio. / None of this is part of the repository.
"""
import hashlib, os, re, struct, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAI = os.path.join(RAIZ, 'assets_raw')
JOGO = os.path.join(RAIZ, 'src', 'game')
SETOR = 2352
SHA1 = '68f32a8657376cb4d4504c160fd5e8ae4a4f18d6', 'ba8cbc6a371250a92b3d12c1154f489bd6b4b70b'

# blocos que o codigo inclui na compilacao: nome, arquivo do disco, posicao, tamanho, tipo (1: corpo de banco de som, usado so em build_media)
BLOCOS = [
    ('frontend_menu_texs', 'TEKKEN3.BNS', 0x34F24C, 75501, 0),
    ('frontend_default_tex', 'TEKKEN3.BNS', 0x337C44, 972, 0),
    ('frontend_alternate_tex', 'TEKKEN3.BNS', 0x33D6D8, 57, 0),
    ('frontend_options_texs', 'TEKKEN3.BNS', 0x338010, 22214, 0),
    ('intro_transition_texs', 'TEKKEN3.BNS', 0xAE8, 71041, 0),
    ('intro_showcase_texs', 'TEKKEN3.BNS', 0x51288, 182436, 0),
    ('intro_stage_cfg', 'TEKKEN3.BNS', 0x4B84C, 18068, 0),
    ('force_result_texs', 'TEKKEN3.BNS', 0x243F6A8, 87774, 0),
    ('time_result_texs', 'TEKKEN3.BNS', 0x242063C, 127083, 0),
    ('selection_texs', 'TEKKEN3.BNS', 0x30A8D0, 69480, 0),
    ('selection_portrait_0', 'TEKKEN3.BNS', 0x2AB488, 15487, 0),
    ('selection_portrait_1', 'TEKKEN3.BNS', 0x2AF108, 13320, 0),
    ('selection_portrait_2', 'TEKKEN3.BNS', 0x2B2510, 13731, 0),
    ('selection_portrait_3', 'TEKKEN3.BNS', 0x2B5AB4, 17217, 0),
    ('selection_portrait_4', 'TEKKEN3.BNS', 0x2B9DF8, 17117, 0),
    ('selection_portrait_5', 'TEKKEN3.BNS', 0x2BE0D8, 15325, 0),
    ('selection_portrait_6', 'TEKKEN3.BNS', 0x2C1CB8, 14119, 0),
    ('selection_portrait_7', 'TEKKEN3.BNS', 0x2C53E0, 14646, 0),
    ('selection_portrait_8', 'TEKKEN3.BNS', 0x2C8D18, 15869, 0),
    ('selection_portrait_9', 'TEKKEN3.BNS', 0x2CCB18, 15123, 0),
    ('selection_portrait_10', 'TEKKEN3.BNS', 0x2D062C, 17382, 0),
    ('selection_portrait_11', 'TEKKEN3.BNS', 0x2D4A14, 19144, 0),
    ('selection_portrait_12', 'TEKKEN3.BNS', 0x2D94DC, 15361, 0),
    ('selection_portrait_13', 'TEKKEN3.BNS', 0x2DD0E0, 14796, 0),
    ('selection_portrait_14', 'TEKKEN3.BNS', 0x2E0AAC, 20642, 0),
    ('selection_portrait_15', 'TEKKEN3.BNS', 0x2E5B50, 17326, 0),
    ('selection_portrait_16', 'TEKKEN3.BNS', 0x2E9F00, 13021, 0),
    ('selection_portrait_17', 'TEKKEN3.BNS', 0x2ED1E0, 14040, 0),
    ('selection_portrait_18', 'TEKKEN3.BNS', 0x2F08B8, 14299, 0),
    ('selection_portrait_19', 'TEKKEN3.BNS', 0x2F4094, 17779, 0),
    ('selection_portrait_20', 'TEKKEN3.BNS', 0x2F8608, 23958, 0),
    ('selection_portrait_21', 'TEKKEN3.BNS', 0x2FE3A0, 4341, 0),
    ('force_hud_tex_0', 'TEKKEN3.BNS', 0x29EDD4, 424, 0),
    ('force_hud_tex_1', 'TEKKEN3.BNS', 0x29EF7C, 424, 0),
    ('force_hud_tex_2', 'TEKKEN3.BNS', 0x29F124, 424, 0),
    ('score_tex_0', 'TEKKEN3.BNS', 0x362358, 10652, 0),
    ('score_tex_1', 'TEKKEN3.BNS', 0x364CF4, 10114, 0),
    ('score_tex_2', 'TEKKEN3.BNS', 0x367478, 10596, 0),
    ('font_archive', 'TEKKEN3.BNS', 0x31D330, 108818, 0),
    ('bank0_header', 'SLUS_004.02', 0x16050, 4640, 0),
    ('bank0_body', 'SLUS_004.02', 0xC3E6C, 248240, 1),
    ('bank1_header', 'SLUS_004.02', 0x17270, 3616, 0),
    ('bank1_body', 'SLUS_004.02', 0x10081C, 99936, 1),
    ('gallery_tex0', 'TEKKEN3.BNS', 0x23A4D04, 28192, 0),
    ('gallery_tex1', 'TEKKEN3.BNS', 0x23ABB24, 1960, 0),
    ('gallery_tex2', 'TEKKEN3.BNS', 0x23AC2C0, 28448, 0),
    ('gallery_tex3', 'TEKKEN3.BNS', 0x23B30E0, 1960, 0),
    ('gallery_tex4', 'TEKKEN3.BNS', 0x23B387C, 28192, 0),
    ('gallery_tex5', 'TEKKEN3.BNS', 0x23BA69C, 2056, 0),
    ('gallery_tex6', 'TEKKEN3.BNS', 0x23BAEA4, 4384, 0),
    ('gallery_tex7', 'TEKKEN3.BNS', 0x23A4B84, 384, 0),
    ('credits_tex0', 'TEKKEN3.BNS', 0x23EA818, 4600, 0),
    ('credits_tex1', 'TEKKEN3.BNS', 0x23EBA10, 7624, 0),
    ('credits_tex2', 'TEKKEN3.BNS', 0x23ED7D8, 5914, 0),
    ('gallery_tex_archive', 'TEKKEN3.BNS', 0x23EFE80, 195852, 0),
    ('credits_vab_header', 'TEKKEN3.BNS', 0x23BBFC4, 3104, 0),
    ('credits_vab_body', 'TEKKEN3.BNS', 0x23BCBE4, 116896, 1),
    ('gallery_caption_bitmap', 'TEKKEN3.BNS', 0x2398580, 50688, 2),
]


def sha1(p):
    h = hashlib.sha1()
    with open(p, 'rb') as f:
        while b := f.read(1 << 20):
            h.update(b)
    return h.hexdigest()


def arquivo(f, lba, n):
    o = bytearray()
    while len(o) < n:
        f.seek(lba * SETOR + 24)
        o += f.read(2048)
        lba += 1
    return bytes(o[:n])


def raiz_iso(f):
    d = arquivo(f, 16, 2048)
    assert d[1:6] == b'CD001', 'a faixa 1 nao parece um disco de PlayStation (2352 bytes por setor)'
    lba, n = struct.unpack_from('<I', d, 158)[0], struct.unpack_from('<I', d, 166)[0]
    d, o, r = arquivo(f, lba, n), 0, {}
    while o < n:
        t = d[o]
        if not t:
            o = (o // 2048 + 1) * 2048
            continue
        nome = d[o + 33:o + 33 + d[o + 32]].decode('ascii', 'replace').split(';')[0]
        r[nome] = struct.unpack_from('<I', d, o + 2)[0], struct.unpack_from('<I', d, o + 10)[0], d[o + 25]
        o += t
    return r


def procura(f, nome, pasta=None):
    """acha o arquivo em qualquer pasta do disco"""
    pasta = pasta or raiz_iso(f)
    if nome in pasta:
        return pasta[nome][:2]
    for k, (lba, n, fl) in pasta.items():
        if fl & 2 and len(k) > 1:
            d, o, r = arquivo(f, lba, n), 0, {}
            while o < n:
                t = d[o]
                if not t:
                    o = (o // 2048 + 1) * 2048
                    continue
                q = d[o + 33:o + 33 + d[o + 32]].decode('ascii', 'replace').split(';')[0]
                r[q] = struct.unpack_from('<I', d, o + 2)[0], struct.unpack_from('<I', d, o + 10)[0], 0
                o += t
            if nome in r:
                return r[nome][:2]
    sys.exit('nao achei ' + nome + ' no disco')


def grava(p, d):
    p = os.path.join(SAI, p)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, 'wb') as f:
        f.write(d)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    for p, s in zip(sys.argv[1:], SHA1):
        if sha1(p) != s:
            sys.exit(f'{p}: SHA-1 diferente do esperado ({s}).\nO port foi feito com a versao americana, SLUS-00402.')
    with open(sys.argv[1], 'rb') as f:
        D = {n: arquivo(f, *procura(f, n)) for n in ('SLUS_004.02', 'TEKKEN3.BNS')}
        for n, d in D.items():
            grava(n, d)
        for nome, de, pos, n, tipo in BLOCOS:
            grava('embed/' + nome + '.bin', D[de][pos:pos + n])
        # filmes: setores inteiros, video e som juntos; a lista esta em movies.c
        s = open(os.path.join(JOGO, 'movies.c')).read()
        a = s.index('{', s.index('movie_profiles_tekken3[25]'))
        vistos = set()
        for i, m in enumerate(re.findall(r'\{(\d+), (\d+), (\d+),\s+(\d+),\s*(\d+), (\d+)\}', s[a:s.index('};', a)])):
            ini, fim = int(m[4]), int(m[5])
            if ini in vistos:
                continue
            vistos.add(ini)
            f.seek((604 + ini) * SETOR)
            grava('movie/%02d.str' % i, f.read((fim - ini + 1) * SETOR))
    with open(sys.argv[2], 'rb') as f:      # faixa 2: musica de CD, depois dos 2 segundos de silencio
        d = f.read()[150 * SETOR:]
    grava('music/52.wav', struct.pack('<4sI4s4sIHHIIHH4sI', b'RIFF', 36 + len(d), b'WAVE', b'fmt ', 16, 1, 2, 44100, 176400, 4, 16, b'data', len(d)) + d)
    grava('track1.txt', os.path.abspath(sys.argv[1]).encode())
    print('pronto: assets_raw/')


main()
