// Protocolo do cartucho PSIO, reconstruído a partir do menu 2.6.28.
//
// Este arquivo NÃO contém, de propósito, os comandos que apagam ou gravam
// firmware (0x50 a 0x58). Não os acrescente aqui. A única gravação é a das
// opções (0x24, a mesma do menu original), só com confirmação na tela.
#pragma once
#include <stdint.h>

// 0x0F até o firmware 2.7 (menu 2.6.28); 0x17 no 2.8 (menu 2.7.19)
#define CART_ID_OK(id) ((id) == 0x0f || (id) == 0x17)
#define ARM_NOVO     0x28  // daqui em diante o arquivo sai em setores seguidos
#define ID_RAIZ      0xffff
#define TAM_SETOR    2048
#define MAX_ITENS    1100  // 1000 jogos, os CAPASnn.DAT e sobras
#define TAM_NOME     64
#define TAM_OPCOES   0x2f  // o que o menu original lê de volta

typedef struct {
	char     nome[TAM_NOME + 1];
	uint8_t  pasta;
	uint16_t id;            // posição na lista do cartucho, usada em cart_selecionar
} Item;

typedef struct {
	char     fpga[5];       // "DTY6", por exemplo
	uint8_t  bruto[8];      // começo do setor, para diagnóstico
	uint8_t  arm;           // 0x27 = 2.7
	uint8_t  arm_build;     // 14 em "2.7.14"
	uint8_t  modo;          // 2 = USB
	char     serial[17];
	uint8_t  data[3];   // BCD, mostrada junto do FPGA no menu original
	uint32_t crc_fastboot, crc_loader;
	uint8_t  opcoes[TAM_OPCOES]; // configurações salvas no cartucho; "PSX" no início
} CartInfo;

int     cart_ler_setor(int lba, void *buf);
int     cart_ler_setores(int lba, int n, void *buf);

void    cart_modo_menu(uint8_t ligado); // 0x27
void    cart_cmd21(uint8_t v);
void    cart_cmd88(uint8_t v);
uint8_t cart_id(void);                  // 0x26
uint8_t cart_id_sem_irq(uint8_t *estado);   // diagnóstico
uint8_t cart_tipo_fs(void);             // 0x28
void    cart_disco(uint8_t n);          // 0x40
void    cart_selecionar(uint16_t id);   // 0x21(2) + 0x20
void    cart_caminho(const char *nome); // 0x31
void    cart_regiao(const char *sce);   // 0x25
void    cart_cmd33(uint8_t v);
void    cart_cmd86(uint8_t v);
void    cart_midboot(uint8_t sem_fastboot, uint8_t audio); // 0x90 0x83 0x94 0x84
void    cart_preparar_abertura(const char *sce); // só no 2.8: 0x25 0x33 0x27 0x86, esperando cada resposta
void    cart_tela_ps1(void);            // 0x84 0x21(1): a BIOS abre sem o PSIO
void    cart_cmd84(void);
void    cart_disco_abrir(uint8_t n);    // 0x21(2) + 0x40
void    cart_cmd91(void);

int     cart_ver_setor(int lba, uint8_t *b, int n);     // começo do setor, para diagnóstico
int     cart_info(CartInfo *info);
int     cart_listar(Item *itens, int max);              // quantidade, ou < 0
int     cart_conferir(const Item *itens, int n);        // 0 = o cartucho está nesta pasta
// bytes, 0 = não existe, < 0 = erro; "buf" precisa caber "max" arredondado para setores inteiros
int     cart_ler_arquivo(const char *nome, void *buf, int max);
extern uint32_t cart_t_comandos, cart_t_leituras;       // linhas de vídeo, diagnóstico
int     cart_em_sequencia(void);                        // 1 = firmware 2.8 ou mais novo
int     cart_arquivo_junto(const char *nome, void *buf, int max); // 2.8: como cart_ler_arquivo; usa o setor antes de "buf"
int     cart_arquivo_inteiro(void *buf, int tam);       // só com cart_em_sequencia(); 0 = certo
int     cart_arquivo_abrir(const char *nome);           // tamanho, ou < 0
int     cart_arquivo_parte(void *buf, int falta);       // bytes lidos, ou < 0
void    cart_salvar(const uint8_t *bloco);              // 256 bytes, 0x24
