#!/usr/bin/env python3
"""Transforma a Liberation Sans em pontos e grava letras.txt (só é preciso ao trocar de letra ou tamanho).

Precisa do ImageMagick e da fonte, de licença livre (SIL OFL 1.1). Cada linha de letras.txt é
"fonte código avanço pontos": um algarismo por ponto, de 0 (nada) a f (cheio), e "/" entre linhas.
"""
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

AQUI = Path(__file__).resolve().parent
TTF = "/usr/share/fonts/liberation/LiberationSans-%s.ttf"
FONTES = [("LISA", "Regular", 11), ("NEGRITA", "Bold", 11), ("GRANDE", "Bold", 19)]
LETRAS = "".join(map(chr, range(33, 127))) + "áàâãéêíóôõúüçñÁÀÂÃÉÊÍÓÔÕÚÜÇÑ"


def label(ttf, tam, t):
    t = t.replace("\\", "\\\\").replace("%", "%%")
    d = subprocess.run(["magick", "-background", "black", "-fill", "white", "-font", ttf, "-pointsize", str(tam),
                        "label:" + ("\\@" + t[1:] if t[0] == "@" else t), "-depth", "8", "pgm:-"],
                       stdout=subprocess.PIPE, check=True).stdout
    _, wh, _, p = d.split(b"\n", 3)
    w, h = map(int, wh.split())
    return w, h, p


def glifo(a):
    nome, ttf, tam, c = a
    w, h, p = label(ttf, tam, c)
    largos = label(ttf, tam, "H" + c * 40 + "H")[0] - label(ttf, tam, "HH")[0]
    linhas = ["".join("%x" % min(15, (p[y * w + x] + 8) // 17) for x in range(w)) for y in range(h)]
    return nome, c, round(largos / 40), linhas


if __name__ == "__main__":
    s = ""
    for nome, estilo, tam in FONTES:
        with ThreadPoolExecutor() as e:
            g = list(e.map(glifo, [(nome, TTF % estilo, tam, c) for c in LETRAS]))
        usadas = [y for y in range(len(g[0][3])) if any(x[3][y].strip("0") for x in g)]
        y0, y1 = usadas[0], usadas[-1] + 1
        topo = next(y for y, l in enumerate(next(x[3] for x in g if x[1] == "H")) if max(l) >= "8")
        s += f"{nome} altura {y1 - y0} {topo - y0}\n"  # topo: linha onde começam as maiúsculas
        for _, c, av, ls in g:
            ls = ls[y0:y1]
            w = max((len(l.rstrip("0")) for l in ls), default=0)
            s += f"{nome} {ord(c)} {av} {'/'.join(l[:w] for l in ls)}\n"
        print(nome, y1 - y0, topo - y0, sum(max(len(x.split()[3].split('/')[0]), 1) for x in s.splitlines() if x.startswith(nome + ' ') and 'altura' not in x))
    (AQUI / "letras.txt").write_text(s)
