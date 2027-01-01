#!/usr/bin/env python3
"""Encaixa psio_sim.inc no código do Mednafen 1.32.1. Uso: aplicar.py PASTA_DO_MEDNAFEN"""
import shutil
import sys
from pathlib import Path

psx = Path(sys.argv[1]) / "src/psx"
shutil.copy(Path(__file__).with_name("psio_sim.inc"), psx / "psio_sim.inc")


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
print("aplicado")
