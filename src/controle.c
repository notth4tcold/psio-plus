#include <string.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxpad.h>
#include <psxgpu.h>
#include <hwregs_c.h>
#include "controle.h"

#define N_(t) t // o menu traduz; ver main.c

static uint8_t  _r[34], _bios[2][34];
static uint16_t _estado = 0xffff;
static uint8_t  _id;
static uint16_t _porta; // 0x2000 só durante a conversa com um cartão na entrada 2
static int      _falhas, _achou, _usa_bios, _etapa, _motor, _vibra;

static int _byte(uint8_t tx, uint8_t *rx, int ultimo) {
	int t = 0;
	SIO_DATA(0) = tx;
	while (!(SIO_STAT(0) & 0x0002))
		if (++t > 3000)
			return -1;
	*rx = SIO_DATA(0);
	if (ultimo)
		return 0;
	for (t = 0; !(SIO_STAT(0) & 0x0200);) // o controle confirma cada byte
		if (++t > 600)
			return -1;
	for (t = 0; (SIO_STAT(0) & 0x0080) && t < 600; t++)
		;
	SIO_CTRL(0) = 0x1013 | _porta;
	IRQ_STAT = (uint16_t) ~(1 << IRQ_SIO0);
	return 0;
}

// Troca um pacote com a porta 1; devolve quantos bytes vieram (0 = sem controle).
static int _pacote(const uint8_t *tx, int ntx, uint8_t *rx) {
	int n = 5, i;
	SIO_CTRL(0) = 0x0010;
	for (volatile int e = 0; e < 40; e++)
		;
	SIO_CTRL(0) = 0x1003;
	for (int i = 0; i < 8; i++)
		(void) SIO_DATA(0); // descarta sobras; sem isso a primeira resposta pode não chegar
	for (volatile int e = 0; e < 120; e++)
		;
	for (i = 0; i < n; i++) {
		if (_byte(i < ntx ? tx[i] : 0, &rx[i], i == n - 1))
			break;
		if (i == 1) {
			if (rx[1] == 0xff)
				break;
			n = 3 + (rx[1] & 15) * 2;
			if (n < 5 || n > 33)
				break;
		}
	}
	for (volatile int e = 0; e < 40; e++)
		;
	SIO_CTRL(0) = 0;
	return i == n ? n : 0;
}

// Os cartões de memória dividem os fios com os controles: a mesma conversa serve aos dois.
int controle_cartao_abrir(int porta) {
	if (_usa_bios) // a BIOS está lendo o controle por conta própria
		return 0;
	_porta = porta ? 0x2000 : 0;
	SIO_CTRL(0) = 0x0010;
	for (volatile int e = 0; e < 40; e++)
		;
	SIO_CTRL(0) = 0x1003 | _porta;
	for (int i = 0; i < 8; i++)
		(void) SIO_DATA(0);
	for (volatile int e = 0; e < 200; e++)
		;
	return 1;
}

int controle_cartao_byte(uint8_t tx, uint8_t *rx, int ultimo) {
	return _byte(tx, rx, ultimo);
}

void controle_cartao_fechar(void) {
	for (volatile int e = 0; e < 40; e++)
		;
	SIO_CTRL(0) = 0;
	_porta = 0;
}

void controle_iniciar(void) {
	SIO_CTRL(0) = 0x0040;
	SIO_MODE(0) = 0x000d;
	SIO_BAUD(0) = 0x0088; // 250 kbps
	SIO_CTRL(0) = 0;
}

void controle_ler(void) {
	// entra na configuração, associa os dois motores e sai; só o DUAL SHOCK aceita
	static const uint8_t config[3][9] = {
		{ 0x01, 0x43, 0x00, 0x01 },
		{ 0x01, 0x4d, 0x00, 0x00, 0x01, 0xff, 0xff, 0xff, 0xff },
		{ 0x01, 0x43, 0x00, 0x00 },
	};
	uint8_t tx[5] = { 0x01, 0x42, 0x00, 0, 0 };
	int n;

	if (_usa_bios) {
		const PadResponse *b = (const PadResponse *) _bios[0];
		_id     = _bios[0][0] ? 0 : _bios[0][1];
		_estado = _bios[0][0] ? 0xffff : b->btn;
		return;
	}
	if (_achou && _etapa < 3 && _id && !_falhas) {
		n = _pacote(config[_etapa], 9, _r);
		if (_etapa == 1)
			_motor = n && _r[1] == 0xf3;
		_etapa = (!n && !_etapa) ? 3 : _etapa + 1;
		return; // a leitura dos botões continua no próximo quadro
	}
	if (_vibra) {
		_vibra--;
		tx[3] = 0x01;
		tx[4] = 0x80;
	}
	n = _pacote(tx, 5, _r);
	if (n && _r[2] == 0x5a) {
		if (_id != _r[1] || _falhas > 5) // trocou de modo ou acabou de ser ligado
			_etapa = 0;
		_id     = _r[1];
		_estado = _r[3] | _r[4] << 8;
		_falhas = 0;
		_achou  = 1;
		if (_id == 0x73 || _id == 0x53) { // alavanca esquerda faz o papel das setas
			if (_r[7] < 0x30) _estado &= ~PAD_LEFT;
			if (_r[7] > 0xd0) _estado &= ~PAD_RIGHT;
			if (_r[8] < 0x30) _estado &= ~PAD_UP;
			if (_r[8] > 0xd0) _estado &= ~PAD_DOWN;
		}
		return;
	}
	if (++_falhas > 5) { // uma falha isolada não solta os botões
		_estado = 0xffff;
		_id = _motor = 0;
	}
	if (!_achou && _falhas > 120) { // plano B: a rotina da BIOS, sem vibração
		_usa_bios = 1;
		SIO_CTRL(0) = 0x0040;
		InitPAD(_bios[0], 34, _bios[1], 34);
		_bios[0][0] = 0xff;
		StartPAD();
		ChangeClearPAD(0);
	}
}

uint16_t controle_botoes(void) {
	return _estado;
}

void controle_vibrar(int quadros) {
	if (_motor && quadros > _vibra)
		_vibra = quadros;
}

// O motor continua no último valor recebido: sem isto, ele vibra durante toda a
// carga, enquanto ninguém lê o controle.
void controle_soltar(void) {
	_vibra = 0;
	if (_usa_bios || !_motor)
		return;
	for (int i = 0; i < 3; i++) { // repete porque um pacote pode falhar
		controle_ler();
		VSync(0);
	}
}

void controle_parar(void) {
	controle_soltar();
	if (_usa_bios)
		StopPAD();
	else {
		SIO_CTRL(0) = 0x0040;
	}
}

int controle_tem_motor(void) {
	return _motor;
}

const char *controle_nome(void) {
	switch (_id) {
		case 0x00: return N_("Nenhum");
		case 0x41: return _motor ? "Digital (Dual Shock)" : "Digital SCPH-1080";
		case 0x73: return _motor ? N_("Analógico (Dual Shock)") : N_("Analógico");
		case 0x53: return "FLIGHT STICK SCPH-1110";
		case 0x23: return "NEGCON NPC-101";
		case 0x12: return "MOUSE SCPH-1090";
		case 0x31: case 0x63: return N_("Pistola");
	}
	return N_("Desconhecido");
}
