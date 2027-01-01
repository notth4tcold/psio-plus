#!/usr/bin/env python3
"""Atualiza as capas do cartão SD do PSIO. Rode sempre que puser um jogo novo.

Uso: capas.py                      procura o cartão sozinho
     capas.py /caminho/do/cartao   se houver mais de um

O que faz:
- jogo sem capa que tenha uma imagem PNG ou JPG na pasta: cria o cover.bmp dela
  (80x84, 24 bits), se o ImageMagick estiver instalado;
- junta as capas de todos os jogos na pasta CAPAS do cartão, de onde o menu as
  lê em blocos, bem mais rápido;
- mostra o que entrou, o que saiu e quais jogos estão sem capa.

Só cria esses arquivos; não altera nem apaga jogos, capas ou imagens. Sem este
script o menu também funciona: lê as capas das pastas, mais devagar.
"""
import os
import re
import shutil
import string
import struct
import subprocess
import sys
from collections import Counter
from pathlib import Path

LARG, ALT = 80, 84
SLOT = 7 * 2048          # uma capa de 80x84 em 15 bits e a etiqueta
POR_ARQUIVO = 17         # 119 setores: dentro do limite do papel de parede original
MAXIMO = 62 * POR_ARQUIVO  # o menu lista até 64 arquivos na pasta
JOGO = {".bin", ".iso", ".img"}


def soma(nome: str) -> int:
    """Igual a nome_soma() de main.c."""
    h = 2166136261
    for c in re.sub("[^a-z0-9]", "", re.sub("[A-Z]", lambda m: m[0].lower(), nome)):
        h = (h ^ ord(c)) * 16777619 & 0xFFFFFFFF
    return h


def converter(d: bytes) -> tuple:
    if len(d) < 54 or d[:2] != b"BM" or d[28] != 24 or d[30]:
        raise ValueError("não é BMP de 24 bits sem compressão")
    ini, = struct.unpack_from("<I", d, 10)
    w, h = struct.unpack_from("<ii", d, 18)
    passo = w * 3 + 3 & ~3
    if not (0 < w <= 128 and 0 < h <= 128) or ini + passo * h > len(d):
        raise ValueError(f"tamanho {w}x{h} não aceito (até 128x128) ou arquivo cortado")
    if w > LARG or h > ALT:
        raise ValueError(f"{w}x{h} é maior que 80x84; o menu lê esta da pasta")
    lw = w + 1 & ~1
    px = bytearray()
    for y in range(h):
        o = ini + (h - 1 - y) * passo
        linha = [0x8000 | d[i] >> 3 << 10 | d[i + 1] >> 3 << 5 | d[i + 2] >> 3 for i in range(o, o + w * 3, 3)]
        px += struct.pack(f"<{lw}H", *linha, *[0] * (lw - w))
    return w, h, bytes(px)


def gravar(raiz: Path, n: int, dados: bytes):
    tmp = raiz / "CAPAS.TMP"
    with tmp.open("wb") as f:
        f.write(dados)
        f.flush()
        os.fsync(f.fileno())
    tmp.replace(raiz / f"CAPAS{n:02d}.DAT")


def achar_cartao() -> Path:
    if sys.platform == "win32":
        lugares = [Path(f"{x}:/") for x in string.ascii_uppercase[3:]]
    else:
        lugares = [p for b in ("/run/media/*/*", "/media/*/*", "/media/*", "/mnt/*", "/Volumes/*")
                   for p in Path("/").glob(b[1:])]
    achados = []
    for p in lugares:
        try:
            if (p / "MENU.SYS").is_file():
                achados.append(p)
        except OSError:
            pass
    if not achados:
        sys.exit("Não achei o cartão (procuro um que tenha MENU.SYS na raiz).\n"
                 "Conecte e tente de novo, ou indique: capas.py /caminho/do/cartao")
    if len(achados) > 1:
        sys.exit("Há mais de um cartão; indique qual:\n" + "\n".join(f"  capas.py {p}" for p in achados))
    return achados[0]


def criar_capa(pasta: Path, imagens: list) -> bool:
    """cover.bmp a partir de uma imagem da pasta. Nunca troca um arquivo que existe."""
    magick = shutil.which("magick") or (shutil.which("convert") if sys.platform != "win32" else None)
    alvo = pasta / "cover.bmp"
    if not magick or not imagens or alvo.exists():
        return False
    img = min(imagens, key=lambda a: (not re.search("cover|capa|front|frente", a.name.lower()), a.name.lower()))
    tipo = "png" if img.suffix.lower() == ".png" else "jpeg"
    try:  # pela entrada e saída padrão: o ImageMagick interpreta %, [ e : nos nomes
        bmp = subprocess.run([magick, f"{tipo}:-", "-auto-orient", "-background", "black", "-alpha", "remove", "-alpha", "off",
                              "-resize", f"{LARG}x{ALT}!", "-type", "TrueColor", "-compress", "None", "BMP3:-"],
                             input=img.read_bytes(), check=True, capture_output=True, timeout=60).stdout
        converter(bmp)
        with alvo.open("xb") as f:
            f.write(bmp)
    except (OSError, ValueError, subprocess.SubprocessError):
        print(f"não consegui converter {img.name} de {pasta.name}")
        return False
    print(f"capa criada: {pasta.name} (de {img.name})")
    return True


def somas_antigas(destino: Path) -> set:
    try:
        d = (destino / "CAPAS00.DAT").read_bytes()
        n, = struct.unpack_from("<I", d, 8)
        return set(struct.unpack_from(f"<{n}I", d, 12)) if d[:8] == b"PSIOCAPA" else set()
    except (OSError, struct.error):
        return set()


def main():
    if len(sys.argv) > 2 or (len(sys.argv) == 2 and not (Path(sys.argv[1]) / "MENU.SYS").is_file()):
        sys.exit("uso: capas.py [/caminho/do/cartao] (a pasta que tem o MENU.SYS)")
    raiz = Path(sys.argv[1]) if len(sys.argv) == 2 else achar_cartao()
    print(f"Cartão: {raiz}")
    antes, sem_capa = somas_antigas(raiz / "CAPAS"), []
    slots, somas = [], {}
    pastas = sorted((p for p in raiz.iterdir() if p.is_dir() and not p.name.startswith(".") and p.name.upper() != "CAPAS"),
                    key=lambda p: p.name.lower())
    vezes = Counter(soma(p.name) for p in pastas)
    for pasta in pastas:
        try:
            arqs = [a for a in sorted(pasta.iterdir(), key=lambda a: a.name.lower())
                    if a.is_file() and not a.name.startswith(".")]
        except OSError as e:
            print(f"pulei {pasta.name}: {e.strerror}")
            continue
        bmp = [a for a in arqs if a.suffix.lower() == ".bmp"]
        if not any(a.suffix.lower() in JOGO for a in arqs):
            continue
        if not bmp:
            if criar_capa(pasta, [a for a in arqs if a.suffix.lower() in (".png", ".jpg", ".jpeg")]):
                bmp = [pasta / "cover.bmp"]
            else:
                sem_capa.append(pasta.name)
                continue
        s = soma(pasta.name)
        # o cartucho entrega até 63 letras do nome
        if len(pasta.name.encode()) > 62:
            print(f"pulei {pasta.name}: nome longo demais; o menu lê esta da pasta")
            continue
        if vezes[s] > 1:  # o menu não teria como saber qual é qual
            print(f"pulei {pasta.name}: há outra pasta com nome quase igual; o menu lê esta da pasta")
            continue
        if len(bmp) > 1:
            print(f"aviso: {pasta.name} tem {len(bmp)} BMP; usei {bmp[0].name}")
        if bmp[0].stat().st_size > 1 << 20:
            print(f"pulei {pasta.name}: {bmp[0].name} é grande demais")
            continue
        try:
            w, h, px = converter(bmp[0].read_bytes())
        except ValueError as e:
            print(f"pulei {pasta.name}: {e}")
            continue
        somas[s] = pasta.name
        slots.append((px.ljust(LARG * ALT * 2, b"\0") + b"CAPA" + struct.pack("<IBB", s, w, h)).ljust(SLOT, b"\0"))
    if len(slots) > MAXIMO:
        print(f"aviso: {len(slots)} capas; só as {MAXIMO} primeiras entram, as outras saem das pastas")
        del slots[MAXIMO:]
        somas = dict(list(somas.items())[:MAXIMO])
    # o índice sai primeiro e volta por último: interrompido, o menu usa as pastas
    destino = raiz / "CAPAS"
    if slots:
        destino.mkdir(exist_ok=True)
    (destino / "CAPAS00.DAT").unlink(missing_ok=True)
    n = 0
    for i in range(0, len(slots), POR_ARQUIVO):
        n += 1
        gravar(destino, n, b"".join(slots[i:i + POR_ARQUIVO]))
    if slots:
        gravar(destino, 0, b"PSIOCAPA" + struct.pack(f"<{len(somas) + 1}I", len(somas), *somas))
    for velho in destino.glob("CAPAS[0-9][0-9].DAT"):
        if int(velho.name[5:7]) > n:
            velho.unlink()
    indice = raiz / "CAPAS00.DAT"
    if indice.is_file() and indice.read_bytes()[:8] == b"PSIOCAPA":
        for velho in sorted(raiz.glob("CAPAS[0-9][0-9].DAT"), reverse=True):  # o índice por último
            velho.unlink()
    if hasattr(os, "sync"):
        os.sync()
    novas = [nome for s, nome in somas.items() if s not in antes]
    if antes and novas:
        print("Novas: " + ", ".join(novas))
    saiu = len(antes - set(somas))
    if saiu:
        print(f"Saíram: {saiu}")
    if sem_capa:
        print("Sem capa (ponha um PNG, JPG ou BMP na pasta do jogo e rode de novo):")
        for nome in sem_capa:
            print(f"  {nome}")
    print(f"Pronto: {len(slots)} capas em {n} arquivo(s) na pasta CAPAS. Ejete o cartão antes de tirar.")


if __name__ == "__main__":
    try:
        main()
    finally:
        if sys.platform == "win32" and sys.stdin and sys.stdin.isatty():
            input("Enter para fechar")  # aberto com dois cliques, a janela sumiria
