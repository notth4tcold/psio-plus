#!/bin/sh
# Baixa o PSn00bSDK (kit aberto de desenvolvimento para PS1) para ./sdk.
# Nada é instalado no sistema.
set -eu
cd "$(dirname "$0")/.."
[ -x sdk/bin/mipsel-none-elf-gcc ] && { echo "sdk/ já está pronto"; exit 0; }
url=https://github.com/Lameguy64/PSn00bSDK/releases/download/v0.24/PSn00bSDK-0.24-Linux.zip
soma=5ada7c9478d795b22bde96ee23d6869290c14a740bcde3d57c01c342a26ded35
tmp=$(mktemp -d ./.baixando.XXXXXX)
trap 'rm -rf "$tmp"' EXIT
curl -fL --retry 4 -o "$tmp/sdk.zip" "$url"
echo "$soma  $tmp/sdk.zip" | sha256sum -c -
unzip -q "$tmp/sdk.zip" -d "$tmp"
mv "$tmp/PSn00bSDK-0.24-Linux" sdk
echo "pronto: sdk/"
