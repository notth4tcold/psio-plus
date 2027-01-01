# Notas técnicas

## Firmware 2.7 e 2.8

O PSIO do teste tem ARM 2.8.12 e FPGA DTY8, e usava o menu 2.7.19 (2024). Diferenças desse menu para o 2.6.28:

| | Firmware 2.7 (menu 2.6.28) | Firmware 2.8 (menu 2.7.19) |
|---|---|---|
| ID (0x26) | 0F | 17 |
| Conteúdo de arquivo | reler o setor 3 a cada parte | setores 3, 4, 5... numa leitura só |
| 0x88(0) ao ligar | DTY5 e DTY6 | DTY5 a DTY8 |
| Opções salvas (setor 2, 0x300) | assinatura `PSX` | assinatura `94`, mesmas posições e valores |
| Gravar opções (0x24) | reinicia o CD antes | não reinicia; espera a resposta |

A TESTE 6 escolhe pelo número do ARM (`cart_em_sequencia()`). Também desliga a vibração antes de carregar e mostra o tempo de carga.

## Controle e diagnóstico

O controle é lido direto pela porta serial, para a vibração funcionar; se nada responder em uns 2 segundos,
passa para a rotina da BIOS, sem vibração. O código de diagnóstico é próprio (ARM, ID, sistema de arquivos e
GPU): o original é ligado à checagem de cartucho legítimo do fabricante. A animação também é desenho próprio.

## Testar com o PSIO simulado

`simulador/` adapta o emulador Mednafen para fazer o papel do cartucho: uma pasta do PC
vira o cartão SD e responde aos comandos do PSIO.

    cd simulador
    ./compilar.sh                  # uma vez
    python3 cartao_teste.py cartao # cartão com jogos de mentira (refaça após ./gerar.py)
    ./rodar.sh cartao              # ou outra pasta com MENU.SYS e os seus jogos

Precisa de uma BIOS americana (`BIOS=/caminho/arquivo.bin`; por padrão usa a do DuckStation).
Teclas: setas, X = X, C = bola, S = quadrado, D = triângulo, Enter = Start, Q/W = L1/R1, A/F = L2/R2, F10 = reset (volta ao menu).
Para simular a retirada do SD, crie o arquivo `.retirado` na pasta do cartão; apague para recolocar.
`CONTROLE=dualshock ./rodar.sh cartao` usa um controle com vibração.
No terminal, as linhas `[PSIO]` mostram cada comando recebido.

Limites: o comportamento foi deduzido do menu original, não medido em um PSIO. Não prova que o
cartucho real aceita este `MENU.SYS`, nem mede a velocidade do cartão. O menu 2.6.28 original roda
nele até a checagem final de cartucho legítimo, que não é imitada.

## Testes

    python3 testes/comparar_comandos.py MENU.EXE saida/obra/menu.elf
    python3 testes/simular_cartucho.py saida/obra/menu.elf

O primeiro compara, registrador por registrador, cada comando com o do menu 2.6.28
(`MENU.EXE` extraído do `PSIO.DAT`). O segundo usa um cartucho simulado, feito a partir
do que o menu original espera; não prova como o real se comporta.
