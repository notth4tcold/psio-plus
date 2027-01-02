// Agente do PS1 Link (https://github.com/hudsonbrendon/ps1-link, agent/agent.c, GPL 3), de Hudson Brendon,
// adaptado para viver junto do nosso programa residente: conta ao ESP32, pelo cartão de memória, o que mudou
// na memória que as conquistas olham, e desenha o aviso de conquista. Mudou: quem o chama é res_quadro(),
// que também cuida do IGR; o estado são variáveis comuns; a tabela é menor e sem gancho próprio, porque
// quem instala é o menu. Os comentários em inglês são do original.
#include "agente.h"

// The game's interrupts come first. All of this runs with interrupts off, about two milliseconds of
// it talking to the card, and a game that is loading counts on hearing of things in the order they
// happen. Seen on the console: Castlevania: Symphony of the Night never left its loading rooms. It
// sends each sector of a sound bank to the sound chip and, when the next sector arrives, wants that
// transfer already known to be over; held back together, the two interrupts are served disc first,
// the game calls it a DMA error, starts the disc again and tries for ever.
// So an exchange is not begun while any interrupt the game has enabled is waiting, and one in
// progress is dropped between bytes the moment one arrives (the card takes nothing from an exchange
// that is not clocked to its end, and the same report goes again next frame). Any but two: the
// vertical blank, which is what brought us here, and the controller port's, which is our own bytes
// being acknowledged.
// Nosso: os relógios (bits 4 a 6) também não interrompem uma troca já começada. O do Crash Bandicoot avisa a cada 1 ms, e
// nenhuma troca chegava ao fim. Um aviso espera guardado, dois não: com relógio ligado a troca é curta (CURTA), abaixo de 1 ms.
#define OTHERS 0x077Eu                   // every interrupt but the vertical blank (bit 0) and the controller port (bit 7)
#define RELOGIOS 0x0070u
#define YIELD (I_STAT & I_MASK & (OTHERS & ~RELOGIOS))
#define CURTA 12u                        // bytes para cada lado: 3 mudanças, 3 ordens
#include "sio.h"

extern uint8_t res_tabela[];
#define TABLE res_tabela
#define POPUP (res_tabela + AGENT_TABLE_BYTES - AGENT_POPUP_BYTES)
extern uint32_t res_porta;
static AgentState _agente;

#define GP0      (*(volatile uint32_t *)0x1F801810)
#define GP1      (*(volatile uint32_t *)0x1F801814)   // read: the GPU's status
#define D2_CHCR  (*(volatile uint32_t *)0x1F8010A8)   // the DMA channel games send their display lists on

#define STAT_WIDE     0x00040000u   // 512 or 640 pixels across (unless STAT_368)
#define STAT_368      0x00010000u
#define STAT_480      0x00080000u   // 480 lines, when interlaced
#define STAT_INTERLACE 0x00400000u
#define STAT_24BIT    0x00200000u   // a movie is on screen
#define STAT_IDLE     0x04000000u   // between commands
#define STAT_READING  0x08000000u   // the game is reading the frame buffer back
#define STAT_EMPTY    0x10000000u   // room for a burst of words

#define PAPER 0x2862u               // 15-bit colours, red in the low bits: navy,
#define GOLD  0x1F5Fu               // the heading,
#define WHITE 0x7FFFu               // the achievement's name

// Two pixels on their way to the frame buffer, which takes them two to a word; where the screen's
// pixels are half as wide each one goes twice.
static void send(uint32_t word) {
    // The GPU takes sixteen words at a go: wait for it to be through the last ones.
    for (int turns = 1000; turns && !(GP1 & STAT_EMPTY); turns--) {}
    GP0 = word;
}

static void pair(unsigned wide, uint32_t left, uint32_t right) {
    if (wide) {
        send(left | (left << 16));
        send(right | (right << 16));
    } else {
        send(left | (right << 16));
    }
}

// The picture of an unlocked achievement, kept over the game while it lasts. It goes into the
// buffer the game has just finished drawing (the one about to be shown), near the top and centred,
// and only when the GPU is doing nothing: a frame in which the game is still sending its display
// list, reading the frame buffer or playing a movie goes without.
// All of this runs with interrupts off, and a game reading its disc cannot wait long for them:
// sending the whole picture took milliseconds and a game froze. So each frame the GPU copies the
// picture from where the frame before left it (the buffer on screen now, which the game leaves
// alone) and only two of its rows are sent, going round and round: it unrolls over nine frames
// and whatever gets damaged is repainted within nine more.
// ponytail: a game with a single buffer that it redraws every frame shows only those two rows at
// a time; send more of them per frame for such games if they matter.
// ponytail: games that draw with the mask test on can keep the picture off some pixels; rare.
static void popup(AgentState *state) {
    unsigned frames = state->popup_frames;
    if (!frames) return;
    state->popup_frames = (uint16_t)(frames - 1);
    uint32_t stat = GP1;
    if ((stat & (STAT_IDLE | STAT_READING | STAT_24BIT)) != STAT_IDLE || (D2_CHCR & 0x01000000u)) return;
    GP1 = 0x10000003;                   // where the game draws: top left,
    uint32_t corner = GP0;
    GP1 = 0x10000004;                   // and bottom right
    uint32_t far = GP0;
    unsigned left = corner & 0x3FF, top = (corner >> 10) & 0x1FF;
    unsigned width = (far & 0x3FF) + 1 - left, height = ((far >> 10) & 0x1FF) + 1 - top;
    unsigned wide = (stat & STAT_WIDE) && !(stat & STAT_368);                       // pixels half as wide: each one twice
    unsigned tall = (stat & (STAT_480 | STAT_INTERLACE)) == (STAT_480 | STAT_INTERLACE);   // and half as high
    unsigned across = state->popup[0], rows = state->popup[1] & ~POPUP_RIGHT;
    unsigned w = across << (3 + wide), h = rows << tall;
    // Not a screen we know, or one too small (the subtractions wrap around then).
    if (width - w - 16 > 1024 || height - h - 32 > 512) return;
    uint32_t where = ((top + (12u << tall)) << 16) | (left + ((state->popup[1] & POPUP_RIGHT) ? width - w - 16 : (width - w) >> 1)), size = (h << 16) | w;
    // (After a change of screen mode this copies a frame of the wrong shape; the rows repaint it.)
    // Nosso: a cópia vem sempre do outro quadro, o que está na tela, mesmo que este seja visto duas vezes ou pulado: um jogo
    // de 30 quadros por segundo só mostrava as duas linhas. As linhas só avançam quando o quadro muda.
    unsigned line = state->popup_line, offset = state->popup_offset;
    uint32_t other = state->popup_other;
    if (where != state->popup_where) {
        state->popup_other = other = state->popup_where;
        state->popup_where = where;
        goto avanca;
    }
    if (!other) {
avanca:
        line += 2;
        offset += across << 1;
        if (line >= rows) line = offset = 0;
        state->popup_line = (uint8_t)line;
        state->popup_offset = (uint16_t)offset;
    }
    if (other) {
        GP0 = 0x80000000;               // copy inside the frame buffer: from, to, how big
        GP0 = other;
        GP0 = where;
        GP0 = size;
    }
    // Two rows of it (an even number of rows, so the pair never wraps), from the bytes sent down:
    // the icon's colours and pixels first when there is one, then the rows of one bit per pixel.
    const uint8_t *icon = (state->popup[2] & POPUP_ICON) ? POPUP : 0;
    GP0 = 0xA0000000;                   // copy to the frame buffer: where, how big, then the pixels
    GP0 = where + ((line << tall) << 16);
    GP0 = (0x20000u << tall) | w;
    for (unsigned pass = 0; pass < 2; pass++) {
        const uint8_t *row = POPUP + (icon ? 32 + 128 : 0) + offset;
        uint32_t ink = line < POPUP_HEAD_ROWS ? GOLD : WHITE;
        for (unsigned again = 0; again <= tall; again++)
            for (unsigned at = 0; at < across; at++) {
                if (icon && line - 1 < 16 && at < 2) {             // the icon: 16 pixels from the left, a row down
                    const uint8_t *from = icon + 32 + ((line - 1) << 3) + (at << 2);
                    for (unsigned k = 0; k < 4; k++) {
                        const uint8_t *first = icon + ((from[k] >> 3) & 0x1E), *second = icon + ((from[k] << 1) & 0x1E);
                        pair(wide, first[0] | (first[1] << 8), second[0] | (second[1] << 8));
                    }
                } else {
                    for (unsigned bits = row[at], mask = 0x80; mask; mask >>= 2)
                        pair(wide, (bits & mask) ? ink : PAPER, (bits & (mask >> 1)) ? ink : PAPER);
                }
            }
        offset += across;
        line++;
    }
}

#ifdef SOM
/* Som da conquista (nosso), só na versão que o menu instala com a opção ligada: ocupa o lugar de parte da tabela.
    Toca até oito notas, que o menu escreve em res_som, numa voz do SPU que esteja calada e depois devolve os ajustes dela. A onda é
   um bloco só, de 16 bytes, em 0x1000 da memória de som: as bibliotecas da Sony guardam ali um bloco de silêncio, que volta
   no fim. Um jogo com programa de som próprio pode ter outra coisa ali; nesse caso 16 bytes dela se perdem. */
#define SPU         ((volatile uint16_t *)0x1F801C00)   // 8 registros por voz; os gerais começam em 0xC0
#define SPU_LIGA    0xC4
#define SPU_SOLTA   0xC6
#define SPU_ONDE    0xD3
#define SPU_FILA    0xD4
#define SPU_CTRL    0xD5
#define SPU_ESTADO  0xD7
#define D4_CHCR     (*(volatile uint32_t *)0x1F8010C8)
#define BLOCO       (0x1000 >> 3)
#define SOM_QUADROS 120     // duração; uma nota a cada 8 quadros, de 120 a 64
#define SOM_ESPERA  180     // até chegar em SOM_QUADROS, espera uma voz calada

extern uint16_t res_som[];
#define ONDA   res_som
#define AJUSTE (res_som + 8)
#define NOTAS  (res_som + 14)

static uint16_t _voz[8];    // como o jogo tinha deixado a voz
static uint8_t  _qual;

// Um quadro do som. Devolve quantos faltam.
__attribute__((noinline)) static int som(int n) {
    volatile uint16_t *spu = SPU;
    int comeca = n > SOM_QUADROS, qual = comeca ? 23 : _qual;
    if (comeca)
        while (spu[qual * 8 + 6])
            if (--qual < 0) return n - 1 == SOM_QUADROS ? 0 : n - 1;
    volatile uint16_t *r = spu + qual * 8;
    int perdeu = !comeca && r[3] != BLOCO;           // o jogo quis a voz: é dele
    if (comeca || perdeu || n == 1) {
        uint16_t ctrl = spu[SPU_CTRL], onde = spu[SPU_ONDE];
        if ((ctrl & 0x30) || (D4_CHCR & 0x01000000u))                       // o jogo está enviando sons
            return comeca ? n - 1 == SOM_QUADROS ? 0 : n - 1 : n;
        spu[SPU_ONDE] = BLOCO;
        for (int i = 0; i < 8; i++) spu[SPU_FILA] = comeca ? ONDA[i] : 0x0707;
        spu[SPU_CTRL] = ctrl | 0x10;
        for (int t = 0; t < 30 || ((spu[SPU_ESTADO] & 0x400) && t < 300); t++) {}
        spu[SPU_CTRL] = ctrl;
        spu[SPU_ONDE] = onde;
        if (perdeu) return 0;
        if (!comeca) spu[SPU_SOLTA + (qual >> 4)] = 1 << (qual & 15);       // já está calada
        for (int i = 0; i < 8; i++) {
            if (comeca) _voz[i] = r[i];
            if (!comeca) r[i] = _voz[i];
            else if (i < 6) r[i] = AJUSTE[i];
        }
        if (!comeca) return 0;
        _qual = (uint8_t)qual;
        n = SOM_QUADROS;
    }
    uint16_t nota;
    if (!(n & 7) && n >= SOM_QUADROS - 56 && (nota = NOTAS[15 - (n >> 3)])) {
        r[2] = nota;
        spu[SPU_LIGA + (qual >> 4)] = 1 << (qual & 15);
    }
    return n - 1;
}

#endif

// trocar = 0: só o aviso na tela; o controle acabou de usar a porta.
static void agente_quadro(int trocar) {
    AgentState *state = &_agente;
    unsigned cabem = UP_RECORDS, desce = DOWN_MAX;
    if (I_MASK & RELOGIOS) {
        cabem = (CURTA - UP_HEADER) / 3;
        desce = CURTA;
    }
    if (state->passou < INTERVALO_MAX) state->passou++;
    popup(state);
#ifdef SOM
    if (state->som) state->som = (uint8_t)som(state->som);
#endif
    if (!trocar || (state->passou < INTERVALO && state->logo < 2)) return;
    uint16_t before = JOY_CTRL, before_mode = JOY_MODE, before_baud = JOY_BAUD;
    // Skip when the game is mid pad/card transfer, or when a SIO interrupt is already pending: the
    // BIOS pad driver finished a byte and has not run its handler yet, and clearing that interrupt
    // below would make the game's controller read hang forever.
    if ((before & CTRL_SELECT) || (I_STAT & 0x80u)) return;
    if (I_STAT & I_MASK & OTHERS) goto cedeu;

    // What changed since the last report, starting at the byte where the previous scan stopped and
    // going once around the table.
    uint8_t up[UP_HEADER + 3 * UP_RECORDS], down[DOWN_MAX];
    uint16_t shadow[UP_RECORDS], reported[UP_RECORDS];   // table offsets: values to keep, flags to clear
    unsigned count = state->count, used = state->used, records = 0, flags = 0, left = count;
    unsigned entry = state->at_entry, ordinal = state->at_ordinal, byte = state->at_byte;
    while (left && records < cabem) {
        uint8_t *header = TABLE + entry;
        unsigned length = (header[3] & ENTRY_LENGTH) + 1;
        uint32_t address = header[0] | (header[1] << 8) | ((uint32_t)header[2] << 16);
        const volatile uint8_t *memory = (address & ENTRY_SCRATCHPAD)
            ? (const volatile uint8_t *)(0x1F800000u | (address & 0x3FF))
            : (const volatile uint8_t *)(0x80000000u | (address & 0x1FFFFF));
        for (; byte < length && left && records < cabem; byte++, left--) {
            uint8_t value = memory[byte];
            if ((header[3] & ENTRY_REPORT) || value != header[4 + byte]) {
                uint8_t *record = &up[UP_HEADER + 3 * records];
                record[0] = (uint8_t)(ordinal + byte);
                record[1] = (uint8_t)((ordinal + byte) >> 8);
                record[2] = value;
                shadow[records++] = (uint16_t)(entry + 4 + byte);
            }
        }
        if (byte < length) break;          // no room for more, or back where the scan began
        if (header[3] & ENTRY_REPORT) reported[flags++] = (uint16_t)(entry + 3);
        ordinal += length;
        entry += 4 + length;
        byte = 0;
        if (entry >= used) entry = ordinal = 0;
    }
    if (!records && !state->logo && state->passou < INTERVALO_MAX) return;   // nada mudou
    unsigned up_length = UP_HEADER + 3 * records;
    up[0] = state->seq;
    up[1] = (uint8_t)count;
    up[2] = (uint8_t)(count >> 8) | (uint8_t)((state->passou - 1) << 4) | (left ? COUNT_PARTIAL >> 8 : 0);   // stopped early: more to report

    uint16_t control = CTRL_TX_ENABLE | CTRL_SELECT | CTRL_ACK_IRQ | res_porta;
    JOY_MODE = 0x000D;                   // 8 bits, no parity: what every pad and card uses
    JOY_BAUD = 0x0088;                   // 250 kHz
    JOY_CTRL = control | CTRL_ACKNOWLEDGE;
    for (int drain = 8; drain && (JOY_STAT & STAT_RX_READY); drain--) (void)JOY_DATA;
    for (volatile int settle = SELECT_SETTLE; settle; settle--) {}

    // O cabeçalho, o conteúdo e o fim numa volta só: economiza espaço. at: -5 a -1 é o cabeçalho.
    int ok = 0, down_length = 0, length = 0;
    for (int at = -5; ; at++) {
        unsigned out = at == -5 ? 0x81 : at == -4 ? LINK_COMMAND : at == -3 ? desce : at == -2 ? up_length
                     : at >= 0 && at < (int)up_length ? up[at] : 0;
        int in = exchange((uint8_t)out, control, at >= 0 && at == length);
        if (in < 0) break;
        if (at == -1) {
            down_length = length = in;
            if (in > (int)DOWN_MAX) break;
            if (length < (int)up_length) length = (int)up_length;
        }
        if (at < 0) continue;
        if (at == length) {
            ok = in == (int)LINK_DONE;
            break;
        }
        if (at < down_length) down[at] = (uint8_t)in;
    }

    JOY_CTRL = 0;                        // release the port
    JOY_CTRL = before;
    JOY_MODE = before_mode;              // leave the bus exactly as the game's pad driver set it
    JOY_BAUD = before_baud;
    I_STAT = ~0x80u;                     // ack only our own SIO interrupts (we skipped if one was pending)

    if (!ok) {
cedeu:
        state->cedeu = 1;
        return;
    }
    state->seq = (state->seq + 1) & 0x7F;
    state->passou = 0;
    state->logo = left ? 2 : down_length != 0;
    state->at_entry = (uint16_t)entry;
    state->at_ordinal = (uint16_t)ordinal;
    state->at_byte = (uint8_t)byte;
    for (unsigned at = 0; at < records; at++) TABLE[shadow[at]] = up[UP_HEADER + 3 * at + 2];
    for (unsigned at = 0; at < flags; at++) TABLE[reported[at]] &= (uint8_t)~ENTRY_REPORT;
    for (int at = 0; at + 4 <= down_length; at += 4) {
        unsigned op = down[at];
        if (op & OP_RANGE) {
            unsigned length = (op & ENTRY_LENGTH) + 1;
            if (used + 4 + length <= AGENT_TABLE_BYTES) {
                uint8_t *header = TABLE + used;
                header[0] = down[at + 1];
                header[1] = down[at + 2];
                header[2] = down[at + 3] & 0x3F;
                header[3] = (uint8_t)(ENTRY_REPORT | (length - 1));
                used += 4 + length;
                count += length;
            }
            continue;
        }
        // A picture: its three bytes go to its description or, for data, to where the last ones ended.
        uint8_t *into = 0;
        if (op == OP_POPUP) {                    // a new one: whatever is on screen goes
            state->popup_frames = state->popup_at = 0;
            state->popup_offset = 0;
            state->popup_line = 0;
            into = state->popup;
        } else if (op == OP_POPUP_DATA) {
            unsigned to = state->popup_at;
            state->popup_at = (uint16_t)(to + 3);
            if (to + 3 > AGENT_POPUP_BYTES) continue;
            into = POPUP + to;
        } else if (op == OP_POPUP_SHOW) {        // only when every byte of it arrived
            if (state->popup_at == (down[at + 1] | ((unsigned)down[at + 2] << 8)))
                state->popup_frames = (uint16_t)((state->popup[2] & ~POPUP_ICON) << 3);
            continue;
        }
        if (into) {
            for (int k = 0; k < 3; k++) into[k] = down[at + 1 + k];
            continue;
        }
#ifdef SOM
        if (op == OP_SOUND) {
            if (!state->som) state->som = SOM_ESPERA;
            continue;
        }
#endif
        if (op == OP_RESET) {
            count = used = 0;
        } else if (op == OP_RESYNC) {
            for (unsigned at_entry = 0; at_entry < used; at_entry += 4 + (TABLE[at_entry + 3] & ENTRY_LENGTH) + 1)
                TABLE[at_entry + 3] |= ENTRY_REPORT;
        } else {
            continue;
        }
        // Both start a fresh pass: a flag means "report all of this entry", which a scan resumed
        // in the middle of one would cut short.
        state->at_entry = state->at_ordinal = 0;
        state->at_byte = 0;
    }
    state->count = (uint16_t)count;
    state->used = (uint16_t)used;
}

int res_vigiar(void);
extern uint32_t res_igr;

// Uma vez por quadro, chamado por entrada.S.
void res_quadro(void) {
    // Nosso: quem cede a vez a outro aviso é chamado de novo no mesmo quadro, se o jogo atende um aviso de cada vez. Sem isto
    // eram 12 tentativas por quadro, e o jogo caía para menos da metade da velocidade.
    if (_agente.cedeu) {
        _agente.cedeu = 0;
        return;
    }
    agente_quadro(!(res_igr && res_vigiar()));
}
