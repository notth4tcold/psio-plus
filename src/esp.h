// Fala com o ESP32 ligado ao cartão de memória. Nada aqui espera: esp_passo() faz uma troca curta por quadro.
#pragma once
#include <stdint.h>
#include "conversa.h"

enum { ESP_ESPERANDO = -1, ESP_SEM_CARTAO = -2, ESP_CALADO = -3, ESP_PARADO = -4 };

void           esp_iniciar(void);
void           esp_pedir(int op, const void *dados, int n);
int            esp_passo(void);  // tamanho da resposta (0 ou mais) ou um dos valores acima
const uint8_t *esp_dados(void);
int            esp_vez(void);    // muda a cada pedido: quem divide a conversa percebe que outro pediu no meio

// Para o agente que fica na memória durante o jogo. Estas duas esperam.
int            esp_ponte(void);                                        // 0 ou 0x2000 (a entrada), < 0 = não há
int            esp_jogo_comeca(const uint8_t hash[16], const char *nome, int com_som); // 1 = entregue, e a fila ficou vazia
