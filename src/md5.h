// MD5 (RFC 1321): o RetroAchievements identifica cada jogo por ele.
#pragma once
#include <stdint.h>

typedef struct { uint32_t h[4], total; uint8_t resto[64]; } Md5;

void md5_iniciar(Md5 *m);
void md5_somar(Md5 *m, const void *dados, uint32_t n);
void md5_fechar(Md5 *m, uint8_t saida[16]);
