// Uma tarefa em segundo plano, com pilha própria. Ela só anda dentro de
// fundo_passo() e devolve a vez em fundo_ceder(), que as esperas do CD e do
// cartucho chamam o tempo todo; assim ninguém fica parado esperando o cartão.
#pragma once

void fundo_preparar(void (*tarefa)(void));
void fundo_passo(void);     // começa a tarefa, ou continua até o próximo ceder
int  fundo_ativo(void);     // há uma tarefa pela metade
void fundo_parar(void);     // pede para desistir e espera; depois disto o CD está livre
int  fundo_dentro(void);    // quem pergunta é a tarefa
int  fundo_ceder(void);     // fora da tarefa não faz nada; 1 = desista logo
int  fundo_cancelado(void);
