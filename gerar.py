#!/usr/bin/env python3
"""Compila o menu e monta o MENU.SYS (imagem de CD, setores de 2352 bytes).

Uso: ./gerar.py [--original CAMINHO/MENU.SYS] [--saida PASTA]

Os setores 0 a 15 (área de licença) são copiados do MENU.SYS que você já tem;
por isso o original é necessário, e ele só é lido.
"""
import argparse
import shutil
import struct
import subprocess
import sys
from pathlib import Path

AQUI = Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI / "ferramentas"))
import fonte
import idiomas  # noqa: E402

SDK = AQUI / "sdk"
SETOR, DADOS = 2352, 2048
DATA = bytes([126, 12, 29, 0, 0, 0, 0])  # fixa, para gerar sempre o mesmo arquivo

CNF = b"BOOT=cdrom:\\MAIN.EXE;1\r\nTCB=4\r\nEVENT=10\r\nSTACK=801FFFF0\r\n"


# ---------------------------------------------------------------- compilação
def rodar(*cmd):
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if r.stdout or r.stderr:
        print(r.stdout + r.stderr, end="")
    if r.returncode:
        sys.exit(f"falhou: {Path(cmd[0]).name}")


GCC = SDK / "bin/mipsel-none-elf-gcc"
FLAGS = """-O2 -Wall -Wextra -G0 -ffreestanding -fno-builtin -nostdlib -fdata-sections
        -ffunction-sections -fsigned-char -fno-strict-overflow -msoft-float -march=r3000
        -mtune=r3000 -mabi=32 -mno-mt -mno-llsc -mdivide-breaks -fno-pic -mno-abicalls
        -mno-gpopt""".split()


def compilar_residente(obra: Path):
    """O programa que fica na memória durante o jogo roda em outro endereço; por isso é ligado à parte e entra no menu como dados."""
    r = AQUI / "src/residente"
    texto = ""
    agente = ["-DCONQUISTAS", "-fno-jump-tables", "-fno-tree-loop-distribute-patterns", "-fno-tree-scev-cprop",
              "-fno-move-loop-invariants", "-fno-caller-saves", "-fno-tree-dominator-opts", r / "agente.c"]
    for nome, ld, extra in (("residente", "residente", []), ("conquistas", "conquistas", [*agente, "-Wl,--defsym=TABELA=2152"]),
                            ("conquistas_som", "conquistas", [*agente, "-DSOM", "-Wl,--defsym=TABELA=1272"])):
        elf, bruto = obra / f"{nome}.elf", obra / f"{nome}.bin"
        rodar(GCC, *FLAGS, "-Os", "-nostdlib", "-static", "-T", r / f"{ld}.ld", "-o", elf,
              r / "entrada.S", r / "residente.c", *extra)
        rodar(SDK / "bin/mipsel-none-elf-objcopy", "-O", "binary", elf, bruto)
        b = bruto.read_bytes()
        b += bytes(-len(b) % 4)
        texto += f"static const uint32_t _{nome}[] = {{" + ",".join(map(hex, struct.unpack(f"<{len(b) // 4}I", b))) + "};\n"
    (obra / "residente.h").write_text(texto)


def compilar(obra: Path, fontes: Path, nome: str, mais="") -> bytes:
    libs = SDK / "lib/libpsn00b/release"
    objs = []
    for c in sorted(fontes.glob("*.c")):
        o = obra / (c.stem + ".o")
        rodar(GCC, *FLAGS, "-I", obra, "-isystem", SDK / "include/libpsn00b", "-c", c, "-o", o)
        objs.append(o)
    nomes = "psxgpu psxgte psxspu psxpress psxsio psxetc psxapi smd lzp c".split() + mais.split()
    rodar(GCC, "-nostdlib", "-static", "-G0", "-Wl,-gc-sections",
          "-T", SDK / "lib/libpsn00b/ldscripts/exe.ld", "-o", obra / f"{nome}.elf", *objs,
          "-Wl,--start-group", *[libs / f"lib{n}_exe_nogprel.a" for n in nomes], "-lgcc",
          "-Wl,--end-group")
    rodar(SDK / "bin/elf2x", "-q", obra / f"{nome}.elf", obra / f"{nome}.exe")
    return (obra / f"{nome}.exe").read_bytes()


# ---------------------------------------------------------------- setor de CD
_EDC = []
for i in range(256):
    e = i
    for _ in range(8):
        e = (e >> 1) ^ (0xD8018001 if e & 1 else 0)
    _EDC.append(e)
_F, _B = [0] * 256, [0] * 256
for i in range(256):
    j = ((i << 1) ^ (0x11D if i & 0x80 else 0)) & 0xFF
    _F[i] = j
    _B[i ^ j] = i


def edc(b) -> bytes:
    c = 0
    for x in b:
        c = _EDC[(c ^ x) & 0xFF] ^ (c >> 8)
    return struct.pack("<I", c)


def _ecc(s, maior, menor, mm, mi, dest):
    tam = maior * menor
    for m in range(maior):
        ix = (m >> 1) * mm + (m & 1)
        a = b = 0
        for _ in range(menor):
            t = s[12 + ix]
            ix += mi
            if ix >= tam:
                ix -= tam
            a ^= t
            b ^= t
            a = _F[a]
        a = _B[_F[a] ^ b]
        s[dest + m] = a
        s[dest + m + maior] = a ^ b


def bcd(n):
    return n // 10 * 16 + n % 10


def setor(lba: int, dados: bytes, sub: int = 0x08) -> bytes:
    """Setor Mode 2 Form 1 com EDC e ECC."""
    s = bytearray(SETOR)
    s[0:12] = b"\x00" + b"\xff" * 10 + b"\x00"
    a = lba + 150
    s[12:16] = bytes([bcd(a // 4500), bcd(a // 75 % 60), bcd(a % 75), 2])
    s[16:24] = bytes([0, 0, sub, 0]) * 2
    s[24:24 + len(dados)] = dados
    s[2072:2076] = edc(s[16:2072])
    cab = bytes(s[12:16])
    s[12:16] = bytes(4)  # o ECC é calculado com o cabeçalho zerado
    _ecc(s, 86, 24, 2, 86, 0x81C)
    _ecc(s, 52, 43, 86, 88, 0x8C8)
    s[12:16] = cab
    return bytes(s)


# ---------------------------------------------------------------- ISO 9660
def dois(fmt, v):
    return struct.pack("<" + fmt, v) + struct.pack(">" + fmt, v)


def registro(nome: bytes, lba: int, tam: int, pasta: bool, xa: bool = True) -> bytes:
    r = dois("I", lba) + dois("I", tam) + DATA + bytes([2 if pasta else 0, 0, 0]) + dois("H", 1)
    r += bytes([len(nome)]) + nome
    if len(nome) % 2 == 0:
        r += b"\0"
    if xa:
        r += b"\0\0\0\0" + (b"\x8d\x55" if pasta else b"\x0d\x55") + b"XA" + bytes(6)
    return bytes([len(r) + 2, 0]) + r


def pvd(total: int) -> bytes:
    p = bytearray(DADOS)
    p[0:8] = b"\x01CD001\x01\0"
    # Identificação igual à do menu 2.6.28: não sabemos se o cartucho a confere.
    p[8:40] = b"PLAYSTATION".ljust(32)
    p[40:72] = b"28".ljust(32)
    p[80:88] = dois("I", total)
    p[120:124] = p[124:128] = dois("H", 1)
    p[128:132] = dois("H", DADOS)
    p[132:140] = dois("I", 10)
    p[140:148] = struct.pack("<II", 18, 19)
    p[148:156] = struct.pack(">II", 20, 21)
    p[156:190] = registro(b"\0", 22, DADOS, True, xa=False)
    p[190:813] = b" " * 623
    p[190:318] = b"PSIO_MS".ljust(128)
    p[318:446] = b"PSIO MENU NOVO".ljust(128)
    p[574:702] = b"PLAYSTATION".ljust(128)
    data = b"2026122900000000\0"
    p[813:881] = data * 2 + (b"0" * 16 + b"\0") * 2
    p[881] = 1
    p[1024:1032] = b"CD-XA001"
    return bytes(p)


def montar(licenca: bytes, arquivos: dict) -> bytes:
    pos, lba = {}, 23
    for nome, d in arquivos.items():
        pos[nome] = lba
        lba += (len(d) + DADOS - 1) // DADOS
    total = lba + 150  # folga no fim, como em um disco normal

    raiz = registro(b"\0", 22, DADOS, True) + registro(b"\1", 22, DADOS, True)
    for nome in sorted(arquivos):
        raiz += registro(nome.encode() + b";1", pos[nome], len(arquivos[nome]), False)
    assert len(raiz) <= DADOS

    s = [licenca[i * SETOR:(i + 1) * SETOR] for i in range(16)]
    s.append(setor(16, pvd(total)))
    s.append(setor(17, b"\xffCD001\x01"))
    s += [setor(n, b"\x01\0" + struct.pack("<IH", 22, 1) + b"\0\0") for n in (18, 19)]
    s += [setor(n, b"\x01\0" + struct.pack(">IH", 22, 1) + b"\0\0") for n in (20, 21)]
    s.append(setor(22, raiz))
    for nome, d in arquivos.items():
        n = (len(d) + DADOS - 1) // DADOS
        for i in range(n):
            s.append(setor(len(s), d[i * DADOS:(i + 1) * DADOS], 0x88 if i == n - 1 else 0x08))
    while len(s) < total:
        s.append(setor(len(s), b""))
    return b"".join(s)


def bmp_demo(w=80, h=84) -> bytes:
    """Capa de exemplo do modo demo: vermelho cresce para a direita, verde para baixo."""
    px = b"".join(bytes([64 if (x // 10 + y // 10) % 2 else 160, y * 255 // h, x * 255 // w])
                  for y in reversed(range(h)) for x in range(w))
    cab = b"BM" + struct.pack("<IHHI", 54 + len(px), 0, 0, 54)
    return cab + struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, len(px), 2835, 2835, 0, 0) + px


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--original", type=Path, default=AQUI / "base-menu/MENU.SYS")
    ap.add_argument("--saida", type=Path, default=AQUI / "saida")
    a = ap.parse_args()

    if not a.original.is_file():
        sys.exit(f"não achei o menu original em {a.original}; indique com --original")
    with a.original.open("rb") as f:
        licenca = f.read(16 * SETOR)
    if len(licenca) != 16 * SETOR or licenca[4 * SETOR + 24:][:22].split() != [b"Licensed", b"by"]:
        sys.exit("o arquivo original não parece um MENU.SYS do PSIO")

    a.saida.mkdir(parents=True, exist_ok=True)
    alvo = a.saida / "MENU.SYS"
    if alvo.exists() and alvo.samefile(a.original):
        sys.exit("a saída apontaria para o menu original; escolha outra pasta")
    obra = a.saida / "obra"
    shutil.rmtree(obra, ignore_errors=True)
    obra.mkdir()
    if not GCC.exists():
        sys.exit("falta o kit de compilação: rode ferramentas/preparar.sh")
    fonte.gerar(AQUI / "src/fonte.h")
    idiomas.gerar(AQUI / "src/idiomas.h", [AQUI / "src/main.c", AQUI / "src/controle.c"])
    compilar_residente(obra)
    exe = compilar(obra, AQUI / "src", "menu")
    demo = compilar(obra, AQUI / "src/demo", "demo")
    img = montar(licenca, {
        "SYSTEM.CNF": CNF, "MAIN.EXE": exe, "DEMO.BMP": bmp_demo(), "DEMO.EXE": demo})
    alvo.write_bytes(img)
    # O emulador precisa de um .cue; o console, não.
    (a.saida / "teste.cue").write_text(
        'FILE "MENU.SYS" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n')
    print(f"{alvo}: {len(img)} bytes, {len(img) // SETOR} setores (MAIN.EXE: {len(exe)} bytes)")


if __name__ == "__main__":
    main()
