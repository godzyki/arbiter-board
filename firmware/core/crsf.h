/* CRSF: разбор потока байт и кадров RC_CHANNELS / LINK_STATISTICS. Без зависимостей от HAL. */
#ifndef CRSF_H
#define CRSF_H
#include <stdint.h>
#include <stddef.h>

#define CRSF_SYNC            0xC8u
#define CRSF_TYPE_LINK_STATS 0x14u
#define CRSF_TYPE_RC_CHANNELS 0x16u
#define CRSF_RC_PAYLOAD_LEN  22u
#define CRSF_RC_FRAME_LEN    26u
#define CRSF_MAX_LEN         62u   /* поле длины: тип + данные + CRC */

typedef struct {
    uint8_t state;                       /* 0 sync, 1 len, 2 data */
    uint8_t len;
    uint8_t idx;
    uint8_t buf[CRSF_MAX_LEN + 2];
    uint8_t type;                        /* тип последнего валидного кадра */
    const uint8_t *payload;              /* указывает в buf, действителен до следующего crsf_feed */
    uint8_t payload_len;
} crsf_parser_t;

void    crsf_init(crsf_parser_t *p);
/* Возвращает 1, когда завершён кадр с верным CRC. */
int     crsf_feed(crsf_parser_t *p, uint8_t byte);
uint8_t crsf_crc8(const uint8_t *data, size_t len);                 /* poly 0xD5 */
void    crsf_unpack_channels(const uint8_t payload[CRSF_RC_PAYLOAD_LEN], uint16_t ch[16]);
/* Для тестов и для Pi-стороны: собрать кадр RC_CHANNELS (26 байт). */
size_t  crsf_build_rc_frame(const uint16_t ch[16], uint8_t out[CRSF_RC_FRAME_LEN]);
/* Uplink LQ (%) из кадра LINK_STATISTICS, либо -1 если кадр короткий. */
int     crsf_link_stats_lq(const uint8_t *payload, uint8_t payload_len);
#endif
