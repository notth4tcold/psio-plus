#!/bin/sh
# Baixa o Mednafen 1.32.1, encaixa o cartucho simulado e compila só o PS1.
# Resultado em ./mednafen; nada é instalado no sistema.
# Precisa de: compilador C++, make, pkg-config, SDL2, FLAC, zlib.
set -eu
cd "$(dirname "$0")"
aqui=$PWD
obra=${OBRA:-$aqui/obra}
soma=de7eb94ab66212ae7758376524368a8ab208234b33796625ca630547dbc83832
mkdir -p "$obra/build"
cd "$obra"
[ -f m.tar.xz ] || { curl -fL --retry 4 -o m.parte https://mednafen.github.io/releases/files/mednafen-1.32.1.tar.xz && mv m.parte m.tar.xz; }
echo "$soma  m.tar.xz" | sha256sum -c -
[ -d mednafen ] || tar xf m.tar.xz
python3 "$aqui/aplicar.py" "$obra/mednafen"
cd build
[ -f Makefile ] || ../mednafen/configure --disable-apple2 --disable-gb --disable-gba --disable-lynx \
	--disable-md --disable-nes --disable-ngp --disable-pce --disable-pce-fast --disable-pcfx \
	--disable-sms --disable-snes --disable-snes-faust --disable-ss --disable-ssfplay \
	--disable-vb --disable-wswan
make -j"$(nproc)" CXXFLAGS="-g -O2 -std=gnu++17"
strip -o "$aqui/mednafen" src/mednafen
echo "pronto: $aqui/mednafen"
