// Formato da tabela e da conversa do agente do PS1 Link (agent/agent.h, GPL 3); ver agente.c.
#pragma once
#include <stdint.h>

// Iguais a TABLE_BYTES_PLUS e TABLE_BYTES_PLUS_SOUND em esp32/link_core.h e a residente/conquistas.ld
#ifdef SOM
#define AGENT_TABLE_BYTES 1272u
#else
#define AGENT_TABLE_BYTES 2152u
#endif
#define AGENT_POPUP_BYTES 0x278u  // o aviso ocupa o fim da tabela, só quando ela deixa

// The table is a run of entries, each a range of consecutive bytes to watch:
//   3 bytes  address of the first one (bits 0-20 in main RAM; bit 21 set = scratchpad, bits 0-9)
//   1 byte   bits 0-5 length - 1, bit 7 = report every byte even if unchanged
//   length   the value last reported for each byte
// A watched byte is known to the other side by its ordinal: how many watched bytes come before it.
#define ENTRY_SCRATCHPAD 0x00200000u
#define ENTRY_REPORT     0x80u
#define ENTRY_LENGTH     0x3Fu
#define RANGE_MAX        64u

// One exchange per frame. Up: seq, watched bytes (16 bit), then up to UP_RECORDS of {ordinal
// (16 bit), value}. COUNT_PARTIAL in the count says more bytes changed than fit: what the other
// side holds is then not yet the console's memory as of this frame. Down: 4-byte commands
// {op, address (24 bit)}.
#define UP_HEADER     3u
#define UP_RECORDS    12u
#define COUNT_PARTIAL 0x8000u
#define DOWN_MAX      16u
// Nosso: o relato não sai em todo quadro, que pesava demais (Crash Bandicoot perdia quadros no console). Sai a cada 2, se algo
// mudou, ou a cada 8. Os bits 12 a 14 da contagem dizem quantos quadros ele vale, menos um.
#define INTERVALO     2u
#define INTERVALO_MAX 8u
#define OP_RESET      2u     // forget every address
#define OP_RESYNC     3u     // report every value again
#define OP_RANGE      0x80u  // | (length - 1): watch that many bytes from the address
// A picture to show over the game for a while, one bit per pixel, rows of whole bytes, leftmost
// pixel in the top bit. It comes down as {OP_POPUP, bytes per row, rows, frames to stay / 8}, then
// its bytes three at a time, then {OP_POPUP_SHOW, bytes sent (16 bit)}: shown only if all arrived.
// With POPUP_ICON in the third byte of OP_POPUP an icon comes before the picture's bytes and is
// drawn over its left edge, one row down: sixteen colours of two bytes each, then 16 rows of 16
// pixels, four bits a pixel, the left one in the high bits. The picture has an even number of rows.
#define POPUP_ICON    0x80u
#define OP_POPUP      4u
#define OP_POPUP_DATA 5u
#define OP_POPUP_SHOW 6u
#define POPUP_RIGHT   0x80u  // nosso, junto do número de linhas: no canto direito, e não no meio
#define OP_SOUND      7u     // nosso: toca o som de conquista
#define POPUP_HEAD_ROWS 9u   // the rows from the top drawn in the heading's colour
#define LINK_COMMAND  0x2Au
#define LINK_DONE     0x47u

typedef struct {
    uint16_t count;       // watched bytes
    uint16_t used;        // bytes of table in use
    uint8_t  seq;         // 0x0C
    uint16_t at_entry;    // where the next scan starts: table offset of an entry,
    uint16_t at_ordinal;  // the ordinal of its first byte,
    uint8_t  at_byte;     // and the byte inside it
    uint8_t  popup[3];    // the picture, as OP_POPUP gave it: bytes per row, rows, frames to stay / 8
    uint16_t popup_frames;// frames it still has to stay: 0 = nothing on screen
    uint16_t popup_at;    // bytes of it received
    uint32_t popup_where; // where the last frame put it in the frame buffer (y << 16 | x), 0 = it did not
    uint32_t popup_other; // nosso: idem, o último lugar diferente desse (o outro dos dois quadros do jogo)
    uint16_t popup_offset;// the next row of it to send: where its bits start,
    uint8_t  popup_line;  // and which row it is
    uint8_t  passou;      // nosso: quadros desde o último relato que o cartão recebeu, até 8
    uint8_t  logo;        // nosso: 1 = há mais a mandar ou a receber: não espera algo mudar; 2 = nem o intervalo
    uint8_t  cedeu;       // nosso: a última troca não se completou: a próxima chamada passa em branco
    uint8_t  som;         // quadros que faltam do som, 0 = calado
} AgentState;
