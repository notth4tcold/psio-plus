// Conversa entre o menu e o ESP32, pelo cartão de memória com a firmware do PS1 Link (comando 0x2A).
// Este arquivo serve aos dois lados: o menu (C) e o ESP32 (C++).
//
// Pedido:   A0 seq op n dados[n] soma          cada um vai inteiro numa troca; o PS1 Link aceita até 96 bytes
// Resposta: A5 5A seq op n dados[n] soma       chega em pedaços, no meio de outras coisas
// "soma" deixa a soma de todos os bytes, desde o primeiro, igual a zero.
// As mensagens do programa de conquistas começam com até 0x84, por isso não se confundem com estas.
#pragma once
#include <stdint.h>

#define CV_PEDIDO     0xa0
#define CV_MARCA1     0xa5
#define CV_MARCA2     0x5a
#define CV_PEDIDO_MAX 96
#define CV_DADOS_MAX  120
#define CV_REDE_MAX   32
#define CV_SENHA_MAX  63
#define CV_VERSAO     3    // 2: entende relatos do agente que valem por mais de um quadro; 3: tabelas de 2152 e 1272
#define CV_JOGO_SOM   0x85 // igual, com a versão do agente que toca o som (e tem a tabela menor)
#define CV_JOGO       0x84 // vai começar um jogo com o nosso agente: hash[16], nome do executável (FRAME_GAME_PLUS no ESP32)

enum {
	CV_ESTADO = 1, // nada, ou onde mostrar o aviso de conquista (CV_AVISO_...) e se a luz da placa acende (0/1) -> versão (+ 0x80 = luz apagada), estado, sinal (dBm com sinal), ip[4], nome da rede
	CV_PROCURAR,   // -> começou (1); a lista sai por CV_REDES
	CV_REDES,      // a partir de qual -> pronta (0/1), total, primeira, e para cada: sinal, tem senha, n, nome[n]
	CV_REDE,       // nome: guarda para o CV_SENHA -> 1
	CV_SENHA,      // senha (vazia = rede aberta): conecta à rede do último CV_REDE -> 1 se aceitou
	CV_CONTA,      // -> estado da conta do RetroAchievements (CV_CONTA_...), nome
	CV_USUARIO,    // nome: guarda para o CV_ENTRAR -> 1
	CV_ENTRAR,     // senha da conta; o ESP32 a troca por uma chave e não a guarda -> 1 se aceitou
	CV_SAIR,       // esquece a conta -> 1
	CV_ESQUECER,   // esquece a rede do Wi-Fi -> 1; antes do Psio Plus Link 1.0.2, resposta vazia
};

enum { CV_CONTA_NENHUMA, CV_CONTA_ENTRANDO, CV_CONTA_LIGADA, CV_CONTA_RECUSADA, CV_CONTA_SEM_RESPOSTA };
enum { CV_AVISO_DIREITA, CV_AVISO_MEIO, CV_AVISO_NAO };

enum { CV_SEM_REDE, CV_CONECTANDO, CV_CONECTADO, CV_SENHA_ERRADA, CV_NAO_ACHOU, CV_FALHOU };

static inline uint8_t cv_soma(const uint8_t *p, int n) {
	uint8_t s = 0;
	while (n--)
		s += *p++;
	return (uint8_t) -s;
}
