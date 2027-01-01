#!/usr/bin/env python3
"""Desenha as opções de visual do menu em 320x240, só com o que o PS1 consegue fazer:
15 bits de cor, capas de 80x84 (ou menores) e letras em pontos."""
import subprocess, sys
from functools import lru_cache
from pathlib import Path
import numpy as np
AQUI = Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI.parent.parent / "ferramentas"))
import fonte

def roda(args, ent=None):
    return subprocess.run(args, input=ent, stdout=subprocess.PIPE, check=True).stdout

def svg(w, h, corpo):
    s = f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">{corpo}</svg>'
    d = roda(["magick", "-background", "none", "svg:-", "-depth", "8", "rgba:-"], s.encode())
    return np.frombuffer(d, np.uint8).reshape(h, w, 4).astype(float)

def cor(c):
    return np.array([int(c[i:i + 2], 16) for i in (1, 3, 5)], float)

LIB = "/usr/share/fonts/liberation/LiberationSans-%s.ttf"
@lru_cache(None)
def mascara(t, fam, tam, liso):
    """Texto vira máscara; liso=False dá letra em pontos, sem suavizar."""
    if fam in ("p", "pb"):
        tab = {a: (b, c) for a, b, c in fonte.ACENTUADAS}
        pts, x = set(), 0
        for c in t:
            g, w = fonte.pontos_letra(*tab.get(c, (c,)))
            if fam == "pb":
                if c in "mwMW" and tam != 8:  # senão os vãos somem
                    g = {(a + a // 2, b) for a, b in g}; w += 2
                corte = (0 if c.isupper() else 2) if c in tab else -9  # o acento fica fino
                g = g | {(a + 1, b) for a, b in g if b >= corte}; w += 1
            dx = (8 - w) // 2 if tam == 8 else 0
            pts |= {(x + a + dx, b + 2) for a, b in g}
            x += 8 if tam == 8 else w + 1
        m = np.zeros((11, x + 2))
        for a, b in pts: m[b, a] = 1
        return m
    d = roda(["magick", "-background", "black", "-fill", "white", "-font", fam, "-pointsize", str(tam)]
             + ([] if liso else ["+antialias"]) + ["label:" + t.replace("%", "%%"), "-depth", "8", "pgm:-"])
    p = d.split(b"\n", 3)
    w, h = map(int, p[1].split())
    return np.frombuffer(p[3], np.uint8).reshape(h, w) / 255

class Tela:
    def __init__(s, fundo="#000000"):
        s.p = np.zeros((240, 320, 3)); s.p[:] = cor(fundo)
    def por(s, img, x, y, op=1.0, mult=1.0):
        h, w = img.shape[:2]
        x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + w, 320), min(y + h, 240)
        if x1 <= x0 or y1 <= y0: return
        r = img[y0 - y:y1 - y, x0 - x:x1 - x]
        a = (r[..., 3:] / 255 if r.shape[2] == 4 else 1) * op
        s.p[y0:y1, x0:x1] = s.p[y0:y1, x0:x1] * (1 - a) + r[..., :3] * mult * a
    def svg(s, corpo): s.por(svg(320, 240, corpo), 0, 0)
    def caixa(s, x, y, w, h, c, op=1.0):
        r = s.p[y:y + h, x:x + w]; r[:] = r * (1 - op) + cor(c) * op
    def texto(s, x, y, t, c, fam="p", tam=0, liso=False, al="e", sombra=None, max_w=None):
        m = mascara(t, fam, tam, liso)
        while max_w and m.shape[1] > max_w:
            t = t.rstrip("…")[:-1].rstrip(); m = mascara(t + "..", fam, tam, liso)
        w = m.shape[1]
        x -= {"e": 0, "m": w // 2, "d": w}[al]
        for dx, k in ((1, sombra), (0, c)):
            if k is None: continue
            k = k if isinstance(k, np.ndarray) else cor(k)
            img = np.zeros((*m.shape, 4)); img[..., :3] = k; img[..., 3] = m * 255
            s.por(img, x + dx, y + dx)
        return x + w
    def gravar(s, nome):
        b = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - .47
        d = np.tile(b, (60, 80))[..., None]
        q = np.clip(np.floor(s.p / 255 * 31 + .5 + d * .6), 0, 31)
        q = (q * 255 / 31).astype(np.uint8).repeat(4, 0).repeat(4, 1)
        roda(["magick", "-size", "1280x960", "-depth", "8", "rgb:-", str(AQUI / nome)], q.tobytes())

CORB = {"T": "#3fd9a0", "O": "#ff5a50", "X": "#7fa4ff", "Q": "#f08cd8"}
DES = {"T": "TRIANGULO", "O": "BOLA", "X": "XIS", "Q": "QUADRADO"}
def botao(t, x, y, b, disco="#23232e", borda=None):
    if b in DES:
        for j in range(13):
            for i in range(13):
                d = (i - 6) ** 2 + (j - 6) ** 2
                if d <= 42: t.p[y + j, x + i] = cor(borda if borda and d > 30 else disco)
        for j, l in enumerate(fonte.SIMBOLOS[DES[b]][1].split()):
            for i, c in enumerate(l):
                if c == "#": t.p[y + (2 if b == "T" else 3) + j, x + 3 + i] = cor(CORB[b])
        return x + 13
    w = mascara(b, "p", 0, False).shape[1] + 5
    t.caixa(x + 1, y + 1, w - 2, 11, "#c9c9d2"); t.caixa(x, y + 2, w, 9, "#c9c9d2")
    t.caixa(x + 1, y + 11, w - 2, 1, "#77778a")
    t.texto(x + 3, y + 1, b, "#15151f")
    return x + w
def botoes(t, x, y, itens, c, al="e", fam="p", tam=0, vao=10, **k):
    def larg():
        return sum((13 if b in DES else mascara(b, "p", 0, False).shape[1] + 5) + 4
                   + mascara(r, fam, tam, False).shape[1] + vao for b, r in itens) - vao
    x -= {"e": 0, "m": larg() // 2, "d": larg()}[al]
    for b, r in itens:
        x = botao(t, x, y, b, **k) + 4
        x = t.texto(x, y + (1 if fam in ("p", "pb") else 0), r, c, fam, tam) + vao
PADRAO = [("X", "Abrir"), ("START", "Jogar"), ("Q", "Buscar"), ("T", "Opções")]

def lin(i, *cs):
    n = len(cs) - 1
    return (f'<linearGradient id="{i}" x1="0" y1="0" x2="0" y2="1">'
            + "".join(f'<stop offset="{k / n}" stop-color="{c}"/>' for k, c in enumerate(cs)) + "</linearGradient>")
def capa_svg(nome, a, b, arte, ct="#fff"):
    ls = nome.upper().split("|")
    tx = "".join(f'<text x="40" y="{13 + 10 * i}" font-family="Liberation Sans" font-weight="bold" font-style="italic" '
                 f'font-size="11" text-anchor="middle" fill="{ct}" stroke="#000" stroke-width="2" paint-order="stroke">{l}</text>'
                 for i, l in enumerate(ls))
    return svg(80, 84, lin("f", a, b) + f'<rect width="80" height="84" fill="url(#f)"/>{arte}{tx}')
R = '<path d="M0 84 L32 50 H48 L80 84Z" fill="#33333d"/><path d="M39 52h2l1 8h-4zM37 66h6l2 18h-10z" fill="#ffe066"/>'
JOGOS = [  # nomes e capas inventados
 ("Aurora Racing 2", "USA", 1, ("Aurora|Racing", "#3a1670", "#ff8a3c", '<circle cx="40" cy="46" r="15" fill="#ffe28a"/><rect y="50" width="80" height="34" fill="#4a1f4f"/>' + R + '<path d="M14 72l5-9h16l6 9v6H14z" fill="#e8262c"/><path d="M20 70l3-5h10l3 5z" fill="#bfe6ff"/>')),
 ("Battle Orbit", "USA", 1, ("Battle|Orbit", "#02030f", "#1b2c6b", '<circle cx="58" cy="62" r="26" fill="#3d7fd6"/><circle cx="50" cy="55" r="26" fill="#02030f" opacity=".35"/><path d="M8 62l34-20-16 27-6-6z" fill="#dfe6f2"/><path d="M8 62l12 1-6 8z" fill="#ff6a2a"/><path d="M12 36h1M66 30h1M30 32h1M72 42h1" stroke="#fff" stroke-width="2"/>')),
 ("Castelo das Sombras", "Europe", 2, ("Castelo", "#12040f", "#8a1c2e", '<circle cx="57" cy="34" r="11" fill="#ffd9b0"/><path d="M8 84V48h6v-8h6v8h8V34l6-9 6 9v14h8v-8h6v8h6v36z" fill="#16060f"/><path d="M33 40h3v6h-3zM17 56h3v6h-3zM52 56h3v6h-3z" fill="#ffc43d"/>')),
 ("Crystal Valley", "USA", 1, ("Crystal|Valley", "#0f5f74", "#9fe7c9", '<path d="M0 84V60l18-18 16 20 20-26 26 30v18z" fill="#1c7a5a"/><path d="M40 78L28 56l12-20 12 20z" fill="#e5fbff"/><path d="M40 36v42L52 56z" fill="#79c9ee"/>')),
 ("Dino Rush", "Japan", 1, ("Dino|Rush", "#ffcf3f", "#f0662b", '<path d="M14 80c-4-20 10-24 18-28l4-14h18l8 8-4 6-12 2 2 8c6 8 4 14 2 18z" fill="#1f8a4c"/><circle cx="50" cy="43" r="2.5" fill="#fff"/><path d="M48 52l3 4 3-4z" fill="#fff"/>')),
 ("Esquadrão Delta - Missão Final", "USA", 2, ("Esquadrão|Delta", "#33402a", "#a8a468", '<path d="M40 30L8 78h64z" fill="#22301f"/><path d="M40 40L20 72h40z" fill="#d9c64b"/><path d="M40 52L31 68h18z" fill="#22301f"/>')),
 ("Fantasia Eterna", "USA", 3, ("Fantasia|Eterna", "#e8ecf8", "#8fa4e0", '<path d="M39 30h3l2 36h-7z" fill="#556"/><path d="M28 62h25v4H28zM37 66h7v12h-7z" fill="#a33a5b"/><circle cx="40" cy="50" r="22" fill="none" stroke="#3b56b8" stroke-width="2"/>')),
 ("Galaxy Pinball", "Japan", 1, ("Galaxy|Pinball", "#4b0c6e", "#d02a8c", '<circle cx="24" cy="46" r="9" fill="#39e0d0"/><circle cx="56" cy="50" r="9" fill="#ffd23f"/><circle cx="40" cy="64" r="6" fill="#f4f4ff"/><path d="M14 70l20 9M66 70l-20 9" stroke="#fff" stroke-width="4"/>')),
 ("Hoverboard Street", "Europe", 1, ("Hover|Street", "#0c8f9c", "#f4e04d", '<path d="M0 84V46h14v-8h14v20h10V42h16v14h12V36h14v48z" fill="#174a63"/><path d="M14 72l52-8 3 5-52 9z" fill="#ff4f7b"/>')),
 ("Ilha Perdida", "USA", 1, ("Ilha|Perdida", "#3fb4f0", "#d8f4ff", '<rect y="62" width="80" height="22" fill="#1670b8"/><path d="M10 68c12-14 46-14 60 0z" fill="#f2d48a"/><path d="M40 60c2-12 0-20-3-26" stroke="#7a4a22" stroke-width="4" fill="none"/><path d="M37 35c-12-7-20 0-21 7 7-5 14-5 21-7 12-8 20 0 22 6-8-4-15-4-22-6z" fill="#1f9a4a"/>')),
 ("Jet Thunder 97", "USA", 1, ("Jet|Thunder", "#2a3648", "#8fa3ba", '<path d="M40 34l5 22 25 14v5l-25-5-2 9h-6l-2-9-25 5v-5l25-14z" fill="#e6ebf2"/><path d="M60 30l-8 12h6l-5 10 13-14h-6z" fill="#ffe14a"/>')),
 ("Kart Maluco", "USA", 1, ("Kart|Maluco", "#45b649", "#dce35b", R + '<circle cx="24" cy="74" r="6" fill="#111"/><circle cx="54" cy="74" r="6" fill="#111"/><path d="M16 70l4-10h34l8 10z" fill="#2456d6"/><circle cx="38" cy="54" r="7" fill="#ffcf9e"/>')),
 ("Lendas do Ringue", "Europe", 1, ("Lendas|do Ringue", "#7a0f12", "#1a0506", '<path d="M0 50h80M0 62h80M0 74h80" stroke="#eee" stroke-width="2"/><path d="M26 76c-6-18 2-30 14-30s18 10 14 30z" fill="#e33"/><path d="M28 76h24v6H28z" fill="#fff"/>')),
]
CAPAS = [capa_svg(*j[3]) for j in JOGOS]
def capa(i, w=80, h=84):
    c = CAPAS[i % len(CAPAS)]
    return c[np.arange(h) * 84 // h][:, np.arange(w) * 80 // w]
def discos(n): return f"{n} disco" + "s" * (n > 1)
NEGRITO, NORMAL = LIB % "Bold", LIB % "Regular"

def vitrine():
    t = Tela(); S = 4
    a, b = cor("#ff8a3c"), cor("#3a1670")
    t.svg(lin("g", "#1a0a33", "#5b2452", "#a3503f", "#3a1a38", "#120818") + '<rect width="320" height="240" fill="url(#g)"/>')
    def pos(i, x, w, h, m):
        y = 122 - h
        c = capa(i, w, h); t.por(c, x, y, mult=m)
        for k in range(22): t.por(c[h - 1 - k:h - k], x, 124 + k, op=.34 * (1 - k / 22), mult=m)
    pos(-2, 2, 52, 55, .5); pos(2, 266, 52, 55, .5)
    pos(-1, 48, 64, 67, .75); pos(1, 208, 64, 67, .75)
    t.caixa(117, 35, 86, 90, "#ffffff"); pos(0, 120, 80, 84, 1)
    t.texto(14, 12, "PSIO", "#ffffff", NEGRITO, 13, True); t.texto(306, 14, "1 / 80", "#e8cfd8", al="d")
    t.texto(160, 148, "Aurora Racing 2", "#ffffff", NEGRITO, 21, True, "m")
    t.texto(160, 176, "USA  ·  1 disco".replace("·", "-"), "#f0c9b8", al="m")
    botoes(t, 160, 211, PADRAO, "#ffffff", "m")
    t.gravar("1-vitrine.png")

def noite():
    t = Tela("#0c1018")
    t.texto(16, 11, "Jogos", "#ffffff", NEGRITO, 19, True); t.texto(304, 18, "3 / 80", "#7d8aa5", al="d")
    for i, j in enumerate(JOGOS[:11]):
        y = 42 + i * 14
        if i == 2:
            t.svg(f'<rect x="10" y="{y}" width="196" height="15" rx="4" fill="#ffb638"/>')
        t.texto(17, y + 1, j[0], "#171006" if i == 2 else "#c6cede", NEGRITO if i == 2 else NORMAL, 11, True, max_w=182)
    t.por(capa(2), 222, 43)
    t.texto(222, 133, "Castelo das", "#ffffff", NEGRITO, 11, True); t.texto(222, 145, "Sombras", "#ffffff", NEGRITO, 11, True)
    t.texto(222, 162, "Europe", "#7d8aa5"); t.texto(222, 173, "2 discos", "#7d8aa5")
    t.caixa(210, 42, 2, 154, "#1c2333"); t.caixa(210, 42, 2, 24, "#56627d")
    t.caixa(0, 205, 320, 35, "#141a26")
    botoes(t, 16, 212, PADRAO, "#dfe5f0", disco="#05070c")
    t.gravar("2-noite.png")

def grade():
    t = Tela("#1d3b3a")
    for y in range(0, 240, 2): t.p[y] *= .94
    t.texto(17, 9, "Todos os jogos", "#f4efdc", NEGRITO, 13, True); t.texto(303, 11, "6 / 80", "#9fc2b6", al="d")
    for i in range(8):
        x, y = 17 + i % 4 * 74, 32 + i // 4 * 74
        if i != 5:
            t.caixa(x + 2, y + 2, 64, 67, "#0f2221"); t.por(capa(i, 64, 67), x, y, mult=.86)
    x, y = 17 + 74 - 8, 32 + 74 - 9
    t.caixa(x - 1, y - 1, 88, 92, "#0f2221"); t.caixa(x - 4, y - 4, 88, 92, "#ffd34d"); t.por(capa(5), x, y)
    t.caixa(0, 187, 320, 53, "#f4efdc")
    t.texto(17, 189, JOGOS[5][0], "#1a2b2a", NEGRITO, 12, True)
    t.texto(303, 193, "USA - 2 discos", "#5b6f68", al="d")
    botoes(t, 17, 212, PADRAO, "#1a2b2a", disco="#1a2b2a")
    t.gravar("3-grade.png")

def fliperama():
    t = Tela("#000000"); r = np.random.default_rng(4)
    for _ in range(90):
        t.p[r.integers(240), r.integers(320)] = cor(["#30406a", "#6a7ab0", "#ffffff"][r.integers(3)])
    m = mascara("PSIO", "pb", 0, False)[2:9, :-1].repeat(3, 0).repeat(3, 1); h, w = m.shape
    for d, c in ((3, "#7a1030"), (0, None)):
        img = np.zeros((h, w, 4)); img[..., 3] = m * 255
        for y in range(h):
            img[y, :, :3] = cor(c) if c else cor(["#fff27a", "#ffc62e", "#ff8a1e", "#ff4a2a"][y * 4 // h])
        t.por(img, 160 - w // 2 + d, 12 + d)
    t.texto(160, 40, "ESCOLHA SEU JOGO", "#39e6ff", "pb", 8, al="m")
    cs = ["#ff5ab4", "#ffb02e", "#fff25a", "#62f07a", "#4fd8ff", "#a78cff"]
    for i, j in enumerate(JOGOS[:10]):
        y = 58 + i * 14
        if i == 4:
            t.caixa(12, y - 1, 200, 13, "#ffffff"); k = "#000000"
        else: k = cs[i % 6]
        t.texto(16, y, f"{i + 1:02d}", k, "pb", 8); t.texto(42, y, j[0].upper(), k, "pb", 0, max_w=166)
    t.caixa(219, 58, 90, 94, "#ff5ab4"); t.caixa(221, 60, 86, 90, "#000000"); t.por(capa(4), 224, 63)
    t.texto(264, 158, "DISCOS 1", "#ffffff", "pb", 8, al="m"); t.texto(264, 172, "JAPAN", "#62f07a", "pb", 8, al="m")
    t.texto(264, 186, "05/80", "#fff25a", "pb", 8, al="m")
    botoes(t, 160, 211, [(b, r.upper()) for b, r in PADRAO], "#ffffff", "m", disco="#1b1b2c", borda="#6a7ab0")
    t.gravar("4-fliperama.png")

def revista():
    t = Tela("#f3ead6")
    t.svg('<path d="M206 0H320V240H150z" fill="#ef5b2f"/><circle cx="312" cy="222" r="46" fill="#17827c"/>'
          '<path d="M290 14l24 0-12 20z" fill="#f7c52d"/>'
          '<g transform="rotate(5 258 92)"><rect x="214" y="48" width="92" height="96" fill="#8e2f14"/></g>')
    # capa girada: o PS1 gira a figura sem suavizar
    c, a = capa(8), np.radians(5); M = np.full((96, 92, 4), 255.); M[6:90, 6:86] = c
    for y in range(30, 160):
        for x in range(195, 318):
            dx, dy = x - 255, y - 89
            u, v = int(dx * np.cos(a) + dy * np.sin(a) + 46), int(-dx * np.sin(a) + dy * np.cos(a) + 48)
            if 0 <= u < 92 and 0 <= v < 96: t.p[y, x] = M[v, u, :3]
    t.texto(14, 6, "PSIO", "#1b1a1f", NEGRITO, 27, True); t.texto(86, 20, "80 jogos", "#ef5b2f", NEGRITO, 11, True)
    t.caixa(14, 38, 176, 3, "#1b1a1f")
    for i, j in enumerate(JOGOS[2:13]):
        y = 46 + i * 14
        if i == 6: t.caixa(0, y, 190, 15, "#1b1a1f")
        t.texto(14, y + 1, j[0], "#ffffff" if i == 6 else "#35323a", NEGRITO if i == 6 else NORMAL, 11, True,
                max_w=172 - max(0, i * 4 - 24))
    t.texto(306, 156, "Europe", "#ffffff", NEGRITO, 11, True, al="d"); t.texto(306, 169, "1 disco", "#ffffff", NEGRITO, 11, True, al="d")
    t.caixa(0, 207, 320, 33, "#1b1a1f")
    botoes(t, 14, 212, PADRAO, "#ffffff", disco="#3a3842")
    t.gravar("5-revista.png")

def rpg():
    t = Tela("#000000")
    def jan(x, y, w, h):
        t.svg(lin("g", "#3348b8", "#0a1050") + f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="5" fill="#50566e"/>'
              f'<rect x="{x + 1}" y="{y + 1}" width="{w - 2}" height="{h - 2}" rx="4" fill="#f4f6ff"/>'
              f'<rect x="{x + 3}" y="{y + 3}" width="{w - 6}" height="{h - 6}" rx="2" fill="url(#g)"/>')
    k = dict(fam="pb", sombra="#050826")
    jan(8, 10, 202, 26); t.texto(20, 17, "Escolha um jogo", "#ffffff", **k)
    jan(212, 10, 100, 26); t.texto(262, 17, "7 / 80", "#ffffff", al="m", **k)
    jan(8, 38, 202, 160); jan(212, 38, 100, 104); t.por(capa(6), 222, 48)
    jan(212, 144, 100, 54)
    t.texto(222, 152, "Região", "#8fd0ff", **k); t.texto(302, 152, "USA", "#ffffff", al="d", **k)
    t.texto(222, 165, "Discos", "#8fd0ff", **k); t.texto(302, 165, "3", "#ffffff", al="d", **k)
    t.texto(222, 178, "Capa", "#8fd0ff", **k); t.texto(302, 178, "Sim", "#ffffff", al="d", **k)
    for i, j in enumerate(JOGOS[:11]):
        t.texto(36, 45 + i * 13, j[0], "#ffe36a" if i == 6 else "#ffffff", max_w=166, **k)
    mao = "..kkkkkk........ .kwwwwwkkkkkkk.. kwwwwwwwwwwwwwk. kwwwwwwwwwwwwwk. kwwwwwwwkkkkkk.. kwwwwwwwwk...... kwwwwwwwk....... .kwwwwwwk....... ..kkkkkk........"
    for y, l in enumerate(mao.split()):
        for x, c in enumerate(l):
            if c != ".": t.p[46 + 6 * 13 + y, 17 + x] = cor("#ffffff" if c == "w" else "#101018")
    jan(8, 200, 304, 30)
    botoes(t, 160, 208, PADRAO, "#ffffff", "m", fam="pb", vao=8, disco="#0a0d30", borda="#c8d0ff")
    t.gravar("6-rpg.png")

if __name__ == "__main__":
    for f in (vitrine, noite, grade, fliperama, revista, rpg): f()
    NS = ["1  Vitrine", "2  Noite", "3  Grade", "4  Fliperama", "5  Revista", "6  RPG"]
    a = []
    for n, p in zip(NS, sorted(AQUI.glob("[1-6]-*.png"))):
        a += ["(", str(p), "-filter", "point", "-resize", "640x480", "-background", "#26262b", "-gravity", "north", "-splice", "0x44", "-bordercolor", "#26262b", "-border", "10x6",
              "-font", NEGRITO, "-pointsize", "26", "-fill", "white", "-annotate", "+0+12", n, ")"]
    linhas = []
    for k in range(0, 6, 2):
        m = len(a) // 6
        linhas += ["(", *a[k * m:(k + 2) * m], "+append", ")"]
    roda(["magick", *linhas, "-append", str(AQUI / "todas.png")])
