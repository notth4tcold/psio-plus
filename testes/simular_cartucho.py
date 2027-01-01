#!/usr/bin/env python3
"""Roda a lista, a leitura de arquivos e o exame do jogo do menu novo contra um
cartucho simulado, no mesmo simulador de MIPS de comparar_comandos.py.

O cartucho simulado segue o que o menu original espera; ele não prova que o
cartucho real se comporta assim. Uso: simular_cartucho.py menu.elf
"""
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import gerar
from comparar_comandos import carregar_elf

cpu, simb = carregar_elf(sys.argv[1])
BUF = 0x80180000
estado = {}


def grava(a, d):
    o = a & 0x1FFFFF
    cpu.mem[o:o + len(d)] = d


def texto(a, n=200):
    o = a & 0x1FFFFF
    return bytes(cpu.mem[o:o + n]).split(b"\0")[0]


def ler_setor(lba, buf, _):
    e = estado
    if "disco" in e:
        d = e["disco"][lba * 2352 + 24:lba * 2352 + 2072]
    elif lba == 0:
        d = e["tipos"]
    elif lba == 1:
        d = e["nomes"].pop(0)
    elif lba == 2:
        d = bytes(0x200) + struct.pack("<I", len(e["arq"])) + bytes(0x5FC)
    elif lba == 3:
        d, e["resto"] = e["resto"][:2048].ljust(2048, b"\xee"), e["resto"][2048:]
    else:
        raise RuntimeError(f"setor {lba}")
    e["lidos"] = e.get("lidos", 0) + 1
    grava(buf, d.ljust(2048, b"\0"))
    return 0


for nome in ("VSync", "CdSync", "CdControl"):
    cpu.gancho(simb[nome], nome, False)
cpu.ganchos[simb["cart_ler_setor"]] = ler_setor


def ler_setores(lba, n, buf):
    if "disco" in estado:
        for i in range(n):
            ler_setor(lba + i, buf + i * 2048, 0)
        return 0
    # firmware 2.8: a parte i do arquivo fica no setor 3 + i
    if lba != 3 or n != (len(estado["arq"]) + 2047) // 2048:
        raise RuntimeError(f"leitura de {n} setores a partir do {lba}")
    grava(buf, estado["arq"].ljust(n * 2048, b"\0"))
    estado["inteiras"] = estado.get("inteiras", 0) + 1
    return 0


cpu.ganchos[simb["cart_ler_setores"]] = ler_setores


def tentar_setores(lba, n, buf):
    """Leituras juntadas: "modo" diz se o cartucho aceita, recusa ou devolve lixo."""
    e = estado
    e["juntas"] = e.get("juntas", 0) + 1
    if e["modo"] == "recusa":
        return 0xFFFFFFFF
    if lba == 0 and n == 2:
        d = e["tipos"] + e["pag"]
    elif lba == 2:
        d = bytes(0x200) + struct.pack("<I", len(e["arq"])) + bytes(0x5FC) + e["arq"].ljust(n * 2048, b"\0")[:(n - 1) * 2048]
    else:
        raise RuntimeError(f"leitura juntada {lba},{n}")
    if e["modo"] == "lixo":
        d = d[:2048] + b"\x99" * (len(d) - 2048)
    grava(buf, d)
    return 0


cpu.ganchos[simb["cart_tentar_setores"]] = tentar_setores
falhas = 0


def confere(o_que, ok):
    global falhas
    falhas += not ok
    print("ok   " if ok else "FALHA", o_que)


# lista: n itens reais + 1 byte extra + 0xFF
for n in (0, 1, 31, 32, 33, 64, 500, 1000):
    rnd = random.Random(n)
    itens = [(rnd.choice([0x10, 0x20]), f"Jogo {i:04d} ".ljust(rnd.randint(11, 63), "x").encode()) for i in range(n)]
    nomes = b"".join(x.ljust(64, b"\0") for _, x in itens)
    estado.clear()
    estado.update(tipos=(bytes(t for t, _ in itens) + b"\x20").ljust(2048, b"\xff"),
                  nomes=[nomes[i:i + 2048] for i in range(0, len(nomes), 2048)])
    cpu.mem[0x180000:0x1A0000] = bytes(0x20000)
    r = cpu.chamar(simb["cart_listar"], BUF, 1000)
    veio = []
    for i in range(n):
        o = 0x180000 + i * 68
        veio.append((cpu.mem[o + 65], struct.unpack("<H", cpu.mem[o + 66:o + 68])[0], texto(o)))
    confere(f"lista com {n} itens", r == n and not estado["nomes"]
            and veio == [(int(t == 0x10), i, x) for i, (t, x) in enumerate(itens)])
estado.clear()
estado.update(tipos=(b"\x20" * 1002).ljust(2048, b"\xff"), nomes=[])
confere("lista grande demais é recusada", cpu.chamar(simb["cart_listar"], BUF, 1000) == 0xFFFFFFFE)

# conferência da pasta aberta (usada ao voltar da prévia para a raiz)
for n, muda, espera in ((0, None, 0), (3, None, 0), (32, None, 0), (100, None, 0),
                        (100, "nome", -2), (100, "tipo", -2), (100, "mais", -2), (100, "menos", -2)):
    lista = [(0x10 if i % 3 else 0x20, f"Jogo {i:04d}".encode()) for i in range(n)]
    o = 0x180000
    for i, (t, x) in enumerate(lista):
        cpu.mem[o + i * 68:o + i * 68 + 68] = x.ljust(65, b"\0") + bytes([t == 0x10]) + struct.pack("<H", i)
    if muda == "nome":
        lista[5] = (lista[5][0], b"Outro")
    elif muda == "tipo":
        lista[99] = (0x30 ^ lista[99][0], lista[99][1])
    elif muda == "mais":
        lista.append((0x20, b"Novo"))
    elif muda == "menos":
        lista.pop()
    estado.clear()
    estado.update(tipos=(bytes(t for t, _ in lista) + b"\x20").ljust(2048, b"\xff"),
                  nomes=[b"".join(x.ljust(64, b"\0") for _, x in lista[:32])])
    confere(f"conferir pasta: {n} itens, {muda or 'igual'}",
            cpu.chamar(simb["cart_conferir"], BUF, n) == espera & 0xFFFFFFFF)

# arquivos
for tam in (0, 1, 2047, 2048, 2049, 20214, 50000):
    d = random.Random(tam).randbytes(tam)
    estado.clear()
    estado.update(arq=d, resto=d)
    cpu.mem[0x180000:0x190000] = b"\xaa" * 0x10000
    grava(0x801E0000, b"CAPA.BMP\0")
    r = cpu.chamar(simb["cart_ler_arquivo"], 0x801E0000, BUF, 60000)
    confere(f"arquivo de {tam} bytes", r == tam and cpu.mem[0x180000:0x180000 + tam] == d
            and cpu.mem[0x180000 + tam] == 0xAA)
novo = simb["_novo"] & 0x1FFFFF
cpu.mem[novo:novo + 4] = struct.pack("<I", 1)
cpu.responde = True
for tam in (0, 1, 2048, 2049, 20214, 50000):
    d = random.Random(tam).randbytes(tam)
    estado.clear()
    estado.update(arq=d, resto=b"")
    cpu.mem[0x180000:0x190000] = b"\xaa" * 0x10000
    r = cpu.chamar(simb["cart_ler_arquivo"], 0x801E0000, BUF, 60000)
    confere(f"firmware 2.8: arquivo de {tam} bytes numa leitura só", r == tam
            and cpu.mem[0x180000:0x180000 + tam] == d and estado.get("inteiras", 0) == (tam > 0))


def variavel(nome, v=None):
    o = simb[nome] & 0x1FFFFF
    if v is not None:
        cpu.mem[o:o + 4] = struct.pack("<I", v)
    return struct.unpack("<I", cpu.mem[o:o + 4])[0]


for modo in ("aceita", "recusa", "lixo"):
    for v in ("_arq_junta", "_lista_junta", "_palpite"):
        variavel(v, 0)
    certo = True
    for tam in (20214, 20214, 5000, 5000, 30000, 0, 20214):
        d = random.Random(tam).randbytes(tam)
        estado.clear()
        estado.update(arq=d, resto=b"", modo=modo)
        cpu.mem[0x180000:0x190000] = b"\xaa" * 0x10000
        r = cpu.chamar(simb["cart_arquivo_junto"], 0x801E0000, BUF + 2048, 40000)
        certo &= r == tam and cpu.mem[0x180800:0x180800 + tam] == d
    confere(f"capa com setor 2 junto, cartucho {modo}", certo and variavel("_arq_junta") == (1 if modo == "aceita" else 2))
    certo = True
    for n in (40, 40, 3, 32, 33, 0):
        nomes = [f"Pasta {n} {i:03d}".encode() for i in range(n)]
        pags = [b"".join(x.ljust(64, b"\0") for x in nomes[i:i + 32]).ljust(2048, b"\0") for i in range(0, n, 32)]
        for i, x in enumerate(nomes):
            cpu.mem[0x180000 + i * 68:0x180044 + i * 68] = x.ljust(65, b"\0") + b"\1" + struct.pack("<H", i)
        tipos = (b"\x10" * n + b"\x20").ljust(2048, b"\xff")
        estado.clear()
        estado.update(tipos=tipos, nomes=pags[:], pag=(pags or [bytes(2048)])[0], modo=modo)
        certo &= cpu.chamar(simb["cart_conferir"], BUF, n) == 0
        estado["nomes"] = pags[:]
        certo &= cpu.chamar(simb["cart_listar"], BUF + 0x10000, 1000) == n
        certo &= all(texto(0x190000 + i * 68) == x for i, x in enumerate(nomes))
    confere(f"lista com setores 0 e 1 juntos, cartucho {modo}", certo and variavel("_lista_junta") == (1 if modo == "aceita" else 2))
cpu.mem[novo:novo + 4] = bytes(4)
cpu.responde = False
estado.clear()
estado.update(arq=bytes(60001), resto=b"")
confere("arquivo grande demais é recusado", cpu.chamar(simb["cart_ler_arquivo"], 0x801E0000, BUF, 60000) == 0xFFFFFFFE)


# exame do jogo
def disco(cnf, regiao=b"A", volume=b"JOGO"):
    lic = bytearray(16 * 2352)
    lic[4 * 2352 + 24 + 0x3C:][:0]
    lic[4 * 2352 + 24 + 0x3C] = regiao[0]
    arqs = {"SLUS_123.45": b"PS-X EXE"}
    if cnf is not None:
        arqs["SYSTEM.CNF"] = cnf
    d = bytearray(gerar.montar(bytes(lic), arqs))
    d[16 * 2352 + 24 + 190:16 * 2352 + 24 + 198] = volume.ljust(8)
    return bytes(d)


for rot, cnf, exe, pilha in (
    ("comum", b"BOOT = cdrom:\\SLUS_123.45;1\r\nTCB = 4\r\nEVENT = 10\r\nSTACK = 801FFF00\r\n", b"cdrom:\\SLUS_123.45", 0x801FFF00),
    ("sem espaços, minúsculas", b"BOOT=cdrom:\\slus_123.45;1\nSTACK=0x801ffff0", b"cdrom:\\SLUS_123.45", 0x801FFFF0),
    ("sem barra, com pasta", b"BOOT=cdrom:EXE\\GAME.EXE;1\r\n", b"cdrom:EXE\\GAME.EXE", 0x801FFF00),
    ("linhas vazias e ordem trocada", b"\r\n\r\nSTACK=801FF000\r\nTCB=4\r\nBOOT=cdrom:\\A.EXE;1", b"cdrom:\\A.EXE", 0x801FF000),
    ("sem SYSTEM.CNF", None, b"cdrom:\\PSX.EXE;1", 0x801FFF00),
):
    estado.clear()
    estado["disco"] = disco(cnf, b"E")
    r = cpu.chamar(simb["jogo_examinar"])
    p = struct.unpack("<I", cpu.mem[simb["_pilha"] & 0x1FFFFF:][:4])[0]
    confere(f"jogo: {rot}", r == 0 and texto(simb["_exe"]) == exe and p == pilha
            and cpu.mem[simb["_regiao"] & 0x1FFFFF] == ord("E"))
estado["disco"] = disco(b"BOOT=cdrom:\\A.EXE;1", volume=b"PSIO_MS")
confere("imagem do próprio menu é recusada", cpu.chamar(simb["jogo_examinar"]) == 0xFFFFFFFD)
estado["disco"] = bytes(64 * 2352)
confere("imagem sem ISO 9660 é recusada", cpu.chamar(simb["jogo_examinar"]) == 0xFFFFFFFE)

print("tudo certo" if not falhas else f"{falhas} falha(s)")
sys.exit(bool(falhas))
