#pragma once
#include <stdint.h>

enum { SOM_MOVER, SOM_ABRIR, SOM_VOLTAR, SOM_ERRO, SOM_LOGO /* quatro notas seguidas */ };
void som_iniciar(void);
void som_ligar(int modo);
void som_tocar(int nota);

// Som de conquista: a tabela que o residente toca durante o jogo (onda[8], ajuste da voz[6], notas[8]).
#define SOM_TABELA 22
void som_conquista(uint16_t *t, int qual, int volume);
void som_ouvir(int qual, int volume); // toca no menu; qual < 0 cala
void som_quadro(void);
void som_parar(void);
