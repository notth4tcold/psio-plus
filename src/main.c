// Menu novo do PSIO: base com as funções do menu original.
#include <stdio.h>
#include <string.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxgpu.h>
#include <psxpad.h>
#include <hwregs_c.h>
#include "cart.h"
#include "som.h"
#include "cd.h"
#include "fundo.h"
#include "controle.h"
#include "libcrypt.h"
#include "fonte.h"
#include "esp.h"
#include "md5.h"
#include "idiomas.h"

#define NOME      "Psio Plus"
#define VERSAO    "1.0.34" // o último número sobe a cada versão
#define AUTORIA   "by notth4tcold"
#define LARG      320
#define ALT       240
#define LINHAS    11
#define PASSO     14  // altura de cada linha das listas
#define LISTA_Y   42
#define FONTE_X   960
#define LISA_X    896
#define JA_X      832
#define CAPA_X    640
#define CAPA_MAX  128
#define PAPEL_X   320
#define PAPEL_MAX 250814  // mesmo limite do menu original
#define DISCOS    6
#define SETORES(n) (((n) + 2047) / 2048 * 2048)
#define BMP_MAX   (54 + CAPA_MAX * CAPA_MAX * 3 + 1024)

/* O kit não traz comparação sem diferenciar maiúsculas. */

static int minusc(int c) {
	return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int strncasecmp(const char *a, const char *b, int n) {
	for (; n > 0; n--, a++, b++) {
		int d = minusc((uint8_t) *a) - minusc((uint8_t) *b);
		if (d || !*a)
			return d;
	}
	return 0;
}

static int strcasecmp(const char *a, const char *b) {
	return strncasecmp(a, b, 0x7fffffff);
}

/* Opções: as mesmas do menu original, nas mesmas posições do cartucho. */

static struct {
	int pal, regiao, direto, fastboot, som, cor, japones, papel, az, protetor, x, y;
	int progressivo, logo, boot_rapido, vibra, igr, conquistas, aviso, toque, volume, idioma; // toque: 0 não, 1 a 3 qual
} _op = { .progressivo = 1, .logo = 1, .vibra = 1, .regiao = 3, .fastboot = 1, .som = 1, .cor = 4, .az = 1, .protetor = 1, .idioma = INGLES };

#define OP_IGR 0x2e // posição que os menus 2.6.28 e 2.7.19 não usam: bit 0 = IGR, 1 = conquistas, 3 e 4 = onde vai o aviso, 2 e 5 a 7 = som: 0 não, ou 1 + qual + 3 x volume

// Idioma: cada menu original deixa uma posição sem uso. O A no alto diz que o valor é nosso.
#define OP_IDIOMA (cart_em_sequencia() ? 0x16 : 0x19)
static int _idioma_escolhido;

static uint8_t _dsp; // modo de áudio que o menu 2.7.19 deixou salvo (0 = K1V4, o de fábrica)

static int faixa(int v, int max, int padrao) {
	return v >= 0 && v <= max ? v : padrao;
}

// O 2.7.19 (firmware 2.8) guarda as mesmas opções nas mesmas posições; só a assinatura muda.
static int opcoes_validas(const uint8_t *c) {
	return cart_em_sequencia() ? !memcmp(c, "94", 2) : !memcmp(c, "PSX", 3);
}

static void opcoes_ler(const uint8_t *c) {
	if (!opcoes_validas(c))
		return;
	_dsp         = cart_em_sequencia() ? faixa(c[0x02], 4, 0) : 0;
	_op.pal      = !faixa(c[0x03], 1, !_op.pal);
	_op.som      = faixa(c[0x04], 2, 1);
	_op.logo     = faixa(c[0x05] - 1, 2, 1);
	_op.boot_rapido = faixa(c[0x0c], 1, 0);
	_op.vibra    = faixa(c[0x11], 2, 1);
	_op.progressivo = faixa(c[0x18], 1, 1);
	_op.protetor = faixa(c[0x07], 1, 1);
	_op.cor      = faixa(c[0x08], 5, 4);
	_op.japones  = faixa(c[0x09], 1, 0);
	_op.fastboot = faixa(c[0x0a], 1, 1);
	_op.x        = (int8_t) c[0x0f] - (_op.pal ? -2 : 0);
	_op.y        = (int8_t) c[0x10] - (_op.pal ? 16 : 6);
	_op.regiao   = faixa(c[0x12], 3, 3);
	_op.papel    = faixa(c[0x13], 1, 0);
	_op.direto   = !faixa(c[0x15], 1, 1);
	_op.az       = faixa(c[0x17], 1, 1);
	int e = (c[OP_IGR] & 31) < 24 ? c[OP_IGR] : 0;
	_op.igr      = e & 1;
	_op.conquistas = e >> 1 & 1;
	int s = (e >> 2 & 1) | (e >> 5) << 1;
	_op.toque    = s ? 1 + (s - 1) % 3 : 0;
	_op.volume   = s ? faixa((s - 1) / 3, 2, 0) : 0;
	_op.aviso    = e >> 3 & 3; // CV_AVISO_...
	_idioma_escolhido = c[OP_IDIOMA] >= 0xa0 && c[OP_IDIOMA] < 0xa0 + IDIOMAS;
	if (_idioma_escolhido)
		_op.idioma = c[OP_IDIOMA] - 0xa0;
	if (_op.x < -20 || _op.x > 20)
		_op.x = 0;
	if (_op.y < -16 || _op.y > 16)
		_op.y = 0;
}

// Inverso de opcoes_ler; o que este menu não conhece fica como estava.
static void opcoes_montar(uint8_t *c) {
	c[0x03] = !_op.pal;
	c[0x04] = _op.som;
	c[0x05] = _op.logo + 1;
	c[0x07] = _op.protetor;
	c[0x08] = _op.cor;
	c[0x09] = _op.japones;
	c[0x0a] = _op.fastboot;
	c[0x0c] = _op.boot_rapido;
	c[0x0f] = _op.x + (_op.pal ? -2 : 0);
	c[0x10] = _op.y + (_op.pal ? 16 : 6);
	c[0x11] = _op.vibra;
	c[0x12] = _op.regiao;
	c[0x13] = _op.papel;
	c[0x15] = !_op.direto;
	c[0x17] = _op.az;
	c[0x18] = _op.progressivo;
	int s = _op.toque ? _op.toque + 3 * _op.volume : 0;
	c[OP_IGR] = _op.igr | _op.conquistas << 1 | (s & 1) << 2 | _op.aviso << 3 | (s >> 1) << 5;
	if (_idioma_escolhido)
		c[OP_IDIOMA] = 0xa0 + _op.idioma;
}

/* Idiomas: o texto em português é a chave; ver ferramentas/idiomas.txt. T() traduz na hora de
   desenhar; N_() só marca os textos das tabelas, que passam por T() depois. */

#define N_(t) t

static const char *T(const char *t) {
	uint32_t h = 2166136261u;
	int a = 0, b = TEXTOS - 1;
	if (_op.idioma == PORTUGUES)
		return t;
	for (const uint8_t *p = (const uint8_t *) t; *p; p++)
		h = (h ^ *p) * 16777619u;
	while (a <= b) {
		int m = (a + b) / 2;
		if (_textos_soma[m] == h)
			return _textos[m][_op.idioma - 1];
		if (_textos_soma[m] < h)
			a = m + 1;
		else
			b = m - 1;
	}
	return t; // igual em todos
}

/* Carga do console: linhas de vídeo gastas por quadro, pelo contador 1 */

static int      _controle_ligado;
static volatile uint16_t _gpu_fim;
static uint16_t _ini;
static int      _cpu_soma, _gpu_soma, _medidas, _cpu, _gpu;

static void gpu_terminou(void) {
	_gpu_fim = TIMER_VALUE(1);
}

/* Vídeo */

static DISPENV  _disp[2];
static DRAWENV  _draw[2];
// Camadas, da frente para o fundo
enum { C_TEXTO, C_CAPA, C_CAIXA, C_JANELA, C_FUNDO, CAMADAS };
static uint32_t _ot[2][CAMADAS];
static uint8_t  _pri[2][24576];
static uint8_t *_p;
static int      _q;

static void video_ajustar(void) {
	SetVideoMode(_op.pal ? MODE_PAL : MODE_NTSC);
	for (int i = 0; i < 2; i++) {
		_disp[i].isinter  = !_op.progressivo;
		_disp[i].screen.x = _op.x;
		_disp[i].screen.y = (_op.pal ? 24 : 0) + _op.y;
	}
}

static void video_iniciar(void) {
	ResetGraph(0);
	_op.pal = GetVideoMode() == MODE_PAL;
	for (int i = 0; i < 2; i++) {
		SetDefDispEnv(&_disp[i], 0, i ? 0 : ALT, LARG, ALT);
		SetDefDrawEnv(&_draw[i], 0, i ? ALT : 0, LARG, ALT);
		setRGB0(&_draw[i], FUNDO_R, FUNDO_G, FUNDO_B);
		_draw[i].isbg = 1;
	}
	video_ajustar();
	RECT f;
	setRECT(&f, FONTE_X, 0, FONTE_W / 4, FONTE_H);
	LoadImage(&f, _fonte_px);
	DrawSync(0);
	setRECT(&f, FONTE_X, 256, 16, 1);
	LoadImage(&f, _fonte_pal);
	DrawSync(0);
	setRECT(&f, LISA_X, 0, 64, 256);
	LoadImage(&f, _lisa_px);
	DrawSync(0);
	setRECT(&f, JA_X, 0, 64, 256);
	LoadImage(&f, _ja_px);
	DrawSync(0);
	setRECT(&f, FONTE_X, FONTE_H, LOGO_LADO / 2, LOGO_LADO);
	LoadImage(&f, _logo_px);
	DrawSync(0);
	setRECT(&f, FONTE_X, 257, 16, 1);
	LoadImage(&f, _clara_pal);
	DrawSync(0);
	setRECT(&f, FONTE_X, 258, 16, 1);
	LoadImage(&f, _escura_pal);
	DrawSync(0);
	_q = 0;
	ClearOTagR(_ot[0], CAMADAS);
	_p = _pri[0];
	PutDispEnv(&_disp[0]);
	PutDrawEnv(&_draw[0]);
}

/* Segundo plano: roda no tempo que sobra de cada quadro */

static int _fundo_pode;            // a lista está na tela: pode começar leituras novas
static int _fundo_fez;             // a última tarefa encontrou o que fazer
static int _t_lista_pronta, _t_primeira; // quadros desde que o programa começou
static int _capas_lidas, _capas_quadros;  // lidas das pastas e quanto tempo levaram
static int _perdidos, _maior_salto; // quadros perdidos com a lista na tela

static void esperar_quadro(void) {
	static int ultimo, medindo;
	int v = VSync(-1), pode = _fundo_pode, salto;

	while (VSync(-1) == v)
		if (fundo_ativo() || pode) {
			fundo_passo();
			if (!fundo_ativo() && !_fundo_fez)
				pode = 0; // nada a fazer: volta a procurar no próximo quadro
		}
	v     = VSync(-1);
	salto = v - ultimo - 1;
	if (medindo && _fundo_pode && salto > 0) {
		_perdidos += salto;
		if (salto > _maior_salto)
			_maior_salto = salto;
	}
	medindo = _fundo_pode;
	ultimo  = v;
}

static void quadro(void) {
	uint16_t cpu = TIMER_VALUE(1) - _ini;
	DrawSync(0);
	uint16_t gpu = _gpu_fim - _ini;
	int linhas = _op.pal ? 314 : 263;
	_cpu_soma += cpu > linhas ? 100 : cpu * 100 / linhas;
	_gpu_soma += gpu > linhas ? 100 : gpu * 100 / linhas;
	if (++_medidas == 16) {
		_cpu = _cpu_soma / 16;
		_gpu = _gpu_soma / 16;
		_medidas = _cpu_soma = _gpu_soma = 0;
	}
	esperar_quadro();
	if (_controle_ligado)
		controle_ler();
	PutDispEnv(&_disp[_q]);
	PutDrawEnv(&_draw[_q]);
	SetDispMask(1);
	_ini = _gpu_fim = TIMER_VALUE(1);
	DrawOTag(&_ot[_q][CAMADAS - 1]);
	_q ^= 1;
	ClearOTagR(_ot[_q], CAMADAS);
	_p = _pri[_q];
	som_quadro();
}

/* Letras e botões: ver fonte.py. O texto é UTF-8; B_XIS e companhia são desenhos. */

enum { MIUDA, LISA, NEGRITA, GRANDE };                 // letras; MIUDA é a de pontos
enum { BRANCO, CLARO, CINZA, AMARELO, ESCURO };        // ESCURO: sobre a faixa da linha escolhida
static const uint8_t _tinta[][3] = { { 128, 128, 128 }, { 99, 103, 111 }, { 76, 83, 97 }, { 128, 91, 28 }, { 0, 0, 0 } };

// Linha escolhida e medidores. O âmbar fica na posição 4, a que o menu original grava de fábrica.
static const char *const _cores[] = { N_("Azul"), N_("Vermelho"), N_("Verde"), N_("Amarelo"), N_("Âmbar"), N_("Branco") };
static const uint8_t _rgb[][3] = { { 122, 172, 255 }, { 255, 122, 102 }, { 111, 214, 138 }, { 255, 228, 92 }, { 255, 182, 56 }, { 242, 244, 248 } };

static void pagina(int camada, int dtd, int x, int modo) {
	DR_TPAGE *t = (DR_TPAGE *) _p;
	setDrawTPage(t, 0, dtd, getTPage(modo, 0, x, 0));
	addPrim(&_ot[_q][camada], t);
	_p += sizeof(DR_TPAGE);
}

typedef struct { int u, v, w, h, avanco; } Letra;

// Próximo desenho do texto: 0 no fim, 1 letra, 2 botão ou figura (sempre na textura da MIUDA), 3 letra japonesa.
static int letra(int f, const char **t, Letra *l) {
	int c = (uint8_t) *(*t)++, n;
	if (!c)
		return 0;
	if (c <= ICONES) {
		l->u = _icone[c - 1][0];
		l->v = _icone[c - 1][1];
		l->w = l->avanco = _icone[c - 1][2] + 1;
		l->h = ICONE_H;
		return 2;
	}
	if (c >= 0xe0 && c < 0xf0 && **t) { // número da letra japonesa, em dois bytes; ver idiomas.py
		n = (c & 15) << 6 | ((uint8_t) *(*t)++ & 63);
		if (f == GRANDE && n < JA_GRANDES) {
			l->u = n % JA_GRANDES_LINHA * JA_GRANDE;
			l->v = n / JA_GRANDES_LINHA * JA_GRANDE;
			l->w = l->h = l->avanco = JA_GRANDE;
		} else {
			l->u = n % JA_LINHA * JA_LADO;
			l->v = JA_V + n / JA_LINHA * JA_LADO;
			l->w = l->h = JA_LADO;
			l->avanco = n < JA_ESTREITAS ? JA_LADO / 2 : JA_LADO;
		}
		return 3;
	}
	n = c >= ' ' && c < 127 ? c - ' ' : '?' - ' ';
	if (c == 0xc3 && ((uint8_t) **t & 0xc0) == 0x80) {
		int a = _acentuada[(uint8_t) *(*t)++ & 63];
		n = a ? a : n;
	}
	if (f) {
		const uint8_t *g = _lisa[f - 1][n];
		l->u = g[0];
		l->v = g[1];
		l->w = g[2];
		l->h = _lisa_alt[f - 1][0];
		l->avanco = g[3];
	} else {
		l->u = n % 32 * 8;
		l->v = n / 32 * FONTE_CEL_H;
		l->w = n ? _letra_w[n] : 0;
		l->h = FONTE_CEL_H;
		l->avanco = _letra_w[n];
	}
	return 1;
}

static int largura_de(int f, const char *t) {
	Letra l;
	int x = 0;
	while (letra(f, &t, &l))
		x += l.avanco;
	return x;
}

static int largura(const char *t) {
	return largura_de(LISA, t);
}

// y é o alto das maiúsculas. Devolve onde o texto terminou.
static int escrever(int f, int x, int y, const char *t, int tinta) {
	const uint8_t *c = _tinta[tinta];
	int k, lx = f ? LISA_X : FONTE_X, topo = f ? _lisa_alt[f - 1][1] : 2, folha = lx;
	Letra l;
	while ((k = letra(f, &t, &l))) {
		if (_p > _pri[_q] + sizeof(_pri[0]) - 1024)
			break;
		if (l.w) { // o espaço não se desenha
			int nova = k == 2 ? FONTE_X : k == 3 ? JA_X : lx;
			if (nova != folha) // as letras até aqui são de outra textura
				pagina(C_TEXTO, 0, folha, 0);
			folha = nova;
			SPRT *s = (SPRT *) _p;
			setSprt(s);
			setXY0(s, x, y - (k == 2 ? 3 : k == 3 ? l.h == JA_LADO ? f == GRANDE ? -2 : 3 : 3 : topo));
			setUV0(s, l.u, l.v);
			setWH(s, l.w, l.h);
			if (k == 2 || (k == 1 && !f)) {
				setClut(s, FONTE_X, 256);
			} else {
				setClut(s, FONTE_X, tinta == ESCURO ? 258 : 257);
			}
			if (k == 2)
				setRGB0(s, 128, 128, 128);
			else if ((f || k == 3) && tinta == ESCURO) // aqui a tinta é a cor da faixa; a letra sai preta
				setRGB0(s, _rgb[_op.cor][0], _rgb[_op.cor][1], _rgb[_op.cor][2]);
			else
				setRGB0(s, c[0], c[1], c[2]);
			addPrim(&_ot[_q][C_TEXTO], s);
			_p += sizeof(SPRT);
		}
		x += l.avanco;
	}
	pagina(C_TEXTO, 0, folha, 0);
	return x;
}

static int texto_em(int x, int y, const char *t, int tinta) {
	return escrever(LISA, x, y, t, tinta);
}

static void texto(int x, int y, const char *t) {
	escrever(LISA, x, y, t, BRANCO);
}

static void texto_meio(int x, int y, const char *t, int tinta) {
	escrever(LISA, x - largura(t) / 2, y, t, tinta);
}

static void miudo(int x, int y, const char *t, int tinta) {
	escrever(MIUDA, x, y, t, tinta);
}

// Nome vindo do cartão, cortado para caber e sem os caracteres que a fonte não tem.
// (O sprintf do kit não entende "%.33s".)
static void nome_curto(char *d, const char *nome, int max) {
	int i = 0;
	for (; nome[i] && i < max; i++)
		d[i] = (nome[i] >= ' ' && nome[i] < 127) ? nome[i] : '_';
	d[i] = 0;
	if (nome[i] && max > 2)
		d[max - 1] = d[max - 2] = '.';
}

// Corta o nome pela largura em pontos.
static void nome_caber(char *d, const char *nome, int max, int f) {
	int n = strlen(nome), inteiro = 1, pontos = largura_de(f, "..");
	nome_curto(d, nome, n > 63 ? 63 : n);
	n = strlen(d);
	while (n && largura_de(f, d) > max - (inteiro ? 0 : pontos)) {
		d[--n] = 0;
		inteiro = 0;
	}
	if (!inteiro)
		strcpy(d + n, "..");
}

// Tira "(USA)" e parecidos do nome da pasta. Devolve a região, ou 0 se não achar.
static const char *nome_limpo(char *d, const char *nome) {
	static const char *const reg[][2] = { { "(USA", N_("América") }, { "(Europe", N_("Europa") }, { "(Japan", N_("Japão") },
		{ "(Brazil", N_("Brasil") }, { "(World", N_("Mundial") }, { "(Asia", N_("Ásia") } };
	nome_curto(d, nome, 63);
	for (char *p = d; (p = strchr(p, '(')); p++)
		for (unsigned i = 0; i < sizeof(reg) / sizeof(reg[0]); i++) {
			int n = strlen(reg[i][0]);
			char *f = strchr(p, ')');
			if (!f || p == d || strncasecmp(p, reg[i][0], n) || (p[n] != ')' && p[n] != ','))
				continue;
			while (p > d && p[-1] == ' ')
				p--;
			memmove(p, f + 1, strlen(f + 1) + 1);
			return reg[i][1];
		}
	return 0;
}

static void bloco(int camada, int x, int y, int w, int h, int r, int g, int b) {
	TILE *t = (TILE *) _p;
	setTile(t);
	setXY0(t, x, y);
	setWH(t, w, h);
	setRGB0(t, r, g, b);
	addPrim(&_ot[_q][camada], t);
	_p += sizeof(TILE);
}

static void caixa(int x, int y, int w, int h, int r, int g, int b) {
	bloco(C_CAIXA, x, y, w, h, r, g, b);
}

// Painel liso, um tom acima do fundo.
static void janela(int x, int y, int w, int h) {
	bloco(C_JANELA, x + 1, y, w - 2, h, 20, 26, 38);
	bloco(C_JANELA, x, y + 1, w, h - 2, 20, 26, 38);
}

// Linha escolhida: faixa de cantos redondos, com y no alto da linha.
static void selecao(int x, int y, int w) {
	const uint8_t *c = _rgb[_op.cor];
	for (int i = 0; i < 3; i++) {
		int k = 2 - i;
		bloco(C_CAIXA, x + k, y + i, w - 2 * k, 15 - 2 * i, c[0], c[1], c[2]);
	}
}

static void papel_desenhar(void);
static int cabecalho(const char *t, const char *direita) {
	papel_desenhar();
	if (direita)
		miudo(304 - largura_de(MIUDA, direita), 20, direita, CINZA);
	return escrever(GRANDE, 16, 13, t, BRANCO);
}

/* Registro de etapas: se travar, a última linha diz onde. */

static char _log[20][40];
static int  _nlog;

static void etapas_desenhar(void) {
	cabecalho(NOME, "version " VERSAO);
	for (int i = 0; i < _nlog; i++)
		miudo(17, 42 + i * 9, _log[i], CLARO);
}

static void logo_desenhar(int x, int y) {
	const uint8_t *c = _rgb[_op.cor];
	for (int i = 0; i < 2; i++) { // a lua e o mais
		SPRT *s = (SPRT *) _p;
		setSprt(s);
		setXY0(s, x, y);
		setUV0(s, i * LOGO_LADO, FONTE_H);
		setWH(s, LOGO_LADO, LOGO_LADO);
		setClut(s, FONTE_X, 257);
		setRGB0(s, i ? c[0] / 2 : 128, i ? c[1] / 2 : 128, i ? c[2] / 2 : 128);
		addPrim(&_ot[_q][C_TEXTO], s);
		_p += sizeof(SPRT);
	}
	pagina(C_TEXTO, 0, FONTE_X, 0);
}

// Tela de carregamento. A linha de baixo mostra a etapa: se travar, diz onde.
static void barra_desenhar(int por_cento, const char *t) {
	const uint8_t *c = _rgb[_op.cor];
	papel_desenhar();
	logo_desenhar(160 - LOGO_LADO / 2, 34);
	escrever(GRANDE, 160 - largura_de(GRANDE, NOME) / 2, 84, NOME, BRANCO);
	escrever(MIUDA, 160 - largura_de(MIUDA, "version " VERSAO) / 2, 108, "version " VERSAO, CINZA);
	caixa(70, 130, (por_cento > 100 ? 100 : por_cento) * 180 / 100, 4, c[0], c[1], c[2]);
	caixa(70, 130, 180, 4, 28, 35, 51);
	texto_meio(160, 146, t, CLARO);
	escrever(MIUDA, 160 - largura_de(MIUDA, AUTORIA) / 2, 212, AUTORIA, CINZA);
}

static void etapa(const char *t) {
	if (_nlog == 18) {
		memmove(_log[0], _log[1], sizeof(_log[0]) * 17);
		_nlog--;
	}
	strncpy(_log[_nlog], t, 39);
	_log[_nlog++][39] = 0;
	for (int i = 0; i < 2; i++) {
		barra_desenhar(_nlog * 4, _log[_nlog - 1]);
		quadro();
	}
}

/* Controle */

static uint16_t _antes = 0xffff;
static int      _rep, _parado;

static uint16_t botoes(void) {
	uint16_t agora = controle_botoes();
	uint16_t novo  = _antes & ~agora;
	uint16_t setas = ~agora & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);
	if (setas && agora == _antes) {
		// segurando: começa em 0,2 s e acelera depois de 0,7 s
		if (++_rep >= 12 && !((_rep - 12) % (_rep > 40 ? 2 : 3)))
			novo |= setas;
	} else {
		_rep = 0;
	}
	_antes = agora;
	_parado = novo || setas ? 0 : _parado + 1;
	if ((novo & setas) && !(_rep & 1))
		som_tocar(SOM_MOVER);
	if (_op.japones) // bola confirma, X volta
		novo = (novo & ~(PAD_CROSS | PAD_CIRCLE)) | (novo & PAD_CROSS ? PAD_CIRCLE : 0) | (novo & PAD_CIRCLE ? PAD_CROSS : 0);
	return novo;
}

// "SO NO INICIO" (2): vibra apenas na animação de abertura do jogo.
static void vibrar(int quadros) {
	if (_op.vibra == 1)
		controle_vibrar(quadros);
}

/* Estado */

static Item     _itens[MAX_ITENS];
static uint16_t _ord[MAX_ITENS], _vis[MAX_ITENS]; // ordem de exibição; os que passam na busca
static int      _n, _no, _nv, _sel, _topo, _demo, _na_raiz = 1;
static int      _raiz_id = -1, _raiz_linha; // item aberto por último e sua linha na tela
static char     _busca[24];
static uint32_t _papel[SETORES(PAPEL_MAX) / 4 + 1];
static int      _tem_papel, _papel_ok;
static char     _discos[DISCOS][TAM_NOME + 1];
static int      _ndiscos, _cu2, _pastas;
static uint32_t _arq_todo[(TAM_SETOR + SETORES(BMP_MAX)) / 4 + 1];
static uint32_t *const _arq = _arq_todo + TAM_SETOR / 4; // ver cart_arquivo_junto
static int      _carga, _t_lista, _t_capa, _t_jogo; // quadros gastos para abrir o jogo
static const char *_abrindo; // jogo cuja tela já pode aparecer durante a carga

// Capa na lista: a pasta do jogo é lida em etapas quando a pessoa para em cima dele.
#define CART_RAIZ   -1
#define CART_OUTRO  -2
static Item     _pasta[64];
static int      _np, _cart_em = CART_RAIZ; // pasta aberta no cartucho; >= 0: a de _pasta
static int      _capas = 1;

// Capas na memória, em 15 bits: só as que estão perto do jogo selecionado. As dos
// CAPASnn.DAT (feitos por capas.py) vêm em blocos de 17, em segundo plano; as
// outras, das pastas, uma a uma. Quem fica longe dá lugar a quem está perto.
#define SLOT_W      80
#define SLOT_H      84
#define SLOT_TAM    (7 * TAM_SETOR)
#define SLOT_FIM    (SLOT_W * SLOT_H * 2) // onde fica a etiqueta: "CAPA", soma do nome, largura, altura
#define SLOTS       72 // o que já foi visto continua aqui enquanto houver lugar
#define BLOCO       17
#define BLOCOS      3  // posições 0 a 50; sem CAPASnn.DAT, são avulsas também
#define PERTO       10 // capas adiantadas para cada lado do selecionado
#define LONGE       9999
#define SEM_LEITURA -1
#define SEM_CAPA    -2
static uint32_t _slots[SLOTS][SLOT_TAM / 4];
static uint8_t  _slot_w[SLOTS], _slot_h[SLOTS], _slot_menor[SLOTS]; // menor: capa reduzida para caber
static int16_t  _slot_dono[SLOTS];
static int16_t  _capa_de[MAX_ITENS]; // por id na raiz: posição, SEM_LEITURA ou SEM_CAPA
static uint8_t  _ndiscos_de[MAX_ITENS]; // por id na raiz; 0 até a pasta ser lida
static uint32_t _raiz_soma;
static int      _capas_id = -1; // a pasta CAPAS, na raiz
static int16_t  _capa_ind[MAX_ITENS]; // por id na raiz: lugar nos CAPASnn.DAT, ou -1
static int16_t  _pos[MAX_ITENS];      // por id: linha na lista, ou -1
static int      _capa_vram = -1, _avulsas; // primeira posição avulsa
static int      _bloco_no[BLOCOS];    // bloco inteiro nas posições, ou -1
static enum { INDICE_LER, INDICE_OK, INDICE_NAO } _indice;
static int      _pac_n, _pac_lugar, _pac_bloco, _pac_prontas, _pac_erros;
static Item     _raiz[MAX_ITENS];     // cópia da raiz enquanto uma pasta está aberta
static int      _raiz_n;
static int      _reler, _sd_fora; // avisos do segundo plano para a lista
static uint16_t _px[CAPA_MAX * CAPA_MAX];
static int      _capa_w, _capa_h;
static CartInfo _info;
static uint8_t  _id, _fs;
static char     _aviso[64];
static int      _aviso_erro;       // fica até a pessoa mexer, em vez de sumir sozinho

static const char *extensao(const char *nome) {
	const char *p = strrchr(nome, '.');
	return p ? p + 1 : "";
}

static int eh_jogo(const Item *i) {
	const char *e = extensao(i->nome);
	return !i->pasta && (!strcasecmp(e, "BIN") || !strcasecmp(e, "ISO") || !strcasecmp(e, "IMG"));
}

static int oculto(const char *n) {
	return n[0] == '.' || !strcasecmp(n, "System Volume Information") || !strncasecmp(n, "FOUND.", 6);
}

// BMP de 24 bits sem compressão, até 128x128 (as capas do menu original são 80x84).
static int bmp_medir(const uint8_t *b, int tam, uint32_t *ini, int32_t *w, int32_t *h) {
	if (tam < 54 || b[0] != 'B' || b[1] != 'M' || b[28] != 24 || b[30])
		return -1;
	memcpy(ini, b + 10, 4);
	memcpy(w, b + 18, 4);
	memcpy(h, b + 22, 4);
	if (*w < 1 || *h < 1 || *w > CAPA_MAX || *h > CAPA_MAX)
		return -2;
	if (*ini > (uint32_t) tam || (uint32_t) (((*w * 3 + 3) & ~3) * *h) > (uint32_t) tam - *ini)
		return -3;
	return 0;
}

static int capa_decodificar(int tam) {
	const uint8_t *b = (const uint8_t *) _arq;
	uint16_t *px = _px;
	uint32_t ini;
	int32_t  w, h;
	int      e = bmp_medir(b, tam, &ini, &w, &h);

	_capa_w    = 0;
	_capa_vram = -1;
	if (e)
		return e;
	int passo = (w * 3 + 3) & ~3;
	int lw = (w + 1) & ~1; // a transferência para a VRAM vai em palavras de 32 bits
	for (int y = 0; y < h; y++) {
		const uint8_t *s = b + ini + (h - 1 - y) * passo;
		for (int x = 0; x < w; x++, s += 3)
			px[y * lw + x] = 0x8000 | (s[0] >> 3) << 10 | (s[1] >> 3) << 5 | (s[2] >> 3);
	}
	RECT r;
	setRECT(&r, CAPA_X, 0, lw, h);
	DrawSync(0);
	LoadImage(&r, (uint32_t *) px);
	DrawSync(0);
	_capa_w = w;
	_capa_h = h;
	return 0;
}

static int distancia(int id) {
	int d;
	if (id < 0 || _pos[id] < 0)
		return LONGE;
	d = _pos[id] - _sel;
	return d < 0 ? -d : d;
}

static void slot_soltar(int s) {
	int id = _slot_dono[s];
	if (id >= 0 && _capa_de[id] == s)
		_capa_de[id] = SEM_LEITURA;
	_slot_dono[s] = -1;
	if (_capa_vram == s)
		_capa_vram = -1;
}

static int avulsa_mais_longe(void) {
	int m = _avulsas, md = -1;
	for (int s = _avulsas; s < SLOTS; s++) {
		int d = _slot_dono[s] < 0 ? LONGE + 1 : distancia(_slot_dono[s]);
		if (d > md) {
			m  = s;
			md = d;
		}
	}
	return m;
}

// Converte o BMP lido em _arq e guarda, reduzindo o que passar de 80x84. Roda em
// segundo plano: faz poucas linhas por vez e não toca na VRAM.
static int capa_guardar(int id, int tam) {
	const uint8_t *b = (const uint8_t *) _arq;
	uint32_t ini;
	int32_t  cw, ch;
	int      e = bmp_medir(b, tam, &ini, &cw, &ch), w, h, lw, s;
	static uint8_t coluna[SLOT_W];

	if (e)
		return e;
	w  = cw > SLOT_W ? SLOT_W : cw;
	h  = ch > SLOT_H ? SLOT_H : ch;
	lw = (w + 1) & ~1;
	for (int x = 0; x < w; x++)
		coluna[x] = x * cw / w;
	s = avulsa_mais_longe();
	slot_soltar(s);
	for (int y = 0; y < h; y++) {
		const uint8_t *l = b + ini + (ch - 1 - y * ch / h) * ((cw * 3 + 3) & ~3);
		uint16_t *d = (uint16_t *) _slots[s] + y * lw;
		for (int x = 0; x < w; x++) {
			const uint8_t *p = l + coluna[x] * 3;
			d[x] = 0x8000 | (p[0] >> 3) << 10 | (p[1] >> 3) << 5 | (p[2] >> 3);
		}
		if (!(y & 3))
			fundo_ceder();
	}
	_slot_w[s]     = w;
	_slot_h[s]     = h;
	_slot_menor[s] = w != cw || h != ch;
	_slot_dono[s]  = id;
	_capa_de[id]   = s;
	return 0;
}

// Põe na VRAM uma capa que já está na memória.
static void capa_usar(int s) {
	RECT r;
	if (_capa_vram == s)
		return;
	setRECT(&r, CAPA_X, 0, (_slot_w[s] + 1) & ~1, _slot_h[s]);
	DrawSync(0);
	LoadImage(&r, _slots[s]);
	DrawSync(0);
	_capa_w = _slot_w[s];
	_capa_h = _slot_h[s];
	_capa_vram = s;
}

// No meio de um espaço de 80x84; as maiores (até 128x128) são reduzidas.
static int _brilho = 128; // 128 = cores normais

static void capa_desenhar(int x, int y) {
	int w = _capa_w > SLOT_W ? SLOT_W : _capa_w, h = _capa_h > SLOT_H ? SLOT_H : _capa_h;
	if (!_capa_w)
		return;
	POLY_FT4 *p = (POLY_FT4 *) _p;
	setPolyFT4(p);
	setXYWH(p, x + (SLOT_W - w) / 2, y + (SLOT_H - h) / 2, w, h);
	setUVWH(p, 0, 0, _capa_w, _capa_h);
	setRGB0(p, _brilho, _brilho, _brilho);
	p->tpage = getTPage(2, 0, CAPA_X, 0);
	addPrim(&_ot[_q][C_CAPA], p);
	_p += sizeof(POLY_FT4);
}

static void capa_moldura(int x, int y, const char *sem) {
	if (!sem) {
		capa_desenhar(x, y);
		return;
	}
	janela(x, y, SLOT_W, SLOT_H);
	texto_meio(x + SLOT_W / 2, y + 38, sem, CINZA);
}

// Papel de parede: WALLPAPER.BMP na raiz, 24 bits, 320x240 a 320x256.
static int papel_decodificar(int tam) {
	const uint8_t *b = (const uint8_t *) _papel;
	static uint16_t px[LARG];
	uint32_t ini;
	int32_t  w, h;

	if (tam < 54 || b[0] != 'B' || b[1] != 'M' || b[28] != 24 || b[30])
		return -1;
	memcpy(&ini, b + 10, 4);
	memcpy(&w, b + 18, 4);
	memcpy(&h, b + 22, 4);
	if (w != LARG || h < ALT || h > 256)
		return -2;
	if (ini > (uint32_t) tam || (uint32_t) (LARG * 3 * h) > (uint32_t) tam - ini)
		return -3;
	for (int y = 0; y < ALT; y++) {
		const uint8_t *s = b + ini + (h - 1 - y - (h - ALT) / 2) * LARG * 3;
		RECT r;
		for (int x = 0; x < LARG; x++, s += 3)
			px[x] = 0x8000 | (s[0] >> 3) << 10 | (s[1] >> 3) << 5 | (s[2] >> 3);
		setRECT(&r, PAPEL_X, y, LARG, 1);
		DrawSync(0);
		LoadImage(&r, (uint32_t *) px);
		DrawSync(0);
		fundo_ceder();
	}
	return 0;
}

static int raiz_abrir(void);

static void papel_ler(void) {
	int tam;
	if (raiz_abrir())
		return;
	tam = cart_ler_arquivo("WALLPAPER.BMP", _papel, PAPEL_MAX);
	if (fundo_cancelado() || _sd_fora)
		return; // tenta de novo quando a lista voltar
	_papel_ok = tam > 0 && !papel_decodificar(tam);
	if (!_papel_ok) {
		_tem_papel = 0;
		_aviso_erro = 0;
		strcpy(_aviso, T("WALLPAPER.BMP: use 320x240, 24 bits"));
	}
}

static int papel_na_tela(void) {
	return _op.papel && _papel_ok;
}

static void papel_desenhar(void) {
	if (!papel_na_tela())
		return; // a tela já vem limpa com a cor do fundo
	for (int i = 0; i < 2; i++) { // uma textura de 15 bits alcança 256 pontos
		SPRT *s = (SPRT *) _p;
		setSprt(s);
		setXY0(s, i * 256, 0);
		setUV0(s, 0, 0);
		setWH(s, i ? LARG - 256 : 256, ALT);
		setRGB0(s, 28, 28, 28); // escurecido, para o texto continuar legível
		addPrim(&_ot[_q][C_FUNDO], s);
		_p += sizeof(SPRT);
		DR_TPAGE *t = (DR_TPAGE *) _p;
		setDrawTPage(t, 0, 0, getTPage(2, 0, PAPEL_X + i * 256, 0));
		addPrim(&_ot[_q][C_FUNDO], t);
		_p += sizeof(DR_TPAGE);
	}
}

/* Lista */

static void lista_demo(void) {
	_n = 40;
	for (int i = 0; i < _n; i++) {
		sprintf(_itens[i].nome, T("Jogo de exemplo %d"), i + 1);
		_itens[i].pasta = 1;
		_itens[i].id    = i;
	}
}

static int menor(int x, int y) {
	const Item *a = &_itens[x], *b = &_itens[y];
	int d;
	if (a->pasta != b->pasta)
		return a->pasta > b->pasta;
	if (_op.az && (d = strcasecmp(a->nome, b->nome)))
		return d < 0;
	return x < y;
}

static int contem(const char *nome, const char *parte) {
	int n = strlen(parte);
	for (; *nome; nome++)
		if (!strncasecmp(nome, parte, n))
			return 1;
	return !n;
}

static void lista_filtrar(void) {
	_nv = 0;
	for (int i = 0; i < _no; i++)
		if (contem(_itens[_ord[i]].nome, _busca))
			_vis[_nv++] = _ord[i];
	for (int i = 0; i < MAX_ITENS; i++)
		_pos[i] = -1;
	for (int i = 0; i < _nv; i++)
		_pos[_vis[i]] = i;
	_sel = _topo = 0;
}

// Escolhe o que interessa e ordena índices; o id do cartucho fica no item.
// A pasta dos arquivos de capas.py não é um jogo
static int eh_capas(const Item *it) {
	return it->pasta && !strcasecmp(it->nome, "CAPAS");
}

static void lista_arrumar(void) {
	_no = 0;
	for (int i = 0; i < _n; i++)
		if (_itens[i].nome[0] && !oculto(_itens[i].nome) && !(_na_raiz && eh_capas(&_itens[i])) && (_itens[i].pasta || eh_jogo(&_itens[i])))
			_ord[_no++] = i;
	for (int salto = _no / 2; salto; salto /= 2)
		for (int i = salto; i < _no; i++) {
			int t = _ord[i], j = i;
			for (; j >= salto && menor(t, _ord[j - salto]); j -= salto)
				_ord[j] = _ord[j - salto];
			_ord[j] = t;
		}
	lista_filtrar();
}

// Só letras e números, para acentos não atrapalharem. Igual a soma() de capas.py.
static uint32_t nome_soma(const char *n) {
	uint32_t h = 2166136261u;
	for (; *n; n++) {
		int c = minusc((uint8_t) *n);
		if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
			h = (h ^ c) * 16777619u;
	}
	return h;
}

// As capas guardadas valem enquanto a raiz for a mesma.
static void capas_conferir(void) {
	uint32_t s = _n;
	for (int i = 0; i < _n; i++)
		for (const char *p = _itens[i].nome; *p; p++)
			s = s * 33 + (uint8_t) *p;
	if (s == _raiz_soma)
		return;
	_raiz_soma = s;
	_avulsas = _pac_erros = 0;
	_capa_vram = -1;
	_indice = INDICE_NAO;
	_capas_id = -1;
	for (int i = 0; i < MAX_ITENS; i++) {
		_capa_de[i]  = SEM_LEITURA;
		_capa_ind[i] = -1;
		_ndiscos_de[i] = 0;
	}
	for (int i = 0; i < BLOCOS; i++)
		_bloco_no[i] = -1;
	for (int i = 0; i < SLOTS; i++)
		_slot_dono[i] = -1;
	for (int i = 0; i < _n; i++)
		if (cart_em_sequencia() && eh_capas(&_itens[i])) {
			_capas_id = _itens[i].id;
			_indice   = INDICE_LER;
		}
}

static int  cartao_fora(void);
static void controle_ligar(void);
static void rodape(const char *t);

/* Volta do IGR: com alguns jogos o cartucho abre o menu sem entregar os setores dele. Testado no
   console: o que resolve é o 0x33(0), depois do 0x86(0); os dois são mandados com 1 ao iniciar o jogo. */

static void volta_do_jogo(void) {
	cart_modo_menu(0);
	VSync(10);
	cart_modo_menu(1);
	VSync(10);
	cart_cmd86(0);
	VSync(7);
	cart_cmd33(0);
	VSync(7);
	cart_disco(0);
	cart_selecionar(ID_RAIZ);
	VSync(20);
}

#define JEITOS 4
static const char *const _jeito[JEITOS] = { "40(0) 20(raiz)", "86(0) 33(0)", "o mesmo, 21(2)", "o mesmo, CdInit" };
static int     _volta_n[JEITOS];
static uint8_t _volta_s0[JEITOS][4];

static int volta_tentar(void) {
	for (int j = 0; j < JEITOS; j++) {
		if (j == 3)
			CdInit();
		if (j)
			volta_do_jogo();
		if (!j)
			cart_disco(0);
		if (j == 2) {
			cart_cmd21(2);
			VSync(7);
		}
		if (!j || j == 2)
			cart_selecionar(ID_RAIZ);
		_n = cart_listar(_itens, MAX_ITENS);
		_volta_n[j] = _n;
		if (_n >= 0) {
			// se os dados do cartucho também tinham vindo errados, lê de novo: firmware e opções
			if (strncasecmp(_info.fpga, "DTY", 3) && !cart_info(&_info)) {
				opcoes_ler(_info.opcoes);
				video_ajustar();
			}
			return 0;
		}
		cart_ver_setor(0, _volta_s0[j], 4);
	}
	return -1;
}

// Nenhum jeito serviu: mostra tudo para uma foto e deixa pedir o reinício ao cartucho.
static void tela_volta(void) {
	uint8_t s0[12] = { 0 }, s2[12] = { 0 }, id = cart_id();
	char l[64];
	int e0 = cart_ver_setor(0, s0, 12), e2 = cart_ver_setor(2, s2, 12);

	for (;;) {
		uint16_t b = botoes();
		int y = 44;
		cabecalho(T("O PSIO não deu a lista"), VERSAO);
		texto_em(17, y, T("Tire uma foto desta tela."), AMARELO);
		for (int j = 0; j < JEITOS; j++) {
			sprintf(l, "%d %s", j + 1, _jeito[j]);
			miudo(17, y + 18 + j * 11, l, CLARO);
			sprintf(l, "%d  %02X%02X%02X%02X", _volta_n[j], _volta_s0[j][0], _volta_s0[j][1], _volta_s0[j][2], _volta_s0[j][3]);
			miudo(150, y + 18 + j * 11, l, BRANCO);
		}
		y += 18 + JEITOS * 11 + 6;
		sprintf(l, "ID %02X  ARM %02X  FPGA %s  OP %02X%02X  E %d %d", id, _info.arm, _info.fpga, _info.opcoes[0], _info.opcoes[1], e0, e2);
		miudo(17, y, l, CLARO);
		for (int k = 0; k < 2; k++) {
			const uint8_t *s = k ? s2 : s0;
			int n = sprintf(l, "S%d ", k * 2);
			for (int i = 0; i < 12; i++)
				n += sprintf(l + n, "%02X", s[i]);
			miudo(17, y + 12 + k * 11, l, CLARO);
		}
		texto_em(17, y + 40, T("Depois da foto, aperte X para reiniciar."), CLARO);
		rodape(T(B_XIS " Reiniciar   " B_BOLA " Fechar"));
		quadro();
		if (b & PAD_CIRCLE)
			return;
		if (b & PAD_CROSS)
			break;
	}
	som_parar();
	controle_parar();
	cart_cmd91(); // no midboot é ele que faz o cartucho reiniciar o console
	VSync(180);
	_aviso_erro = 0;
	strcpy(_aviso, T("O cartucho não reiniciou o console"));
	controle_ligar();
}

static int lista_raiz(void) {
	_na_raiz = 1;
	fundo_parar();
	_reler   = 0;
	_cart_em = CART_RAIZ;
	if (_demo) {
		lista_demo();
		lista_arrumar();
		return 0;
	}
	if (volta_tentar()) {
		_aviso_erro = 1;
		sprintf(_aviso, T("Erro %d ao ler a lista"), _n);
		if (!cartao_fora())
			tela_volta();
		_n = 0;
		lista_arrumar();
		return -1;
	}
	capas_conferir();
	_tem_papel = 0;
	for (int i = 0; i < _n; i++)
		_tem_papel |= !strcasecmp(_itens[i].nome, "WALLPAPER.BMP");
	lista_arrumar();
	_pastas = 0;
	for (int i = 0; i < _no; i++)
		_pastas += _itens[_ord[i]].pasta;
	return 0;
}

static int _raiz_com_disco;

// Leva o cartucho de volta à raiz sem reler a lista inteira. Diferente de 0 se
// não deu; quando o conteúdo mudou, pede para a lista ser relida (_reler).
static int raiz_abrir(void) {
	if (_demo || _cart_em == CART_RAIZ)
		return 0;
	// saindo de uma pasta, só a seleção basta; depois de um jogo, ou se ela não
	// bastar, vai com o 0x40(0) antes, como no menu original
	for (int com_disco = _cart_em == CART_OUTRO || _raiz_com_disco; com_disco < 2; com_disco++) {
		_cart_em = CART_OUTRO;
		if (com_disco)
			cart_disco(0);
		cart_selecionar(ID_RAIZ);
		if (!cart_conferir(_itens, _n)) {
			_cart_em = CART_RAIZ;
			return 0;
		}
		if (fundo_cancelado())
			return -1;
		if (!com_disco)
			_raiz_com_disco = 1;
	}
	if (!fundo_cancelado()) {
		if (cartao_fora())
			_sd_fora = 1;
		else
			_reler = 1;
	}
	return -1;
}

static void lista_reler(void) {
	_busca[0] = 0;
	if (!lista_raiz()) {
		_aviso_erro = 0;
		strcpy(_aviso, T("A lista foi relida"));
	}
}

// O mesmo, fora do segundo plano. Devolve 1 se quem chamou deve desistir.
static int raiz_garantir(void) {
	if (!raiz_abrir())
		return 0;
	lista_reler();
	return 1;
}

// Volta à raiz no ponto em que o usuário estava.
static void lista_voltar(void) {
	fundo_parar();
	if (_raiz_n > 0) { // a cópia evita reler a lista toda; raiz_garantir confere
		_n = _raiz_n;
		memcpy(_itens, _raiz, _n * sizeof(Item));
		_na_raiz = 1;
		_cart_em = CART_OUTRO;
		lista_arrumar();
		raiz_garantir();
	} else {
		lista_raiz();
	}
	for (int i = 0; i < _nv; i++)
		if (_itens[_vis[i]].id == _raiz_id) {
			_sel  = i;
			_topo = i > _raiz_linha ? i - _raiz_linha : 0;
		}
}

/* Capa na lista */

typedef struct {
	const char *bmp;
	int jogos, pastas, lst, cu2;
} Resumo;

static Resumo resumir(const Item *it, int n) {
	Resumo r = { 0 };
	for (; n > 0; n--, it++) {
		const char *e = extensao(it->nome);
		if (!r.bmp && !it->pasta && !strcasecmp(e, "BMP"))
			r.bmp = it->nome;
		r.cu2    |= !it->pasta && !strcasecmp(e, "CU2");
		r.lst    |= !strcasecmp(it->nome, "MULTIDISC.LST");
		r.jogos  += eh_jogo(it);
		r.pastas += it->pasta && !oculto(it->nome);
	}
	return r;
}

static int capas_na_lista(void) {
	return _capas && _na_raiz && !_demo;
}

/* Leituras em segundo plano. Aqui nada pode mexer em _itens nem na lista. */

static void capas_recebidas(int prontas) {
	for (; _pac_prontas < prontas; _pac_prontas++) {
		int s = _pac_lugar * BLOCO + _pac_prontas, ind = _pac_bloco * BLOCO + _pac_prontas, i;
		const uint8_t *e = (const uint8_t *) _slots[s] + SLOT_FIM;
		uint32_t soma;
		memcpy(&soma, e + 4, 4);
		for (i = 0; i < _n && _capa_ind[i] != ind; i++)
			;
		if (i == _n)
			continue; // capa de um jogo que não está mais no cartão
		if (memcmp(e, "CAPA", 4) || !e[8] || e[8] > SLOT_W || !e[9] || e[9] > SLOT_H || nome_soma(_itens[i].nome) != soma) {
			_capa_ind[i] = -1; // não confere com o índice: esta vem da pasta
			continue;
		}
		_slot_w[s] = e[8];
		_slot_h[s] = e[9];
		_slot_menor[s] = 0;
		_slot_dono[s]  = i;
		_capa_de[i]    = s;
	}
}

// Entra na pasta CAPAS. Diferente de 0 se não deu; se o motivo é a pasta, as
// capas passam a vir das pastas dos jogos.
static int capas_abrir(void) {
	int n;
	if (_cart_em == _capas_id)
		return 0;
	if (raiz_abrir())
		return -1;
	_cart_em = CART_OUTRO;
	_np = 0;
	cart_selecionar(_capas_id);
	n = cart_listar(_pasta, sizeof(_pasta) / sizeof(_pasta[0]));
	if (fundo_cancelado())
		return -1;
	if (n > 0) {
		_np = n;
		_cart_em = _capas_id;
		return 0;
	}
	if (!(_sd_fora = cartao_fora())) {
		_indice = INDICE_NAO;
		for (int i = 0; i < _n; i++)
			_capa_ind[i] = -1;
	}
	return -1;
}

// CAPAS/CAPAS00.DAT: "PSIOCAPA", quantidade e a soma do nome de cada pasta, na ordem
// em que as capas estão em CAPAS01.DAT em diante.
static void indice_ler(void) {
	uint32_t *d = _arq;
	int tam, n;

	if (capas_abrir())
		return;
	tam = cart_ler_arquivo("CAPAS00.DAT", d, BMP_MAX);
	if (fundo_cancelado())
		return;
	_indice = INDICE_NAO;
	if (tam < 12 || memcmp(d, "PSIOCAPA", 8))
		return;
	n = d[2];
	if (n < 1 || n > MAX_ITENS || 12 + n * 4 > tam)
		return;
	for (int i = 0; i < _n; i++) {
		uint32_t soma;
		if (!_itens[i].pasta)
			continue;
		soma = nome_soma(_itens[i].nome);
		if (!(i & 3) && fundo_ceder()) { // recomeça na próxima vez
			_indice = INDICE_LER;
			return;
		}
		for (int k = 0; k < n; k++)
			if (d[3 + k] == soma) {
				_capa_ind[i] = k;
				d[3 + k] = 0; // outro nome com a mesma soma: a capa dele vem da pasta
				break;
			}
	}
	_indice  = INDICE_OK;
	_avulsas = BLOCO * BLOCOS;
	for (int s = 0; s < SLOTS; s++)
		slot_soltar(s);
}

static int bloco_distancia(int lugar) {
	int m = LONGE;
	if (_bloco_no[lugar] < 0)
		return LONGE + 1;
	for (int i = 0; i < BLOCO; i++) {
		int d = distancia(_slot_dono[lugar * BLOCO + i]);
		m = d < m ? d : m;
	}
	return m;
}

// O item sem capa na memória mais perto do selecionado; "bloco": 1 = dos que
// estão nos CAPASnn.DAT, 0 = dos que só estão nas pastas.
static const Item *sem_capa_perto(int bloco, int ate) {
	for (int d = 0; d <= ate; d++)
		for (int lado = 1; lado >= -1; lado -= 2) {
			int k = _sel + d * lado;
			if (k < 0 || k >= _nv)
				continue;
			const Item *it = &_itens[_vis[k]];
			if (it->pasta && _capa_de[it->id] == SEM_LEITURA && (_capa_ind[it->id] >= 0) == bloco)
				return it;
		}
	return 0;
}

// O bloco que está chegando ainda interessa? (a pessoa pode ter ido para longe)
static int bloco_perto(void) {
	for (int d = -2 * PERTO; d <= 2 * PERTO; d++) {
		int k = _sel + d;
		if (k >= 0 && k < _nv && _capa_ind[_vis[k]] >= 0 && _capa_ind[_vis[k]] / BLOCO == _pac_bloco)
			return 1;
	}
	return 0;
}

// Traz o bloco que faz falta; 0 se não há nenhum.
static int bloco_buscar(void) {
	const Item *it = sem_capa_perto(1, PERTO);
	char nome[16];
	int  tam, lugar = 0, ld = -1, r, agora;

	if (!it)
		return 0;
	for (int i = 0; i < BLOCOS; i++) {
		int d = bloco_distancia(i);
		if (d > ld) {
			lugar = i;
			ld    = d;
		}
	}
	if (ld <= distancia(it->id))
		return 0; // tudo o que está na memória está mais perto
	if (capas_abrir())
		return 1;
	_pac_bloco = _capa_ind[it->id] / BLOCO;
	sprintf(nome, "CAPAS%02d.DAT", _pac_bloco + 1);
	tam = cart_arquivo_abrir(nome);
	if (fundo_cancelado())
		return 1;
	_pac_n = tam > 0 ? tam / SLOT_TAM : 0;
	if (_pac_n > BLOCO)
		_pac_n = BLOCO;
	if (_pac_n <= _capa_ind[it->id] % BLOCO) { // o arquivo falta ou está cortado
		_capa_ind[it->id] = -1;
		return 1;
	}
	_pac_lugar   = lugar;
	_pac_prontas = 0;
	_bloco_no[lugar] = -1;
	for (int i = 0; i < BLOCO; i++)
		slot_soltar(lugar * BLOCO + i);
	cd_iniciar(3, _pac_n * 7, _slots[lugar * BLOCO]);
	agora = VSync(-1);
	while ((r = cd_andamento()) > 0) {
		int fim = fundo_ceder();
		if (VSync(-1) != agora) {
			agora = VSync(-1);
			capas_recebidas(_pac_n - (r + 6) / 7);
			fim |= !bloco_perto();
		}
		if (fim) {
			cd_parar();
			return 1;
		}
	}
	if (!r) {
		capas_recebidas(_pac_n);
		_bloco_no[lugar] = _pac_bloco;
		// quem devia estar neste bloco e não veio não volta a pedi-lo
		for (int i = 0; i < _n; i++)
			if (_capa_ind[i] >= 0 && _capa_ind[i] / BLOCO == _pac_bloco && _capa_de[i] == SEM_LEITURA)
				_capa_ind[i] = -1;
		_pac_erros = 0;
	} else if (++_pac_erros == 3) { // desiste deste; as capas vêm das pastas
		_pac_erros = 0;
		for (int i = 0; i < _n; i++)
			if (_capa_ind[i] >= 0 && _capa_ind[i] / BLOCO == _pac_bloco)
				_capa_ind[i] = -1;
	}
	return 1;
}

// A pessoa foi para outro jogo, que ainda está sem capa: ele vem primeiro.
static int largar(int id) {
	const Item *it;
	if (fundo_ceder())
		return 1;
	if (!_nv)
		return 0;
	it = &_itens[_vis[_sel]];
	return it->id != id && it->pasta && _capa_de[it->id] == SEM_LEITURA;
}

// Uma capa lida da pasta: a do jogo selecionado ou a de um vizinho. Sem capas a
// buscar, deixa lida a pasta do selecionado, para ele abrir mais rápido.
static int previa_buscar(void) {
	static int falhou = -1;
	const Item *it = &_itens[_vis[_sel]];
	Resumo r;
	int tam, id;

	if (!it->pasta || _capa_de[it->id] != SEM_LEITURA) {
		const Item *v = sem_capa_perto(0, PERTO);
		if (_parado < 4)
			return 0;
		if (v && distancia(_slot_dono[avulsa_mais_longe()]) > distancia(v->id))
			it = v;
		else if (!it->pasta || _cart_em == it->id || falhou == it->id)
			return 0;
	}
	id = it->id;
	int inicio = VSync(-1);
	if (_cart_em != id) {
		if (raiz_abrir() || largar(id))
			return 1;
		_cart_em = CART_OUTRO;
		_np = 0;
		cart_selecionar(id);
		tam = cart_listar(_pasta, sizeof(_pasta) / sizeof(_pasta[0]));
		if (fundo_cancelado())
			return 1;
		if (tam <= 0) {
			falhou = id;
			if (_capa_de[id] == SEM_LEITURA && !(_sd_fora = cartao_fora()))
				_capa_de[id] = SEM_CAPA;
			return 1;
		}
		_np = tam;
		_cart_em = id;
		r = resumir(_pasta, _np);
		_ndiscos_de[id] = r.lst || r.jogos == 1 ? r.jogos : 0;
	}
	if (_capa_de[id] != SEM_LEITURA || largar(id))
		return 1;
	r   = resumir(_pasta, _np);
	tam = r.jogos && r.bmp ? cart_arquivo_junto(r.bmp, _arq, BMP_MAX) : 0;
	if (fundo_cancelado() || (tam < 0 && (_sd_fora = cartao_fora())))
		return 1;
	if (tam <= 0 || capa_guardar(id, tam)) {
		_capa_de[id] = SEM_CAPA;
	} else {
		_capas_lidas++;
		_capas_quadros += VSync(-1) - inicio;
	}
	return 1;
}

static void tarefa_da_lista(void) {
	static int conferido;

	_fundo_fez = 1;
	if (_demo || _sd_fora || _reler) {
		_fundo_fez = 0;
		return;
	}
	if (VSync(-1) - conferido > 40) {
		conferido = VSync(-1);
		_sd_fora  = cartao_fora();
		return;
	}
	if (_na_raiz) {
		const Item *it = _nv ? &_itens[_vis[_sel]] : 0;
		int falta = _capas && it && it->pasta && _capa_de[it->id] == SEM_LEITURA;
		// a capa do selecionado vem antes do papel de parede
		if (_op.papel && _tem_papel && !_papel_ok && !falta) {
			papel_ler();
			return;
		}
		if (_capas && _nv) {
			if (_indice == INDICE_LER) {
				indice_ler();
				return;
			}
			if (_indice == INDICE_OK && bloco_buscar())
				return;
			// com a lista correndo, uma a uma não daria tempo
			if (_rep < 12 && previa_buscar())
				return;
		}
	}
	_fundo_fez = 0;
}

static void previa_desenhar(void) {
	const Item *it = &_itens[_vis[_sel]];
	char nome[64], l[64];
	const char *n = nome, *regiao = nome_limpo(nome, it->nome);
	int  tem = it->pasta && _capa_de[it->id] >= 0, y = LISTA_Y + 94, linhas = 0;

	if (tem) {
		capa_usar(_capa_de[it->id]);
		if (!_t_primeira)
			_t_primeira = VSync(-1);
	}
	capa_moldura(222, LISTA_Y + 1, tem ? 0 : it->pasta && _capa_de[it->id] == SEM_LEITURA ? "..." : T("Sem capa"));
	for (; linhas < 4 && *n; linhas++) { // nome inteiro, quebrado entre palavras
		int k = 0, corte = 0;
		while (*n == ' ')
			n++;
		if (linhas == 3) {
			nome_caber(l, n, 84, NEGRITA);
			k = strlen(n);
		} else {
			for (; n[k] && k < 62; k++) {
				l[k] = n[k];
				l[k + 1] = 0;
				if (largura_de(NEGRITA, l) > 84)
					break;
				if (n[k] == ' ')
					corte = k;
			}
			if (n[k] && corte)
				k = corte;
			l[k] = 0;
		}
		escrever(NEGRITA, 222, y, l, BRANCO);
		y += 12;
		n += k;
	}
	y += 5;
	if (regiao) {
		miudo(222, y, T(regiao), CINZA);
		y += 11;
	}
	if (_ndiscos_de[it->id] && it->pasta && y < 196) {
		sprintf(l, _ndiscos_de[it->id] > 1 ? T("%d discos") : T("%d disco"), _ndiscos_de[it->id]);
		miudo(222, y, l, CINZA);
	}
}

/* Leitura da imagem do jogo selecionado */

char     _exe[64];
static char     _exe_puro[40]; // como está no SYSTEM.CNF: entra na conta do RetroAchievements
uint32_t _pilha;
char     _regiao; // 'A', 'E', 'I' ou 0

// Quase sempre o diretório e o SYSTEM.CNF ficam logo depois do setor 16: lê o
// trecho de uma vez e só volta ao cartão para o que estiver fora dele.
#define TRECHO 8
static uint32_t _trecho[TAM_SETOR * TRECHO / 4];

static int jogo_setor(uint32_t lba, uint8_t *b) {
	if (lba - 16 < TRECHO) {
		memcpy(b, (uint8_t *) _trecho + (lba - 16) * TAM_SETOR, TAM_SETOR);
		return 0;
	}
	return cart_ler_setor(lba, b);
}

__attribute__((noinline)) int jogo_examinar(void) {
	static uint32_t bufw[TAM_SETOR / 4 + 1];
	uint8_t *b = (uint8_t *) bufw;
	uint32_t dir, tam, lba = 0, cnf = 0;

	strcpy(_exe, "cdrom:\\PSX.EXE;1");
	strcpy(_exe_puro, "PSX.EXE");
	_pilha  = 0x801fff00;
	_regiao = 0;

	if (cart_ler_setores(16, TRECHO, _trecho))
		return -1;
	jogo_setor(16, b);
	if (memcmp(b + 1, "CD001", 5))
		return -2;
	if (!memcmp(b + 190, "PSIO_MS", 7))
		return -3; // o cartucho continua mostrando o menu, não o jogo
	memcpy(&dir, b + 156 + 2, 4);
	memcpy(&tam, b + 156 + 10, 4);

	if (cart_ler_setor(4, b))
		return -1;
	if (b[0x3c] == 'A' || b[0x3c] == 'E' || b[0x3c] == 'I')
		_regiao = b[0x3c];

	for (uint32_t s = 0; s < (tam + 2047) / 2048 && s < 16 && !lba; s++) {
		if (jogo_setor(dir + s, b))
			return -1;
		for (int o = 0; o < 2048 && b[o]; o += b[o]) {
			if (o + 33 + b[o + 32] > 2048)
				break;
			if (b[o + 32] == 12 && !strncasecmp((char *) b + o + 33, "SYSTEM.CNF;1", 12)) {
				memcpy(&lba, b + o + 2, 4);
				memcpy(&cnf, b + o + 10, 4);
			}
		}
	}
	if (!lba)
		return 0; // sem SYSTEM.CNF: vale o padrão PSX.EXE
	if (jogo_setor(lba, b))
		return -1;
	b[cnf < 2048 ? cnf : 2048] = 0;

	for (char *l = (char *) b; *l;) {
		char chave[8], *d;
		int  k = 0;
		while (*l == ' ' || *l == '\t' || *l == '\r' || *l == '\n')
			l++;
		while (*l && *l != '=' && *l != '\r' && *l != '\n') {
			if (*l != ' ' && *l != '\t' && k < 7)
				chave[k++] = *l;
			l++;
		}
		chave[k] = 0;
		if (*l == '=') {
			l++;
			while (*l == ' ' || *l == '\t')
				l++;
			if (!strcasecmp(chave, "BOOT")) {
				// como o original, corta em ';' e deixa o nome em maiúsculas
				d = _exe;
				while (*l && *l != ';' && *l != '\r' && *l != '\n' && *l != ' ' && *l != '\t' && d < _exe + 62)
					*d++ = *l++;
				*d = 0;
				d = strchr(_exe, ':');
				for (d = d ? d + 1 : _exe; *d == '\\'; d++)
					;
				strncpy(_exe_puro, d, sizeof(_exe_puro) - 1);
				d = strchr(_exe, ':');
				for (d = d ? d + 1 : _exe; *d; d++)
					if (*d >= 'a' && *d <= 'z')
						*d -= 32;
			} else if (!strcasecmp(chave, "STACK")) {
				uint32_t v = 0;
				if (l[0] == '0' && (l[1] == 'x' || l[1] == 'X'))
					l += 2;
				for (;; l++) {
					int c = *l | 32;
					if (*l >= '0' && *l <= '9')
						v = v << 4 | (*l - '0');
					else if (c >= 'a' && c <= 'f')
						v = v << 4 | (c - 'a' + 10);
					else
						break;
				}
				if (v)
					_pilha = v;
			}
		}
		while (*l && *l != '\r' && *l != '\n')
			l++;
	}
	return 0;
}

// Letra da região no texto de versão da BIOS: "System ROM Version 4.5 05/25/00 A".
static char regiao_do_console(void) {
	char c = *(const char *) 0xbfc7ff52;
	return c == 'A' || c == 'E' ? c : c == 'J' ? 'I' : 0;
}

static const char *regiao_nome(char r) {
	return r == 'A' ? N_("América") : r == 'E' ? N_("Europa") : r == 'I' ? N_("Japão") : 0;
}

// A abertura da Sony só com jogo da região do console: nos outros a BIOS pode recusar o disco
// e parar na tela do Memory Card (visto num console Fat). Esses vão pelo fastboot.
static int abertura_da_sony(void) {
	return !_op.fastboot && _regiao && _regiao == regiao_do_console();
}

/* Conquistas: o agente (src/residente/agente.c) conta ao ESP32 o que muda na memória do jogo. */

// Posição e tamanho de um arquivo do disco ("PASTA\\NOME.EXE"). 0 = não achou.
static uint32_t disco_achar(const char *nome, uint32_t *tam) {
	static uint32_t bufw[TAM_SETOR / 4];
	uint8_t *b = (uint8_t *) bufw;
	uint32_t lba, n;

	if (jogo_setor(16, b))
		return 0;
	memcpy(&lba, b + 156 + 2, 4);
	memcpy(&n, b + 156 + 10, 4);
	for (;;) {
		int k = 0, ultimo;
		uint32_t achou = 0, t = 0;
		while (*nome == '\\')
			nome++;
		while (nome[k] && nome[k] != '\\' && nome[k] != ';')
			k++;
		ultimo = nome[k] != '\\';
		for (uint32_t s = 0; k && s < (n + 2047) / 2048 && s < 64 && !achou; s++) {
			if (jogo_setor(lba + s, b))
				return 0;
			for (int o = 0; o < 2048 - 33 && b[o] && !achou; o += b[o])
				if (b[o + 32] >= k && o + 33 + b[o + 32] <= 2048 && !strncasecmp((char *) b + o + 33, nome, k)
						&& (b[o + 32] == k || b[o + 33 + k] == ';')) {
					memcpy(&achou, b + o + 2, 4);
					memcpy(&t, b + o + 10, 4);
				}
		}
		lba = achou;
		n   = t;
		if (!achou || ultimo) {
			*tam = n;
			return achou;
		}
		nome += k;
	}
}

// A conta que o RetroAchievements faz: MD5 do nome do executável seguido do conteúdo.
static int jogo_hash(uint8_t hash[16]) {
	const int bloco = BMP_MAX / TAM_SETOR;
	uint32_t tam, lba = disco_achar(_exe_puro, &tam);
	Md5 m;

	if (!lba)
		return 0;
	md5_iniciar(&m);
	md5_somar(&m, _exe_puro, strlen(_exe_puro));
	for (uint32_t i = 0, total = 1; i < total; i += bloco) {
		uint32_t n = i ? total - i : (uint32_t) bloco, bytes;
		n = n > (uint32_t) bloco ? (uint32_t) bloco : n;
		if (!i && n > (tam + 2047) / 2048)
			n = (tam + 2047) / 2048;
		if (!n || cart_ler_setores(lba + i, n, _arq))
			return 0;
		if (!i) {
			if (!memcmp(_arq, "PS-X EXE", 8))
				tam = _arq[7] + 2048;
			if (tam > 0x200000)
				return 0;
			total = (tam + 2047) / 2048;
		}
		bytes = tam - i * 2048;
		md5_somar(&m, _arq, bytes < n * 2048 ? bytes : n * 2048);
	}
	md5_fechar(&m, hash);
	return 1;
}

static void aviso_inicio(const char *t) {
	for (int i = 0; i < 2; i++) {
		papel_desenhar();
		capa_desenhar(120, 44);
		texto_meio(160, 184, t, CLARO);
		quadro();
	}
}

static int _luz = 1, _luz_mudou; // a da placa: quem guarda a escolha é ela

// O estado do ESP32, contando a ele o que se escolheu para o aviso e a luz.
static void pedir_estado(void) {
	uint8_t d[2] = { _op.aviso, _luz };
	esp_pedir(CV_ESTADO, d, _luz_mudou ? 2 : 1);
	_luz_mudou = 0;
}

// Devolve a entrada do cartão com o ESP32, ou -1 para abrir o jogo sem conquistas.
static int conquistas_preparar(void) {
	uint8_t hash[16];
	int porta, r = ESP_ESPERANDO;

	if (!_op.conquistas || !_op.direto || _demo)
		return -1;
	aviso_inicio(T("Preparando as conquistas..."));
	controle_soltar();
	esp_iniciar();
	porta = esp_ponte();
	if (porta >= 0) {
		pedir_estado();
		for (int i = 0; i < 95 && r == ESP_ESPERANDO; i++) { // antes de o pedido se repetir
			r = esp_passo();
			VSync(0);
		}
	}
	const char *e = r < 7 ? T("Sem o ESP32: jogo sem conquistas.") : (esp_dados()[0] & 0x7f) < CV_VERSAO ? T("Atualize o ESP32: jogo sem conquistas.") : esp_dados()[1] != CV_CONECTADO ? T("Sem Wi-Fi: jogo sem conquistas.")
		: !jogo_hash(hash) || !esp_jogo_comeca(hash, _exe_puro, !!_op.toque) ? T("Não deu: jogo sem conquistas.") : 0;
	if (!e)
		return porta;
	aviso_inicio(e);
	VSync(90);
	return -1;
}

/* Início Direto: src/residente fica na memória do sistema e entra antes do tratador da BIOS.
   Cuida do som do CD e do IGR. */

#include "residente.h" // feito por gerar.py

typedef struct { // começo de src/residente/entrada.S
	uint32_t original[4], novo, regiao, entrada, igr;
	uint32_t porta; // só nos das conquistas
	uint16_t som[SOM_TABELA]; // só no que tem som
} Cabecalho;

// Chame com as interrupções desligadas, logo antes de abrir o jogo.
static void residente_instalar(int porta) {
	Cabecalho *c = (Cabecalho *) (porta < 0 ? 0x8000d000 : 0x8000c200);
	uint32_t *vetor = (uint32_t *) 0x80000080;

	// Sempre o tratador da BIOS, mesmo que alguém já tenha desviado o vetor.
	static const uint32_t bios[4] = { 0x3c1a0000, 0x275a0c80, 0x03400008, 0 };
	memset(c, 0, 0x8000df80 - (uint32_t) c);
	if (porta < 0) {
		memcpy(c, _residente, sizeof(_residente));
	} else {
		if (_op.toque) {
			memcpy(c, _conquistas_som, sizeof(_conquistas_som));
			som_conquista(c->som, _op.toque - 1, _op.volume);
		} else
			memcpy(c, _conquistas, sizeof(_conquistas));
		c->porta = porta;
	}
	memcpy(c->original, bios, 16);
	c->igr    = _op.igr;
	c->novo   = cart_em_sequencia();
	c->regiao = regiao_do_console();
	vetor[0] = 0x3c1a0000 | c->entrada >> 16;       // lui k0
	vetor[1] = 0x375a0000 | (c->entrada & 0xffff);  // ori k0
	vetor[2] = 0x03400008;                          // jr k0
	vetor[3] = 0;
	FlushCache();

	*(volatile uint32_t *) 0x1f801db4 = 0;          // o mesmo estado que o 2.7.19 deixa
	*(volatile uint32_t *) 0x1f801db0 = 0x3f003f00;
	*(volatile uint16_t *) 0x1f801daa = 0xc085;
}

// Mesma sequência do menu original. Não volta.
static void jogo_iniciar(int midboot) {
	int abertura = midboot && abertura_da_sony();
	char sce[8] = "SCE?";
	char reg = _op.regiao < 3 ? "AEI"[_op.regiao] : _regiao;
	int  porta = midboot ? -1 : conquistas_preparar();

	som_parar();
	controle_parar();
	if (abertura)
		reg = _regiao;
	sce[3] = reg;
	if (abertura && cart_em_sequencia()) {
		cart_preparar_abertura(reg ? sce : "");
	} else {
		cart_regiao(reg ? sce : "");
		cart_cmd33(1);
		VSync(7);
		cart_modo_menu(0);
		cart_cmd86(1);
	}
	VSync(0x46);

	strcpy((char *) 0x8000b8b0, _exe);
	EnterCriticalSection();
	FlushCache();
	memset((void *) 0x1f800000, 0, 0x400);
	ExitCriticalSection();

	if (midboot) {
		cart_midboot(abertura, _dsp);
		StopCallback();
		cart_cmd91();
		// o cartucho reinicia o console aqui; se não reiniciar, segue pelo LoadExec
	}
	SetDispMask(0);
	StopCallback();
	_96_init();
	EnterCriticalSection();
	if (!midboot && !_demo)
		residente_instalar(porta);
	LoadExec(_exe, (int) _pilha, 0);
	for (;;)
		;
}

// Sai do PSIO e salta para a BIOS: a tela inicial do console, com o cartão de memória.
// É o "Go to the PlayStation BIOS" do menu original.
static void sair_para_bios(void) {
	som_parar();
	controle_parar();
	VSync(10);
	if (!_demo)
		cart_tela_ps1();
	SetDispMask(0);
	StopCallback();
	EnterCriticalSection();
	((void (*)(void)) 0xbfc00000)();
}

/* Telas */

// O que cada botão faz.
static void rodape(const char *a) {
	char l[96];
	int i = 0;
	bloco(C_JANELA, 0, 205, LARG, ALT - 205, 20, 26, 38);
	for (; a[i] && i < 95; i++) // com BOLA confirmando, os dois trocam de papel
		l[i] = !_op.japones ? a[i] : a[i] == *B_XIS ? *B_BOLA : a[i] == *B_BOLA ? *B_XIS : a[i];
	l[i] = 0;
	miudo(16, 215, l, BRANCO);
}

static int tem_libcrypt(void) {
	static const char *const serie[] = { "SCED", "SCES", "SLED", "SLES" };
	const char *p = _exe;
	uint32_t n = 0;
	int s;
	for (const char *q = _exe; *q; q++)
		if (*q == ':' || *q == '\\')
			p = q + 1;
	for (s = 0; s < 4 && strncmp(p, serie[s], 4); s++)
		;
	if (s == 4)
		return 0;
	for (p += 4; *p && *p != ';'; p++)
		if (*p >= '0' && *p <= '9')
			n = n * 10 + *p - '0';
	n += s * 100000;
	for (unsigned i = 0; i < sizeof(_libcrypt) / sizeof(_libcrypt[0]); i++)
		if (_libcrypt[i] == n)
			return 1;
	return 0;
}

// Jogos que conferem a BIOS e só funcionam em console PAL com correção.
static int precisa_patch(void) {
	return *(const char *) 0xbfc7ff52 == 'E' &&
		(contem(_exe, "SLUS_009.40") || contem(_exe, "SLPS_028.86") || contem(_exe, "SCUS_945.68"));
}

// SD retirado: mesma detecção do original (o cartucho imita a tampa aberta).
static int cartao_fora(void) {
	uint8_t st[16];
	int     quando;
	if (_demo)
		return 0;
	for (int i = 0; i < 2; i++) { // duas vezes: um sinal passageiro não conta
		st[0] = 0;
		CdControl(CD_NOP, 0, st);
		if (!(st[0] & CD_TAMPA))
			return 0;
		quando = VSync(-1) + 2;
		while (VSync(-1) < quando)
			fundo_ceder();
	}
	return 1;
}

static void tela_sem_cartao(void) {
	do {
		botoes();
		papel_desenhar();
		janela(44, 88, 232, 54);
		texto_meio(160, 101, T("Cartão SD retirado"), AMARELO);
		texto_meio(160, 119, T("Coloque o mesmo cartão de volta."), BRANCO);
		quadro();
	} while (cartao_fora());
	VSync(25);
	_papel_ok = 0;
	_raiz_soma = 0; // relê também as capas
	_aviso[0] = 0;
	lista_raiz();
}

// Tela antes do jogo: capa, nome e a barra da tela de carregamento, que enche ao som de
// quatro notas. 0 = longa, com a capa surgindo aos poucos; 1 = curta; 2 = nada, só o fundo.
static void animacao_inicio(const char *nome) {
	const uint8_t *c = _rgb[_op.cor];
	int  longa = _op.logo == 0, total = longa ? 156 : 60, cheia = total - 12, nota = cheia / 4;
	int  y = _capa_w ? 142 : 92, f_nome = GRANDE;
	char l[80];

	nome_limpo(l, nome);
	if (largura_de(GRANDE, l) > 288) {
		f_nome = NEGRITA;
		nome_caber(l, l, 288, NEGRITA);
	}
	for (int f = 0; f < total && _op.logo != 2; f++) {
		int w = f >= cheia ? 180 : 180 * (f + 1) / cheia;
		papel_desenhar();
		_brilho = longa && f < 48 ? 8 + f * 120 / 48 : 128;
		capa_desenhar(120, 44);
		if (!longa || f >= 24)
			escrever(f_nome, 160 - largura_de(f_nome, l) / 2, y, l, !longa || f >= 48 ? BRANCO : f >= 36 ? CLARO : CINZA);
		caixa(70, y + 28, w, 4, c[0], c[1], c[2]);
		caixa(70, y + 28, 180, 4, 28, 35, 51);
		texto_meio(160, y + 42, T("Iniciando..."), CINZA);
		if (f % nota == 0 && f / nota < 4) {
			som_tocar(SOM_LOGO + f / nota);
			if (_op.vibra && (longa || !f))
				controle_vibrar(longa ? 5 : 14);
		}
		quadro();
	}
	_brilho = 128;
	if (_op.logo == 2) { // limpa as duas telas
		papel_desenhar();
		quadro();
		papel_desenhar();
		quadro();
	}
	quadro();
	DrawSync(0);
}

// O nome do jogo no lugar do título; os compridos vão na letra menor.
static void jogo_titulo(const char *nome) {
	char l[80];
	nome_limpo(l, nome);
	if (largura_de(GRANDE, l) <= 288) {
		cabecalho(l, 0);
		return;
	}
	cabecalho("", 0);
	nome_caber(l, nome, 288, NEGRITA);
	escrever(NEGRITA, 16, 18, l, BRANCO);
}

static void tela_jogo(const char *nome, int erro) {
	char l[80];
	int  disco = 0;
	for (;;) {
		uint16_t b = botoes();
		int novo = disco;
		jogo_titulo(nome);
		capa_moldura(16, 44, _capa_w ? 0 : T("Sem capa"));
		if (!erro) {
			static const char *const rot[] = { N_("Região"), N_("Trilha CU2"), "LibCrypt", N_("Discos") };
			for (int i = 0; i < 4; i++) {
				texto_em(112, 48 + i * 15, T(rot[i]), CINZA);
				if (i == 3)
					sprintf(l, "%d", _ndiscos ? _ndiscos : 1);
				texto(190, 48 + i * 15, i == 0 ? (regiao_nome(_regiao) ? T(regiao_nome(_regiao)) : T("Desconhecida")) :
					i == 1 ? (_cu2 ? T("Sim") : T("Não")) : i == 2 ? (tem_libcrypt() ? T("Sim") : T("Não")) : l);
			}
			nome_caber(l, _exe, 192, MIUDA);
			if (!_op.fastboot && !_op.direto && !_demo) {
				texto_em(112, 108, T("Abertura"), CINZA);
				texto(190, 108, abertura_da_sony() ? "Sony" : T("Só a do menu"));
				miudo(112, 126, l, CINZA);
			} else {
				miudo(112, 117, l, CINZA);
			}
			if (precisa_patch())
				texto_em(17, 190, T("Em console PAL, precisa de patch"), AMARELO);
		}
		if (_ndiscos) {
			texto_em(17, 140, T("Começar pelo disco"), CLARO);
			for (int i = 0; i < _ndiscos; i++) {
				if (i == disco)
					selecao(16 + i * 34, 153, 28);
				else
					janela(16 + i * 34, 153, 28, 15);
				sprintf(l, "%d", i + 1);
				escrever(NEGRITA, 27 + i * 34, 157, l, i == disco ? ESCURO : CLARO);
			}
			nome_caber(l, _discos[disco], 288, MIUDA);
			miudo(17, 175, l, CINZA);
			if (b & (PAD_UP | PAD_LEFT))
				novo = disco ? disco - 1 : _ndiscos - 1;
			if (b & (PAD_DOWN | PAD_RIGHT))
				novo = disco + 1 < _ndiscos ? disco + 1 : 0;
		}
		if (novo != disco) {
			disco = novo;
			quadro();
			if (!_demo) {
				cart_disco(disco + 1);
				erro = jogo_examinar();
			}
			continue;
		}
		if (erro) {
			sprintf(l, T("Não dá para iniciar: erro %d"), erro);
			texto_em(112, 48, l, AMARELO);
			rodape(T(B_BOLA " Voltar"));
		} else {
			if (_ndiscos)
				miudo(17 + _ndiscos * 34, 157, T(B_ESQ_DIR " Trocar"), CLARO);
			rodape(_demo ? T(B_XIS " Iniciar demo   " B_BOLA " Voltar") : T(B_XIS " Iniciar   " B_BOLA " Voltar"));
			if (b & (PAD_CROSS | PAD_START)) {
				animacao_inicio(nome);
				jogo_iniciar(!_demo && !_op.direto);
			}
		}
		if (b & (PAD_CIRCLE | PAD_TRIANGLE)) {
			som_tocar(SOM_VOLTAR);
			return;
		}
		quadro();
	}
}

// Aviso de carga: a tela do jogo, assim que se sabe que é um jogo.
static void quadro_carga(void) {
	if (_abrindo) {
		jogo_titulo(_abrindo);
		capa_moldura(16, 44, _capa_w ? 0 : "...");
		texto_em(112, 48, T("Carregando..."), CLARO);
	} else {
		papel_desenhar();
		janela(100, 104, 120, 30);
		texto_meio(160, 115, T("Carregando..."), BRANCO);
	}
	quadro();
}

// Mantém a tela por alguns quadros, para a vibração curta ser sentida.
static void quadros_carregando(void) {
	for (int i = 0; i < 4 && _op.vibra == 1 && controle_tem_motor(); i++)
		quadro_carga();
}

static void carregando(void) {
	for (int i = 0; i < 2; i++)
		quadro_carga();
	controle_soltar();
}

static void capa_demo(void) {
	int lba, tam = cd_arquivo("DEMO.BMP;1", &lba);
	_capa_w    = 0;
	_capa_vram = -1;
	if (tam > 0 && tam <= BMP_MAX && !cd_ler(lba, (tam + 2047) / 2048, _arq))
		capa_decodificar(tam);
}

// MULTIDISC.LST: um nome de imagem por linha, até seis.
static void discos_ler(void) {
	static uint32_t buf[0x3000 / 4 + 1];
	char *p = (char *) buf;
	int t = cart_ler_arquivo("MULTIDISC.LST", buf, 0x3000);
	if (t <= 0)
		return;
	p[t] = 0;
	while (*p && _ndiscos < DISCOS) {
		int k = 0;
		for (; *p && *p != '\r' && *p != '\n'; p++)
			if (k < TAM_NOME)
				_discos[_ndiscos][k++] = *p;
		_discos[_ndiscos][k] = 0;
		if (k)
			_ndiscos++;
		while (*p == '\r' || *p == '\n')
			p++;
	}
}

// Com "rapido" (Start), o jogo inicia sem passar pela tela de detalhes.
static void abrir(int rapido) {
	static char nome[TAM_NOME + 1];
	Resumo r;
	int erro;

	if (!_nv)
		return;
	fundo_parar();
	const Item *it = &_itens[_vis[_sel]];
	strcpy(nome, it->nome);
	_aviso[0] = 0;
	som_tocar(SOM_ABRIR);
	vibrar(5);
	if (_na_raiz) {
		_raiz_id    = it->id;
		_raiz_linha = _sel - _topo;
	}
	// a prévia da lista pode já ter lido a pasta e a capa
	int id = it->id, lida = _na_raiz && it->pasta && _cart_em == id;
	int slot = _na_raiz && it->pasta && !_demo ? _capa_de[id] : SEM_LEITURA;
	int capa = slot == SEM_CAPA || (slot >= 0 && !_slot_menor[slot]);
	if (slot >= 0)
		capa_usar(slot);
	else if (_na_raiz) {
		_capa_w    = 0;
		_capa_vram = -1;
	}
	r = resumir(_pasta, lida ? _np : 0);
	_abrindo = slot >= 0 && (!lida || r.lst || (r.jogos == 1 && !r.pastas)) ? nome : 0;
	quadros_carregando();
	carregando();
	_carga = VSync(-1);
	_t_lista = _t_capa = _t_jogo = 0;
	_ndiscos = 0;

	if (_demo) {
		capa_demo();
		_regiao = 'A';
		strcpy(_exe, "cdrom:\\DEMO.EXE");
		tela_jogo(nome, 0);
		return;
	}
	if (_na_raiz && !lida && raiz_garantir())
		return;

	if (it->pasta) {
		_cart_em = CART_OUTRO;
		if (_na_raiz) { // _itens deixa de ser a raiz
			_raiz_n = _n;
			memcpy(_raiz, _itens, _n * sizeof(Item));
		}
		if (lida) {
			_n = _np;
			memcpy(_itens, _pasta, _np * sizeof(Item));
		} else {
			cart_selecionar(id);
			_n = cart_listar(_itens, MAX_ITENS);
		}
		if (_n < 0) {
			int e = _n;
			lista_voltar();
			_aviso_erro = 1;
			sprintf(_aviso, T("Erro %d ao abrir a pasta"), e);
			som_tocar(SOM_ERRO);
			return;
		}
		_t_lista = VSync(-1) - _carga;
		r = resumir(_itens, _n);
		_cu2 = r.cu2;
		int direto = r.jogos && (r.lst || (r.jogos == 1 && !r.pastas));
		if (!capa) {
			if (slot < 0)
				_capa_w = 0;
			if (direto && slot < 0) { // mostra a tela do jogo já; a capa entra em seguida
				_abrindo = nome;
				quadro_carga();
				quadro_carga();
			}
			if (r.jogos && r.bmp) {
				int t = cart_ler_arquivo(r.bmp, _arq, BMP_MAX);
				if (t > 0 && !capa_decodificar(t) && direto) {
					quadro_carga();
					quadro_carga();
				}
			}
		}
		if (r.jogos && r.lst)
			discos_ler();
		_t_capa = VSync(-1) - _carga - _t_lista;
		_busca[0] = 0;
		lista_arrumar();
		_na_raiz = 0;
		if (_ndiscos) {
			cart_disco_abrir(1);
			goto detalhes;
		}
		// um único jogo: abre direto; vários itens: mostra o conteúdo da pasta
		if (r.jogos != 1 || r.pastas) {
			_abrindo = 0;
			if (!_nv) {
				_aviso_erro = 0;
				strcpy(_aviso, T("Pasta sem jogos"));
			}
			return;
		}
		it = &_itens[_vis[0]];
		id = it->id;
	}
	_cart_em = CART_OUTRO;
	cart_selecionar(id);
detalhes:
	_abrindo = 0;
	erro = jogo_examinar();
	_carga  = VSync(-1) - _carga;
	_t_jogo = _carga - _t_lista - _t_capa;
	if (rapido && !erro) {
		animacao_inicio(nome);
		jogo_iniciar(!_op.direto);
	}
	tela_jogo(nome, erro);
	carregando();
	lista_voltar(); // selecionar um jogo sai da pasta; o original também volta à raiz
}

static uint32_t crc32(const uint8_t *d, uint32_t n) {
	static uint32_t t[256];
	uint32_t c = 0xffffffff;
	for (uint32_t i = 0; i < 256; i++) {
		uint32_t v = i;
		for (int k = 0; k < 8; k++)
			v = v >> 1 ^ (v & 1 ? 0xedb88320 : 0);
		t[i] = v;
	}
	while (n--)
		c = t[(c ^ *d++) & 0xff] ^ c >> 8;
	return ~c;
}

static uint32_t _bios_crc;

static const char *bios_nome(void) {
	static const struct { uint32_t crc; const char *nome; } v[] = {
		{ 0x3b601fc8, "V1.0 NTSC-J" },  { 0x3539def6, "V1.1 NTSC-J" },  { 0x55847d8c, "V2.0 NTSC-UC" },
		{ 0x9bb87c4b, "V2.0 PAL" },     { 0xbc190209, "V2.1 NTSC-J" },  { 0xaff00f2f, "V2.1 NTSC-UC" },
		{ 0x86c30531, "V2.1 PAL" },     { 0x24fc7e17, "V2.2 NTSC-J" },  { 0x37157331, "V2.2 NTSC-UC" },
		{ 0x3cd5f586, "V2.2 CHINESE" }, { 0x1e26792f, "V2.2 PAL" },     { 0x446ec5b2, "V2.2 VCD" },
		{ 0xdecb22f5, "V2.2 DBG" },     { 0xff3eeb8c, "V3.0 NTSC-J" },  { 0x8d8cb7e4, "V3.0 NTSC-UC" },
		{ 0xd786f0b9, "V3.0 PAL" },     { 0xec541cd0, "V4.0 NTSC-J" },  { 0xb7c43dad, "V4.1 10 MILL" },
		{ 0x502224b6, "V4.1 NTSC-UC" }, { 0x318178bf, "V4.1 PAL" },     { 0xf2af798b, "V4.3 NTSC-J" },
		{ 0x6a0e22a0, "V4.4 NTSC-UC" }, { 0x0bad7ea9, "V4.4 PAL" },     { 0x171bdcec, "V4.5 NTSC-UC" },
		{ 0x76b880e5, "V4.5 PAL" },
	};
	if (!_bios_crc)
		_bios_crc = crc32((const uint8_t *) 0xbfc00000, 0x80000);
	for (unsigned i = 0; i < sizeof(v) / sizeof(v[0]); i++)
		if (v[i].crc == _bios_crc)
			return v[i].nome;
	return T("DESCONHECIDA");
}

static int _gpu_tipo;

// Mesmo teste do menu original: a GPU nova responde 2 à consulta 7.
static void gpu_identificar(void) {
	DrawSync(0);
	GPU_GP1 = 0x10000007;
	for (volatile int i = 0; i < 100; i++)
		;
	if ((GPU_GP0 & 0xffffff) == 2) {
		_gpu_tipo = 1;
		return;
	}
	GPU_GP0 = (GPU_GP1 & 0x3fff) | 0xe1001000;
	for (volatile int i = 0; i < 100; i++)
		;
	_gpu_tipo = (GPU_GP1 & 0x1000) ? 0 : 2;
}

static void linha(int *y, const char *rotulo, const char *valor) {
	texto_em(17, *y, rotulo, CINZA);
	if (valor)
		texto_em(130, *y, valor, CLARO);
	*y += 13;
}

static void medidor(int y, int v) {
	const uint8_t *c = _rgb[_op.cor];
	caixa(164, y + 2, v * 140 / 100, 4, c[0], c[1], c[2]);
	caixa(164, y + 2, 140, 4, 28, 35, 51);
}

static void tela_info(void) {
	char l[64];
	static const char *const fs[] = { "?", "FAT12", "FAT16", "FAT32", "EXFAT" };
	const char *bios;

	som_tocar(SOM_ABRIR);
	carregando();
	bios = bios_nome();
	if (!_demo && !_fs)
		_fs = cart_tipo_fs();
	for (;;) {
		uint16_t b = botoes();
		const uint8_t *o = _info.opcoes;
		int y = 44;
		cabecalho(T("Sistema"), 0);
		linha(&y, T("Versão do menu"), NOME " " VERSAO " - " __DATE__);
		sprintf(l, T("%d de %d"), _pastas, MAX_ITENS);
		linha(&y, T("Pastas"), l);
		sprintf(l, "%d.%d.%d", _info.arm >> 4, _info.arm & 15, _info.arm_build);
		linha(&y, "Firmware ARM", l);
		sprintf(l, "%s %02X/%02X/20%02X", _info.fpga, _info.data[0], _info.data[1], _info.data[2]);
		linha(&y, "Firmware FPGA", l);
		// só nosso: resume versões e console num número, para relatar problemas
		sprintf(l, "%02X%02X%02X%X%X", _info.arm, _info.arm_build, _id, _fs & 15, _gpu_tipo);
		linha(&y, T("Cód. de diagnóstico"), l);
		nome_curto(l, _info.serial, 12);
		linha(&y, T("Serial do PSIO"), l);
		sprintf(l, "%s (%08X)", _info.crc_loader == 0x4659b24a ? "1.4" :
			_info.crc_loader == 0xc471e187 ? "1.3" : "?", (unsigned) _info.crc_loader);
		linha(&y, "System loader", l);
		sprintf(l, "%s (%08X)", _info.crc_fastboot == 0x6feb7504 ? "3.0" :
			_info.crc_fastboot == 0x9d860fa2 ? "2.0" : "?", (unsigned) _info.crc_fastboot);
		linha(&y, "Fastboot", l);
		sprintf(l, "%s (%08X)", bios, (unsigned) _bios_crc);
		linha(&y, T("BIOS do PSX"), l);
		linha(&y, T("Sist. de arquivos"), _fs < 5 ? fs[_fs] : fs[0]);
		nome_curto(l, !memcmp(o, "PSX", 3) && o[0x1a] >= ' ' ? (const char *) o + 0x1a : "N/A", 19);
		linha(&y, T("Usuário"), l);
		rodape(T(B_BOLA " Voltar"));
		if (b & (PAD_CIRCLE | PAD_CROSS | PAD_TRIANGLE))
			return;
		quadro();
	}
}

static void tela_diagnostico(void) {
	extern uint8_t _end[];
	static const char *const gpu[] = { N_("Desconhecida"), "CXD8561Q/CXD9500Q", "CXD8514Q DP-VRAM" };
	char l[64];
	int livre = 0x801f8000 - (int) _end; // o topo da memória fica para a pilha

	som_tocar(SOM_ABRIR);
	for (;;) {
		uint16_t b = botoes();
		int y = 44, hz = _op.pal ? 50 : 60;
		cabecalho(T("Diagnóstico"), 0);
		sprintf(l, "%d bytes (%d%%)", livre, livre / (0x200000 / 100));
		linha(&y, T("Memória livre"), l);
		sprintf(l, T("%dx%d %s %s"), LARG, ALT, _op.pal ? "PAL" : "NTSC", _op.progressivo ? T("progressiva") : T("entrelaçada"));
		linha(&y, T("Resolução"), l);
		linha(&y, "GPU", T(gpu[_gpu_tipo]));
		linha(&y, T("Controle"), T(controle_nome()));
		linha(&y, T("Vibração"), controle_tem_motor() ? T("Sim") : T("Não"));
		medidor(y, _cpu);
		sprintf(l, "%d%%", _cpu);
		linha(&y, T("Carga da CPU"), l);
		medidor(y, _gpu);
		sprintf(l, "%d%%", _gpu);
		linha(&y, T("Carga da GPU"), l);
		sprintf(l, "%d (maior: %d)", _perdidos, _maior_salto);
		linha(&y, T("Quadros perdidos"), l);
		int dl = _t_lista_pronta * 10 / hz, dp = _t_primeira * 10 / hz, dc = _carga * 10 / hz;
		sprintf(l, T("lista %d.%d s, capa %d.%d s"), dl / 10, dl % 10, dp / 10, dp % 10);
		linha(&y, T("Tempo ao ligar"), l);
		sprintf(l, T("%d, %d ms cada"), _capas_lidas, _capas_lidas ? _capas_quadros * 1000 / hz / _capas_lidas : 0);
		linha(&y, T("Capas das pastas"), l);
		uint32_t total = cart_t_comandos + cart_t_leituras;
		sprintf(l, T("comandos %d%%, leituras %d%%"), total ? (int) (cart_t_comandos / (total / 100 + 1)) : 0,
			total ? (int) (cart_t_leituras / (total / 100 + 1)) : 0);
		linha(&y, T("Uso do cartucho"), l);
		sprintf(l, "%d.%d s (L%d C%d J%d)", dc / 10, dc % 10, _t_lista, _t_capa, _t_jogo); // quadros por etapa
		linha(&y, T("Último jogo aberto"), l);
		rodape(T(B_QUADRADO " Testar vibração   " B_BOLA " Voltar"));
		if (b & PAD_SQUARE)
			controle_vibrar(30);
		if (b & (PAD_CIRCLE | PAD_CROSS | PAD_TRIANGLE))
			return;
		quadro();
	}
}

static int confirmar(const char *l1, const char *l2) {
	som_tocar(SOM_ABRIR);
	for (;;) {
		uint16_t b = botoes();
		papel_desenhar();
		janela(40, 84, 240, 54);
		texto_meio(160, 98, l1, AMARELO);
		texto_meio(160, 114, l2, BRANCO);
		rodape(T(B_XIS " Sim   " B_BOLA " Não"));
		quadro();
		if (b & PAD_CROSS)
			return 1;
		if (b & (PAD_CIRCLE | PAD_TRIANGLE))
			return 0;
	}
}

// Grava com o mesmo comando do menu original e confere lendo de volta.
static void opcoes_salvar(void) {
	static uint8_t  bloco[0x100];
	static CartInfo lido;

	if (_demo || !CART_ID_OK(_id) || _info.modo == 2 || !opcoes_validas(_info.opcoes)) {
		_aviso_erro = 0;
		strcpy(_aviso, T("As opções valem só até desligar"));
		return;
	}
	memset(bloco, 0, sizeof(bloco));
	memcpy(bloco, _info.opcoes, TAM_OPCOES);
	opcoes_montar(bloco);
	if (!memcmp(bloco, _info.opcoes, TAM_OPCOES))
		return;
	if (!confirmar(T("Salvar as mudanças no PSIO?"), T("Não desligue durante a gravação.")))
		return;
	for (int i = 0; i < 2; i++) {
		papel_desenhar();
		janela(100, 104, 120, 30);
		texto_meio(160, 115, T("Salvando..."), BRANCO);
		quadro();
	}
	cart_salvar(bloco);
	VSync(15);
	if (cart_info(&lido) || memcmp(lido.opcoes, bloco, TAM_OPCOES)) {
		_aviso_erro = 1;
		strcpy(_aviso, T("Erro: as opções não foram salvas"));
		som_tocar(SOM_ERRO);
		return;
	}
	_info = lido;
	_aviso_erro = 0;
	strcpy(_aviso, T("Opções salvas no PSIO"));
	vibrar(8);
}

static void barra_rolagem(int x, int topo, int total, int linhas) {
	int t = linhas * PASSO;
	if (total <= linhas)
		return;
	int h = t * linhas / total;
	h = h < 8 ? 8 : h;
	caixa(x, LISTA_Y + (t - h) * topo / (total - linhas), 2, h, 86, 98, 125);
	caixa(x, LISTA_Y, 2, t, 28, 35, 51);
}

/* Wi-Fi: o ESP32 fica ligado ao cartão de memória (ver esp.h). */

// Digita em "buf" (até max letras). Devolve 1 em Start, 0 se desistiu.
// "tela" é o que vai no alto; "senha" começa escondida; o olho no campo mostra como está.
static int teclado(const char *tela, const char *titulo, const char *ajuda, const char *fim_diz, char *buf, int max, int minimo, int senha) {
	static const char paginas[3][41] = {
		"abcdefghijklmnopqrstuvwxyz0123456789-_. ",
		"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_. ",
		"!@#$%&*()+=/\\|?<>[]{}:;,.'\"`~^-_0123456 ",
	};
	int s = 0, pag = 0, esconde = senha;
	char l[CV_SENHA_MAX + 40];

	som_tocar(SOM_ABRIR);
	for (;;) {
		uint16_t b = botoes();
		int n = strlen(buf);
		if (b & PAD_LEFT)  s = s % 10 ? s - 1 : s + 9;
		if (b & PAD_RIGHT) s = s % 10 == 9 ? s - 9 : s + 1;
		if (b & PAD_UP)    s = (s + 30) % 40;
		if (b & PAD_DOWN)  s = (s + 10) % 40;
		if (b & PAD_L1)    pag = (pag + 2) % 3;
		if (b & PAD_R1)    pag = (pag + 1) % 3;
		if ((b & PAD_SELECT) && senha) esconde ^= 1;
		if ((b & PAD_CROSS) && n < max) {
			buf[n++] = paginas[pag][s];
			buf[n] = 0;
		}
		if ((b & PAD_SQUARE) && n)
			buf[--n] = 0;
		if (b & PAD_START) {
			if (n >= minimo)
				return 1;
			som_tocar(SOM_ERRO);
		}
		if (b & PAD_CIRCLE) {
			som_tocar(SOM_VOLTAR);
			return 0;
		}

		sprintf(l, "%d/%d", n, max);
		cabecalho(tela, l);
		texto_em(17, 42, titulo, CLARO);
		janela(10, 56, 300, 19);
		strcpy(l, buf);
		if (esconde)
			memset(l, '*', n);
		strcpy(l + n, VSync(-1) >> 4 & 1 ? "_" : "");
		const char *fim = l; // senha comprida: mostra o final
		while (largura_de(NEGRITA, fim) > (senha ? 262 : 280))
			fim++;
		escrever(NEGRITA, 17, 62, fim, AMARELO);
		if (senha)
			texto_em(290, 62, esconde ? B_OLHO_FECHADO : B_OLHO, CLARO);
		for (int i = 0; i < 40; i++) {
			int x = 43 + i % 10 * 26, y = 84 + i / 10 * PASSO;
			char c[3] = { paginas[pag][i], 0, 0 };
			if (i == s)
				selecao(x - 9, y, 18);
			if (c[0] == ' ')
				strcpy(c, "__");
			escrever(NEGRITA, x - largura_de(NEGRITA, c) / 2, y + 4, c, i == s ? ESCURO : CLARO);
		}
		caixa(16, 146, 288, 1, 28, 35, 51);
		texto_em(17, 154, T(B_L1 B_R1 "  Minúsculas, maiúsculas e sinais"), CINZA);
		if (senha)
			texto_em(17, 170, esconde ? T(B_SELECT "  Mostrar a senha") : T(B_SELECT "  Esconder a senha"), CINZA);
		texto_em(17, 186, ajuda, CINZA);
		strcpy(l, T(B_XIS " Letra  " B_QUADRADO " Apagar  " B_BOLA " Voltar  " B_START " "));
		strcat(l, fim_diz);
		rodape(l);
		quadro();
	}
}

typedef struct { char nome[CV_REDE_MAX + 1]; int8_t sinal; uint8_t senha; } RedeWifi;

// O nome vem do ar: só passa o que as letras do menu sabem desenhar. Pode ocupar menos que o original.
static void rede_mostrar(char *d, const char *s) {
	for (; *s; s++) {
		uint8_t c = *s;
		if (c == 0xc3 && ((uint8_t) s[1] & 0xc0) == 0x80) {
			*d++ = c;
			*d++ = *++s;
		} else if ((c & 0xc0) != 0x80) { // o resto de uma letra desconhecida some
			*d++ = c >= ' ' && c < 127 ? c : '?';
		}
	}
	*d = 0;
}

// Como nome_caber, mas sem perder nem partir os acentos.
static void rede_caber(char *d, const char *nome, int max, int f) {
	strcpy(d, nome);
	if (largura_de(f, d) <= max)
		return;
	for (int n = strlen(d); n && largura_de(f, d) > max - largura_de(f, "..");) {
		if (((uint8_t) d[--n] & 0xc0) == 0x80)
			n--;
		d[n] = 0;
	}
	strcat(d, "..");
}

static void sinal_desenhar(int x, int y, int dbm, int escuro) {
	const uint8_t *c = _rgb[_op.cor];
	int n = dbm > -55 ? 4 : dbm > -67 ? 3 : dbm > -78 ? 2 : 1;
	for (int i = 0; i < 4; i++) {
		int k = i < n ? 2 : 0;
		if (escuro)
			bloco(C_TEXTO, x + i * 4, y + 8 - (i + 1) * 2, 3, (i + 1) * 2, k ? 0 : c[0] * 2 / 3, k ? 0 : c[1] * 2 / 3, k ? 0 : c[2] * 2 / 3);
		else
			caixa(x + i * 4, y + 8 - (i + 1) * 2, 3, (i + 1) * 2, k ? c[0] : 48, k ? c[1] : 56, k ? c[2] : 74);
	}
}

static void tela_wifi(void) {
	static RedeWifi redes[32];
	static const char *const estados[] = { N_("Nenhuma rede configurada"), N_("Conectando..."), N_("Conectado"), N_("Senha errada"),
		N_("Rede não encontrada"), N_("Não deu para conectar") };
	enum { VER, PROCURAR, LISTAR, ENVIAR_REDE, ENVIAR_SENHA, ESQUECER } fase = VER;
	const int linhas = 8;
	char senha[CV_SENHA_MAX + 1] = "", nome[CV_REDE_MAX + 1], atual[CV_REDE_MAX + 1] = "", l[64];
	uint8_t ip[4] = { 0 };
	int total = 0, s = 0, topo = 0, procurou = 0, estado = -1, avisado = -1, sinal = 0, erro = 0, espera = 0, tentou = 0, antigo = 0;

	som_tocar(SOM_ABRIR);
	esp_iniciar();
	esp_pedir(CV_ESTADO, 0, 0);
	for (;;) {
		uint16_t b = botoes();
		int n = esp_passo();
		const uint8_t *d = esp_dados();

		if (n == ESP_SEM_CARTAO || n == ESP_CALADO) {
			erro = n;
		} else if (n >= 0 && !espera) {
			// chegou a resposta do pedido da fase
			erro = 0;
			espera = 1;
			if (fase == VER && n >= 7) {
				int k = n - 7 > CV_REDE_MAX ? CV_REDE_MAX : n - 7;
				estado = faixa(d[1], CV_FALHOU, CV_FALHOU);
				sinal  = (int8_t) d[2];
				memcpy(ip, d + 3, 4);
				memcpy(nome, d + 7, k);
				nome[k] = 0;
				rede_mostrar(atual, nome);
				if (tentou && estado != CV_CONECTANDO && estado != avisado) {
					som_tocar(estado == CV_CONECTADO ? SOM_ABRIR : SOM_ERRO);
					vibrar(8);
					tentou = 0;
				}
				avisado = estado;
				if (!procurou && estado != CV_CONECTANDO) {
					fase = PROCURAR;
					espera = 90; // já: a lista é o que se quer ver
				}
			} else if (fase == PROCURAR) {
				fase = LISTAR;
				total = s = topo = 0;
				procurou = 1;
			} else if (fase == LISTAR && n >= 3) {
				int i = d[2], p = 3;
				while (i < 32 && p + 3 <= n && d[p + 2] <= CV_REDE_MAX && p + 3 + d[p + 2] <= n) {
					redes[i].sinal = d[p];
					redes[i].senha = d[p + 1];
					memcpy(redes[i].nome, d + p + 3, d[p + 2]);
					redes[i].nome[d[p + 2]] = 0;
					p += 3 + d[p + 2];
					i++;
				}
				if (d[0]) {
					int andou = i > total;
					total = i;
					procurou = 2;
					if (total >= d[1] || !andou)
						fase = VER;
					else
						espera = 90;
				}
			} else if (fase == ENVIAR_REDE) {
				fase = ENVIAR_SENHA;
				espera = 90;
			} else if (fase == ENVIAR_SENHA) {
				memset(senha, 0, sizeof(senha));
				estado = n && d[0] ? CV_CONECTANDO : CV_FALHOU;
				avisado = -1;
				tentou = 1;
				fase = VER;
			} else if (fase == ESQUECER) {
				antigo = !n; // a placa não conhece o pedido
				som_tocar(antigo ? SOM_ERRO : SOM_ABRIR);
				fase = VER;
				espera = 90;
			}
		}
		// o próximo pedido: 0,5 s depois, ou já
		if (espera && ++espera > (fase == VER && estado != CV_CONECTANDO ? 120 : 30)) {
			uint8_t de = total;
			espera = 0;
			if (fase == VER)
				esp_pedir(CV_ESTADO, 0, 0);
			else if (fase == PROCURAR)
				esp_pedir(CV_PROCURAR, 0, 0);
			else if (fase == LISTAR)
				esp_pedir(CV_REDES, &de, 1);
			else if (fase == ENVIAR_REDE)
				esp_pedir(CV_REDE, redes[s].nome, strlen(redes[s].nome));
			else if (fase == ESQUECER)
				esp_pedir(CV_ESQUECER, 0, 0);
			else
				esp_pedir(CV_SENHA, senha, strlen(senha));
		}

		int ocupado = fase >= ENVIAR_REDE, lista = procurou == 2 && !erro, guardada = lista && estado > CV_SEM_REDE && estado != CV_CONECTANDO;
		if (b & PAD_CIRCLE)
			break;
		if (erro) {
			if (b & (PAD_CROSS | PAD_SQUARE)) {
				erro = procurou = espera = 0;
				fase = VER;
				estado = -1;
				esp_iniciar();
				esp_pedir(CV_ESTADO, 0, 0);
			}
		} else if (!ocupado && lista && fase == VER) {
			if ((b & PAD_UP) && total)
				s = s ? s - 1 : total - 1;
			if ((b & PAD_DOWN) && total)
				s = s + 1 < total ? s + 1 : 0;
			if (b & PAD_SQUARE) {
				fase = PROCURAR;
				procurou = 1;
				espera = 90;
			} else if ((b & PAD_TRIANGLE) && guardada) {
				antigo = 0;
				if (confirmar(T("Esquecer a rede do Wi-Fi?"), T("Para voltar a ela, será preciso a senha."))) {
					fase = ESQUECER;
					espera = 90;
				}
				continue;
			}
			if ((b & PAD_CROSS) && total) {
				rede_mostrar(nome, redes[s].nome);
				senha[0] = 0;
				if (!redes[s].senha || teclado(T("Senha do Wi-Fi"), nome, T("A senha fica guardada no ESP32, não no PSIO."), T("Conectar"), senha, CV_SENHA_MAX, 8, 1)) {
					fase = ENVIAR_REDE;
					espera = 90;
				}
				continue;
			}
		}

		sprintf(l, total == 1 ? T("%d rede") : T("%d redes"), total);
		cabecalho("Wi-Fi", lista ? l : 0);
		if (erro) {
			janela(10, 60, 300, 104);
			texto_meio(160, 72, erro == ESP_SEM_CARTAO ? T("Cartão de memória com Wi-Fi não encontrado") : T("O ESP32 não respondeu"), AMARELO);
			static const char *const ajuda[2][4] = {
				{ N_("Precisa de um PSXMemCard Gen2 ou parecido,"), N_("com a firmware do PS1 Link e em modo PS1."), N_("Pode ficar na entrada 1 ou na 2."), N_("O resto do menu funciona sem ele.") },
				{ N_("O cartão está certo, mas falta o ESP32."), N_("Confira se ele está ligado na energia e se"), N_("o cabo até o cartão passa dados."), N_("O resto do menu funciona sem ele.") },
			};
			for (int i = 0; i < 4; i++)
				texto_meio(160, 94 + i * 15, T(ajuda[erro == ESP_CALADO][i]), CLARO);
			rodape(T(B_XIS " Tentar de novo   " B_BOLA " Voltar"));
			quadro();
			continue;
		}
		janela(10, 38, 300, 32);
		if (ocupado)
			texto_em(17, 43, T("Enviando ao ESP32..."), AMARELO);
		else if (antigo)
			texto_em(17, 43, T("Atualize o ESP32 para esquecer a rede"), AMARELO);
		else
			texto_em(17, 43, estado < 0 ? T("Falando com o ESP32...") : T(estados[estado]), estado == CV_CONECTADO ? BRANCO : AMARELO);
		if (estado == CV_CONECTADO && !ocupado) {
			sinal_desenhar(288, 43, sinal, 0);
			sprintf(l, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
			texto_em(303 - largura(l), 57, l, CINZA);
		}
		if (estado > CV_SEM_REDE && !ocupado) {
			rede_caber(l, atual, 180, LISA);
			texto_em(17, 57, l, CLARO);
		}
		if (!lista) {
			if (procurou)
				texto_meio(160, 126, T("Procurando redes..."), CINZA);
		} else if (!total) {
			texto_meio(160, 120, T("Nenhuma rede encontrada."), CLARO);
			texto_meio(160, 136, T("O ESP32 só enxerga redes de 2,4 GHz."), CINZA);
		}
		if (s < topo)
			topo = s;
		if (s >= topo + linhas)
			topo = s - linhas + 1;
		for (int i = topo; lista && i < topo + linhas && i < total; i++) {
			int y = 78 + (i - topo) * PASSO;
			if (i == s)
				selecao(10, y, 290);
			rede_mostrar(nome, redes[i].nome);
			rede_caber(l, nome, 200, i == s ? NEGRITA : LISA);
			escrever(i == s ? NEGRITA : LISA, 17, y + 4, l, i == s ? ESCURO : CLARO);
			if (!redes[i].senha)
				escrever(i == s ? NEGRITA : LISA, 234, y + 4, T("Aberta"), i == s ? ESCURO : CINZA);
			sinal_desenhar(278, y + 3, redes[i].sinal, i == s);
		}
		if (lista && total > linhas) {
			int h = linhas * PASSO * linhas / total;
			caixa(306, 78 + (linhas * PASSO - h) * topo / (total - linhas), 2, h, 86, 98, 125);
		}
		rodape(guardada ? T(B_XIS " Conectar " B_QUADRADO " Procurar " B_TRIANGULO " Esquecer " B_BOLA " Voltar") : lista && total ? T(B_XIS " Conectar   " B_QUADRADO " Procurar   " B_BOLA " Voltar") : lista ? T(B_QUADRADO " Procurar   " B_BOLA " Voltar") : T(B_BOLA " Voltar"));
		quadro();
	}
	memset(senha, 0, sizeof(senha));
	som_tocar(SOM_VOLTAR);
}

/* Link: o que depende do ESP32. Só abre quando ele responde. */

static void tela_link(void) {
	static const char *const sim[] = { N_("Não"), N_("Sim") }, *const onde[] = { N_("No canto direito"), N_("No meio"), N_("Não") };
	static const char *const sons[] = { N_("Não"), N_("Clássico"), N_("Moeda"), N_("Fanfarra") }, *const volumes[] = { N_("Normal"), N_("Alto"), N_("Baixo") };
	static const char *const redes[] = { N_("Sem rede"), N_("Conectando..."), N_("Conectado"), N_("Senha errada"), N_("Rede não encontrada"), N_("Não conectou") };
	static const char *const contas[] = { N_("Entrar"), N_("Entrando..."), "", N_("Recusada"), N_("Sem resposta") };
	const struct { const char *nome; int *v, max; const char *const *t; const char *a, *b; } op[] = {
		{ "Wi-Fi",              0, 0, 0, N_("Conecta o ESP32 à internet."), N_("Ele só enxerga redes de 2,4 GHz.") },
		{ "RetroAchievements",  0, 0, 0, N_("Sua conta do retroachievements.org."), N_("A senha não fica guardada no PSIO.") },
		{ N_("Conquistas no jogo"), &_op.conquistas, 1, sim, N_("Liga as conquistas ao abrir um jogo."), N_("O jogo demora uns segundos a mais para abrir.") },
		{ N_("Aviso na tela"),      &_op.aviso, 2, onde, N_("Onde aparece o nome da conquista,"), N_("no alto da tela, durante o jogo.") },
		{ N_("Som da conquista"),   &_op.toque, 3, sons, N_("Toca ao ganhar uma conquista. Ocupa memória:"), N_("em jogo com conquistas demais, pode faltar alguma.") },
		{ N_("Volume do som"),      &_op.volume, 2, volumes, N_("O quanto o som da conquista se destaca"), N_("da música do jogo.") },
		{ N_("Luz da placa"),       &_luz, 1, sim, N_("A luz colorida do ESP32."), N_("Verde é tudo pronto; dourada, conquista.") },
	};
	enum { CONTA = 1 };
	const int total = sizeof(op) / sizeof(op[0]);
	char rede[CV_REDE_MAX + 1] = "", conta[CV_REDE_MAX + 1] = "", usuario[CV_REDE_MAX + 1] = "", senha[CV_SENHA_MAX + 1] = "", l[64];
	int s = 0, estado = -1, estado_conta = -1, pedido = CV_ESTADO, espera = 0, fazer = 0, entrando = 0;

	som_tocar(SOM_ABRIR);
	esp_iniciar();
	pedir_estado();
	for (;;) {
		uint16_t b = botoes();
		int n = esp_passo();
		const uint8_t *d = esp_dados();

		if (n == ESP_SEM_CARTAO || n == ESP_CALADO) { // as Opções dizem o que falta
			som_tocar(SOM_ERRO);
			memset(senha, 0, sizeof(senha));
			return;
		}
		if (n >= 0 && !espera) {
			espera = 1;
			if (pedido == CV_ESTADO && n >= 7) {
				int k = n - 7 > CV_REDE_MAX ? CV_REDE_MAX : n - 7;
				estado = faixa(d[1], CV_FALHOU, CV_FALHOU);
				if (!_luz_mudou)
					_luz = !(d[0] & 0x80);
				memcpy(l, d + 7, k);
				l[k] = 0;
				rede_mostrar(rede, l);
				pedido = CV_CONTA;
				if (estado_conta < 0)
					espera = 90;
			} else if (pedido == CV_CONTA && n >= 1) {
				int k = n - 1 > CV_REDE_MAX ? CV_REDE_MAX : n - 1;
				estado_conta = faixa(d[0], CV_CONTA_SEM_RESPOSTA, CV_CONTA_SEM_RESPOSTA);
				memcpy(l, d + 1, k);
				l[k] = 0;
				rede_mostrar(conta, l);
				pedido = CV_ESTADO;
				if (entrando && estado_conta != CV_CONTA_ENTRANDO) {
					entrando = 0;
					som_tocar(estado_conta == CV_CONTA_LIGADA ? SOM_ABRIR : SOM_ERRO);
					vibrar(8);
				}
			} else if (pedido == CV_USUARIO) {
				pedido = CV_ENTRAR;
				espera = 90;
			} else if (pedido == CV_ENTRAR || pedido == CV_SAIR) {
				entrando = pedido == CV_ENTRAR;
				memset(senha, 0, sizeof(senha));
				pedido = CV_CONTA;
				espera = 90;
			} else {
				pedido = CV_ESTADO;
			}
			if (fazer && pedido != CV_ENTRAR) { // o que se escolheu na tela passa na frente
				pedido = fazer;
				fazer  = 0;
				espera = 90;
			}
		}
		if (espera && ++espera > 30) {
			espera = 0;
			if (pedido == CV_USUARIO)
				esp_pedir(pedido, usuario, strlen(usuario));
			else if (pedido == CV_ENTRAR)
				esp_pedir(pedido, senha, strlen(senha));
			else if (pedido == CV_ESTADO)
				pedir_estado();
			else
				esp_pedir(pedido, 0, 0);
		}

		if (b & PAD_UP)
			s = s ? s - 1 : total - 1;
		if (b & PAD_DOWN)
			s = s + 1 < total ? s + 1 : 0;
		if (b & (PAD_CIRCLE | PAD_TRIANGLE))
			break;
		int ocupado = fazer || pedido == CV_USUARIO || pedido == CV_ENTRAR || pedido == CV_SAIR || estado_conta == CV_CONTA_ENTRANDO;
		int fora = op[s].v && op[s].v != &_luz && !_op.direto;
		if (op[s].v) {
			int a = (b & (PAD_RIGHT | PAD_CROSS)) ? 1 : (b & PAD_LEFT) ? -1 : 0, v = *op[s].v + a;
			if (a && fora)
				som_tocar(SOM_ERRO);
			else if (a)
				*op[s].v = v > op[s].max ? 0 : v < 0 ? op[s].max : v;
			if (a && op[s].v == &_luz)
				_luz_mudou = 1;
			if (a && !fora && (op[s].v == &_op.toque || op[s].v == &_op.volume)) // para escolher de ouvido
				som_ouvir(_op.toque - 1, _op.volume);
		} else if (b & PAD_CROSS) {
			if (s != CONTA) {
				tela_wifi();
				esp_iniciar();
				pedido = CV_ESTADO;
				espera = 0;
				esp_pedir(pedido, 0, 0);
			} else if (ocupado || estado_conta < 0) {
				som_tocar(SOM_ERRO);
			} else if (estado_conta == CV_CONTA_LIGADA) {
				if (confirmar(T("Sair da conta do RetroAchievements?"), T("As conquistas já ganhas continuam no site.")))
					fazer = CV_SAIR;
			} else if (estado != CV_CONECTADO) {
				som_tocar(SOM_ERRO);
			} else if (teclado("RetroAchievements", T("Nome de usuário"), T("O mesmo do site retroachievements.org."), T("Seguir"), usuario, CV_REDE_MAX, 2, 0)
					&& teclado("RetroAchievements", T("Senha da conta"), T("O ESP32 usa a senha só para entrar."), T("Entrar"), senha, CV_SENHA_MAX, 1, 1)) {
				fazer = CV_USUARIO;
			} else {
				memset(senha, 0, sizeof(senha));
			}
			continue;
		}

		cabecalho("Link", 0);
		janela(10, 171, 298, 31);
		const char *a1 = T(op[s].a), *a2 = T(op[s].b);
		if (fora) {
			a1 = T("As conquistas só funcionam no modo Direto.");
			a2 = T("Mude o Modo de início, nas Opções.");
		} else if (s == CONTA && estado_conta == CV_CONTA_LIGADA) {
			a1 = T("Conta ligada.");
			a2 = T(B_XIS " sai dela neste ESP32.");
		} else if (s == CONTA && estado >= 0 && estado != CV_CONECTADO) {
			a1 = T("Conecte o Wi-Fi primeiro.");
			a2 = "";
		} else if (s == CONTA && estado_conta == CV_CONTA_RECUSADA) {
			a1 = T("O site não aceitou o usuário ou a senha.");
			a2 = T(B_XIS " tenta de novo.");
		} else if (s == CONTA && estado_conta == CV_CONTA_SEM_RESPOSTA) {
			a1 = T("O site não respondeu. Veja se o Wi-Fi tem");
			a2 = T("internet e tente de novo.");
		}
		texto_em(17, 176, a1, CLARO);
		texto_em(17, 189, a2, CLARO);
		for (int i = 0; i < total; i++) {
			int y = LISTA_Y + i * PASSO, f = i == s ? NEGRITA : LISA;
			const char *v;
			if (i == s)
				selecao(10, y, 290);
			if (op[i].v)
				v = _op.direto || op[i].v == &_luz ? T(op[i].t[*op[i].v]) : T("Só no Direto");
			else if (i == CONTA)
				v = estado_conta < 0 ? "..." : ocupado ? T(contas[CV_CONTA_ENTRANDO]) : estado_conta == CV_CONTA_LIGADA ? conta : T(contas[estado_conta]);
			else
				v = estado < 0 ? "..." : estado == CV_CONECTADO && rede[0] ? rede : T(redes[estado]);
			rede_caber(l, v, 128, f);
			escrever(f, 17, y + 4, T(op[i].nome), i == s ? ESCURO : op[i].v && op[i].v != &_luz && !_op.direto ? CINZA : CLARO);
			escrever(f, 168, y + 4, l, i == s ? ESCURO : CINZA);
		}
		rodape(fora ? T(B_BOLA " Voltar") : op[s].v ? T(B_ESQ_DIR " Mudar   " B_BOLA " Voltar") : T(B_XIS " Abrir   " B_BOLA " Voltar"));
		quadro();
	}
	memset(senha, 0, sizeof(senha));
	som_tocar(SOM_VOLTAR);
}

// Todos os botões da lista, que não cabem no rodapé.
static void tela_botoes(void) {
	static const char *const b1[] = { B_XIS, B_START, B_QUADRADO, B_TRIANGULO, B_BOLA, B_CIMA_BAIXO, B_ESQ_DIR " " B_L1 B_R1, B_L2 B_R2, B_SELECT };
	static const char *const t1[] = { N_("Abrir o jogo"), N_("Jogar direto, sem abrir"), N_("Buscar pelo nome"), N_("Opções"),
		N_("Voltar ou limpar a busca"), N_("Mudar de jogo"), N_("Mudar de página"), N_("Mudar de letra"), N_("Mostrar ou esconder as capas") };
	som_tocar(SOM_ABRIR);
	for (;;) {
		uint16_t b = botoes();
		cabecalho(T("Botões"), 0);
		for (int i = 0; i < 9; i++) {
			const char *d = b1[i];
			if (_op.japones && (i == 0 || i == 4))
				d = i ? B_XIS : B_BOLA;
			miudo(17, 46 + i * 17, d, BRANCO);
			texto_em(86, 46 + i * 17, T(t1[i]), CLARO);
		}
		rodape(T(B_BOLA " Voltar"));
		if (b & (PAD_CIRCLE | PAD_CROSS | PAD_TRIANGLE))
			return;
		quadro();
	}
}

// O fastboot no jogo só existe no Midboot; o IGR, só no Direto.
static int so_no_outro_modo(const int *v) {
	return (v == &_op.fastboot && _op.direto) || (v == &_op.igr && !_op.direto);
}

static void tela_opcoes(void) {
	static const char *const sim[] = { N_("Não"), N_("Sim") }, *const video[] = { "NTSC", "PAL" };
	static const char *const reg[] = { N_("América"), N_("Europa"), N_("Japão"), N_("Automática") };
	static const char *const modo[] = { "Midboot", N_("Direto") }, *const confirma[] = { B_XIS, B_BOLA };
	static const char *const som[] = { N_("Não"), N_("Sim"), N_("Sem rolagem") }, *const vib[] = { N_("Não"), N_("Sim"), N_("Só no início") };
	static const char *const logo[] = { N_("Longa"), N_("Curta"), N_("Não") };
	// "a" e "b" são as duas linhas da explicação (até uns 50 caracteres cada)
	const char *sem_fastboot = regiao_nome(regiao_do_console())
		? N_("Não: abertura só em jogo da região do console.") : N_("Não: sem efeito neste console.");
	const struct { const char *nome; int *v, min, max; const char *const *t; const char *a, *b; } op[] = {
		{ N_("Idioma"),               &_op.idioma,   0, IDIOMAS - 1, _idiomas, N_("Idioma dos textos do menu."), "" },
		{ N_("Sistema de vídeo"),     &_op.pal,      0, 1, video, N_("Sinal de vídeo do menu. Se a imagem rolar"), N_("ou perder a cor, troque.") },
		{ N_("Varredura progressiva"), &_op.progressivo, 0, 1, sim, N_("Sim: imagem firme, 240p."), N_("Não: entrelaçada, para TV que não aceita 240p.") },
		{ N_("Região do jogo"),       &_op.regiao,   0, 3, reg, N_("Região informada ao console ao iniciar o jogo."), N_("Automática: usa a do próprio jogo.") },
		{ N_("Modo de início"),       &_op.direto,   0, 1, modo, N_("Midboot: reinicia o console já com o jogo."), N_("Direto: mais rápido, mas pode falhar em alguns.") },
		{ N_("Fastboot no jogo"),     &_op.fastboot, 0, 1, sim, N_("Sim: vai direto ao jogo, sem a abertura da Sony."), sem_fastboot },
		{ N_("Voltar ao menu (IGR)"), &_op.igr,      0, 1, sim, N_("No jogo, segure L1+L2+R1+R2+Select+Start"), N_("por meio segundo para sair. Salve o jogo antes.") },
		{ N_("Fastboot ao ligar"),    &_op.boot_rapido, 0, 1, sim, N_("Sim: ao ligar, pula a abertura do PS1 e vai"), N_("para o menu. Vale depois de salvar.") },
		{ N_("Animação de início"),   &_op.logo,     0, 2, logo, N_("Tela com a capa antes do jogo."), N_("Longa: uns 3 s. Curta: 1 s. Não: tela vazia.") },
		{ N_("Efeitos sonoros"),      &_op.som,      0, 2, som, N_("Sons do menu."), N_("Sem rolagem: cala só ao andar pela lista.") },
		{ N_("Vibração do controle"), &_op.vibra,    0, 2, vib, N_("Vibra ao abrir e iniciar jogos."), N_("Só no início: apenas na animação de início.") },
		{ N_("Cor da seleção"),       &_op.cor,      0, 5, _cores, N_("Cor da linha escolhida e das barras."), "" },
		{ N_("Botão que confirma"),   &_op.japones,  0, 1, confirma, N_("Botão que aceita; o outro volta."), N_("Nos jogos japoneses é comum ser a bola.") },
		{ N_("Papel de parede"),      &_op.papel,    0, 1, sim, N_("Mostra o WALLPAPER.BMP da raiz do cartão"), N_("(320x240, 24 bits) atrás do menu.") },
		{ N_("Ordem alfabética"),     &_op.az,       0, 1, sim, N_("Sim: jogos de A a Z."), N_("Não: na ordem em que estão no cartão.") },
		{ N_("Protetor de tela"),     &_op.protetor, 0, 1, sim, N_("Escurece a tela quando o menu fica parado,"), N_("para não marcar a TV.") },
		{ N_("Tela: esquerda/direita"),        &_op.x,      -20, 20, 0, N_("Move a imagem do menu para os lados,"), N_("se ela estiver cortada na TV.") },
		{ N_("Tela: cima/baixo"),     &_op.y,      -16, 16, 0, N_("Move a imagem do menu para cima ou para"), N_("baixo, se ela estiver cortada na TV.") },
		{ "Link",                    0, 0, 0, 0, N_("Internet e conquistas do RetroAchievements,"), N_("pelo ESP32 ligado ao cartão de memória.") },
		{ N_("Botões do menu"),          0, 0, 0, 0, N_("O que cada botão faz na lista de jogos."), "" },
		{ N_("Informações do sistema"),  0, 0, 0, 0, N_("Versões do menu, do PSIO e do console."), "" },
		{ N_("Diagnóstico do sistema"),  0, 0, 0, 0, N_("Testes do cartucho, do cartão e do controle."), "" },
		{ N_("Tela inicial do PS1"),     0, 0, 0, 0, N_("Abre a tela do console, sem o PSIO, para copiar"), N_("ou apagar saves do cartão de memória.") },
	};
	const int total = sizeof(op) / sizeof(op[0]);
	const int linhas = LINHAS - 2; // as duas últimas dão lugar à explicação
	int s = 0, topo = 0, az = _op.az;
	char l[16];
	__typeof__(_op) antes = _op;
	static const char *const link_falta[2][2] = {
		{ N_("Falta o cartão de memória com o PS1 Link"), N_("(PSXMemCard ou parecido, em modo PS1).") },
		{ N_("O cartão está certo, mas o ESP32 não responde."), N_("Confira a energia dele e o cabo até o cartão.") },
	};
	int link = ESP_ESPERANDO, link_espera = 0; // o ESP32 está lá? confere sem parar o menu

	som_tocar(SOM_ABRIR);
	esp_iniciar();
	esp_pedir(CV_ESTADO, 0, 0);
	for (;;) {
		uint16_t b = botoes();
		int achou = esp_passo();
		if (achou != ESP_ESPERANDO && !link_espera) {
			link = achou;
			link_espera = 1;
		}
		if (link_espera && ++link_espera > 120) {
			link_espera = 0;
			esp_pedir(CV_ESTADO, 0, 0);
		}
		if (b & PAD_UP)
			s = s ? s - 1 : total - 1;
		if (b & PAD_DOWN)
			s = s + 1 < total ? s + 1 : 0;
		int fora = so_no_outro_modo(op[s].v);
		if (fora) {
			if (b & (PAD_LEFT | PAD_RIGHT | PAD_CROSS))
				som_tocar(SOM_ERRO);
		} else if (op[s].v) {
			int v = *op[s].v, d = (b & (PAD_RIGHT | PAD_CROSS)) ? 1 : (b & PAD_LEFT) ? -1 : 0;
			if (d) {
				v += d;
				*op[s].v = v > op[s].max ? op[s].min : v < op[s].min ? op[s].max : v;
				som_ligar(_op.som);
				if (op[s].v == &_op.idioma)
					_idioma_escolhido = 1;
				if (op[s].v == &_op.vibra && _op.vibra)
					controle_vibrar(12);
				if (op[s].v == &_op.pal || op[s].v == &_op.progressivo || op[s].v == &_op.x || op[s].v == &_op.y)
					video_ajustar();
			}
		} else if (b & PAD_CROSS) {
			if (s == total - 5) {
				if (link < 0) {
					som_tocar(SOM_ERRO);
				} else {
					tela_link();
					link = ESP_ESPERANDO; // confere outra vez
					link_espera = 0;
					esp_iniciar();
					esp_pedir(CV_ESTADO, 0, 0);
				}
			}
			else if (s == total - 4)
				tela_botoes();
			else if (s == total - 3)
				tela_info();
			else if (s == total - 2)
				tela_diagnostico();
			else if (s == total - 1 && confirmar(T("Ir para a tela inicial do PS1?"), T("Para voltar ao menu, desligue e ligue.")))
				sair_para_bios();
			continue;
		}
		if (b & (PAD_CIRCLE | PAD_TRIANGLE))
			break;

		sprintf(l, "%d/%d", s + 1, total);
		cabecalho(T("Opções"), l);
		if (s < topo)
			topo = s;
		if (s >= topo + linhas)
			topo = s - linhas + 1;
		barra_rolagem(306, topo, total, linhas);
		janela(10, 171, 298, 31);
		texto_em(17, 176, fora ? _op.direto ? T("Só vale no modo de início Midboot.") : T("Sai do jogo pelo controle. Para usar, mude o") : s == total - 5 && link < ESP_ESPERANDO ? T(link_falta[link == ESP_CALADO][0]) : T(op[s].a), CLARO);
		texto_em(17, 189, fora ? _op.direto ? T("No Direto o console não reinicia.") : T("Modo de início para Direto.") : s == total - 5 && link < ESP_ESPERANDO ? T(link_falta[link == ESP_CALADO][1]) : T(op[s].b), CLARO);
		for (int i = topo; i < topo + linhas && i < total; i++) {
			int y = LISTA_Y + (i - topo) * PASSO;
			if (i == s)
				selecao(10, y, 290);
			escrever(i == s ? NEGRITA : LISA, 17, y + 4, T(op[i].nome), i == s ? ESCURO : so_no_outro_modo(op[i].v) ? CINZA : CLARO);
			if (!op[i].v) {
				texto_em(200, y + 4, i != total - 5 ? "..." : link >= 0 ? T("Conectado") : link == ESP_ESPERANDO ? T("Procurando...") : T("Não encontrado"), i == s ? ESCURO : CINZA);
				continue;
			}
			if (so_no_outro_modo(op[i].v)) {
				escrever(i == s ? NEGRITA : LISA, 200, y + 4, _op.direto ? T("Só no Midboot") : T("Só no Direto"), i == s ? ESCURO : CINZA);
				continue;
			}
			sprintf(l, "%d", *op[i].v);
			escrever(i == s ? NEGRITA : LISA, 200, y + 4, op[i].t ? T(op[i].t[*op[i].v]) : l, i == s ? ESCURO : CINZA);
		}
		rodape(fora || (s == total - 5 && link < 0) ? T(B_BOLA " Voltar") : op[s].v ? T(B_ESQ_DIR " Mudar   " B_BOLA " Voltar") : T(B_XIS " Abrir   " B_BOLA " Voltar"));
		quadro();
	}
	som_tocar(SOM_VOLTAR);
	if (_op.papel && !_papel_ok && !_tem_papel) {
		_aviso_erro = 0;
		strcpy(_aviso, T("Não há WALLPAPER.BMP no cartão"));
	}
	if (az != _op.az)
		lista_arrumar();
	if (memcmp(&antes, &_op, sizeof(_op)))
		opcoes_salvar();
}

// Só enquanto nenhum idioma foi salvo. A tela não tem texto a traduzir: cada um se reconhece no nome.
static void tela_idioma(void) {
	static const uint8_t ordem[IDIOMAS] = { INGLES, ESPANHOL, PORTUGUES, JAPONES };
	int s = 0;
	for (;;) {
		uint16_t b = botoes();
		if (b & PAD_UP)
			s = s ? s - 1 : IDIOMAS - 1;
		if (b & PAD_DOWN)
			s = s + 1 < IDIOMAS ? s + 1 : 0;
		_op.idioma = ordem[s];
		cabecalho(T("Idioma"), 0);
		for (int i = 0; i < IDIOMAS; i++) {
			int y = 74 + i * 22;
			if (i == s)
				selecao(70, y, 180);
			escrever(i == s ? NEGRITA : LISA, 160 - largura_de(i == s ? NEGRITA : LISA, _idiomas[ordem[i]]) / 2, y + 4, _idiomas[ordem[i]], i == s ? ESCURO : CLARO);
		}
		rodape(T(B_CIMA_BAIXO " Escolher   " B_XIS " Confirmar"));
		quadro();
		if (b & (PAD_CROSS | PAD_START))
			break;
	}
	som_tocar(SOM_ABRIR);
	_idioma_escolhido = 1;
	opcoes_salvar();
}

static void tela_busca(void) {
	static const char teclas[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-'. ";
	int s = 0;
	char l[64];

	som_tocar(SOM_ABRIR);
	for (;;) {
		uint16_t b = botoes();
		int n = strlen(_busca), mudou = 0;
		if (b & PAD_LEFT)  s = s % 10 ? s - 1 : s + 9;
		if (b & PAD_RIGHT) s = s % 10 == 9 ? s - 9 : s + 1;
		if (b & PAD_UP)    s = (s + 30) % 40;
		if (b & PAD_DOWN)  s = (s + 10) % 40;
		if ((b & PAD_CROSS) && n < (int) sizeof(_busca) - 1) {
			_busca[n] = teclas[s];
			_busca[n + 1] = 0;
			mudou = 1;
		}
		if ((b & PAD_SQUARE) && n) {
			_busca[n - 1] = 0;
			mudou = 1;
		}
		if (b & PAD_TRIANGLE) {
			_busca[0] = 0;
			mudou = 1;
		}
		if (mudou)
			lista_filtrar();
		if (b & (PAD_START | PAD_CIRCLE))
			break;

		sprintf(l, _nv == 1 ? T("%d encontrado") : T("%d encontrados"), _nv);
		cabecalho(T("Busca"), l);
		janela(10, 40, 300, 19);
		sprintf(l, "%s%s", _busca, VSync(-1) >> 4 & 1 ? "_" : "");
		escrever(NEGRITA, 17, 46, l, AMARELO);
		for (int i = 0; i < 40; i++) {
			int x = 43 + i % 10 * 26, y = 66 + i / 10 * PASSO;
			char c[3] = { teclas[i], 0, 0 };
			if (i == s)
				selecao(x - 9, y, 18);
			if (teclas[i] == ' ')
				strcpy(c, "__");
			escrever(NEGRITA, x - largura_de(NEGRITA, c) / 2, y + 4, c, i == s ? ESCURO : CLARO);
		}
		caixa(16, 126, 288, 1, 28, 35, 51);
		for (int i = 0; i < 5 && i < _nv; i++) {
			nome_caber(l, _itens[_vis[i]].nome, 286, LISA);
			texto_em(17, 134 + i * PASSO, l, CINZA);
		}
		rodape(T(B_XIS " Letra  " B_QUADRADO " Apagar  " B_TRIANGULO " Limpar  " B_START " Pronto"));
		quadro();
	}
	som_tocar(SOM_VOLTAR);
}

static void tela_protetor(void) {
	int x = 40, y = 40, dx = 1, dy = 1;
	for (;;) {
		if (botoes())
			break;
		caixa(0, 0, LARG, ALT, 0, 0, 0);
		escrever(GRANDE, x, y, NOME, AMARELO);
		x += dx;
		y += dy;
		if (x < 10 || x > LARG - 10 - largura_de(GRANDE, NOME)) dx = -dx;
		if (y < 10 || y > ALT - 28)  dy = -dy;
		if (!(x & 31) && cartao_fora())
			break;
		quadro();
	}
	_parado = 0;
}

static int inicial(int i) {
	return minusc(_itens[_vis[i]].nome[0]);
}

// Só ao ligar: segura a lista até as capas em volta do primeiro jogo e a pasta dele
// estarem prontas. Qualquer botão pula; o resto continua atrás da lista.
static void tela_carregando(void) {
	int limite = VSync(-1) + 20 * (_op.pal ? 50 : 60);
	char l[40];

	if (_demo || !_nv || !_capas)
		return;
	for (int n = 0; VSync(-1) < limite && !_sd_fora && !_reler; n++) {
		int total = 0, prontas = 0;
		for (int i = _sel - PERTO; i <= _sel + PERTO; i++)
			if (i >= 0 && i < _nv && _itens[_vis[i]].pasta) {
				total++;
				prontas += _capa_de[_vis[i]] != SEM_LEITURA;
			}
		if (botoes() || (n > 8 && prontas == total && !fundo_ativo() && !_fundo_fez))
			break;
		sprintf(l, T("Carregando capas: %d de %d"), prontas, total);
		barra_desenhar(20 + (total ? prontas * 80 / total : 80), l);
		escrever(MIUDA, 160 - largura_de(MIUDA, T("Aperte um botão para pular")) / 2, 166, T("Aperte um botão para pular"), CINZA);
		_fundo_pode = 1;
		quadro();
		_fundo_pode = 0;
	}
	_parado = 0;
}

// Nomes sem a região, a não ser que o vizinho fique com o mesmo nome.
/* Ícones da internet e do RetroAchievements no alto da lista. Sem o ESP32, nada aparece. */

static int _tem_link, _tem_rede, _tem_conta;

// Uma troca curta por quadro, só enquanto espera a resposta. Sem resposta, demora para perguntar de novo.
static void link_vigiar(void) {
	static int vez = -1, op = CV_ESTADO, espera, falhas;
	if (espera) {
		espera--;
		return;
	}
	if (vez != esp_vez()) { // primeira vez, ou outra tela usou a conversa
		if (vez < 0 || falhas)
			esp_iniciar();
		if (op == CV_ESTADO)
			pedir_estado();
		else
			esp_pedir(op, 0, 0);
		vez = esp_vez();
		return;
	}
	int n = esp_passo();
	if (n == ESP_ESPERANDO)
		return;
	vez = -2;
	if (n < 0) {
		// o ESP32 demora a acordar; depois de um tempo, quem não tem um não precisa pagar por isso
		espera = ++falhas < 5 ? 180 : 1800;
		if (falhas > 1)
			_tem_link = _tem_rede = _tem_conta = 0;
		op = CV_ESTADO;
		return;
	}
	falhas = 0;
	if (op == CV_ESTADO) {
		_tem_link = n >= 7;
		_tem_rede = n >= 7 && esp_dados()[1] == CV_CONECTADO;
		op = CV_CONTA;
	} else {
		_tem_conta = n && esp_dados()[0] == CV_CONTA_LIGADA;
		op = CV_ESTADO;
		espera = 180;
	}
}

static void icone(int x, int y, const uint16_t *d, int linhas, const uint8_t *c) {
	for (int j = 0; j < linhas; j++)
		for (int i = 0; i < 11; i++) {
			int n = 0;
			while (i + n < 11 && d[j] >> (10 - i - n) & 1)
				n++;
			if (n)
				caixa(x + i, y + j, n, 1, c[0], c[1], c[2]);
			i += n;
		}
}

// Devolve onde os ícones começam; fim é onde eles precisam acabar.
static int link_desenhar(int fim) {
	static const uint16_t rede[]  = { 0x0f8, 0x306, 0x471, 0x18c, 0x070, 0x088, 0x020 };
	static const uint16_t trofeu[] = { 0x1fc, 0x3fe, 0x2fa, 0x2fa, 0x1fc, 0x0f8, 0x070, 0x020, 0x0f8 };
	static const uint8_t apagado[] = { 62, 70, 88 }, verde[] = { 111, 214, 138 }, ouro[] = { 255, 200, 60 };
	if (!_tem_link)
		return fim;
	// o troféu fica longe do "1 / 77", para não parecer que são as conquistas do jogo
	icone(fim - 27, 20, trofeu, 9, _tem_rede && _tem_conta ? ouro : apagado);
	icone(fim - 11, 21, rede, 7, _tem_rede ? verde : apagado);
	return fim - 27;
}

static void lista_desenhar(int w) {
	static char n[3][64]; // anterior, atual e seguinte
	char l[64];
	for (int i = _topo - 1; i <= _topo + LINHAS && i <= _nv; i++) {
		char *prox = n[(i + 3) % 3], *atual = n[(i + 2) % 3], *antes = n[(i + 1) % 3];
		prox[0] = 0;
		if (i >= 0 && i < _nv) {
			const Item *it = &_itens[_vis[i]];
			if (_na_raiz && it->pasta)
				nome_limpo(prox, it->nome);
			else
				nome_curto(prox, it->nome, 63);
		}
		int k = i - 1;
		if (k < _topo || k >= _topo + LINHAS)
			continue;
		const Item *it = &_itens[_vis[k]];
		int x = 17, y = LISTA_Y + (k - _topo) * PASSO, f = k == _sel ? NEGRITA : LISA;
		int igual = !strcasecmp(atual, prox) || (k && !strcasecmp(atual, antes));
		if (k == _sel)
			selecao(10, y, w);
		if (!_na_raiz || !it->pasta) { // na raiz quase tudo é pasta: o desenho só cansaria
			miudo(x, y + 4, it->pasta ? B_PASTA : B_DISCO, BRANCO);
			x += 13;
		}
		nome_caber(l, igual ? it->nome : atual, 10 + w - 6 - x, f);
		escrever(f, x, y + 4, l, k == _sel ? ESCURO : CLARO);
	}
}

static void tela_lista(void) {
	char l[64];
	for (;;) {
		uint16_t b = botoes();
		int passo = 0;
		if (b & PAD_UP)               passo = -1;
		if (b & PAD_DOWN)             passo = 1;
		if (b & (PAD_LEFT | PAD_L1))  passo = -LINHAS;
		if (b & (PAD_RIGHT | PAD_R1)) passo = LINHAS;
		if (passo && _nv) {
			_sel += passo;
			// só dá a volta apertando de novo, não segurando
			if (_sel < 0)
				_sel = passo == -1 && !_rep ? _nv - 1 : 0;
			if (_sel >= _nv)
				_sel = passo == 1 && !_rep ? 0 : _nv - 1;
		}
		if (_nv && (b & (PAD_L2 | PAD_R2))) { // letra anterior ou seguinte
			int d = b & PAD_R2 ? 1 : -1, c = inicial(_sel);
			while (_sel + d >= 0 && _sel + d < _nv && inicial(_sel) == c)
				_sel += d;
			if (d < 0) // para no primeiro item da letra
				while (_sel && inicial(_sel - 1) == inicial(_sel))
					_sel--;
			som_tocar(SOM_MOVER);
		}
		if (_sel < _topo)
			_topo = _sel;
		if (_sel >= _topo + LINHAS)
			_topo = _sel - LINHAS + 1;

		if (_sd_fora) {
			fundo_parar();
			_sd_fora = 0;
			tela_sem_cartao();
			continue;
		}
		if (_reler) {
			fundo_parar();
			carregando();
			lista_reler();
			continue;
		}
		if (_op.protetor && _parado > 60 * 120) {
			fundo_parar();
			tela_protetor();
			continue;
		}
		if (b & (PAD_CROSS | PAD_START)) {
			abrir(!(b & PAD_CROSS));
			continue;
		}
		if (b & PAD_TRIANGLE) {
			fundo_parar();
			tela_opcoes();
			continue;
		}
		if (b & PAD_SQUARE) {
			tela_busca();
			continue;
		}
		if ((b & PAD_CIRCLE) && (_busca[0] || !_na_raiz)) {
			som_tocar(SOM_VOLTAR);
			_aviso[0] = 0;
			if (_busca[0]) {
				_busca[0] = 0;
				lista_filtrar();
			} else {
				carregando();
				lista_voltar();
			}
			continue;
		}

		if ((b & PAD_SELECT) && _na_raiz) {
			_capas = !_capas;
		}
		int estreita = capas_na_lista() && _nv, w = estreita ? 196 : 290, x;
		sprintf(l, "%d / %d", _nv ? _sel + 1 : 0, _nv);
		x = cabecalho(_demo ? T("Demo") : _na_raiz ? T("Jogos") : T("Pasta"), _aviso[0] ? 0 : l) + 12;
		link_vigiar();
		int livre = link_desenhar(_aviso[0] ? 304 : 304 - largura_de(MIUDA, l) - 10);
		if (_aviso[0]) {
			static int mostrou;
			int cabe = largura_de(LISA, _aviso) <= livre - 8 - x;
			if (!cabe)
				rede_caber(l, _aviso, livre - 8 - x, LISA);
			texto_em(x, 19, cabe ? _aviso : l, AMARELO);
			if (++mostrou > 240 && !_aviso_erro) // 4 segundos, e a contagem de jogos volta; erro fica
				_aviso[0] = 0;
			if (!_aviso[0])
				mostrou = 0;
		} else if (_busca[0]) {
			sprintf(l, T("Busca: %s"), _busca);
			nome_caber(l, l, (livre < 240 ? livre - 8 : 232) - x, LISA);
			texto_em(x, 19, l, AMARELO);
		}
		barra_rolagem(estreita ? 210 : 306, _topo, _nv, LINHAS);
		if (estreita)
			previa_desenhar();
		if (!_nv)
			texto_meio(160, 112, _busca[0] ? T("Nada encontrado") : T("Nenhum jogo aqui"), CINZA);
		lista_desenhar(w);
		rodape(_busca[0] ? T(B_XIS " Abrir  " B_START " Jogar  " B_QUADRADO " Buscar  " B_BOLA " Limpar busca") :
			_na_raiz ? T(B_XIS " Abrir   " B_START " Jogar   " B_QUADRADO " Buscar   " B_TRIANGULO " Opções") :
			T(B_XIS " Abrir   " B_START " Jogar   " B_QUADRADO " Buscar   " B_BOLA " Voltar"));
		_fundo_pode = 1;
		quadro();
		_fundo_pode = 0;
	}
}

static int _partes_ruins;

static void controle_ligar(void) {
	if (!_controle_ligado)
		controle_iniciar();
	_controle_ligado = 1;
}

// Confere se o cartucho ainda responde depois de ligar cada parte.
static void conferir(const char *parte) {
	char l[40];
	if (_demo)
		return;
	uint8_t id = cart_id();
	sprintf(l, "  %s: ID %02X %s", parte, id, CART_ID_OK(id) ? "ok" : T("falhou"));
	etapa(l);
	if (!CART_ID_OK(id))
		_partes_ruins++;
}

int main(void) {
	char l[64];

	video_iniciar();
	TIMER_CTRL(1) = 0x0100; // conta linhas de vídeo
	// A ordem é a do menu original: CD, 0x27, dados do setor 2, 0x88 e só então o
	// id. Som, controle e medidores vêm depois do cartucho. A primeira tentativa
	// quase não espera; se o cartucho não estiver pronto, a segunda dá o tempo todo.
	etapa(T("1 Programa rodando"));
	int achou = 0;
	for (int vez = 0; vez < 3; vez++) {
		// atende, mas sem os dados do menu: está voltando de um jogo (IGR)
		int volta = vez && CART_ID_OK(_id);
		if (vez)
			etapa(volta ? T("  Voltando do jogo") : T("  Sem resposta, esperando mais"));
		VSync(vez && !volta ? 170 : 20);

		int cd = CdInit();
		etapa(cd ? "2 CD ok" : T("2 CD: erro"));

		if (volta)
			volta_do_jogo();
		else
			cart_modo_menu(1);
		etapa(T("3 Modo menu ligado"));

		int e = cart_info(&_info);
		achou = !e && !strncasecmp(_info.fpga, "DTY", 3);
		if (achou) {
			sprintf(l, "4 FPGA %s ARM %d.%d.%d", _info.fpga, _info.arm >> 4, _info.arm & 15, _info.arm_build);
			etapa(l);
			opcoes_ler(_info.opcoes);
			if (_info.arm > 0x26 && _info.fpga[3] >= '5' && _info.fpga[3] <= (cart_em_sequencia() ? '8' : '6')) {
				cart_cmd88(0);
				VSync(7);
			}
		} else {
			const uint8_t *f = _info.bruto;
			sprintf(l, "4 %s %02X%02X%02X%02X %02X%02X%02X%02X", e ? T("Erro de leitura") : T("Dados estranhos"),
				f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7]);
			etapa(l);
		}

		_id = cart_id();
		sprintf(l, T("5 ID do cartucho: %02X %s"), _id, CART_ID_OK(_id) ? "ok" : T("(esperado 0F ou 17)"));
		etapa(l);
		if (achou && CART_ID_OK(_id))
			break;
	}
	if (!CART_ID_OK(_id)) {
		uint8_t estado, id = cart_id_sem_irq(&estado);
		sprintf(l, T("  Sem IRQ: ID %02X estado %02X"), id, estado);
		etapa(l);
		_id = cart_id();
		sprintf(l, T("  De novo: ID %02X"), _id);
		etapa(l);
	}

	if (!achou && !CART_ID_OK(_id)) {
		controle_ligar();
		for (;;) {
			uint16_t b = botoes();
			etapas_desenhar();
			texto_em(17, 190, T("O cartucho não respondeu. Tire uma foto desta tela."), AMARELO);
			rodape(T(B_START " Demo   " B_QUADRADO " Seguir mesmo assim"));
			quadro();
			if (b & PAD_START) {
				_demo = 1;
				break;
			}
			if (b & PAD_SQUARE)
				break;
		}
	}

	som_iniciar();
	controle_ligar();
	DrawSyncCallback(gpu_terminou);
	gpu_identificar();
	conferir(T("Som, controle e vídeo"));
	if (!_demo && (_partes_ruins || !CART_ID_OK(_id))) // tempo para fotografar
		for (int i = 0; i < 600; i++) {
			etapas_desenhar();
			rodape(T("Tire uma foto desta tela"));
			quadro();
		}
	som_ligar(_op.som);
	video_ajustar();
	if (!_idioma_escolhido)
		tela_idioma();
	fundo_preparar(tarefa_da_lista);
	lista_raiz();
	tela_carregando();
	_t_lista_pronta = VSync(-1);
	tela_lista();
	return 0;
}
