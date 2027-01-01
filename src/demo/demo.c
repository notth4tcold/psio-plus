// Programa que faz o papel de "jogo" no modo demo: prova que o menu entrega o
// console em bom estado para outro executável.
#include <psxapi.h>
#include <psxetc.h>
#include <psxgpu.h>

int main(void) {
	DISPENV disp;
	DRAWENV draw;
	ResetGraph(0);
	SetDefDispEnv(&disp, 0, 0, 320, 240);
	SetDefDrawEnv(&draw, 0, 0, 320, 240);
	setRGB0(&draw, 0, 70, 30);
	draw.isbg = 1;
	FntLoad(960, 0);
	FntOpen(40, 100, 240, 60, 0, 100);
	for (int n = 0;; n++) {
		PutDispEnv(&disp);
		PutDrawEnv(&draw);
		FntPrint(-1, "O \"JOGO\" INICIOU\n\nQUADRO %d", n);
		FntFlush(-1);
		DrawSync(0);
		SetDispMask(1);
		VSync(0);
	}
}
