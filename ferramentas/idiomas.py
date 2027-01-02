#!/usr/bin/env python3
"""Monta src/idiomas.h com os textos do menu em inglês, espanhol e japonês (idiomas.txt).

gerar.py chama este arquivo sozinho. Para tudo se faltar uma tradução, se sobrar uma, se os %d ou os
botões não forem os mesmos do português, ou se faltar o desenho de uma letra japonesa (letras-ja.txt).
"""
import re
import sys
from pathlib import Path

AQUI = Path(__file__).resolve().parent
NOMES = ["Português", "English", "Español", "日本語"]  # na ordem de _op.idioma
LADO, GRANDE = 12, 18  # letra japonesa; a grande é só para os títulos
ESTREITAS = "、。"     # ocupam meia letra
PEDACO = r'(?:B_[A-Z0-9_]+|"(?:[^"\\]|\\.)*")'
MARCA = re.compile(r'\b(?:T|N_)\(((?:' + PEDACO + r'\s*)+)\)')


def chave(m) -> str:
    return "".join("{%s}" % p[2:] if p[0] == "B" else p[1:-1] for p in re.findall(PEDACO, m[1]))


def ler() -> dict:
    t = {}
    blocos = re.split(r"\n\n+", "\n".join(
        l for l in (AQUI / "idiomas.txt").read_text().split("\n") if not l.startswith("#")).strip("\n"))
    for b in blocos:
        l = b.split("\n")
        if len(l) != 4 or l[0] in t:
            sys.exit(f"idiomas.txt: bloco errado ou repetido: {l[0]!r}")
        t[l[0]] = l[1:]
    return t


def conferir(textos: dict, fontes: list):
    codigo = "\n".join(f.read_text() for f in fontes)
    usados = {chave(m) for m in MARCA.finditer(codigo)}
    for falta in sorted(usados - set(textos)):
        print("sem tradução:", falta, file=sys.stderr)
    for sobra in sorted(set(textos) - usados):
        print("tradução sem uso:", sobra, file=sys.stderr)
    erro = usados != set(textos)
    for pt, outros in textos.items():
        for o in outros:
            if re.findall(r"%[^ ]?\d*[dsXu]|%%", pt) != re.findall(r"%[^ ]?\d*[dsXu]|%%", o) or \
                    sorted(re.findall(r"{\w+}", pt)) != sorted(re.findall(r"{\w+}", o)):
                print("os %d ou os botões mudaram:", o, file=sys.stderr)
                erro = True
    if erro:
        sys.exit("arrume ferramentas/idiomas.txt")
    titulos = set()
    for trecho in re.findall(r"\b(?:cabecalho\([^;]*;|teclado\(T\([^)]*\))", codigo):
        titulos |= {chave(m) for m in MARCA.finditer(trecho)}
    return titulos


def japonesas(textos: dict, titulos: set):
    """As letras na ordem dos números: estreitas, as dos títulos e o resto. Devolve também quantas têm desenho grande."""
    fora = lambda s: {c for c in s if ord(c) > 0x2FFF}
    grandes = ESTREITAS + "".join(sorted(fora("".join(textos[t][2] for t in titulos)) - set(ESTREITAS)))
    resto = fora(NOMES[3] + "".join(t[2] for t in textos.values())) - set(grandes)
    return grandes + "".join(sorted(resto)), len(grandes)


def gerar(destino: Path, fontes: list):
    textos = ler()
    titulos = conferir(textos, fontes)
    letras, grandes = japonesas(textos, titulos)
    desenho = {}
    for l in (AQUI / "letras-ja.txt").read_text().splitlines() if (AQUI / "letras-ja.txt").exists() else []:
        lado, c, g = l.split()
        desenho[int(lado), c] = g.split("/")
    linha, linha_g = 256 // LADO, 256 // GRANDE
    alto = (grandes + linha_g - 1) // linha_g * GRANDE
    px = [[0] * 256 for _ in range(256)]
    for n, c in enumerate(letras):
        for lado, por, v0 in ((LADO, linha, alto), (GRANDE, linha_g, 0)):
            if lado == GRANDE and (n >= grandes or c in ESTREITAS):
                continue
            if (lado, c) not in desenho:
                sys.exit(f"falta o desenho de {c!r}: rode ferramentas/rasterizar.py --ja")
            u, v = n % por * lado, v0 + n // por * lado
            if v + lado > 256:
                sys.exit("as letras japonesas não cabem na textura")
            for y, l in enumerate(desenho[lado, c]):
                for x, k in enumerate(l):
                    px[v + y][u + x] = int(k, 16)

    def c_texto(t: str) -> str:
        s = ""
        for p in re.split(r"({\w+})", t):
            if re.fullmatch(r"{\w+}", p):
                s += f'" B_{p[1:-1]} "'
                continue
            for c in p:
                n = letras.find(c)
                s += "\\%03o\\%03o" % (0xE0 | n >> 6, 0x80 | n & 63) if n >= 0 else "÷" if c == "¿" else c
        return f'"{s}"'.replace('"" ', "").replace(' ""', "")

    def soma(t: str) -> int:
        h = 2166136261
        b = re.sub(r"{(\w+)}", lambda m: chr(botoes.index(m[1]) + 1), t).replace('\\"', '"').encode()
        for x in b:
            h = (h ^ x) * 16777619 & 0xFFFFFFFF
        return h

    botoes = re.findall(r"#define B_(\w+)", (destino.parent / "fonte.h").read_text())
    ordem = sorted(textos, key=soma)
    assert len({soma(t) for t in ordem}) == len(ordem)
    s = "// Feito por idiomas.py; não edite aqui.\n"
    s += "enum { PORTUGUES, INGLES, ESPANHOL, JAPONES, IDIOMAS };\n"
    s += f"#define TEXTOS {len(ordem)}\n#define JA_LADO {LADO}\n#define JA_LINHA {linha}\n#define JA_GRANDE {GRANDE}\n"
    s += f"#define JA_GRANDES_LINHA {linha_g}\n#define JA_GRANDES {grandes}\n#define JA_ESTREITAS {len(ESTREITAS)}\n#define JA_V {alto}\n"
    s += "static const char *const _idiomas[] = { " + ", ".join(map(c_texto, NOMES)) + " };\n"
    s += "static const uint32_t _textos_soma[] = { " + ", ".join("0x%08x" % soma(t) for t in ordem) + " };\n"
    s += "static const char *const _textos[][3] = {\n" + "".join(
        "{ " + ", ".join(map(c_texto, textos[t])) + " },\n" for t in ordem) + "};\n"
    s += "static const uint32_t _ja_px[] = { " + ", ".join(
        "0x%x" % sum(l[x + k] << 4 * k for k in range(8)) for l in px for x in range(0, 256, 8)) + " };\n"
    destino.write_text(s)
    return len(letras), grandes


if __name__ == "__main__":
    src = AQUI.parent / "src"
    print("letras japonesas: %d, grandes: %d" % gerar(src / "idiomas.h", [src / "main.c", src / "controle.c"]))
