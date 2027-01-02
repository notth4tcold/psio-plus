#!/usr/bin/env python3
"""Monta o site do Psio Plus (site/): compila a firmware do ESP32, junta a do cartão de memória e o menu, e abre no navegador.

Uso: instalar.py            monta (na primeira vez) e abre a página no navegador
     instalar.py --refazer  compila de novo
     instalar.py --so-montar  só cria saida/site, pronta para pôr num site (precisa ser https)
Precisa de git, do PlatformIO (pio) e, para gravar, do Chrome ou do Edge. Nada é gravado sem clicar na página.
"""
import argparse
import functools
import hashlib
import http.server
import io
import json
import re
import shutil
import subprocess
import sys
import tarfile
import urllib.request
import webbrowser
from pathlib import Path

AQUI = Path(__file__).resolve().parent
RAIZ = AQUI.parent
ORIGEM = "https://github.com/hudsonbrendon/ps1-link"
VERSAO = "91b7a9ed15940ac76699182ac0965345eeeddba0"
VERSAO_CARTAO = "1.5.2-link3"  # a que o arquivo abaixo responde ao comando "version"
CARTAO = "sd2psx-link.uf2"  # sd2psx e PSXMemCard Gen2
CARTAO_SHA = "4f17eae4b9e3dcca02f3d028f6c3f4dd30aa80f7eab4a9708bfc9b7d733c4dcc"
ESPTOOL = "https://registry.npmjs.org/esptool-js/-/esptool-js-0.7.1.tgz"  # grava o ESP32 pelo navegador (Apache 2.0)
ESPTOOL_SHA = "d6a4b0b7c9b747a7370cfa976164a962f56332d5faa7c3b45cdb95a2a8b1d456"  # do bundle.js
PARTES = {"bootloader.bin": 0, "partitions.bin": 0x8000, "boot_app0.bin": 0xE000, "firmware.bin": 0x10000}


def rodar(*c, **k):
    if subprocess.run(list(map(str, c)), **k).returncode:
        sys.exit(f"falhou: {' '.join(map(str, c))}")


def versao(arquivo: Path, nome: str) -> str:
    return re.search(rf'#define {nome}\s+"([^"]+)"', arquivo.read_text())[1]


def baixar_esptool(obra: Path) -> bytes:
    guardado = obra / "esptool.js"
    if not guardado.exists():
        with urllib.request.urlopen(ESPTOOL, timeout=60) as r, tarfile.open(fileobj=io.BytesIO(r.read())) as t:
            guardado.write_bytes(t.extractfile("package/bundle.js").read())
    b = guardado.read_bytes()
    if hashlib.sha256(b).hexdigest() != ESPTOOL_SHA:
        guardado.unlink()
        sys.exit("o esptool-js não é o esperado")
    return b


def textos(destino: Path):
    """As páginas, o menu e os números que elas mostram; não precisa compilar."""
    for f in (RAIZ / "site").iterdir():
        if f.is_dir():
            shutil.copytree(f, destino / f.name, dirs_exist_ok=True)
        else:
            shutil.copy(f, destino / f.name)
    # cada mudança num .js ou .css muda o endereço dele: o navegador não fica com o antigo guardado
    for pagina in destino.glob("*.html"):
        pagina.write_text(re.sub(r'((?:src|href)=")([\w-]+\.(?:js|css))"', lambda m: '%s%s?v=%s"' % (
            m[1], m[2], hashlib.sha256((destino / m[2]).read_bytes()).hexdigest()[:10]), pagina.read_text()))
    # o menu vai sem os setores 0 a 15, que são da Sony: a página os tira do MENU.SYS que a pessoa já tem
    menu, quer = RAIZ / "saida/MENU.SYS", versao(RAIZ / "src/main.c", "VERSAO")
    if not menu.exists() or f"version {quer}".encode() not in b"".join(
            menu.read_bytes()[i + 24:i + 2072] for i in range(0, menu.stat().st_size, 2352)):
        sys.exit(f"saida/MENU.SYS não é o {quer}; rode gerar.py antes")
    (destino / "menu.bin").write_bytes(menu.read_bytes()[16 * 2352:])
    (destino / "versoes.json").write_text(json.dumps({
        "esp": versao(AQUI / "versao.h", "VERSAO_ESP"), "cartao": VERSAO_CARTAO, "menu": versao(RAIZ / "src/main.c", "VERSAO")}))


def montar(obra: Path, origem: str, destino: Path):
    link = obra / "ps1-link"
    if not link.exists():
        obra.mkdir(parents=True, exist_ok=True)
        rodar("git", "clone", "-q", origem, link)
    rodar("git", "-C", link, "checkout", "-q", "-f", VERSAO)
    rodar("git", "-C", link, "apply", AQUI / "0001-menu-do-psio-plus.patch")
    for h in [*AQUI.glob("*.h"), RAIZ / "src/conversa.h"]:
        shutil.copy(h, link / "firmware/src" / h.name)
    for falta in (2, 1, 0):  # o PlatformIO baixa um pacote a cada uso, e às vezes falha nisso
        if not subprocess.run(["pio", "run", "-e", "ps1link"], cwd=link / "firmware").returncode:
            break
        if not falta:
            sys.exit("o programa do ESP32 não compilou; veja as mensagens acima")
    cartao = (link / "docs/card" / CARTAO).read_bytes()
    if hashlib.sha256(cartao).hexdigest() != CARTAO_SHA:
        sys.exit("o arquivo do cartão não é o esperado")
    novo = destino.with_name(destino.name + ".novo")
    shutil.rmtree(novo, ignore_errors=True)
    novo.mkdir(parents=True)
    feito = link / "firmware/.pio/build/ps1link"
    for nome in PARTES:
        shutil.copy(link / "docs/firmware" / nome if nome == "boot_app0.bin" else feito / nome, novo / nome)
    (novo / CARTAO).write_bytes(cartao)
    (novo / "esptool.js").write_bytes(baixar_esptool(obra))
    textos(novo)
    (novo / "manifest.json").write_text(json.dumps({
        "name": "Psio Plus Link", "version": versao(AQUI / "versao.h", "VERSAO_ESP"), "new_install_prompt_erase": True,
        "builds": [{"chipFamily": "ESP32-S3", "parts": [{"path": n, "offset": o} for n, o in PARTES.items()]}],
    }, indent=1))
    shutil.rmtree(destino, ignore_errors=True)
    novo.rename(destino)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--refazer", action="store_true")
    p.add_argument("--so-montar", action="store_true")
    p.add_argument("--obra", type=Path, default=AQUI / "obra")
    p.add_argument("--origem", default=ORIGEM)
    p.add_argument("--porta", type=int, default=8017)
    a = p.parse_args()
    destino = RAIZ / "saida/site"
    if a.refazer or not (destino / "manifest.json").exists():
        print("Montando; a primeira vez baixa o compilador do ESP32 e demora vários minutos.")
        montar(a.obra.resolve(), a.origem, destino)
    if (destino / "firmware.bin").read_bytes().find(f"{versao(AQUI / 'versao.h', 'VERSAO_ESP')}\0".encode()) < 0:
        sys.exit("o programa montado é de outra versão; rode com --refazer")
    textos(destino)
    print("pronto:", destino)
    if a.so_montar:
        return
    pagina = functools.partial(http.server.SimpleHTTPRequestHandler, directory=destino)
    with http.server.ThreadingHTTPServer(("127.0.0.1", a.porta), pagina) as s:
        url = f"http://localhost:{a.porta}/"
        print("Abra no Chrome ou no Edge:", url, "(Ctrl+C encerra)")
        webbrowser.open(url)
        try:
            s.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
