![Psio Plus, um menu novo e aberto para o PSIO](site/img/banner.jpg)

<h1 align="center">Psio Plus</h1>

<p align="center"><a href="README.md">English</a> · <b>Português</b></p>

<p align="center">Menu novo e aberto para o PSIO, o cartucho que carrega jogos de PlayStation 1 pelo cartão SD.<br>Por <b>notth4tcold</b>, para a comunidade.<br>Em português, English, español e 日本語.</p>

<p align="center"><a href="https://psio-plus.notth4tcold.com"><b>psio-plus.notth4tcold.com</b></a>: instale o menu e baixe as capas pelo navegador</p>

<p align="center">
<img alt="Menu 1.0.34" src="https://img.shields.io/badge/menu-1.0.34-78aaff">
<img alt="Psio Plus Link 1.0.2" src="https://img.shields.io/badge/Link-1.0.2-5fd38a">
<img alt="PSIO firmware 2.8" src="https://img.shields.io/badge/PSIO-firmware%202.8-9aa5b8">
<img alt="Licença GPL 3" src="https://img.shields.io/badge/licen%C3%A7a-GPL%203-ffc24a">
</p>

<p align="center"><img src="site/img/menu.gif" width="586" alt="O menu em uso: lista com capas, busca, detalhes do jogo e opções"></p>

<table>
<tr>
<td width="50%"><img src="site/img/lista.png" alt="Lista de jogos com capa"><br><b>Lista com capas</b><br>Rápida com 10 ou com 1000 jogos.</td>
<td width="50%"><img src="site/img/busca.png" alt="Busca"><br><b>Busca</b><br>Duas letras e a lista já diminui.</td>
</tr>
<tr>
<td><img src="site/img/detalhes.png" alt="Detalhes do jogo"><br><b>Detalhes do jogo</b><br>Região, discos e código, antes de abrir.</td>
<td><img src="site/img/opcoes.png" alt="Opções"><br><b>Opções que se explicam</b><br>Cada uma diz na tela o que faz.</td>
</tr>
<tr>
<td><img src="site/img/abrindo.png" alt="Abrindo um jogo"><br><b>Abre e volta</b><br>No modo Direto, L1+L2+R1+R2+Select+Start volta ao menu.</td>
<td><img src="site/img/carregando.png" alt="Tela de carregamento"><br><b>Carrega as capas antes</b><br>Aperte um botão para pular.</td>
</tr>
</table>

Os jogos e as capas destas fotos são inventados.

## Em quatro idiomas

<table>
<tr>
<td width="33%"><img src="site/img/en/opcoes.png" alt="Opções em inglês"><br>English</td>
<td width="33%"><img src="site/img/es/opcoes.png" alt="Opções em espanhol"><br>Español</td>
<td width="33%"><img src="site/img/ja/opcoes.png" alt="Opções em japonês"><br>日本語</td>
</tr>
</table>

Na primeira vez, o menu pergunta o idioma; depois dá para trocar em Opções. O site segue o do navegador.
Achou uma tradução ruim? Os textos ficam em [ferramentas/idiomas.txt](ferramentas/idiomas.txt) (menu) e [site/idiomas.txt](site/idiomas.txt) (site).

> [!NOTE]
> Não apaga nem grava firmware no PSIO. A única coisa que grava no cartucho são as opções, e só depois de você confirmar.
> Testado num PlayStation Fat com PSIO de firmware 2.8; no firmware 2.7, só no simulador.

## Conquistas no PS1 de verdade

![Conquista aparecendo durante Crash Bandicoot](site/img/conquista.jpg)

O Psio Plus Link põe o console no Wi-Fi e mostra as conquistas do RetroAchievements durante o jogo, com aviso e som.
Tudo se configura pelo menu, em Opções, Link:

<img src="site/img/link.png" width="480" alt="Tela Link, com Wi-Fi, conta, aviso e som">

![Ligação: o PSXMemCard Gen2 no console, ligado por cabo à placa ESP32, e a placa num carregador](site/img/ligacao.svg)

Precisa de um PSXMemCard Gen2 e de uma placa ESP32-S3 N16R8. É experimental. Como funciona e como montar: [esp32/](esp32/README.md).

## Site: cartão e capas

![A página Cartão e capas](site/img/cartao.jpg)

Abre o cartão SD no Chrome ou no Edge, instala o menu (e guarda o antigo), acha os jogos sem capa e baixa cada uma pelo código do
jogo. Também aceita imagens suas. Para montar e abrir no seu computador: `./gerar.py` e depois `./esp32/instalar.py`.

## O que o menu faz

| Botão na lista | Ação |
|---|---|
| X / Start | abrir detalhes / jogar direto |
| Quadrado / Triângulo | busca / opções |
| Bola | voltar à raiz ou limpar a busca |
| Esq/Dir ou L1/R1; L2/R2 | página; letra anterior/seguinte |

Também tem: multidisco (`MULTIDISC.LST`), papel de parede (`WALLPAPER.BMP` na raiz, 320x240 a 320x256,
24 bits), LibCrypt, CU2, aviso de patch em console PAL, cartão retirado, protetor de tela, sons,
tela inicial do PS1 e informações do sistema.

Opções, com os mesmos valores e posições do menu original: vídeo, varredura progressiva, região, modo de
início, fastboot no jogo e ao ligar, animação de início, efeitos sonoros, vibração, cor, botão que
confirma, papel de parede, ordem alfabética, protetor e ajuste de tela.

Ao sair das opções com algo mudado, o menu pergunta se deve salvar no PSIO. Só com "sim" ele envia o
comando 0x24, o mesmo do original, e lê de volta para conferir. É a única gravação que ele faz.

Ainda não tem, do original: música, outros modos de EXTDSP no início Direto, modo USB, assistente inicial, troca do
nome de usuário, vídeo de abertura e atualização de firmware (esta, de propósito).

## Voltar ao menu de dentro do jogo (IGR)

Em Opções, ponha **Modo de início** em Direto e **Voltar ao menu (IGR)** em Sim. No jogo, segure
L1+L2+R1+R2+Select+Start por meio segundo.
O que não foi salvo no cartão de memória se perde. Aprovado num console com firmware 2.8, em alguns jogos; outros podem
não aceitar.

## Para quem quer compilar e testar

<details>
<summary><b>Gerar</b></summary>

    ferramentas/preparar.sh   # uma vez: baixa o kit de compilação para sdk/
    ./gerar.py                # cria saida/MENU.SYS

Precisa do `MENU.SYS` original do PSIO em `base-menu/`, ou de `--original CAMINHO`: os setores de licença
(0 a 15) são copiados dele. Essa área é da Sony; para distribuir, publique o código, não a imagem.

</details>

<details>
<summary><b>Capas pelo terminal</b></summary>

Quem prefere o terminal pode pôr uma imagem na pasta de cada jogo e rodar:

    ./capas.py                       # acha o cartão sozinho
    ./capas.py /caminho/do/cartao    # se houver mais de um

</details>

<details>
<summary><b>Testar no console</b></summary>

1. Use de preferência outro cartão, com 2 ou 3 jogos em pastas. Se usar o mesmo, guarde antes o `MENU.SYS` original.
2. Copie `saida/MENU.SYS` para a raiz. Não deixe `FIRMWARE.AFW`, `UPDATE.FPG` nem `RECOVERY.BIN` no cartão.
3. Ligue e anote até onde foi:

| O que aparece | O que significa |
|---|---|
| Tela do PSIO ou da Sony, sem o menu | O cartucho não aceitou ou não achou a imagem |
| `1 Programa rodando` | Menu próprio funciona |
| `5 ID do cartucho: 17 ok` (ou `0F` em firmware 2.7) | O cartucho responde aos comandos |
| A lista de jogos aparece | O cartão é lido |
| Capa ao abrir um jogo (BMP 24 bits, 80x84, na pasta) | Arquivos do cartão são lidos: base para fichas, vídeo e temas |
| O jogo inicia com X | Início normal, igual ao do menu original |
| O jogo inicia com Modo de início em Direto | Início direto, sem reiniciar o console |

Se travar, a última linha numerada mostra a etapa. Para desfazer, recoloque o `MENU.SYS` original.

</details>

<details>
<summary><b>Testar no emulador</b></summary>

Abra `saida/teste.cue` no DuckStation. Sem cartucho, aperte Start para o modo demo.

</details>

<details>
<summary><b>Pôr o site no ar</b></summary>

Com o menu já gerado e o Docker instalado:

    make            # monta o site e sobe o container
    make status     # mostra se está de pé
    make validate   # confere a configuração e a resposta
    make logs
    make down       # tira do ar

Depois de mudar uma página ou o menu, rode `make` de novo. O container volta sozinho quando o computador liga, se o serviço do
Docker estiver ativado (`systemctl enable docker`). A porta 8017
atende em https, para o Cloudflare (Origin Rule para a 8017, modo SSL "Full"): ponha o
seu endereço em `.env`, como `SITE_HOST=psio.exemplo.com`. Fora do `localhost`, o navegador só deixa
gravar aparelhos e abrir o cartão em https.

</details>

<details>
<summary><b>Pastas</b></summary>

| Onde | O que é |
|---|---|
| `src/` | o menu, em C |
| `gerar.py` | compila e cria `saida/MENU.SYS` |
| `capas.py` | prepara as capas do cartão; rode ao pôr jogos novos |
| `site/` | as páginas: início, Psio Plus Link e cartão com capas; `esp32/instalar.py` monta em `saida/site/` |
| `ferramentas/` | kit de compilação, letras, botões e traduções do menu |
| `simulador/` | emulador adaptado que faz o papel do PSIO |
| `testes/` | conferência dos comandos enviados ao cartucho |
| `docs/` | [histórico](docs/historico.md), [notas técnicas](docs/tecnico.md) e desenhos do visual |

Só no seu computador, fora do git: `base-menu/` (menu e firmware originais), `analise-rea/`, `sdk/` e `saida/`,
com as versões antigas em `saida/versoes/`.

</details>

## Créditos

| Projeto | De | O que devemos a ele |
|---|---|---|
| [sd2snes+](https://github.com/ludufre/sd2snes) | ludufre | a inspiração: mostrou, no Super Nintendo, como um menu da comunidade pode ser |
| [PS1 Link](https://github.com/hudsonbrendon/ps1-link) | Hudson Brendon | a base do Psio Plus Link: as conquistas no PS1 e o programa do PSXMemCard Gen2, que usamos sem mudança |
| [sd2psXtd](https://github.com/sd2psXtd/firmware) | equipe sd2psXtd | o programa aberto de cartão de memória sobre o qual o PS1 Link foi feito |
| [RetroAchievements](https://retroachievements.org) | comunidade | as conquistas |
| [psx-covers](https://github.com/xlenore/psx-covers) | xlenore | a coleção de capas que o site baixa |
| [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK) | Lameguy64 | o kit com que o menu é feito |
| [Mednafen](https://mednafen.github.io) | equipe Mednafen | o emulador que virou o nosso simulador |
| [esptool-js](https://github.com/espressif/esptool-js) | Espressif | grava a placa ESP32 pelo navegador |

## Licença

Psio Plus é software livre, sob a [GPL 3](LICENSE): pode usar, mudar e distribuir, desde que o código da sua versão
também seja aberto. Exceções:

- `ferramentas/letras.txt` deriva da Liberation Sans, e `letras-ja.txt`, da Noto Sans CJK JP; as duas seguem a [SIL OFL 1.1](ferramentas/letras-LICENSE.txt).
- `simulador/psio_sim.inc` segue a GPL 2 ou posterior, a mesma do Mednafen.

O menu usa as bibliotecas do [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK), que tem licença própria.
Projeto independente, sem ligação com a Sony nem com a Cybdyn Systems. PlayStation e PSIO são marcas dos seus donos.
