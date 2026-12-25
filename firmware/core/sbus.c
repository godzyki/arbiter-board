#include "sbus.h"
#include <string.h>

void sbus_init(sbus_parser_t *p) { p->n = 0; }

static int end_ok(uint8_t e) { return e == 0x00 || (e & 0x0F) == 0x04; }

int sbus_feed(sbus_parser_t *p, uint8_t b)
{
    if (p->n == 0) {
        if (b != 0x0F) return 0;
        p->buf[p->n++] = b;
        return 0;
    }
    p->buf[p->n++] = b;
    if (p->n < 25) return 0;
    if (end_ok(p->buf[24])) { p->n = 0; return 1; }
    /* рассинхронизация: ищем следующий 0x0F внутри буфера */
    uint8_t i;
    for (i = 1; i < 25; i++) if (p->buf[i] == 0x0F) break;
    if (i < 25) { memmove(p->buf, p->buf + i, (size_t)(25 - i)); p->n = (uint8_t)(25 - i); }
    else p->n = 0;
    return 0;
}

void sbus_unpack_channels(const uint8_t f[25], uint16_t ch[16])
{
    uint32_t acc = 0; int bits = 0, n = 0;
    for (int i = 1; i <= 22; i++) {
        acc |= (uint32_t)f[i] << bits; bits += 8;
        while (bits >= 11 && n < 16) { ch[n++] = (uint16_t)(acc & 0x7FF); acc >>= 11; bits -= 11; }
    }
}
