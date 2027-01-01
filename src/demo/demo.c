// Programa que faz o papel de "jogo" no modo demo e no simulador: prova que o menu entrega o console
// em bom estado. Lê o controle pela BIOS, como muitos jogos, e conta os quadros em que ele sumiu.
#include <psxapi.h>
#include <psxetc.h>
#include <psxgpu.h>

static uint8_t _pad[2][34];

int main(void) {
	DISPENV disp;
	DRAWENV draw;
	int sumiu = 0;
	ResetGraph(0);
	SetDefDispEnv(&disp, 0, 0, 320, 240);
	SetDefDrawEnv(&draw, 0, 0, 320, 240);
	setRGB0(&draw, 0, 70, 30);
	draw.isbg = 1;
	FntLoad(960, 0);
	FntOpen(40, 100, 240, 90, 0, 160);
	InitPAD(_pad[0], 34, _pad[1], 34);
	StartPAD();
	ChangeClearPAD(0);
	*(volatile uint32_t *) 0x1f801db0 = 0x12345678; // no início Direto, a entrada externa deve copiar
	*(volatile uint16_t *) 0x1f801daa = 0xc001;
	for (int n = 0;; n++) {
		PutDispEnv(&disp);
		PutDrawEnv(&draw);
		if (n > 60 && _pad[0][0])
			sumiu++;
		FntPrint(-1, "O \"JOGO\" INICIOU\n\nQUADRO %d\n\nCONTROLE %02X %02X%02X\nSUMIU %d\nSOM %08X %04X", n, _pad[0][1], _pad[0][2], _pad[0][3], sumiu,
			*(volatile uint32_t *) 0x1f801db4, *(volatile uint16_t *) 0x1f801daa);
		FntFlush(-1);
		DrawSync(0);
		SetDispMask(1);
		VSync(0);
	}
}
