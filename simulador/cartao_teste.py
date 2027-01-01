#!/usr/bin/env python3
"""Cria um cartão de teste com "jogos" que só mostram uma tela verde.
Uso: cartao_teste.py PASTA (depois de ../gerar.py)"""
import shutil
import struct
import sys
from pathlib import Path

AQUI = Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI.parent))
import gerar

dest = Path(sys.argv[1])
if dest.exists() and any(dest.iterdir()) and not (dest / ".cartao-de-teste").exists():
    sys.exit("a pasta não está vazia; escolha outra")
shutil.rmtree(dest, ignore_errors=True)
dest.mkdir(parents=True)
(dest / ".cartao-de-teste").touch()
saida = AQUI.parent / "saida"
menu = (saida / "MENU.SYS").read_bytes()
exe = (saida / "obra/demo.exe").read_bytes()


def capa(r, g, b, w=80, h=84):
    px = b"".join(bytes(min(255, c * (y + 40) // (h + 40)) if (x + y) % 20 > 3 else 255 for c in (b, g, r))
                  for y in reversed(range(h)) for x in range(w))
    return (b"BM" + struct.pack("<IHHI", 54 + len(px), 0, 0, 54)
            + struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, len(px), 0, 0, 0, 0) + px)


def jogo(pasta, nome, regiao, cor, discos=1):
    p = dest / pasta
    p.mkdir()
    for n in range(1, discos + 1):
        lic = bytearray(menu[:16 * gerar.SETOR])
        lic[4 * gerar.SETOR + 24 + 0x3C] = ord(regiao)
        cnf = f"BOOT = cdrom:\\TEST_000.0{n};1\r\nTCB = 4\r\nEVENT = 10\r\nSTACK = 801FFF00\r\n".encode()
        d = bytearray(gerar.montar(bytes(lic), {"SYSTEM.CNF": cnf, f"TEST_000.0{n}": exe}))
        i = 16 * gerar.SETOR + 24 + 190
        d[i:i + 7] = b"TESTE  "
        sufixo = f" (Disc {n})" if discos > 1 else ""
        (p / f"{nome}{sufixo}.bin").write_bytes(d)
    if cor:
        (p / f"{nome}.bmp").write_bytes(capa(*cor))
    if discos > 1:
        (p / "MULTIDISC.LST").write_bytes(b"".join(f"{nome} (Disc {n}).bin\r\n".encode() for n in range(1, discos + 1)))


jogo("Corrida Vermelha", "Corrida Vermelha", "A", (230, 40, 40))
jogo("Aventura Azul", "Aventura Azul", "E", (50, 90, 240))
jogo("Luta Amarela", "Luta Amarela", "I", (240, 210, 40))
jogo("Sem Capa", "Sem Capa", "A", None)
jogo("Dois Discos", "Dois Discos", "A", (60, 200, 90), discos=2)
(dest / "Pasta Vazia").mkdir()
for i in range(1, 41):
    jogo(f"Jogo de Teste {i:02d}", f"Jogo {i:02d}", "A", (i * 6, 255 - i * 6, 128))
(dest / "WALLPAPER.BMP").write_bytes(capa(90, 60, 200, 320, 240))
shutil.copy(saida / "MENU.SYS", dest / "MENU.SYS")
print("cartão de teste criado em", dest)
