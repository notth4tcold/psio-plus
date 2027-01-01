#!/usr/bin/env python3
"""Executa cada comando do cartucho no menu original e no menu novo, num
simulador de MIPS, e compara tudo o que chega aos registradores do CD.

Uso: comparar_comandos.py MENU.EXE_2.6.28 menu.elf_novo [MENU.EXE_2.7.19]
(MENU.EXE: o binário extraído do PSIO.DAT de cada menu; com o 2.7.19, compara
também os comandos que esperam a resposta do cartucho, usados no firmware 2.8)
"""
import struct
import sys

M = 0xFFFFFFFF
RET = 0xBADC0DE0
CD = 0x1F801800


def s32(v):
    return v - (1 << 32) if v & 0x80000000 else v


def s16(v):
    return v - 65536 if v & 0x8000 else v


class Cpu:
    def __init__(self):
        self.mem = bytearray(2 << 20)
        self.pad = bytearray(1024)
        self.r = [0] * 32
        self.hi = self.lo = 0
        self.ganchos = {}
        self.eventos = []
        self.responde = False  # cartucho que confirma cada comando
        self.pendente = self.ocupado = self.banco = 0

    def onde(self, a):
        a &= 0x1FFFFFFF
        if a < len(self.mem):
            return self.mem, a
        if 0x1F800000 <= a < 0x1F800400:
            return self.pad, a - 0x1F800000
        return None, a

    def le(self, a, n):
        m, o = self.onde(a)
        if m is not None:
            return int.from_bytes(m[o:o + n], "little")
        if CD <= o < CD + 4:
            if self.responde:
                self.eventos.append(("le", o - CD))
                if o == CD and self.ocupado:
                    self.ocupado -= 1
                    return 0x98
                if o == CD + 3:
                    return (0xE0 | self.pendente) if self.banco else 0x1F
            if o == CD:
                return 0x18  # pronto, sem resposta pendente
            self.eventos.append(("le", o - CD))
            return 0x0F
        if o == 0x1F801110:
            return 0  # contador de linhas, só para o diagnóstico
        raise RuntimeError(f"leitura inesperada em {a:08x}")

    def grava(self, a, v, n):
        m, o = self.onde(a)
        if m is not None:
            m[o:o + n] = (v & ((1 << 8 * n) - 1)).to_bytes(n, "little")
        elif CD <= o < CD + 4:
            self.eventos.append(("grava", o - CD, v & 0xFF))
            if o == CD:
                self.banco = v & 3
            elif o == CD + 1 and not self.banco:
                self.pendente, self.ocupado = 3, 3 if v & 0xFF == 0x40 else 0
            elif o == CD + 3 and self.banco == 1 and v & 7 == 7:
                self.pendente = 0
        else:
            raise RuntimeError(f"escrita inesperada em {a:08x}")

    def chamar(self, pc, *args):
        self.eventos = []
        r = self.r
        r[29] = 0x801F0000
        r[31] = RET
        for i, a in enumerate(args):
            r[4 + i] = a & M
        npc = pc + 4
        for _ in range(400000):
            if pc == RET:
                return r[2]
            g = self.ganchos.get(pc)
            if g:
                v = g(r[4], r[5], r[6])
                r[2] = 0 if v is None else v & M
                pc, npc = r[31], r[31] + 4
                continue
            i = self.le(pc, 4)
            prox = npc
            alvo = npc + 4
            op, rs, rt, rd = i >> 26, i >> 21 & 31, i >> 16 & 31, i >> 11 & 31
            imm = i & 0xFFFF
            si = s16(imm)
            a, b = r[rs], r[rt]
            if op == 0:
                f, sh = i & 63, i >> 6 & 31
                v = None
                if f == 0: v = b << sh
                elif f == 2: v = b >> sh
                elif f == 3: v = s32(b) >> sh
                elif f == 4: v = b << (a & 31)
                elif f == 6: v = b >> (a & 31)
                elif f == 7: v = s32(b) >> (a & 31)
                elif f == 8: alvo = a
                elif f == 9: v = npc + 4; alvo = a
                elif f == 16: v = self.hi
                elif f == 18: v = self.lo
                elif f in (24, 25):
                    p = s32(a) * s32(b) if f == 24 else a * b
                    self.lo, self.hi = p & M, p >> 32 & M
                elif f in (32, 33): v = a + b
                elif f in (34, 35): v = a - b
                elif f == 36: v = a & b
                elif f == 37: v = a | b
                elif f == 38: v = a ^ b
                elif f == 39: v = ~(a | b)
                elif f == 42: v = int(s32(a) < s32(b))
                elif f == 43: v = int(a < b)
                else: raise RuntimeError(f"função {f} em {pc:08x}")
                if v is not None: r[rd] = v & M
            elif op == 1:
                if rt & 16: r[31] = npc + 4
                if (s32(a) < 0) ^ bool(rt & 1): alvo = npc + si * 4
            elif op in (2, 3):
                if op == 3: r[31] = npc + 4
                alvo = (npc & 0xF0000000) | (i & 0x3FFFFFF) << 2
            elif op in (4, 5, 6, 7):
                c = {4: a == b, 5: a != b, 6: s32(a) <= 0, 7: s32(a) > 0}[op]
                if c: alvo = npc + si * 4
            elif op in (8, 9): r[rt] = (a + si) & M
            elif op == 10: r[rt] = int(s32(a) < si)
            elif op == 11: r[rt] = int(a < (si & M))
            elif op == 12: r[rt] = a & imm
            elif op == 13: r[rt] = a | imm
            elif op == 14: r[rt] = a ^ imm
            elif op == 15: r[rt] = imm << 16
            elif op in (32, 33, 35, 36, 37):
                e = (a + si) & M
                n = {32: 1, 33: 2, 35: 4, 36: 1, 37: 2}[op]
                v = self.le(e, n)
                if op == 32 and v & 0x80: v |= 0xFFFFFF00
                if op == 33 and v & 0x8000: v |= 0xFFFF0000
                r[rt] = v
            elif op in (40, 41, 43): self.grava(a + si & M, b, {40: 1, 41: 2, 43: 4}[op])
            elif op in (34, 38):  # lwl / lwr
                e = (a + si) & M; k = e & 3; w = self.le(e & ~3, 4)
                r[rt] = (b & (0x00FFFFFF >> 8 * k) | w << (24 - 8 * k)) & M if op == 34 else \
                    (b & ~(M >> 8 * k) | w >> 8 * k) & M
            elif op in (42, 46):  # swl / swr
                e = (a + si) & M; k = e & 3; w = self.le(e & ~3, 4)
                v = (w & ~(M >> (24 - 8 * k)) | b >> (24 - 8 * k)) if op == 42 else \
                    (w & ((1 << 8 * k) - 1) | b << 8 * k)
                self.grava(e & ~3, v & M, 4)
            else: raise RuntimeError(f"op {op} em {pc:08x}")
            r[0] = 0
            pc, npc = prox, alvo
        raise RuntimeError("não terminou")

    def gancho(self, end, nome, conta=True):
        def f(a, b, c):
            if conta:
                self.eventos.append((nome, s32(a)))
        self.ganchos[end] = f


def carregar_exe(caminho):
    d = open(caminho, "rb").read()
    assert d[:8] == b"PS-X EXE", "esperava um PS-X EXE"
    base, tam = struct.unpack("<II", d[0x18:0x20])
    c = Cpu()
    o = base & 0x1FFFFF
    c.mem[o:o + len(d) - 0x800] = d[0x800:]
    # o código de partida carrega $gp com lui + addiu; as funções dependem dele
    pc, = struct.unpack("<I", d[0x10:0x14])
    ini = pc - base + 0x800
    alto = None
    for i, in struct.iter_unpack("<I", d[ini:ini + 0x100]):
        if i >> 16 == 0x3C1C:
            alto = (i & 0xFFFF) << 16
        elif i >> 16 == 0x279C and alto is not None:
            c.r[28] = (alto + s16(i & 0xFFFF)) & M
            break
    if not c.r[28]:  # o 2.7.19 não usa o $gp
        print("aviso: programa original sem $gp")
    return c


def carregar_elf(caminho):
    d = open(caminho, "rb").read()
    c = Cpu()
    phoff, shoff = struct.unpack("<II", d[28:36])
    phn, = struct.unpack("<H", d[44:46])
    shn, = struct.unpack("<H", d[48:50])
    for i in range(phn):
        t, off, va, _, fs = struct.unpack("<5I", d[phoff + 32 * i:phoff + 32 * i + 20])
        if t == 1:
            o = va & 0x1FFFFF
            c.mem[o:o + fs] = d[off:off + fs]
    simb = {}
    secs = [struct.unpack("<10I", d[shoff + 40 * i:shoff + 40 * i + 40]) for i in range(shn)]
    for s in secs:
        if s[1] == 2:
            nomes = secs[s[6]][4]
            for k in range(s[4], s[4] + s[5], 16):
                n, v, _, _ = struct.unpack("<IIIB", d[k:k + 13])
                if n:
                    fim = d.index(b"\0", nomes + n)
                    simb[d[nomes + n:fim].decode()] = v
    return c, simb


# nome no menu novo, endereço no original, argumentos
CASOS = [
    ("cart_modo_menu", 0x800170B4, (1,)), ("cart_modo_menu", 0x800170B4, (0,)),
    ("cart_cmd21", 0x800173D4, (2,)), ("cart_cmd33", 0x80017158, (1,)),
    ("cart_cmd86", 0x80017D48, (1,)), ("cart_cmd88", 0x800171FC, (0,)),
    ("cart_id", 0x80016F0C, ()), ("cart_tipo_fs", 0x80016FE0, ()),
    ("cart_disco", 0x80017330, (0,)), ("cart_disco", 0x80017330, (1,)),
    ("cart_caminho", 0x80017794, ("Final Fantasy VII.BMP",)),
    ("cart_caminho", 0x80017794, ("",)), ("cart_caminho", 0x80017794, ("X" * 63,)),
    ("cart_regiao", 0x80017464, ("SCEA",)), ("cart_regiao", 0x80017464, ("SCEE",)),
    ("cart_regiao", 0x80017464, ("SCEI",)), ("cart_regiao", 0x80017464, ("",)),
    ("cart_cmd91", 0x80018040, ()),
    ("cart_midboot", (0x80017F9C, 0x80017CAC, 0x80017E54, 0x80017DEC), (1,)),
    ("cart_salvar", 0x80017AA0, ("PSX\x01\x01\x02 teste",)),
    ("cart_tela_ps1", (0x80017DEC, 0x800173D4), (1,)),
    ("cart_cmd84", 0x80017DEC, ()), ("cart_cmd21", 0x800173D4, (1,)),
    ("cart_disco", 0x80017330, (6,)),
    ("cart_selecionar", 0x80066360, (0,)), ("cart_selecionar", 0x80066360, (0x1A5,)),
    ("cart_selecionar", 0x80066360, (0xFFFF,)),
]


def main():
    orig = carregar_exe(sys.argv[1])
    novo, simb = carregar_elf(sys.argv[2])
    orig.gancho(END_ORIG["VSync"], "VSync")
    orig.gancho(END_ORIG["CdSync"], "CdSync")
    orig.gancho(END_ORIG["CdReset"], "reinicia CD", True)
    orig.gancho(END_ORIG["printf"], "printf", False)
    novo.gancho(simb["VSync"], "VSync")
    novo.gancho(simb["CdSync"], "CdSync")
    novo.ganchos[simb["CdReset"]] = lambda a, b, c: novo.eventos.append(("reinicia CD", 0))

    ruins = 0
    for nome, end, args in CASOS:
        res = []
        for cpu, alvos in ((orig, end if isinstance(end, tuple) else (end,)), (novo, (simb[nome],))):
            ev = []
            for alvo in alvos:
                a = list(args)
                if a and isinstance(a[0], str):
                    cpu.mem[0x1E0000:0x1E0200] = bytes(0x200)
                    t = a[0].encode()
                    cpu.mem[0x1E0000:0x1E0000 + len(t)] = t
                    a[0] = 0x801E0000
                if nome == "cart_selecionar" and cpu is orig:
                    a += [1, 0, 0]
                ret = cpu.chamar(alvo, *a)
                ev += cpu.eventos
            if nome in ("cart_id", "cart_tipo_fs"):
                ev.append(("devolve", ret & 0xFF))
            res.append(ev)
        ok = res[0] == res[1] and (res[0] or args == ("",))
        ruins += not ok
        print(f"{'igual    ' if ok else 'DIFERENTE'}  {nome}{args}  ({len(res[0])} eventos)")
        if not ok:
            for i, (x, y) in enumerate(zip(res[0] + [None] * 999, res[1] + [None] * 999)):
                if x != y:
                    print("   posição", i, "original", x, "novo", y)
                    break
    if len(sys.argv) > 3:
        ruins += comparar_novos(carregar_exe(sys.argv[3]), novo, simb)
    print("tudo igual" if not ruins else f"{ruins} diferença(s)")
    return bool(ruins)


# menu 2.7.19: nome no menu novo, endereço, argumentos
CASOS_NOVOS = [
    ("cart_cmd21", 0x80044D34, (1,)), ("cart_cmd21", 0x80044D34, (2,)),
    ("cart_disco", 0x80044CE0, (0,)), ("cart_disco", 0x80044CE0, (3,)),
    ("cart_selecionar", 0x80044BD4, (0,)),
    ("cart_selecionar", 0x80044BD4, (0x1A5,)),
    ("cart_selecionar", 0x80044BD4, (0xFFFF,)),
    ("cart_caminho", 0x80044E70, ("Final Fantasy VII.BMP",)), ("cart_caminho", 0x80044E70, ("",)),
    ("cart_midboot", (0x80044FF8, 0x80044F78, 0x80044FC0, 0x80044FDC, 0x80044FB0), (1, 1)),
    ("cart_tela_ps1", (0x80044FB0, 0x80044D34), (1,)),
    ("cart_preparar_abertura", ((0x80044D50, ("SCEA",)), (0x80044CA8, (1,)), (0x80044C8C, (0,)), (0x80044F94, (1,))), ("SCEA",)),
    ("cart_salvar", 0x80044EF4, ("94\0\x01\x01\x02 teste",)),
]


def escritas(ev):
    """O que chega ao cartucho: valor gravado em cada registrador e banco, sem as trocas
    de banco e sem repetições do reconhecimento."""
    banco, sai = 0, []
    for e in ev:
        if e[0] == "grava" and e[1] == 0:
            banco = e[2]
        elif e[0] == "grava":
            sai.append((banco, e[1], e[2]))
    return sai


def comparar_novos(orig, novo, simb):
    ruins = 0
    novo.gancho(simb["VSync"], "VSync", False)
    o = simb["_novo"] & 0x1FFFFF
    novo.mem[o:o + 4] = b"\1\0\0\0"
    orig.responde = novo.responde = True
    for nome, end, args in CASOS_NOVOS:
        res = []
        for cpu, alvos in ((orig, end if isinstance(end, tuple) else (end,)), (novo, (simb[nome],))):
            ev = []
            for alvo in alvos:
                alvo, a = (alvo[0], list(alvo[1])) if isinstance(alvo, tuple) else (alvo, list(args))
                if a and isinstance(a[0], str):
                    cpu.mem[0x1E0000:0x1E0200] = a[0].encode().ljust(0x200, b"\0")
                    a[0] = 0x801E0000
                cpu.chamar(alvo, *a)
                ev += cpu.eventos
            res.append((escritas(ev), cpu.pendente, cpu.ocupado))
        ok = res[0] == res[1] and (res[0][0] or args == ("",))
        ruins += not ok
        print(f"{'igual    ' if ok else 'DIFERENTE'}  2.8: {nome}{args}  ({len(res[0][0])} escritas)")
        if not ok:
            print("   original", res[0], "\n   novo    ", res[1])
    return ruins


# endereços no MENU.EXE 2.6.28
END_ORIG = {"VSync": 0x80097E58, "CdSync": 0x8009C238, "CdReset": 0x8009C1C8, "printf": 0x80099398}

if __name__ == "__main__":
    sys.exit(main())
