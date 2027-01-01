// Driver de CD próprio.
//
// O PSIO observa as escritas nos registradores do CD. A biblioteca do kit faz
// acessos que a do menu original nunca faz: grava 0x40 no registrador 3 antes de
// cada comando (para o PSIO, 0x40 ali abre um bloco de dados), reconhece as
// interrupções de outro jeito, não acerta o tempo do barramento e pede setores
// sem cabeçalho (o PSIO manda com cabeçalho). Aqui a sequência é a do original.
#include <string.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxgpu.h>
#include <hwregs_c.h>
#include "cd.h"
#include "fundo.h"

#define TEMPO_COM   0x1325
#define MODO        0xa0 // velocidade dupla, setor com cabeçalho
#define LIMITE      240  // quadros de espera por um comando
#define CMD_LER     6
#define CMD_PAUSA   9
#define CMD_INICIO  10
#define CMD_SOM     12
#define CMD_MODO    14

static volatile uint8_t _sync = 2, _resp[8], _status;
static volatile int     _faltam, _pausando;
static uint8_t          _cmd, _modo;
static uint8_t         *_destino;
static int              _lba;

static int bcd(int n) {
	return n / 10 * 16 + n % 10;
}

static void posicao(int lba, uint8_t *p) {
	lba += 150;
	p[0] = bcd(lba / 4500);
	p[1] = bcd(lba / 75 % 60);
	p[2] = bcd(lba % 75);
	p[3] = 0;
}

static void escrever(uint8_t cmd, const uint8_t *p, int n) {
	_sync = 0;
	CD_REG(0) = 0;
	for (int i = 0; i < n; i++)
		CD_REG(2) = p[i];
	_cmd = cmd;
	CD_REG(1) = cmd;
}

static void buscar(void *buf, int palavras) {
	CD_REG(0) = 0;
	CD_REG(3) = 0x80;
	BUS_CD_CFG    = 0x20943;
	BUS_COM_DELAY = 0x1323;
	DMA_DPCR |= 0x8000;
	DMA_MADR(3) = (uint32_t) buf;
	DMA_BCR(3)  = palavras | 0x10000;
	for (int i = 0; !(CD_REG(0) & 0x40) && i < 100000; i++)
		;
	DMA_CHCR(3) = 0x11000000;
	while (DMA_CHCR(3) & 0x01000000)
		;
	BUS_COM_DELAY = TEMPO_COM;
}

static void setor_chegou(void) {
	uint32_t cab[3];
	uint8_t  p[4];

	if (_faltam <= 0)
		return;
	buscar(cab, 3);
	posicao(_lba, p);
	if (memcmp(cab, p, 3)) { // setor errado: quem chamou tenta de novo
		_faltam = -1;
	} else {
		buscar(_destino, 512);
		_destino += 2048;
		_lba++;
		_faltam--;
	}
	if (_faltam <= 0) {
		_pausando = 1;
		escrever(CMD_PAUSA, 0, 0);
	}
}

// Trata uma interrupção; devolve 0 quando não há mais nenhuma.
static int tratar(void) {
	uint8_t r[8] = { 0 };
	int     n = 0, tipo;

	CD_REG(0) = 1;
	tipo = CD_REG(3) & 7;
	if (!tipo)
		return 0;
	while (tipo != (CD_REG(3) & 7))
		tipo = CD_REG(3) & 7;
	while (n < 8 && (CD_REG(0) & 0x20))
		r[n++] = CD_REG(1);
	CD_REG(0) = 1;
	CD_REG(3) = 7;
	CD_REG(2) = 7;
	_status = r[0];

	if (tipo == 1) {
		CD_REG(0) = 0;
		CD_REG(3) = 0;
		setor_chegou();
		return 1;
	}
	if (tipo == 4) { // fim da faixa: não interessa ao menu
		if (_faltam > 0)
			_faltam = -1;
		return 1;
	}
	for (int i = 0; i < 8; i++)
		_resp[i] = r[i];
	if (tipo == 5 || (tipo == 3 && (r[0] & 0x1d)))
		_sync = 5;
	else if (tipo == 2)
		_sync = 2;
	else // estes ainda mandam uma segunda resposta
		_sync = (_cmd >= 7 && _cmd <= 10) ? 3 : 2;
	if (_pausando && _sync != 3)
		_pausando = 0;
	return 1;
}

static void interrupcao(void) {
	uint8_t banco = CD_REG(0) & 3;
	while (tratar())
		;
	CD_REG(0) = banco;
}

static void esvaziar(void) {
	int saiu = EnterCriticalSection();
	CD_REG(0) = 1;
	while (CD_REG(3) & 7) {
		CD_REG(0) = 1;
		CD_REG(3) = 7;
		CD_REG(2) = 7;
	}
	_sync = 2;
	_faltam = _pausando = 0;
	CD_REG(0) = 0;
	CD_REG(3) = 0;
	BUS_COM_DELAY = TEMPO_COM;
	if (saiu)
		ExitCriticalSection();
}

__attribute__((noinline)) int CdSync(int modo, uint8_t *resp) {
	int fim = VSync(-1) + LIMITE, s;
	while ((s = _sync) != 2 && s != 5) {
		if (modo)
			return 0;
		fundo_ceder();
		if (VSync(-1) > fim) {
			esvaziar();
			return -1;
		}
	}
	_sync = 2;
	if (resp)
		for (int i = 0; i < 8; i++)
			resp[i] = _resp[i];
	return s;
}

// Espera só a primeira resposta, como o CdControl original.
__attribute__((noinline)) int CdControl(uint8_t cmd, const void *param, uint8_t *resp) {
	int n = cmd == CD_SETLOC ? 3 : cmd == CMD_MODO ? 1 : 0, fim, s;

	CdSync(0, 0);
	if (cmd == CMD_MODO)
		_modo = *(const uint8_t *) param;
	escrever(cmd, param, n);
	fim = VSync(-1) + LIMITE;
	while (!(s = _sync)) {
		fundo_ceder();
		if (VSync(-1) > fim) {
			esvaziar();
			return 0;
		}
	}
	if (resp)
		for (int i = 0; i < 8; i++)
			resp[i] = _resp[i];
	return s != 5;
}

__attribute__((noinline)) int CdReset(void) {
	int saiu = EnterCriticalSection();
	InterruptCallback(IRQ_CD, interrupcao);
	if (saiu)
		ExitCriticalSection();
	_modo = 0;
	esvaziar();
	CdControl(CD_NOP, 0, 0);
	if (_status & CD_TAMPA)
		CdControl(CD_NOP, 0, 0);
	if (!CdControl(CMD_INICIO, 0, 0) || !CdControl(CMD_SOM, 0, 0))
		return 0;
	return CdSync(0, 0) == 2;
}

__attribute__((noinline)) int CdInit(void) {
	for (int i = 0; i < 5; i++)
		if (CdReset()) {
			// volumes do CD, como no original
			CD_REG(0) = 2;
			CD_REG(2) = 0x80;
			CD_REG(3) = 0;
			CD_REG(0) = 3;
			CD_REG(1) = 0x80;
			CD_REG(2) = 0;
			CD_REG(3) = 0x20;
			return 1;
		}
	return 0;
}

static int _ultimo, _quando;

// Começa uma leitura e volta logo: os setores chegam pelas interrupções. Até
// cd_andamento() devolver 0 ou -1, ou cd_parar(), nada mais pode usar o CD.
void cd_iniciar(int lba, int n, void *buf) {
	uint8_t p[4], modo = MODO;

	posicao(lba, p);
	CdControl(CD_SETLOC, p, 0);
	if (_status & 0xe0)
		CdControl(CMD_PAUSA, 0, 0);
	if (_status & CD_TAMPA)
		CdControl(CD_NOP, 0, 0);
	CdSync(0, 0);
	esvaziar();
	if (_modo != MODO)
		CdControl(CMD_MODO, &modo, 0);
	CdSync(0, 0);
	_destino = buf;
	_lba     = lba;
	_faltam  = n;
	escrever(CMD_LER, 0, 0);
	_ultimo = n;
	_quando = VSync(-1);
}

void cd_parar(void) { // também recomeça do zero depois de um erro
	esvaziar();
	CdControl(CMD_PAUSA, 0, 0);
	CdSync(0, 0);
	_modo = 0;
}

// Setores que faltam (pelo menos 1 enquanto não termina), 0 = pronto, -1 = erro.
int cd_andamento(void) {
	int f = _faltam;
	if (f != _ultimo) {
		_ultimo = f;
		_quando = VSync(-1);
	}
	if (f >= 0 && VSync(-1) > _quando + 120)
		f = -1;
	else if (f > 0 || _pausando)
		return f > 0 ? f : 1;
	if (f < 0) {
		cd_parar();
		return -1;
	}
	return 0;
}

int cd_ler(int lba, int n, void *buf) {
	int r;

	if (fundo_cancelado())
		return -1;
	cd_iniciar(lba, n, buf);
	while ((r = cd_andamento()) > 0)
		if (fundo_ceder()) {
			cd_parar();
			return -1;
		}
	return r;
}

int cd_arquivo(const char *nome, int *lba) {
	static uint32_t setor[512];
	const uint8_t  *s = (const uint8_t *) setor;
	int             t = strlen(nome), tam;

	if (cd_ler(16, 1, setor))
		return -1;
	memcpy(lba, s + 156 + 2, 4);
	if (cd_ler(*lba, 1, setor))
		return -1;
	for (int i = 0; i < 2048 && s[i]; i += s[i])
		if (s[i + 32] == t && !memcmp(s + i + 33, nome, t)) {
			memcpy(lba, s + i + 2, 4);
			memcpy(&tam, s + i + 10, 4);
			return tam;
		}
	return -1;
}
