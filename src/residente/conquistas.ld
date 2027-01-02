/* O residente com as conquistas: precisa de mais lugar e começa antes. Num SCPH-5501 o autor do PS1 Link viu a
   BIOS usar até 0x8000C1EA e nada depois disso. O fim é o mesmo de residente.ld. */
SECTIONS {
	. = 0x8000c200;
	.tudo : { *(.inicio) *(.text*) *(.rodata*) *(.data*) *(.sdata*) }
	.bss : { *(.sbss*) *(.bss*) *(COMMON) }
	res_tabela = 0x8000df80 - TABELA; /* gerar.py diz quanto */
	res_pilha = res_tabela - 16;
	ASSERT(. + 240 <= res_pilha, "não cabe: falta lugar para a pilha")
	/DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.comment) *(.pdr) *(.gnu.attributes) }
}
