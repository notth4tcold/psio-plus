#include <stdint.h>
#include "fundo.h"

typedef struct { uint32_t s[8], gp, sp, fp, ra; } Contexto;

void fundo_trocar(Contexto *de, const Contexto *para);
__asm__(
	".set push\n.set noreorder\n.set noat\n.text\n.globl fundo_trocar\n.ent fundo_trocar\nfundo_trocar:\n"
	"sw $s0, 0($a0)\nsw $s1, 4($a0)\nsw $s2, 8($a0)\nsw $s3, 12($a0)\n"
	"sw $s4, 16($a0)\nsw $s5, 20($a0)\nsw $s6, 24($a0)\nsw $s7, 28($a0)\n"
	"sw $gp, 32($a0)\nsw $sp, 36($a0)\nsw $fp, 40($a0)\nsw $ra, 44($a0)\n"
	"lw $s0, 0($a1)\nlw $s1, 4($a1)\nlw $s2, 8($a1)\nlw $s3, 12($a1)\n"
	"lw $s4, 16($a1)\nlw $s5, 20($a1)\nlw $s6, 24($a1)\nlw $s7, 28($a1)\n"
	"lw $gp, 32($a1)\nlw $sp, 36($a1)\nlw $fp, 40($a1)\nlw $ra, 44($a1)\n"
	"nop\njr $ra\nnop\n.end fundo_trocar\n.set pop\n");

static uint32_t _pilha_fundo[8192 / 4] __attribute__((aligned(8)));
static Contexto _principal, _fundo;
static void   (*_tarefa)(void);
static volatile int _ativo, _dentro, _cancelar;

static void rodar(void) {
	for (;;) {
		_tarefa();
		_ativo = 0;
		fundo_trocar(&_fundo, &_principal);
	}
}

void fundo_preparar(void (*tarefa)(void)) {
	uint32_t gp;
	__asm__ volatile("move %0, $gp" : "=r"(gp));
	_tarefa   = tarefa;
	_fundo.gp = gp;
	_fundo.sp = (uint32_t) _pilha_fundo + sizeof(_pilha_fundo) - 32;
	_fundo.ra = (uint32_t) rodar;
}

void fundo_passo(void) {
	_ativo = _dentro = 1;
	fundo_trocar(&_principal, &_fundo);
	_dentro = 0;
}

int fundo_ativo(void)  { return _ativo; }
int fundo_dentro(void) { return _dentro; }
int fundo_cancelado(void) { return _dentro && _cancelar; }

int fundo_ceder(void) {
	if (!_dentro)
		return 0;
	fundo_trocar(&_fundo, &_principal);
	return _cancelar;
}

void fundo_parar(void) {
	_cancelar = 1;
	while (_ativo)
		fundo_passo();
	_cancelar = 0;
}
