#include "crsf.h"

uint8_t crsf_crc8(const uint8_t *d, size_t n)
{
    uint8_t c = 0;
    while (n--) {
        c ^= *d++;
        for (int i = 0; i < 8; i++)
            c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0xD5) : (uint8_t)(c << 1);
    }
    return c;
}

void crsf_init(crsf_parser_t *p)
{
    p->state = 0; p->len = 0; p->idx = 0; p->type = 0;
    p->payload = 0; p->payload_len = 0;
}

int crsf_feed(crsf_parser_t *p, uint8_t b)
{
    switch (p->state) {
    case 0:
        if (b == CRSF_SYNC) p->state = 1;
        break;
    case 1:
        if (b < 2 || b > CRSF_MAX_LEN) {
            p->state = (b == CRSF_SYNC) ? 1 : 0;
        } else {
            p->len = b; p->idx = 0; p->state = 2;
        }
        break;
    default:
        p->buf[p->idx++] = b;
        if (p->idx == p->len) {
            p->state = 0;
            if (crsf_crc8(p->buf, p->len - 1u) == p->buf[p->len - 1u]) {
                p->type = p->buf[0];
                p->payload = p->buf + 1;
                p->payload_len = (uint8_t)(p->len - 2u);
                return 1;
            }
        }
        break;
    }
    return 0;
}

void crsf_unpack_channels(const uint8_t pl[CRSF_RC_PAYLOAD_LEN], uint16_t ch[16])
{
    uint32_t acc = 0; int bits = 0, n = 0;
    for (int i = 0; i < (int)CRSF_RC_PAYLOAD_LEN; i++) {
        acc |= (uint32_t)pl[i] << bits; bits += 8;
        while (bits >= 11 && n < 16) { ch[n++] = (uint16_t)(acc & 0x7FF); acc >>= 11; bits -= 11; }
    }
}

size_t crsf_build_rc_frame(const uint16_t ch[16], uint8_t out[CRSF_RC_FRAME_LEN])
{
    uint32_t acc = 0; int bits = 0; int o = 3;
    out[0] = CRSF_SYNC; out[1] = 24; out[2] = CRSF_TYPE_RC_CHANNELS;
    for (int i = 0; i < 16; i++) {
        acc |= (uint32_t)(ch[i] & 0x7FF) << bits; bits += 11;
        while (bits >= 8) { out[o++] = (uint8_t)(acc & 0xFF); acc >>= 8; bits -= 8; }
    }
    out[25] = crsf_crc8(out + 2, 23);
    return CRSF_RC_FRAME_LEN;
}

int crsf_link_stats_lq(const uint8_t *pl, uint8_t n)
{
    return (n >= 3) ? (int)pl[2] : -1;   /* uplink LQ */
}
