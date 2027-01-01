#!/bin/sh
# Liga o "console" com uma pasta no lugar do cartão SD do PSIO.
# Uso: BIOS=/caminho/SCPH1001.BIN ./rodar.sh PASTA_DO_CARTAO [opções do Mednafen]
# A pasta precisa ter um MENU.SYS na raiz e só é lida.
set -eu
aqui=$(cd "$(dirname "$0")" && pwd)
cartao=$(cd "${1:?diga a pasta do cartão}" && pwd)
shift
: "${BIOS:=$HOME/.var/app/org.duckstation.DuckStation/config/duckstation/bios/SCPH1001.BIN}"
[ -f "$BIOS" ] || { echo "BIOS americana não encontrada; use BIOS=/caminho/arquivo.bin" >&2; exit 1; }
[ -f "$cartao/MENU.SYS" ] || { echo "não há MENU.SYS em $cartao" >&2; exit 1; }
estado=${ESTADO:-$aqui/estado.bin}
[ -f "$estado" ] || python3 -I "$aqui/cartucho.py" "$aqui/../base-menu/MENU.SYS" \
	"$aqui/../base-menu" "$estado"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT INT TERM
ln -s "$cartao/MENU.SYS" "$tmp/menu.bin"
printf 'FILE "menu.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n' > "$tmp/menu.cue"
mkdir -p "$aqui/config"
# teclas: setas, X = X, C = bola, S = quadrado, D = triângulo, Enter = Start, Backspace = Select
# Q/W = L1/R1, A/F = L2/R2; no dualshock, O/P = L3/R3 e I = botão ANALOG
# CONTROLE=dualshock usa um controle com vibração
controle=${CONTROLE:-gamepad}
g=-psx.input.port1.$controle
[ "$controle" = dualshock ] && set -- $g.l3 "keyboard 0x0 18" $g.r3 "keyboard 0x0 19" $g.analog "keyboard 0x0 12" "$@"
MEDNAFEN_HOME="$aqui/config" PSIO_SIM_CARTAO="$cartao" PSIO_SIM_ESTADO="$estado" PSIO_SIM_TMP="$tmp" \
	"${MEDNAFEN:-$aqui/mednafen}" -force_module psx -psx.bios_na "$BIOS" -psx.bios_sanity 0 -psx.region_autodetect 0 \
	-psx.region_default na -filesys.untrusted_fip_check 0 \
	-psx.input.port1 $controle $g.up "keyboard 0x0 82" $g.down "keyboard 0x0 81" $g.left "keyboard 0x0 80" \
	$g.right "keyboard 0x0 79" $g.cross "keyboard 0x0 27" $g.circle "keyboard 0x0 6" $g.square "keyboard 0x0 22" \
	$g.l1 "keyboard 0x0 20" $g.r1 "keyboard 0x0 26" $g.l2 "keyboard 0x0 4" $g.r2 "keyboard 0x0 9" \
	$g.triangle "keyboard 0x0 7" $g.start "keyboard 0x0 40" $g.select "keyboard 0x0 42" \
	"$@" "$tmp/menu.cue"
