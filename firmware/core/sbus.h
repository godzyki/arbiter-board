/* SBUS: кадр 25 байт (0x0F, 22 байта каналов, флаги, конец). Инверсию уровня делает UART (RXINV). */
#ifndef SBUS_H
#define SBUS_H
#include <stdint.h>

#define SBUS_FLAG_FRAME_LOST 0x04u
#define SBUS_FLAG_FAILSAFE   0x08u

typedef struct { uint8_t buf[25]; uint8_t n; } sbus_parser_t;

void sbus_init(sbus_parser_t *p);
/* 1, когда в p->buf лежит валидный кадр. */
int  sbus_feed(sbus_parser_t *p, uint8_t byte);
void sbus_unpack_channels(const uint8_t frame[25], uint16_t ch[16]);
static inline uint8_t sbus_flags(const uint8_t frame[25]) { return frame[23]; }
#endif
