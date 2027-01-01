// CD com os mesmos acessos da biblioteca usada pelo menu original (ver cd.c).
#pragma once
#include <stdint.h>

#define CD_NOP       1
#define CD_SETLOC    2
#define CD_TAMPA     0x10 // bit do estado: tampa aberta ou SD retirado

int     CdInit(void);                                          // 1 = certo
int     CdReset(void);
int     CdSync(int modo, uint8_t *resp);
int     CdControl(uint8_t cmd, const void *param, uint8_t *resp); // 1 = certo; resp: 8 bytes
int     cd_ler(int lba, int n, void *buf);                     // 0 = certo
int     cd_arquivo(const char *nome, int *lba);                // tamanho, ou -1; só na raiz
void    cd_iniciar(int lba, int n, void *buf);                 // leitura em segundo plano
int     cd_andamento(void);                                    // faltam; 0 = pronto; -1 = erro
void    cd_parar(void);
