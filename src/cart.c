#include <string.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxgpu.h>
#include <hwregs_c.h>
#include "cart.h"
#include "cd.h"
#include "fundo.h"

static uint32_t _setor[2 * TAM_SETOR / 4];
// Leituras vizinhas juntadas numa só. O menu original não faz isso; por isso a
// primeira vez é feita dos dois jeitos e só vale se o resultado for o mesmo.
enum { NAO_SEI, JUNTA, SEPARA };
static int      _lista_junta, _arq_junta, _palpite;

static void separar(int *como) {
	if (!fundo_cancelado()) // desistir no meio não diz nada sobre o cartucho
		*como = SEPARA;
}

static void pausa(int quadros) {
	int fim;
	if (!fundo_dentro()) {
		VSync(quadros);
		return;
	}
	fim = VSync(-1) + quadros;
	while (VSync(-1) < fim)
		fundo_ceder();
}

static int      _novo; // firmware 2.8 ou mais novo
uint32_t cart_t_comandos, cart_t_leituras; // linhas de vídeo gastas, para o diagnóstico

static int ler_medindo(int lba, int n, void *buf) {
	uint16_t t = TIMER_VALUE(1);
	int r = cd_ler(lba, n, buf);
	cart_t_leituras += (uint16_t) (TIMER_VALUE(1) - t);
	return r;
}

// noinline: os testes substituem esta função por um cartucho simulado
__attribute__((noinline)) int cart_ler_setores(int lba, int n, void *buf) {
	for (int i = 0; i < 4; i++) {
		if (!ler_medindo(lba, n, buf))
			return 0;
		if (fundo_cancelado())
			break;
		pausa(10);
	}
	return -1;
}

// Uma tentativa só.
__attribute__((noinline)) int cart_tentar_setores(int lba, int n, void *buf) {
	return ler_medindo(lba, n, buf);
}

__attribute__((noinline)) int cart_ler_setor(int lba, void *buf) {
	return cart_ler_setores(lba, 1, buf);
}

/* Comandos. A ordem das escritas e das esperas é a do menu original, conferida
   por testes/comparar_comandos.py; noinline deixa cada um visível para o teste. */
#define COMANDO __attribute__((noinline))

static void _cmd_cdsync(uint8_t cmd, uint8_t v) {
	CdSync(0, 0);
	CD_REG(0) = 0;
	CD_REG(2) = v;
	CD_REG(1) = cmd;
	CdSync(0, 0);
}

// Firmware 2.8: como o menu 2.7.19, manda o comando e espera a resposta do cartucho,
// em vez de esperar um tempo fixo. A máscara do CD fica desligada para o tratador
// de interrupções não consumir a resposta.
static void _enviar(uint8_t cmd) {
	uint16_t t = TIMER_VALUE(1);
	int fim = VSync(-1) + 120;
	uint8_t mascara;

	CD_REG(0) = 0;
	mascara   = CD_REG(3);
	CD_REG(0) = 1;
	CD_REG(2) = 0;
	CD_REG(0) = 0;
	CD_REG(1) = cmd;
	CD_REG(0) = 1;
	while (!(CD_REG(3) & 7) && VSync(-1) < fim)
		fundo_ceder();
	CD_REG(0) = 1;
	do
		CD_REG(3) = 7;
	while ((CD_REG(3) & 7) && VSync(-1) < fim);
	CD_REG(2) = mascara;
	CD_REG(0) = 0;
	cart_t_comandos += (uint16_t) (TIMER_VALUE(1) - t);
}

static uint8_t _cmd_le_byte(uint8_t cmd) {
	VSync(7);
	CD_REG(0) = 0;
	CD_REG(3) = 0x1f;
	CD_REG(1) = cmd;
	CD_REG(0) = 0;
	VSync(7);
	return CD_REG(1);
}

void    cart_modo_menu(uint8_t v) { _cmd_cdsync(0x27, v); }
void    cart_cmd33(uint8_t v)     { _cmd_cdsync(0x33, v); }
void    cart_cmd86(uint8_t v)     { _cmd_cdsync(0x86, v); }
void    cart_cmd88(uint8_t v)     { _cmd_cdsync(0x88, v); }
uint8_t cart_id(void)             { return _cmd_le_byte(0x26); }
// Só para diagnóstico: o mesmo pedido com as interrupções paradas, para saber se
// o tratador do kit está consumindo a resposta. Devolve também o estado do CD.
uint8_t cart_id_sem_irq(uint8_t *estado) {
	uint8_t id;
	VSync(7);
	int saiu = EnterCriticalSection();
	CD_REG(0) = 0;
	CD_REG(3) = 0x1f;
	CD_REG(1) = 0x26;
	CD_REG(0) = 0;
	for (volatile int i = 0; i < 300000; i++)
		;
	*estado = CD_REG(0);
	id = CD_REG(1);
	if (saiu)
		ExitCriticalSection();
	return id;
}

uint8_t cart_tipo_fs(void)        { return _cmd_le_byte(0x28); }

COMANDO void cart_cmd21(uint8_t v) {
	if (_novo) {
		CD_REG(0) = 0;
		CD_REG(2) = v;
		_enviar(0x21);
		return;
	}
	pausa(5);
	CD_REG(0) = 0;
	CD_REG(2) = v;
	CD_REG(1) = 0x21;
}

COMANDO void cart_disco(uint8_t n) {
	if (fundo_cancelado())
		return;
	if (_novo) {
		int fim = VSync(-1) + 120;
		CD_REG(0) = 0;
		CD_REG(2) = n;
		_enviar(0x40);
		while ((CD_REG(0) & 0x80) && VSync(-1) < fim)
			fundo_ceder();
		return;
	}
	pausa(7);
	CD_REG(0) = 0;
	CD_REG(2) = n;
	CD_REG(1) = 0x40;
	pausa(7);
}

COMANDO void cart_selecionar(uint16_t id) {
	if (fundo_cancelado())
		return;
	if (_novo) { // o 2.7.19 não manda o 0x21(2) antes
		CD_REG(0) = 0;
		CD_REG(2) = id & 0xff;
		CD_REG(2) = id >> 8;
		_enviar(0x20);
		return;
	}
	cart_cmd21(2);
	pausa(5);
	CD_REG(2) = id & 0xff;
	CD_REG(2) = id >> 8;
	CD_REG(1) = 0x20;
}

COMANDO void cart_caminho(const char *nome) {
	if (!*nome || fundo_cancelado())
		return;
	if (!_novo)
		pausa(5);
	CD_REG(0) = 0;
	CD_REG(3) = 0;
	CD_REG(3) = 0x40;
	CD_REG(0) = 1;
	for (int i = 0; i < 0x100; i++) {
		CD_REG(1) = nome[i];
		if (!nome[i])
			break;
	}
	if (_novo) {
		_enviar(0x31);
		return;
	}
	CD_REG(0) = 0;
	CD_REG(1) = 0x31;
}

// Bloco de 256 bytes seguido de 0x55 0xAA e da soma.
// CMD_REGIAO é o 0x25 no modo antigo, sem espera: o início com fastboot funciona assim no console.
#define CMD_REGIAO 0x125
static void _enviar_bloco(int cmd, const uint8_t *bloco) {
	int soma = 0, espera = _novo && cmd != CMD_REGIAO;

	if (!espera) // o 2.7.19 não reinicia o CD aqui; espera a resposta
		CdReset();
	CD_REG(0) = 0;
	CD_REG(3) = 0;
	CD_REG(3) = 0x40;
	CD_REG(0) = 1;
	for (int i = 0; i < 0x100; i++) {
		CD_REG(1) = bloco[i];
		soma += bloco[i];
	}
	CD_REG(0) = 0;
	CD_REG(3) = 0;
	CD_REG(2) = 0x55;
	CD_REG(2) = 0xaa;
	CD_REG(2) = soma & 0xff;
	CD_REG(2) = (soma >> 8) & 0xff;
	if (espera) {
		_enviar(cmd);
		return;
	}
	CD_REG(0) = 0;
	CD_REG(1) = cmd;
}

static void _regiao_enviar(int cmd, const char *sce) {
	static uint8_t bloco[0x100];
	memset(bloco, 0, sizeof(bloco));
	strncpy((char *) bloco, sce, 8);
	_enviar_bloco(cmd, bloco);
}

COMANDO void cart_regiao(const char *sce) {
	_regiao_enviar(CMD_REGIAO, sce);
}

COMANDO void cart_salvar(const uint8_t *bloco) {
	_enviar_bloco(0x24, bloco);
}

COMANDO void cart_disco_abrir(uint8_t n) {
	cart_cmd21(2);
	if (!_novo)
		VSync(5);
	cart_disco(n);
}

COMANDO void cart_cmd84(void) {
	VSync(5);
	CD_REG(0) = 0;
	CD_REG(1) = 0x84;
}

static void _cmd_espera(uint8_t cmd, uint8_t v) {
	CD_REG(0) = 0;
	CD_REG(2) = v;
	_enviar(cmd);
}

// Como o 2.7.19 prepara o jogo.
COMANDO void cart_preparar_abertura(const char *sce) {
	_regiao_enviar(0x25, sce);
	_cmd_espera(0x33, 1);
	VSync(7);
	_cmd_espera(0x27, 0);
	_cmd_espera(0x86, 1);
}

COMANDO void cart_tela_ps1(void) {
	if (!_novo) {
		cart_cmd84();
		cart_cmd21(1);
		return;
	}
	_enviar(0x84);
	CdSync(0, 0);
	cart_cmd21(1);
	CdSync(0, 0);
}

COMANDO void cart_midboot(uint8_t sem_fastboot, uint8_t audio) {
	// Sem o fastboot, a sequência completa do 2.7.19, com o 0x98 e as esperas. Com ele fica
	// a de sempre, que já funciona no console.
	if (_novo && sem_fastboot) {
		_cmd_espera(0x90, 1);
		_cmd_espera(0x83, 1);
		_cmd_espera(0x94, 1);
		_cmd_espera(0x98, audio);
		_enviar(0x84);
		return;
	}
	_cmd_cdsync(0x90, 1);
	VSync(7);
	CD_REG(0) = 0;
	CD_REG(2) = 1;
	CD_REG(1) = 0x83;
	VSync(7);
	_cmd_cdsync(0x94, sem_fastboot);
	cart_cmd84();
}

COMANDO void cart_cmd91(void) {
	CD_REG(0) = 0;
	CD_REG(1) = 0x91;
}

/* Operações compostas */

int cart_ver_setor(int lba, uint8_t *b, int n) {
	if (cart_ler_setor(lba, _setor))
		return -1;
	memcpy(b, _setor, n);
	return 0;
}

int cart_info(CartInfo *info) {
	const uint8_t *s = (const uint8_t *) _setor;
	if (cart_ler_setor(2, _setor))
		return -1;
	memcpy(info->bruto, s, sizeof(info->bruto));
	memcpy(info->fpga, s, 4);
	info->fpga[4]   = 0;
	info->arm       = s[0x0b];
	info->arm_build = s[8];
	_novo           = info->arm >= ARM_NOVO && !memcmp(info->fpga, "DTY", 3);
	info->modo      = s[0x400];
	memcpy(info->serial, s + 0x100, 12);
	info->serial[12] = 0;
	memcpy(info->data, s + 5, 3);
	memcpy(&info->crc_fastboot, s + 0x604, 4);
	memcpy(&info->crc_loader, s + 0x704, 4);
	memcpy(info->opcoes, s + 0x300, TAM_OPCOES);
	return 0;
}

// Setor 0: um byte por item até 0xFF, bit 0x10 = pasta. Setor 1: cada leitura
// do MESMO setor entrega os 32 nomes seguintes.
__attribute__((noinline)) int cart_listar(Item *itens, int max) {
	const uint8_t *s = (const uint8_t *) _setor;
	int n = 0, junto = _novo && _lista_junta == JUNTA;

	if (junto && cart_tentar_setores(0, 2, _setor)) {
		separar(&_lista_junta);
		junto = 0;
	}
	if (!junto && cart_ler_setor(0, _setor))
		return -1;
	while (n < TAM_SETOR && s[n] != 0xff)
		n++;
	n--; // o original também descarta o último byte antes do 0xFF
	if (n <= 0)
		return 0;
	if (n > max)
		return -2;
	for (int i = 0; i < n; i++) {
		itens[i].pasta = (s[i] & 0x10) ? 1 : 0;
		itens[i].id    = i;
	}
	if (junto && n > 32) { // várias páginas: do jeito comum, desde o começo
		if (cart_ler_setor(0, _setor))
			return -1;
		junto = 0;
	}
	if (junto)
		s += TAM_SETOR;
	for (int i = 0; i < n; i++) {
		if (!junto && !(i & 31) && cart_ler_setor(1, _setor))
			return -3;
		memcpy(itens[i].nome, &s[(i & 31) * TAM_NOME], TAM_NOME);
		itens[i].nome[TAM_NOME] = 0;
	}
	return n;
}

static uint32_t somar(const uint32_t *p, int palavras) {
	uint32_t s = 0;
	while (palavras-- > 0)
		s = s * 31 + *p++;
	return s;
}

static int nomes_diferentes(const Item *itens, int n) {
	const char *s = (const char *) _setor + TAM_SETOR;
	for (int i = 0; i < n && i < 32; i++)
		if (strncmp(itens[i].nome, s + i * TAM_NOME, TAM_NOME))
			return 1;
	return 0;
}

// Confere se a pasta aberta no cartucho é a de "itens" (n itens), comparando os
// tipos e os primeiros nomes. 0 = é a mesma.
__attribute__((noinline)) int cart_conferir(const Item *itens, int n) {
	const uint8_t *s = (const uint8_t *) _setor;
	int junto = _novo && _lista_junta == JUNTA;

	if (junto && cart_tentar_setores(0, 2, _setor)) {
		separar(&_lista_junta);
		junto = 0;
	}
	if (!junto && cart_ler_setor(0, _setor))
		return -1;
	for (int i = 0; i < n; i++)
		if (s[i] == 0xff || itens[i].pasta != !!(s[i] & 0x10))
			return -2;
	if (n + 1 < TAM_SETOR && ((n && s[n] == 0xff) || s[n + 1] != 0xff)) // há um byte a mais, ver cart_listar
		return -2;
	if (n <= 0)
		return 0;
	if (!junto && cart_ler_setor(1, _setor + TAM_SETOR / 4))
		return -1;
	if (nomes_diferentes(itens, n))
		return -2;
	if (_novo && _lista_junta == NAO_SEI) {
		uint32_t soma = somar(_setor, TAM_SETOR / 4);
		if (!cart_tentar_setores(0, 2, _setor) && somar(_setor, TAM_SETOR / 4) == soma
			&& !nomes_diferentes(itens, n))
			_lista_junta = JUNTA;
		else
			separar(&_lista_junta);
	}
	return 0;
}

// Tamanho no setor 2 (+0x200). O conteúdo começa no setor 3: até o firmware 2.7,
// cada leitura do MESMO setor 3 traz a parte seguinte; no 2.8, a parte i está no
// setor 3 + i, e o menu 2.7.19 lê tudo de uma vez.
int cart_arquivo_abrir(const char *nome) {
	uint32_t tam;
	cart_caminho(nome);
	CdControl(CD_NOP, 0, 0);
	if (cart_ler_setor(2, _setor))
		return -1;
	memcpy(&tam, (uint8_t *) _setor + 0x200, 4);
	return tam > 0x7fffffff ? -2 : (int) tam;
}

// Lê a próxima parte (até um setor) do arquivo aberto.
int cart_arquivo_parte(void *buf, int falta) {
	int parte = falta > TAM_SETOR ? TAM_SETOR : falta;
	if (cart_ler_setor(3, _setor))
		return -3;
	memcpy(buf, _setor, parte);
	return parte;
}

int cart_em_sequencia(void) {
	return _novo;
}

int cart_arquivo_inteiro(void *buf, int tam) {
	return cart_ler_setores(3, (tam + TAM_SETOR - 1) / TAM_SETOR, buf) ? -3 : 0;
}

__attribute__((noinline)) int cart_ler_arquivo(const char *nome, void *buf, int max) {
	int tam = cart_arquivo_abrir(nome);
	if (tam > max)
		return -2;
	if (_novo && tam > 0)
		return cart_arquivo_inteiro(buf, tam) ? -3 : tam;
	for (int lido = 0; lido < tam;) {
		int n = cart_arquivo_parte((uint8_t *) buf + lido, tam - lido);
		if (n < 0)
			return n;
		lido += n;
	}
	return tam;
}

// Tamanho (setor 2) e conteúdo (3 em diante) numa leitura só, contando que o
// arquivo tenha o tamanho do anterior, o que é comum nas capas.
__attribute__((noinline)) int cart_arquivo_junto(const char *nome, void *buf, int max) {
	uint32_t *antes = (uint32_t *) buf - TAM_SETOR / 4, soma;
	int tam, n;

	if (_arq_junta == JUNTA && _palpite && _palpite * TAM_SETOR <= max) {
		cart_caminho(nome);
		CdControl(CD_NOP, 0, 0);
		if (!cart_tentar_setores(2, 1 + _palpite, antes)) {
			memcpy(&tam, (uint8_t *) antes + 0x200, 4);
			if (tam <= 0 || tam > max)
				return tam ? -2 : 0;
			n = (tam + TAM_SETOR - 1) / TAM_SETOR;
			if (n > _palpite && cart_arquivo_inteiro(buf, tam))
				return -3;
			_palpite = n;
			return tam;
		}
		separar(&_arq_junta);
	}
	tam = cart_ler_arquivo(nome, buf, max);
	if (tam <= 0)
		return tam;
	n = _palpite = (tam + TAM_SETOR - 1) / TAM_SETOR;
	if (_novo && _arq_junta == NAO_SEI) {
		uint32_t veio;
		soma = somar(buf, tam / 4);
		separar(&_arq_junta);
		if (!cart_tentar_setores(2, 1 + n, antes)) {
			memcpy(&veio, (uint8_t *) antes + 0x200, 4);
			if (veio == (uint32_t) tam && somar(buf, tam / 4) == soma)
				_arq_junta = JUNTA;
		}
		if (_arq_junta != JUNTA)
			return cart_ler_arquivo(nome, buf, max);
	}
	return tam;
}
