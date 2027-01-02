// Programa que fica na memória do sistema enquanto o jogo roda, no início Direto. entrada.S passa o
// som do CD para a entrada do PSIO; este arquivo faz o IGR: vê no controle o pedido de sair e volta
// ao menu. No Midboot não serve: o console reinicia, a memória do sistema é refeita e o cartucho
// cuida do som.
#include <stdint.h>

#define R8(a)  (*(volatile uint8_t *) (a))
#define R16(a) (*(volatile uint16_t *) (a))
#define R32(a) (*(volatile uint32_t *) (a))
#define CD(n)  R8(0x1f801800 + (n))

#define SIO_DADO   R8(0x1f801040)
#define SIO_ESTADO R16(0x1f801044)
#define SIO_MODO   R16(0x1f801048)
#define SIO_CTRL   R16(0x1f80104a)
#define SIO_VEL    R16(0x1f80104e)
#define IRQ_ESTADO R16(0x1f801070)
#define IRQ_MASCARA R16(0x1f801074)

extern uint32_t res_novo, res_regiao;

static void pausa(int n) {
	while (n--)
		__asm__ volatile("nop");
}

/* Controle */

static int byte(uint8_t tx, uint8_t *rx, int ultimo) {
	int t = 0;
	SIO_DADO = tx;
	while (!(SIO_ESTADO & 2))
		if (++t > 1500)
			return -1;
	*rx = SIO_DADO;
	if (ultimo)
		return 0;
	for (t = 0; !(SIO_ESTADO & 0x200);)
		if (++t > 400)
			return -1;
	for (t = 0; (SIO_ESTADO & 0x80) && t < 400; t++)
		;
	SIO_CTRL = 0x1013;
	IRQ_ESTADO = (uint16_t) ~0x80;
	return 0;
}

// Botões do controle 1 (0 = apertado), 0xffff sem controle, < 0 se o jogo está usando a porta.
static int botoes(void) {
	static const uint8_t tx[5] = { 0x01, 0x42 };
	uint16_t ctrl = SIO_CTRL, modo = SIO_MODO, vel = SIO_VEL;
	static int aberta;
	uint8_t rx[5];
	int i;

	// Aviso pendente só conta se o jogo o espera; quem lê a porta sem interrupções o deixa ligado.
	if (IRQ_ESTADO & IRQ_MASCARA & 0x80)
		return -1;
	if (ctrl & 2) {
		// Porta aberta: ou há uma troca em curso (controle ou cartão de memória), ou o jogo a deixa
		// assim. Só depois de 15 quadros seguidos, e se nada se mexer em 0,5 ms, é o segundo caso.
		if (++aberta < 15)
			return -1;
		uint16_t antes = SIO_ESTADO;
		for (i = 0; i < 1000; i++)
			if ((SIO_ESTADO & 0x202) || ((SIO_ESTADO ^ antes) & 7) || (IRQ_ESTADO & IRQ_MASCARA & 0x80))
				return -1;
	}
	aberta = 0;
	SIO_CTRL = 0x0040;
	SIO_MODO = 0x000d;
	SIO_VEL  = 0x0088;
	SIO_CTRL = 0x0010;
	pausa(40);
	SIO_CTRL = 0x1003;
	for (i = 0; i < 8; i++)
		(void) SIO_DADO;
	pausa(200);
	for (i = 0; i < 5; i++)
		if (byte(tx[i], &rx[i], i == 4))
			break;
	pausa(40);
	SIO_CTRL = 0x0010;
	SIO_CTRL = 0;
	IRQ_ESTADO = (uint16_t) ~0x80;
	SIO_MODO = modo;
	SIO_VEL  = vel;
	SIO_CTRL = ctrl & ~0x50;
	pausa(1500); // o jogo costuma ler o controle logo em seguida: dá tempo de ele soltar a linha
	if (i < 5 || rx[2] != 0x5a)
		return 0xffff;
	i = rx[1] >> 4; // digital, manche, analógico e em configuração
	return i == 4 || i == 5 || i == 7 || i == 15 ? rx[3] | rx[4] << 8 : 0xffff;
}

/* Volta ao menu. As interrupções já estão desligadas e não voltam a ligar. */

static void quadros(int n) {
	while (n--) {
		IRQ_ESTADO = (uint16_t) ~1;
		for (int t = 0; !(IRQ_ESTADO & 1) && t < 200000; t++)
			;
	}
}

static void cd_limpar(void) {
	CD(0) = 1;
	for (int t = 0; t < 1000; t++) {
		CD(3) = 7;
		if (!(CD(3) & 7))
			break;
	}
	CD(0) = 0;
}

// Como _enviar() de cart.c: manda o comando e espera a resposta, mas não para sempre.
static void cd_cmd(uint8_t cmd, int n, uint8_t a, uint8_t b) {
	int q = 0;
	CD(0) = 0;
	while ((CD(0) & 0x80) && q++ < 30)
		quadros(1);
	CD(0) = 1;
	CD(2) = 0;
	cd_limpar();
	if (n > 0)
		CD(2) = a;
	if (n > 1)
		CD(2) = b;
	CD(1) = cmd;
	CD(0) = 1;
	for (int t = 0; !(CD(3) & 7) && t < 400000; t++)
		;
	cd_limpar();
}

static void regiao_do_console(void) {
	const uint8_t sce[4] = { 'S', 'C', 'E', res_regiao };
	int soma = 0;
	CD(0) = 0;
	CD(3) = 0;
	CD(3) = 0x40;
	CD(0) = 1;
	for (int i = 0; i < 256; i++) {
		uint8_t v = i < 4 ? sce[i] : 0;
		CD(1) = v;
		soma += v;
	}
	CD(0) = 0;
	CD(3) = 0;
	CD(2) = 0x55;
	CD(2) = 0xaa;
	CD(2) = soma & 0xff;
	CD(2) = soma >> 8;
	CD(1) = 0x25;
	CD(0) = 1;
	for (int t = 0; !(CD(3) & 7) && t < 400000; t++)
		;
	cd_limpar();
}

static void voltar(void) {
	IRQ_MASCARA = 0;
	SIO_CTRL = 0x0040;
	for (uint32_t a = 0x1f801088; a < 0x1f8010f0; a += 0x10) // para as transferências
		R32(a) = 0;
	R32(0x1f8010f0) = 0x07654321;
	R16(0x1f801d80) = 0; // cala o som
	R16(0x1f801d82) = 0;
	R16(0x1f801d8c) = 0xffff;
	R16(0x1f801d8e) = 0xffff;
	R16(0x1f801db0) = 0;
	R16(0x1f801db2) = 0;
	R32(0x1f801db4) = 0;
	R32(0x1f801824) = 0x80000000;
	R32(0x1f801814) = 0; // vídeo no estado de ligar, com a tela apagada

	// Esta ordem e estes tempos deram certo no console na primeira volta (1.0.23 e 1.0.24). Com o
	// 0x40(0) e uma leitura de conferência (1.0.25), nem a primeira deu.
	cd_cmd(0x09, 0, 0, 0); // o jogo podia estar lendo
	quadros(10);
	cd_cmd(0x27, 1, 1, 0); // modo menu
	quadros(7);
	if (res_regiao) // a do jogo pode ser outra, e a BIOS confere de novo ao ler o menu
		regiao_do_console();
	if (!res_novo) {
		cd_cmd(0x21, 1, 2, 0);
		quadros(5);
	}
	cd_cmd(0x20, 2, 0xff, 0xff); // raiz do cartão: o disco volta a ser o MENU.SYS
	quadros(20);
	// como ao ligar; no modo menu os setores vêm com cabeçalho e a BIOS não reconhece o disco
	cd_cmd(0x27, 1, 0, 0);
	quadros(7);

	// nada do jogo fica para trás
	for (uint32_t *p = (uint32_t *) 0x80010000; p < (uint32_t *) 0x80200000; p++)
		*(volatile uint32_t *) p = 0;
	for (uint32_t a = 0x1f800000; a < 0x1f800400; a += 4)
		R32(a) = 0;
	// começo da BIOS, como quando se liga o console
	__asm__ volatile("mtc0 $0, $7\n\tnop\n\tjr %0\n\tnop" : : "r"(0xbfc00000));
	for (;;)
		;
}

// Lê o controle a cada 12 quadros, para pesar pouco no jogo e na vibração. Precisa ver os botões
// quatro vezes seguidas (meio segundo) para não sair sem querer.
// Com as conquistas, diz se usou a porta do controle.
#ifdef CONQUISTAS
int res_vigiar(void) {
#define USOU(v) return v
#else
void res_vigiar(void) {
#define USOU(v) return
#endif
	static int espera = 120, vistos;
	int b;

	if (--espera > 0)
		USOU(0);
	b = botoes();
	if (b < 0)
		USOU(0); // tenta no próximo quadro
	espera = 12;
	// L1 L2 R1 R2 Select Start. L3 e R3 não servem: no modo digital o controle não os informa
	if (b & 0x0f09) {
		vistos = 0;
		USOU(1);
	}
	espera = 6;
	if (++vistos >= 4)
		voltar();
	USOU(1);
}
