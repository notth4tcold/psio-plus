# Porta de entrada do programa residente. O vetor de exceções (0x80000080) salta para res_entrada, que
# segue depois para o tratador da BIOS. Na entrada só k0 pode ser usado à vontade.
	.set noreorder
	.set noat
	.section .inicio, "ax"

# Igual a Cabecalho em main.c, que preenche tudo isto ao instalar
original:                       # as 4 instruções que levam ao tratador da BIOS
	.word 0, 0, 0, 0
	.globl res_novo, res_regiao
res_novo:   .word 0             # 1 = firmware 2.8
res_regiao: .word 0             # 'A', 'E' ou 'I': a do console
	.word res_entrada
	.globl res_igr
res_igr:    .word 0             # 1 = vigiar o controle
#ifdef CONQUISTAS
	.globl res_porta
res_porta:  .word 0             # 0 ou 0x2000: a entrada do cartão com o ESP32
#ifdef SOM
	.globl res_som
res_som:    .space 44           # o som escolhido no menu: onda[8], ajuste da voz[6], notas[8] (ver som.c)
#endif
#endif

res_entrada:
	lui  $k0, %hi(guarda_k1)
	sw   $k1, %lo(guarda_k1)($k0)

	# Som do CD: o PSIO o entrega pela entrada externa do SPU, e os jogos só ajustam a do CD.
	# Copia o volume do CD (1DB0) para a externa (1DB4) e os bits 0 e 2 do controle para 1 e 3,
	# como o menu 2.7.19 faz no modo LoadExec K1V4.
	lui  $k0, 0x1f80
	lw   $k1, 0x1db0($k0)
	nop
	sw   $k1, 0x1db4($k0)
	lhu  $k1, 0x1daa($k0)
	nop
	andi $k0, $k1, 5
	sll  $k0, $k0, 1
	andi $k1, $k1, 0xfff5
	or   $k1, $k1, $k0
	lui  $k0, 0x1f80
	sh   $k1, 0x1daa($k0)

#ifdef CONQUISTAS
	mfc0 $k1, $13
	nop
#else
	lui  $k0, %hi(res_igr)
	lw   $k0, %lo(res_igr)($k0)
	mfc0 $k1, $13
	beqz $k0, sair
#endif
	andi $k1, 0x7c
	bnez $k1, sair              # não é interrupção
	lui  $k0, 0x1f80
	lw   $k1, 0x1070($k0)
	lw   $k0, 0x1074($k0)
	nop
	and  $k1, $k0
	andi $k1, 1
	beqz $k1, sair              # não é o começo de um quadro
	lui  $k0, %hi(guarda)
	addiu $k0, %lo(guarda)
	sw $1, 0($k0)
	sw $2, 4($k0)
	sw $3, 8($k0)
	sw $4, 12($k0)
	sw $5, 16($k0)
	sw $6, 20($k0)
	sw $7, 24($k0)
	sw $8, 28($k0)
	sw $9, 32($k0)
	sw $10, 36($k0)
	sw $11, 40($k0)
	sw $12, 44($k0)
	sw $13, 48($k0)
	sw $14, 52($k0)
	sw $15, 56($k0)
	sw $24, 60($k0)
	sw $25, 64($k0)
	sw $28, 68($k0)
	sw $29, 72($k0)
	sw $31, 76($k0)
	mfhi $2
	mflo $3
	sw $2, 80($k0)
	sw $3, 84($k0)
	lui  $sp, %hi(res_pilha)
#ifdef CONQUISTAS
	jal  res_quadro
#else
	jal  res_vigiar
#endif
	addiu $sp, %lo(res_pilha)
	lui  $k0, %hi(guarda)
	addiu $k0, %lo(guarda)
	lw $2, 80($k0)
	lw $3, 84($k0)
	nop
	mthi $2
	mtlo $3
	lw $1, 0($k0)
	lw $2, 4($k0)
	lw $3, 8($k0)
	lw $4, 12($k0)
	lw $5, 16($k0)
	lw $6, 20($k0)
	lw $7, 24($k0)
	lw $8, 28($k0)
	lw $9, 32($k0)
	lw $10, 36($k0)
	lw $11, 40($k0)
	lw $12, 44($k0)
	lw $13, 48($k0)
	lw $14, 52($k0)
	lw $15, 56($k0)
	lw $24, 60($k0)
	lw $25, 64($k0)
	lw $28, 68($k0)
	lw $29, 72($k0)
	lw $31, 76($k0)
sair:
	lui  $k0, %hi(guarda_k1)
	lw   $k1, %lo(guarda_k1)($k0)
	j    original
	nop

	.section .bss
	.balign 4
guarda_k1: .space 4
guarda:    .space 88
