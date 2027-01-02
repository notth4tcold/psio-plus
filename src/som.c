// Bipes do menu: uma onda quadrada curta, criada aqui mesmo.
#include <stdint.h>
#include <string.h>
#include <psxspu.h>
#include <hwregs_c.h>
#include "som.h"

#define ENDERECO 0x1010

static int _ligado, _resta; // _ligado: 0 não, 1 sim, 2 sem rolagem

void som_iniciar(void) {
	static uint32_t bloco[16];
	uint8_t *b = (uint8_t *) bloco;

	// um bloco ADPCM de 28 amostras (meia onda alta, meia baixa) que se repete
	b[0] = 0x01;
	b[1] = 0x07;
	for (int i = 2; i < 16; i++)
		b[i] = i < 9 ? 0x77 : 0x99;
	SpuInit();
	SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
	SpuSetTransferStartAddr(ENDERECO);
	SpuWrite(bloco, sizeof(bloco));
	SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
	SpuSetVoiceStartAddr(0, ENDERECO);
	SpuSetVoiceADSR(0, 0, 0, 0, 0, 15);
	SpuSetVoiceVolume(0, 0x1c00, 0x1c00);
}

void som_ligar(int modo) {
	_ligado = modo;
}

void som_tocar(int nota) {
	static const uint16_t tom[] = { 0x0700, 0x0a80, 0x0500, 0x0300, 0x0600, 0x0800, 0x0980, 0x0c00 };
	if (!_ligado || (_ligado == 2 && nota == SOM_MOVER)) // 2 = sem som ao rolar
		return;
	SpuSetVoicePitch(0, tom[nota & 7]);
	SpuSetKey(1, 1);
	_resta = nota == SOM_ERRO ? 10 : nota == SOM_MOVER ? 2 : nota >= SOM_LOGO ? 12 : 4;
}

/* Som de conquista */

#define ENDERECO2 0x1030 // voz 1

static uint16_t _tab[SOM_TABELA];
static int      _falta; // quadros

void som_conquista(uint16_t *t, int qual, int volume) {
	// blocos ADPCM de 28 amostras que se repetem: um seno e uma onda quadrada (mais baixa, que já soa forte)
	static const uint16_t seno[8] = { 0x0700, 0x4320, 0x7765, 0x4567, 0xe023, 0xabcd, 0xa999, 0xedcb };
	static const uint16_t quadrada[8] = { 0x0700, 0x5555, 0x5555, 0x5555, 0xbb55, 0xbbbb, 0xbbbb, 0xbbbb };
	static const uint16_t volumes[] = { 0x2800, 0x3f00, 0x1400 };
	// uma nota a cada 8 quadros, 0 = deixa soar a anterior; 0x0aa3 é um dó
	static const struct { const uint16_t *onda; uint16_t notas[8]; } sons[] = {
		{ seno,     { 0x0aa3, 0, 0x0d66, 0, 0x0fed, 0, 0x1546, 0 } },
		{ quadrada, { 0x0a09, 0x0d66 } },
		{ quadrada, { 0x07f7, 0x0aa3, 0x0d66, 0x0fed, 0, 0x0d66, 0x0fed, 0 } },
	};
	for (int i = 0; i < 8; i++) {
		t[i]      = sons[qual].onda[i];
		t[14 + i] = sons[qual].notas[i];
	}
	t[8]  = t[9] = volumes[volume];
	t[10] = t[14];
	t[11] = 0x1000 >> 3; // onde o residente põe a onda
	t[12] = 0x000f;
	t[13] = 0xcdc8;
}

void som_ouvir(int qual, int volume) {
	static uint32_t bloco[16];
	SpuSetKey(0, 2);
	_falta = 0;
	if (qual < 0)
		return;
	som_conquista(_tab, qual, volume);
	memcpy(bloco, _tab, 16);
	SpuSetTransferStartAddr(ENDERECO2);
	SpuWrite(bloco, sizeof(bloco));
	SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
	SpuSetVoiceStartAddr(1, ENDERECO2);
	SpuSetVoiceVolume(1, _tab[8], _tab[9]);
	SPU_CH_ADSR1(1) = _tab[12];
	SPU_CH_ADSR2(1) = _tab[13];
	_falta = 120;
}

void som_quadro(void) {
	if (_falta) {
		int i = 15 - (_falta >> 3);
		if (!(_falta & 7) && i < 8 && _tab[14 + i]) {
			SpuSetVoicePitch(1, _tab[14 + i]);
			SpuSetKey(1, 2);
		}
		if (!--_falta)
			SpuSetKey(0, 2);
	}
	if (_resta && !--_resta)
		SpuSetKey(0, 1);
}

void som_parar(void) {
	SpuSetKey(0, 0xffffff);
	SpuSetCommonMasterVolume(0, 0);
}
