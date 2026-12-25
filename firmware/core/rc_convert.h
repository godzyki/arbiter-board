/* Пересчёт значения канала (CRSF, 172..1811, центр 992) в мкс. Для SBUS тот же закон,
 * пока не проверены реальные границы HotRC на стенде. */
#ifndef RC_CONVERT_H
#define RC_CONVERT_H
#include <stdint.h>

static inline uint16_t rc_raw_to_us(uint16_t raw)
{
    int32_t us = ((int32_t)raw - 992) * 5 / 8 + 1500;
    if (us < 1000) us = 1000;
    if (us > 2000) us = 2000;
    return (uint16_t)us;
}
#endif
