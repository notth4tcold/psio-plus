// Leitura direta do controle pela porta serial, para poder ligar a vibração
// (a rotina da BIOS não envia nada aos motores).
#pragma once
#include <stdint.h>

void        controle_iniciar(void);
void        controle_ler(void);          // uma vez por quadro
uint16_t    controle_botoes(void);       // 0 = apertado, como na BIOS
void        controle_vibrar(int quadros);
void        controle_soltar(void);       // desliga os motores já; antes de ficar sem ler o controle
void        controle_parar(void);        // antes de iniciar outro programa
const char *controle_nome(void);
int         controle_tem_motor(void);

// Conversa com um cartão de memória (porta 0 ou 1), entre uma leitura do controle e outra.
int         controle_cartao_abrir(int porta);                          // 0 = não dá agora
int         controle_cartao_byte(uint8_t tx, uint8_t *rx, int ultimo); // 0 = ok; "ultimo" não espera confirmação
void        controle_cartao_fechar(void);
