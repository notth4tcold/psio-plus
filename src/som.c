// Bipes do menu: uma onda quadrada curta, criada aqui mesmo.
#include <stdint.h>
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

void som_quadro(void) {
	if (_resta && !--_resta)
		SpuSetKey(0, 1);
}

void som_parar(void) {
	SpuSetKey(0, 0xffffff);
	SpuSetCommonMasterVolume(0, 0);
}
