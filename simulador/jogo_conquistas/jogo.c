// Jogo de teste para as conquistas: duas telas alternadas, controle lido pela BIOS e leitura contínua do próprio
// disco, com conferência. Mostra quantas vezes o controle sumiu, a leitura falhou ou um quadro se perdeu.
// O contador fica em 0x80100000 e os botões em 0x80100004, onde o ESP32 de mentira os procura.
#include <psxapi.h>
#include <psxcd.h>
#include <psxetc.h>
#include <psxgpu.h>

#define CONTA  (*(volatile uint32_t *) 0x80100000)
#define BOTOES ((volatile uint8_t *) 0x80100004)
#define LER    16

static uint8_t  _pad[2][34];
static uint32_t _buf[LER * 512];

// Um tom baixo e sem fim na voz 23, para o som da conquista ter de achar outra; soma dos ajustes das vozes, sem o volume atual.
#define SPU ((volatile uint16_t *) 0x1f801c00)

static void tom(void) {
	SPU[0xc0] = SPU[0xc1] = 0x3fff;
	SPU[0xd5] = 0xc001;
	for (int v = 0; v < 24; v++) { // como as bibliotecas da Sony deixam: caladas, no bloco 0x1000
		SPU[v * 8] = SPU[v * 8 + 1] = 0;
		SPU[v * 8 + 2] = 0x100 + v;
		SPU[v * 8 + 3] = 0x200;
		SPU[v * 8 + 4] = SPU[v * 8 + 5] = 0;
	}
	SPU[0xc6] = 0xffff;
	SPU[0xc7] = 0xff;
	VSync(3);
	SPU[0xd3] = 0x1010 >> 3;
	SPU[0xd4] = 0x0704;
	for (int i = 0; i < 7; i++)
		SPU[0xd4] = i < 4 ? 0x7777 : 0x9999;
	SPU[0xd5] = 0xc011;
	VSync(1);
	SPU[0xd5] = 0xc001;
	volatile uint16_t *r = SPU + 23 * 8;
	r[0] = r[1] = 0x0300;
	r[2] = 0x0400;
	r[3] = 0x1010 >> 3;
	r[4] = 0x000f;
	r[5] = 0;
	SPU[0xc5] = 0x80;
}

static uint32_t vozes(void) {
	uint32_t s = 0;
	for (int i = 0; i < 192; i++)
		if ((i & 7) < 6)
			s = s * 31 + SPU[i];
	return s;
}

int main(void) {
	DISPENV disp[2];
	DRAWENV draw[2];
	CdlFILE f;
	uint32_t certa = 0;
	int sumiu = 0, leu = 0, errou = 0, perdeu = 0, q = 0, ativo = 0, ultimo = 0, folga = 0, sobra = 0;

	ResetGraph(0);
	for (int i = 0; i < 2; i++) {
		SetDefDispEnv(&disp[i], 0, i * 240, 320, 240);
		SetDefDrawEnv(&draw[i], 0, (1 - i) * 240, 320, 240);
		setRGB0(&draw[i], 20, 40, 90);
		draw[i].isbg = 1;
	}
	FntLoad(960, 0);
	FntOpen(40, 90, 240, 100, 0, 200);
	InitPAD(_pad[0], 34, _pad[1], 34);
	StartPAD();
	ChangeClearPAD(0);
	CdInit();
	int tem = CdSearchFile(&f, "\\TEST_000.01;1") != 0;
	CONTA = 0;
	tom();
	uint32_t antes = vozes();
	int emprestada = 0;
	*(volatile uint32_t *) 0x1f801db0 = 0x12345678; // no início Direto, a entrada externa deve copiar
	*(volatile uint16_t *) 0x1f801daa = 0xc001;
	ultimo = VSync(-1);
	for (int n = 0;; n++) {
		PutDispEnv(&disp[q]);
		PutDrawEnv(&draw[q]);
		q ^= 1;
		CONTA = n;
		BOTOES[0] = _pad[0][2];
		BOTOES[1] = _pad[0][3]; // X = 0x40
		if (n > 60 && _pad[0][0])
			sumiu++;
		if (tem && ativo && !CdReadSync(1, 0)) {
			uint32_t s = 0;
			for (int i = 0; i < LER * 512; i++)
				s = s * 31 + _buf[i];
			if (!certa)
				certa = s;
			if (s != certa)
				errou++;
			leu++;
			ativo = 0;
		} else if (tem && ativo && CdReadSync(1, 0) < 0) {
			errou++;
			ativo = 0;
		}
		if (tem && !ativo) {
			CdControl(CdlSetloc, &f.pos, 0);
			ativo = CdRead(LER, _buf, CdlModeSpeed);
		}
		if (vozes() != antes)
			emprestada++;
		FntPrint(-1, "JOGO DE CONQUISTAS\n\nQUADRO %d SOBRA %d\nPERDIDOS %d\nCONTROLE %02X%02X SUMIU %d\nDISCO %s LEU %d ERROU %d\nSOM %08X %04X\nVOZES %s, EMPRESTADA %d", n, sobra, perdeu,
			_pad[0][2], _pad[0][3], sumiu, tem ? "OK" : "NAO ACHOU", leu, errou,
			*(volatile uint32_t *) 0x1f801db4, *(volatile uint16_t *) 0x1f801daa,
			vozes() == antes ? "IGUAIS" : "MUDARAM", emprestada);
		FntFlush(-1);
		DrawSync(0);
		SetDispMask(1);
		// quanto sobra do quadro para o jogo: cai quando o programa residente toma tempo
		for (int v0 = VSync(-1); VSync(-1) == v0;)
			folga++;
		if (!(n & 63)) {
			sobra = folga >> 6;
			folga = 0;
		}
		int v = VSync(-1);
		if (n > 60 && v - ultimo > 1)
			perdeu += v - ultimo - 1;
		ultimo = v;
	}
}
