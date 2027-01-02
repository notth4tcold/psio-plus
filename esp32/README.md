# Wi-Fi no menu e conquistas no jogo, por um ESP32 (experimental)

    Psio Plus <-- entrada do cartão de memória --> PSXMemCard Gen2 <-- USB --> ESP32-S3 <-- Wi-Fi

Usa o [PS1 Link](https://github.com/hudsonbrendon/ps1-link) (GPL 3), de Hudson Brendon: o cartão leva a firmware dele, sem
mudança nossa, e o ESP32 leva a dele com o remendo daqui. Testado num PlayStation Fat com o PSXMemCard Gen2 e uma placa ESP32-S3 N16R8 (Crash Bandicoot).

| Arquivo | O que é |
|---|---|
| `../src/conversa.h` | as mensagens, iguais nos dois lados |
| `menu_link.h` | atende os pedidos do menu; o emulador usa este mesmo arquivo |
| `radio_esp32.h` | procura e troca de rede, e a conta, no ESP32 |
| `versao.h` | a versão do nosso programa do ESP32 |
| `link_core.h`, `font5x7.h` | do PS1 Link; o primeiro aprendeu o tamanho da nossa tabela. O emulador também os usa |
| `0001-menu-do-psio-plus.patch` | liga tudo ao PS1 Link (versão 91b7a9e) |

## Instalar

    ./esp32/instalar.py

Baixa o PS1 Link e o esptool-js, aplica o remendo, compila e abre o site (`../site`) com tudo dentro: a página Psio Plus Link
grava o ESP32 e o PSXMemCard Gen2. Precisa antes do `../gerar.py`. `--so-montar` só cria `saida/site/`, que pode ir para um site https.

O servidor web e a atualização pela rede do PS1 Link ficam desligados: nenhum dos dois pede senha. Quem configura é o menu, e quem atualiza
é a página, pelo cabo.

Mudou o programa do ESP32? Suba o número em `versao.h`: é ele que a página compara com o da placa.

## Conquistas (RetroAchievements)

Opções, Link, com Modo de início "Direto". O login é pelo menu: a senha passa pelo cartão até o ESP32, que a troca por uma
chave no site e não a guarda. O menu calcula a identificação do jogo, avisa o ESP32 e deixa na memória um
programa só (`../src/residente`, com `-DCONQUISTAS`): som do Direto, IGR e o agente do PS1 Link. Os jogos não são alterados.
Sem cartão, ESP32 ou Wi-Fi, o jogo abre sem conquistas.

| Memória | Uso |
|---|---|
| `0x8000C200` | programa e variáveis, uns 5,1 KB |
| até `0x8000D708` | pilha, 256 bytes |
| `0x8000D718`–`0x8000DF80` | tabela do que as conquistas olham: 2152 bytes (3440 no original) |

Com "Som da conquista" ligado vai outra versão (`-DSOM`), com um tocador de até oito notas (o menu escreve nele o som escolhido) e a tabela de 1272 bytes. O som usa uma voz
calada do SPU e a devolve; a onda fica por dois segundos no bloco 0x1000 da memória de som, onde as bibliotecas da Sony guardam
silêncio. Jogo com programa de som próprio pode ter outra coisa ali.

Jogo de teste: `../simulador/jogo_conquistas/montar.py PASTA`, e `PSIO_ESP_LIGADO=1` no emulador.

## No emulador

`PSIO_ESP=1 simulador/rodar.sh PASTA` e Opções, Link. `PSIO_ESP_CONTA=1` começa com a conta ligada. A senha das redes é `senha123`. `PSIO_ESP=mudo` é o cartão
sem o ESP32; sem a variável, um cartão comum. As outras opções estão em `../simulador/esp_falso.inc`.
