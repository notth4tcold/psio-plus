#!/usr/bin/env python3
"""Encaixa psio_sim.inc no código do Mednafen 1.32.1. Uso: aplicar.py PASTA_DO_MEDNAFEN"""
import shutil
import sys
from pathlib import Path

psx = Path(sys.argv[1]) / "src/psx"
aqui = Path(__file__).resolve().parent
shutil.copy(aqui / "psio_sim.inc", psx / "psio_sim.inc")
shutil.copy(aqui / "esp_falso.inc", psx / "input/esp_falso.inc")
shutil.copy(aqui / "../esp32/menu_link.h", psx / "input/menu_link.h")
for h in ("link_core.h", "font5x7.h"):
    shutil.copy(aqui / "../esp32" / h, psx / "input" / h)
shutil.copy(aqui / "../src/conversa.h", psx / "input/conversa.h")


def trocar(arq, pares):
    t = (psx / arq).read_text()
    if "PsioSim" in t:
        return
    for velho, novo in pares:
        assert t.count(velho) == 1, f"{arq}: trecho não encontrado: {velho[:50]!r}"
        t = t.replace(velho, novo)
    (psx / arq).write_text(t)


trocar("cdc.cpp", [
    ('using namespace CDUtility;\n\nnamespace MDFN_IEN_PSX\n{\n',
     '#include <algorithm>\n#include <cstdarg>\n#include <cstdio>\n#include <cstdlib>\n#include <cstring>\n#include <filesystem>\n#include <fstream>\n#include <map>\n#include <string>\n#include <vector>\n\nusing namespace CDUtility;\n\nnamespace MDFN_IEN_PSX\n{\n#include "psio_sim.inc"\n'),
    ('  if(disc_id)\n  {\n   memcpy(DiscID, disc_id, std::min<size_t>(4, strlen(disc_id)));\n   IsPSXDisc = true;\n  }\n',
     '  if(PsioSim::Ativo())\n  {\n   PsioSim::AoInserir(Cur_CDIF);\n   disc_id = "SCEA"; // BIOS americana\n  }\n'
     '  if(disc_id)\n  {\n   memcpy(DiscID, disc_id, std::min<size_t>(4, strlen(disc_id)));\n   IsPSXDisc = true;\n  }\n'),
    (' DiscStartupDelay = 0;\n\n SPUCounter = SPU->UpdateFromCDC(0);\n',
     ' DiscStartupDelay = 0;\n if(CDInterface* d = PsioSim::AoLigar())\n {\n  Cur_CDIF = d;\n  Cur_CDIF->ReadTOC(&toc);\n }\n\n'
     ' SPUCounter = SPU->UpdateFromCDC(0);\n'),
    ('  switch(reg_index)\n  {\n',
     '  if(PsioSim::Escrita(reg_index, V))\n  {\n   Cur_CDIF = PsioSim::disco;\n   Cur_CDIF->ReadTOC(&toc);\n  }\n\n'
     '  switch(reg_index)\n  {\n'),
    ('10500 + PSX_GetRandU32(0, 3000) + 1815;', '10500 + PSX_GetRandU32(0, 3000) + 1815 + PsioSim::Demora(V);'),
    ('   case 0x01:\n\tret = ReadResult();\n',
     '   case 0x01:\n\tif(!ResultsIn && PsioSim::Resposta(ret))\n\t break;\n\tret = ReadResult();\n'),
    (' if(!Cur_CDIF || DiscChanged)\n  ret |= 0x10;\n',
     ' if(!Cur_CDIF || DiscChanged || PsioSim::CartaoFora())\n  ret |= 0x10;\n'),
    # a área de licença tem EDC fora do padrão e os setores 0 a 3 são trocados
    ('     if(!(buf[12 + 6] & 0x20))\n', '     if(!(buf[12 + 6] & 0x20) && !PsioSim::Ativo())\n'),
    ('     int32 offs = (Mode & 0x20) ? 0 : 12;\n',
     '     PsioSim::Setor(buf);\n\n     int32 offs = ((Mode & 0x20) || PsioSim::SempreCabecalho()) ? 0 : 12;\n'),
])
trocar("psx.cpp", [
    ('static void Emulate(EmulateSpecStruct *espec)\n{\n pscpu_timestamp_t timestamp = 0;\n',
     'namespace MDFN_IEN_PSX { bool PsioSim_PediuReinicio(void); }\n\n'
     'static void Emulate(EmulateSpecStruct *espec)\n{\n pscpu_timestamp_t timestamp = 0;\n\n'
     ' if(PsioSim_PediuReinicio())\n  PSX_Reset(false);\n'),
])
trocar("input/memcard.cpp", [
    ('#include "memcard.h"\n\nnamespace MDFN_IEN_PSX\n{\n',
     '#include "memcard.h"\n#include <chrono>\n#include <cstdio>\n#include <cstdlib>\n#include <cstring>\n#include <deque>\n'
     '#include "menu_link.h"\n#include "link_core.h"\n\nnamespace MDFN_IEN_PSX\n{\n#include "esp_falso.inc"\nstatic int PsioSim_cartoes;\n'),
    (' uint8 transmit_buffer;\n uint32 transmit_count;\n};\n',
     ' uint8 transmit_buffer;\n uint32 transmit_count;\n PsioEsp::Troca esp;\n int entrada = PsioSim_cartoes++ % 8;\n};\n'),
    ("\telse\n\t{\n\t if(command == 'S')\n",
     "\telse if(command == 0x2A && PsioEsp::Ativo(entrada))\n\t{\n\t esp = PsioEsp::Troca();\n\t command_phase = 3000;\n"
     "\t transmit_buffer = 0;\n\t transmit_count = 1;\n\t}\n\telse\n\t{\n\t if(command == 'S')\n"),
    ("  else if(command_phase == 2)\n  {\n",
     "  else if(command_phase == 3000)\n  {\n\tint r = esp.Byte(receive_buffer);\n\ttransmit_buffer = r;\n\ttransmit_count = r >= 0;\n"
     "\tif(r < 0)\n\t command_phase = -1;\n  }\n  else if(command_phase == 2)\n  {\n"),
])
print("aplicado")
