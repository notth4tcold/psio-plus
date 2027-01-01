# Psio Plus

Menu novo e aberto para o PSIO, o cartucho que carrega jogos de PlayStation 1 pelo cartão SD. Por notth4tcold.

Mostra a lista de jogos com capa, busca, opções explicadas na tela e início de jogo com a capa ou com a
abertura original do console. Testado num console japonês com PSIO de firmware 2.8; no firmware 2.7, só no simulador.

Não apaga nem grava firmware. A única coisa que grava no cartucho são as opções, e só depois de você confirmar.

## Pastas

| Onde | O que é |
|---|---|
| `src/` | o menu, em C |
| `gerar.py` | compila e cria `saida/MENU.SYS` |
| `capas.py` | prepara as capas do cartão; rode ao pôr jogos novos |
| `ferramentas/` | kit de compilação, letras e botões |
| `simulador/` | emulador adaptado que faz o papel do PSIO |
| `testes/` | conferência dos comandos enviados ao cartucho |
| `docs/` | [histórico](docs/historico.md), [notas técnicas](docs/tecnico.md) e desenhos do visual |

Só no seu computador, fora do git: `base-menu/` (menu e firmware originais), `analise-rea/`, `sdk/` e `saida/`,
com as versões antigas em `saida/versoes/`.

## Gerar

    ferramentas/preparar.sh   # uma vez: baixa o kit de compilação para sdk/
    ./gerar.py                # cria saida/MENU.SYS

Precisa do `MENU.SYS` original do PSIO em `base-menu/`, ou de `--original CAMINHO`: os setores de licença
(0 a 15) são copiados dele. Essa área é da Sony; para distribuir, publique o código, não a imagem.

## Capas

    ./capas.py                       # acha o cartão sozinho
    ./capas.py /caminho/do/cartao    # se houver mais de um

## Testar no console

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

## Testar no emulador

Abra `saida/teste.cue` no DuckStation. Sem cartucho, aperte Start para o modo demo.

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

## Licença

Psio Plus é software livre, sob a [GPL 3](LICENSE): pode usar, mudar e distribuir, desde que o código da sua versão
também seja aberto. Exceções:

- `ferramentas/letras.txt` deriva da Liberation Sans e segue a [SIL OFL 1.1](ferramentas/letras-LICENSE.txt).
- `simulador/psio_sim.inc` segue a GPL 2 ou posterior, a mesma do Mednafen.

O menu usa as bibliotecas do [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK), que tem licença própria.
Projeto independente, sem ligação com a Sony nem com a Cybdyn Systems. PlayStation e PSIO são marcas dos seus donos.
