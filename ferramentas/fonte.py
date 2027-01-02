#!/usr/bin/env python3
"""Monta as duas texturas de letras e botões do menu e grava src/fonte.h.

A primeira (256x128, 16 cores) é desenho próprio, em pontos: a letra miúda e os botões.
A segunda (256x256, 16 tons) traz as letras lisas de letras.txt (ver rasterizar.py).
gerar.py chama este arquivo sozinho.
"""
from pathlib import Path

LARG, ALT = 256, 128
CEL_W, CEL_H = 8, 12     # cada letra; o desenho começa 2 linhas abaixo do topo
ICONE_H = 13
LISAS = ["LISA", "NEGRITA", "GRANDE"]
FUNDO_COR = (12, 16, 24)  # cor do fundo do menu: as bordas da letra lisa se misturam com ela

# (r, g, b) de 0 a 31; a cor 0 é transparente
CORES = [(0, 0, 0), (31, 31, 31), (0, 0, 0), (6, 6, 11), (17, 18, 24), (8, 27, 20), (31, 11, 10),
         (14, 19, 31), (30, 16, 26), (25, 25, 27), (15, 15, 18), (16, 16, 16), (13, 13, 13), (31, 23, 6),
         (20, 20, 22), (4, 4, 8)]

# Colunas de cada letra, de " " a "~"; o bit 0 é a linha de cima.
LETRAS = """0000000000 00005F0000 0007000700 147F147F14 242A7F2A12 2313086462 3649562050 0000070000 001C224100
0041221C00 2A1C7F1C2A 08083E0808 0080600000 0008080800 0000600000 2010080402 3E5149453E 00427F4000 7249494946
2141494D33 1814127F10 2745454539 3C4A494931 4121110907 3649494936 464949291E 0000140000 0080680000 0008142241
1414141414 4122140800 0201590906 3E415D594E 7C1211127C 7F49494936 3E41414122 7F4141413E 7F49494941 7F09090901
3E41415173 7F0808087F 00417F4100 2040413F01 7F08142241 7F40404040 7F021C027F 7F0408107F 3E4141413E 7F09090906
3E4151215E 7F09192946 2649494932 03017F0103 3F4040403F 1F2040201F 3F4038403F 6314081463 0304780403 6159494D43
007F414100 0204081020 0041417F00 0402010204 4040404040 0001020000 2054547840 7F28444438 3844444428 384444287F
3854545418 00087E0902 18A4A49C78 7F08040478 00447D4000 0080807D00 7F10284400 00417F4000 7C04780478 7C08040478
3844444438 FC18242418 18242418FC 7C08040408 4854545424 04043F4424 3C4040207C 1C2040201C 3C4030403C 4428102844
4C9090907C 4464544C44 0008364100 0000770000 0041360800 0201020402""".split()

ACENTOS = {  # pontos (coluna, linha) das duas linhas acima da letra
    "agudo": [(3, 0), (2, 1)], "grave": [(1, 0), (2, 1)], "circ": [(2, 0), (1, 1), (3, 1)],
    "til": [(1, 0), (2, 0), (4, 0), (0, 1), (3, 1)], "trema": [(1, 0), (3, 0)], "ced": []}
ACENTUADAS = []
for letra, base, ac in zip("áàâãéêíóôõúüçñÁÀÂÃÉÊÍÓÔÕÚÜÇÑ", "aaaaeeiooouucnAAAAEEIOOOUUCN",
                           "agudo grave circ til agudo circ agudo agudo circ til agudo trema ced til".split() * 2):
    ACENTUADAS.append((letra, base, ac))
ACENTUADAS.append(("÷", "?", "virada"))  # o ¿ do espanhol; idiomas.py troca um pelo outro

SIMBOLOS = {
    "TRIANGULO": (5, "...#... ...#... ..#.#.. ..#.#.. .#...#. .#...#. #######"),
    "BOLA": (6, "..###.. .#...#. #.....# #.....# #.....# .#...#. ..###.."),
    "XIS": (7, "#.....# .#...#. ..#.#.. ...#... ..#.#.. .#...#. #.....#"),
    "QUADRADO": (8, "####### #.....# #.....# #.....# #.....# #.....# #######"),
}
PLACAS = ["START", "SELECT", "L1", "R1", "L2", "R2"]
FIGURAS = {
    "PASTA": "ddd...... ddddddddd dDDDDDDDd dDDDDDDDd dDDDDDDDd ddddddddd",
    "OLHO": "....11111.... ..11.....11.. .1...111...1. 1...11111...1 1...11111...1 .1...111...1. ..11.....11.. ....11111....",
    "OLHO_FECHADO": "...........e. ....eeeee.e.. ..ee.....e... .e...eee.e.e. e...eeeee...e e...eeee....e .e..eeee...e. ..ee.....ee.. ..e.eeeee.... .e...........",
    "DISCO": "..eee.. .eeeee. eee.eee ee...ee eee.eee .eeeee. ..eee..",
}


class Tela:
    def __init__(self):
        self.p = [[0] * LARG for _ in range(ALT)]

    def ponto(self, x, y, c):
        self.p[y][x] = c


def colunas(c):
    return list(bytes.fromhex(LETRAS[ord(c) - 32]))


def pontos_letra(base, acento=None):
    """Pontos (x, y) com y a partir de -2, e a largura."""
    cols = colunas(base)
    alta = base.isupper()
    if acento and base == "i":
        cols = [0, 0x44, 0x7C, 0x40, 0]
    pts = {(x, y) for x, col in enumerate(cols) for y in range(8) if col >> y & 1}
    if acento == "virada":
        pts = {(4 - x, 6 - y) for x, y in pts}
    elif acento:
        pts |= {(x, y - (2 if alta else 0)) for x, y in ACENTOS[acento]}
        if acento == "ced":
            pts |= {(2, 7)}
    if not pts:
        return set(), 3
    ini = min(x for x, _ in pts)
    pts = {(x - ini, y) for x, y in pts}
    return pts, max(x for x, _ in pts) + 1


def desenhar():
    t, glifos = Tela(), []

    def letra(pts, w):
        n = len(glifos)
        u, v = n % 32 * CEL_W, n // 32 * CEL_H
        for x, y in pts:
            t.ponto(u + x + 1, v + y + 3, 2)
        for x, y in pts:
            t.ponto(u + x, v + y + 2, 1)
        glifos.append((u, v, w + 1))

    for i in range(95):
        letra(*pontos_letra(chr(32 + i)))
    for _, base, ac in ACENTUADAS:
        letra(*pontos_letra(base, ac))
    assert len(glifos) <= 128

    icones, pos = [], [0, 48]

    def lugar(w):
        if pos[0] + w > LARG:
            pos[:] = [0, pos[1] + ICONE_H + 1]
        u, v = pos
        pos[0] += w
        assert v + ICONE_H <= ALT
        return u, v

    def botao(cor, des):
        u, v = lugar(14)
        for y in range(13):
            for x in range(13):
                d = (x - 6) ** 2 + (y - 6) ** 2
                if d <= 42:
                    t.ponto(u + x, v + y, 4 if d > 30 else 3)
        for y, l in enumerate(des.split()):
            for x, c in enumerate(l):
                if c == "#":
                    t.ponto(u + 3 + x, v + (2 if cor == 5 else 3) + y, cor)
        return u, v, 13

    def placa(txt):
        w = sum(pontos_letra(c)[1] + 1 for c in txt) + 7
        u, v = lugar(w + 1)
        for y in range(1, 12):
            for x in range(w):
                if (x in (0, w - 1)) and y in (1, 11):
                    continue
                t.ponto(u + x, v + y, 10 if y >= 10 or x == w - 1 else 9)
        cx = u + 4
        for c in txt:
            pts, lw = pontos_letra(c)
            for x, y in pts:
                t.ponto(cx + x, v + 3 + y - 1, 15)
            cx += lw + 1
        return u, v, w

    def direcional(vertical):
        u, v = lugar(14)
        for y in range(13):
            for x in range(13):
                if 4 <= x <= 8 or 4 <= y <= 8:
                    borda = (x in (0, 12) or y in (0, 12) or (x in (4, 8) and not 4 < y < 8)
                             or (y in (4, 8) and not 4 < x < 8))
                    t.ponto(u + x, v + y, 4 if borda else 3)
        for i in range(3):
            for k in range(-i, i + 1):
                if abs(k) > 1:
                    continue
                for a, b in ((6 + k, 1 + i), (6 + k, 11 - i)):
                    x, y = (a, b) if vertical else (b, a)
                    t.ponto(u + x, v + y, 13)
        return u, v, 13

    def figura(des):
        linhas = des.split()
        w = max(map(len, linhas))
        u, v = lugar(w + 1)
        for y, l in enumerate(linhas):
            for x, c in enumerate(l):
                if c != ".":
                    t.ponto(u + x, v + 3 + y, {"1": 1, "2": 1, "d": 13, "D": 13, "e": 14}[c])
        return u, v, w

    nomes = []
    for n, (cor, des) in SIMBOLOS.items():
        icones.append(botao(cor, des)); nomes.append(n)
    for n in PLACAS:
        icones.append(placa(n)); nomes.append(n)
    icones.append(direcional(True)); nomes.append("CIMA_BAIXO")
    icones.append(direcional(False)); nomes.append("ESQ_DIR")
    for n, des in FIGURAS.items():
        icones.append(figura(des)); nomes.append(n)

    return t, glifos, icones, nomes


def lisas():
    """Encaixa as letras de letras.txt em 256x256; devolve os pontos e as medidas."""
    dados, medidas = {n: {} for n in LISAS}, {}
    for l in (Path(__file__).resolve().parent / "letras.txt").read_text().splitlines():
        n, c, a, g = l.split()
        if c == "altura":
            medidas[n] = int(a), int(g)
        else:
            dados[n][int(c)] = int(a), g.split("/")
    px = [[0] * 256 for _ in range(256)]
    tabs, v = [], 0
    for n in LISAS:
        alt, u, tab = medidas[n][0], 0, [(0, 0, 0, 5 if n == "GRANDE" else 3)]
        for c in [*range(33, 127), *(ord(x[0].replace("÷", "¿")) for x in ACENTUADAS)]:
            av, g = dados[n][c]
            w = len(g[0])
            if u + w > 256:
                u, v = 0, v + alt + 1
            assert v + alt <= 256, "as letras lisas não cabem na textura"
            for y, lin in enumerate(g):
                for x, k in enumerate(lin):
                    px[v + y][u + x] = int(k, 16)
            tab.append((u, v, w, av))
            u += w + 1
        v += alt + 1
        tabs.append(tab)
    return px, tabs, [medidas[n] for n in LISAS]


def logo(lado=40):
    """A lua e o mais (site/img/logo.svg, 96x96), um ao lado do outro: cada um recebe a sua cor no menu."""
    def lua(x, y):
        return (x - 45) ** 2 + (y - 51) ** 2 < 41 ** 2 and (x - 62) ** 2 + (y - 36) ** 2 > 31 ** 2

    def mais(x, y):
        a, b = abs(x - 67), abs(y - 31)
        return a < 17 and b < 5.5 or b < 17 and a < 5.5
    k, fino = 96 / lado, 8
    return [[round(15 * sum(f((x + (i + .5) / fino) * k, (y + (j + .5) / fino) * k) for i in range(fino) for j in range(fino)) / fino ** 2)
             for f in (lua, mais) for x in range(lado)] for y in range(lado)]


def palavras_de(px):
    return [sum(l[x + k] << 4 * k for k in range(8)) for l in px for x in range(0, len(l), 8)]


def gerar(destino: Path):
    t, glifos, icones, nomes = desenhar()
    pal = []
    for i, (r, g, b) in enumerate(CORES):
        pal.append(0 if not i else (0x8000 if not (r | g | b) else r | g << 5 | b << 10))
    palavras = palavras_de(t.p)
    # clara: do fundo ao branco; escura: da cor da faixa (dada pela tinta) ao preto
    clara = [0] + [0x8000 | sum(round(f + (255 - f) * i / 15) >> 3 << 5 * k for k, f in enumerate(FUNDO_COR))
                   for i in range(1, 16)]
    escura = [0] + [0x8000 | round(16 * (15 - i) / 15) * 0x421 for i in range(1, 16)]
    px, tabs, medidas = lisas()
    tab = [0] * 64
    for k, (letra, _, _) in enumerate(ACENTUADAS):
        b = letra.encode()
        assert b[0] == 0xC3
        tab[b[1] - 0x80] = 95 + k
    s = "// Feito por fonte.py; não edite aqui.\n"
    s += f"#define FONTE_W {LARG}\n#define FONTE_H {ALT}\n#define FONTE_CEL_H {CEL_H}\n"
    s += f"#define ICONE_H {ICONE_H}\n#define ICONES {len(icones)}\n"
    # em octal com três algarismos, para poder encostar em qualquer letra
    for i, n in enumerate(nomes):
        s += f'#define B_{n} "\\{i + 1:03o}"\n'

    def vetor(tipo, nome, v, f="{}"):
        c = ", ".join(f.format(x) for x in v)
        return f"static const {tipo} {nome}[] = {{ {c} }};\n"
    s += vetor("uint8_t", "_letra_w", [g[2] for g in glifos])
    s += vetor("uint8_t", "_acentuada", tab)
    s += "static const uint8_t _icone[][3] = { " + ", ".join("{%d, %d, %d}" % i for i in icones) + " };\n"
    s += vetor("uint32_t", "_fonte_pal", [pal[i] | pal[i + 1] << 16 for i in range(0, 16, 2)], "0x{:08x}")
    s += vetor("uint32_t", "_fonte_px", palavras, "0x{:x}")
    s += f"#define FUNDO_R {FUNDO_COR[0]}\n#define FUNDO_G {FUNDO_COR[1]}\n#define FUNDO_B {FUNDO_COR[2]}\n"
    s += "static const uint8_t _lisa_alt[][2] = { " + ", ".join("{%d, %d}" % m for m in medidas) + " };\n"
    s += "static const uint8_t _lisa[][%d][4] = {\n" % len(tabs[0])
    s += "".join("{ " + ", ".join("{%d, %d, %d, %d}" % g for g in tab) + " },\n" for tab in tabs) + "};\n"
    for n, p in (("_clara_pal", clara), ("_escura_pal", escura)):
        s += vetor("uint32_t", n, [p[i] | p[i + 1] << 16 for i in range(0, 16, 2)], "0x{:08x}")
    s += "#define LOGO_LADO 40\n" + vetor("uint32_t", "_logo_px", palavras_de(logo()), "0x{:x}")
    s += vetor("uint32_t", "_lisa_px", palavras_de(px), "0x{:x}")
    destino.write_text(s)
    return t


if __name__ == "__main__":  # com um argumento, grava também a imagem para conferir
    import sys
    t = gerar(Path(__file__).resolve().parent.parent / "src/fonte.h")
    if len(sys.argv) > 1:
        with open(sys.argv[1], "wb") as f:
            f.write(b"P6 %d %d 255\n" % (LARG, ALT))
            for l in t.p:
                for c in l:
                    f.write(bytes(v * 8 for v in CORES[c]) if c else bytes((40, 40, 110)))
