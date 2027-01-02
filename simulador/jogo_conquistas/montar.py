#!/usr/bin/env python3
"""Cria a pasta "Jogo de Conquistas" num cartão de teste. Uso: montar.py PASTA_DO_CARTAO (depois de ../../gerar.py)"""
import hashlib
import sys
import tempfile
from pathlib import Path

AQUI = Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI.parents[1]))
import gerar

menu = (gerar.AQUI / "saida/MENU.SYS").read_bytes()
with tempfile.TemporaryDirectory() as t:
    exe = gerar.compilar(Path(t), AQUI, "jogo", "psxcd")
lic = bytearray(menu[:16 * gerar.SETOR])
lic[4 * gerar.SETOR + 24 + 0x3C] = ord("A")
cnf = b"BOOT = cdrom:\\TEST_000.01;1\r\nTCB = 4\r\nEVENT = 10\r\nSTACK = 801FFF00\r\n"
d = bytearray(gerar.montar(bytes(lic), {"SYSTEM.CNF": cnf, "TEST_000.01": exe}))
i = 16 * gerar.SETOR + 24 + 190
d[i:i + 7] = b"TESTE  "
p = Path(sys.argv[1]) / "Jogo de Conquistas"
p.mkdir(exist_ok=True)
(p / "Jogo de Conquistas.bin").write_bytes(d)
tam = int.from_bytes(exe[0x1C:0x20], "little") + 2048
print("hash esperado:", hashlib.md5(b"TEST_000.01" + exe[:tam]).hexdigest(), len(exe), "bytes")
