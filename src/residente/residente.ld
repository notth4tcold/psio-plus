/* 0x8000D000 a 0x8000DF80: memória reservada ao sistema que a BIOS não usa. Os jogos começam em
   0x80010000. De 0x8000DF80 em diante ficam as correções que alguns jogos põem na BIOS. */
SECTIONS {
	. = 0x8000d000;
	.tudo : { *(.inicio) *(.text*) *(.rodata*) *(.data*) *(.sdata*) }
	.bss : { *(.sbss*) *(.bss*) *(COMMON) }
	res_pilha = 0x8000df70;
	ASSERT(. < 0x8000dd00, "o vigia não cabe: falta lugar para a pilha")
	/DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.comment) *(.pdr) *(.gnu.attributes) }
}
