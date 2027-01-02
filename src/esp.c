#include <string.h>
#include <psxetc.h>
#include <psxgpu.h>
#include <hwregs_c.h>
#include "controle.h"
#include "esp.h"

#define DESCE    64  // bytes recebidos por quadro, no máximo: uns 3 ms
#define REPETE   100 // quadros até mandar o mesmo pedido outra vez
#define DESISTE  420 // quadros até dizer que o ESP32 não respondeu

static uint8_t _pedido[CV_PEDIDO_MAX], _dados[CV_DADOS_MAX], _msg[CV_DADOS_MAX + 6];
static int     _npedido, _nmsg, _quadros, _mandar, _porta = -1, _falhas, _estado = ESP_PARADO;
static uint8_t _seq;

void esp_iniciar(void) {
	_porta  = -1;
	_estado = ESP_PARADO;
	_nmsg   = _falhas = 0;
	_seq    = TIMER_VALUE(1); // não repete o número da última vez que o menu abriu
}

void esp_pedir(int op, const void *dados, int n) {
	if (n > CV_PEDIDO_MAX - 5)
		n = CV_PEDIDO_MAX - 5;
	_pedido[0] = CV_PEDIDO;
	_pedido[1] = ++_seq;
	_pedido[2] = op;
	_pedido[3] = n;
	memcpy(_pedido + 4, dados, n);
	_pedido[4 + n] = cv_soma(_pedido, 4 + n);
	_npedido = n + 5;
	_quadros = _falhas = 0;
	_mandar  = 1;
	_estado  = ESP_ESPERANDO;
}

// Uma troca com o cartão. Devolve quantos bytes desceram ou -1.
static int _trocar(int porta, const uint8_t *sobe, int n, uint8_t *desce) {
	uint8_t r;
	int     vem = -1, i, total;

	if (!controle_cartao_abrir(porta))
		return -1;
	if (!controle_cartao_byte(0x81, &r, 0) && !controle_cartao_byte(0x2a, &r, 0)
			&& !controle_cartao_byte(DESCE, &r, 0) && !controle_cartao_byte(n, &r, 0)
			&& !controle_cartao_byte(0, &r, 0) && r <= DESCE) {
		total = r > n ? r : n;
		vem   = r;
		for (i = 0; i < total; i++) {
			if (controle_cartao_byte(i < n ? sobe[i] : 0, &r, 0))
				break;
			if (i < vem)
				desce[i] = r;
		}
		if (i < total || controle_cartao_byte(0, &r, 1) || r != 0x47)
			vem = -1;
	}
	controle_cartao_fechar();
	return vem;
}

// Junta os bytes até formar a resposta ao pedido atual; o que não for isso é descartado.
static void _juntar(uint8_t b) {
	_msg[_nmsg++] = b;
	while (_nmsg) {
		int n = _nmsg > 4 ? _msg[4] : 0, usa = 1;
		if (_msg[0] == CV_MARCA1 && (_nmsg < 2 || _msg[1] == CV_MARCA2) && n <= CV_DADOS_MAX) {
			if (_nmsg < n + 6)
				return; // falta chegar o resto
			if (!cv_soma(_msg, n + 6)) {
				usa = n + 6;
				if (_estado == ESP_ESPERANDO && _msg[2] == _pedido[1] && _msg[3] == _pedido[2]) {
					memcpy(_dados, _msg + 5, n);
					_estado = n;
				}
			}
		}
		_nmsg -= usa; // estragada ou alheia: tenta do byte seguinte
		memmove(_msg, _msg + usa, _nmsg);
	}
}

int esp_passo(void) {
	static uint8_t desce[DESCE];
	int n;

	if (_estado != ESP_ESPERANDO)
		return _estado;
	n = _trocar(_porta < 0 ? _quadros & 1 : _porta, _pedido, _mandar ? _npedido : 0, desce);
	_quadros++;
	if (n < 0) {
		// um tropeço isolado não conta; sem nenhuma troca boa, o cartão não está lá ou não tem a ponte
		if (++_falhas > 30)
			_estado = ESP_SEM_CARTAO, _porta = -1;
	} else {
		if (_porta < 0)
			_porta = (_quadros - 1) & 1;
		_falhas = 0;
		_mandar = 0;
		for (int i = 0; i < n; i++)
			_juntar(desce[i]);
	}
	if (_estado == ESP_ESPERANDO) {
		if (_quadros >= DESISTE)
			_estado = ESP_CALADO;
		else if (!(_quadros % REPETE))
			_mandar = 1;
	}
	return _estado;
}

int esp_vez(void) {
	return _seq;
}

const uint8_t *esp_dados(void) {
	return _dados;
}

int esp_ponte(void) {
	uint8_t lixo[DESCE];
	for (int i = 0; i < 8; i++) {
		if (_trocar(i & 1, 0, 0, lixo) >= 0)
			return (i & 1) ? 0x2000 : 0;
		VSync(0);
	}
	return -1;
}

// O agente lê ordens de 4 em 4 bytes: um resto de resposta ao menu na fila do cartão o deixaria torto.
int esp_jogo_comeca(const uint8_t hash[16], const char *nome, int com_som) {
	uint8_t lixo[DESCE], msg[17 + 40];
	int     n = strlen(nome), porta = _porta < 0 ? 0 : _porta, vazios = 0, ok = 0;

	for (int i = 0; i < 90 && vazios < 12; i++) {
		int r = _trocar(porta, 0, 0, lixo);
		vazios = r ? 0 : vazios + 1;
		VSync(0);
	}
	if (vazios < 12)
		return 0;
	n = n > 39 ? 39 : n;
	msg[0] = com_som ? CV_JOGO_SOM : CV_JOGO;
	memcpy(msg + 1, hash, 16);
	memcpy(msg + 17, nome, n);
	for (int i = 0; i < 5 && !ok; i++) {
		ok = _trocar(porta, msg, 17 + n, lixo) >= 0;
		VSync(0);
	}
	return ok;
}
