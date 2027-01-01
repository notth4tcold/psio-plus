#pragma once
enum { SOM_MOVER, SOM_ABRIR, SOM_VOLTAR, SOM_ERRO, SOM_LOGO /* quatro notas seguidas */ };
void som_iniciar(void);
void som_ligar(int modo);
void som_tocar(int nota);
void som_quadro(void);
void som_parar(void);
