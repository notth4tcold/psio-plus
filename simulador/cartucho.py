#!/usr/bin/env python3
"""Cria o setor 2 do cartucho simulado: versões, serial e CRCs do firmware 2.6.28.

Os CRCs vêm dos arquivos do usuário; com eles o menu original vê um cartucho em
dia e não tenta regravar nada. A assinatura de cartucho legítimo não é imitada:
por isso o menu original para, com tela preta, no fim da inicialização. Uso: cartucho.py MENU.SYS PASTA_DO_FIRMWARE SAIDA
"""
import struct
import sys
import zlib
from pathlib import Path

menu, update, saida = map(Path, sys.argv[1:4])
img = menu.open("rb")


def ler(lba, tam):
    b = b""
    for i in range((tam + 2047) // 2048):
        img.seek((lba + i) * 2352 + 24)
        b += img.read(2048)
    return b[:tam]


raiz = ler(struct.unpack("<I", ler(16, 2048)[158:162])[0], 2048)
o = raiz.index(b"PSIO.DAT;1") - 33
pck, = struct.unpack("<I", raiz[o + 2:o + 6])
cab = ler(pck, 4096)
assert cab[:3] == b"PCK", "PSIO.DAT com formato inesperado"
tab = {}
for i in range(cab[3]):
    e = cab[4 + 24 * i:28 + 24 * i]
    tam, s = struct.unpack("<II", e[16:])
    tab.setdefault(e[:16].split(b"\0")[0].decode("latin1"), (s, tam))


def crc(d):
    return struct.pack("<I", zlib.crc32(d))


arm = (update / "FIRMWARE.AFW").read_bytes()
fpga = (update / "UPDATE.FPG").read_bytes()
s = bytearray(2048)
s[0:4] = b"DTY6"
s[5:8] = bytes([0x16, 0x12, 0x20])
s[8] = 14
s[0x0B] = 0x27
s[0x100:0x10C] = b"0" * 12
s[0x244:0x248] = crc(fpga)
s[0x250:0x258] = fpga[0x2D:0x35]
s[0x28C:0x290] = crc(arm)
s[0x29C:0x2A0] = arm[0x0C:0x10]
s[0x400] = 1
# opções de fábrica do menu original
s[0x300:0x319] = b"PSX" + bytes([1, 1, 2, 1, 0, 4, 0, 1, 5, 0, 1, 0x1C, 0, 6, 1, 3, 0, 0, 1, 0, 1, 1])
for nome, pos in (("FBOOT.SPI", 0x604), ("LOADER.SPI", 0x704)):
    lba, tam = tab[nome]
    s[pos:pos + 4] = crc(ler(pck + lba, tam))
saida.write_bytes(s)
print("cartucho simulado criado em", saida)
