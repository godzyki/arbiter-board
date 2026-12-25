/* Защита выхода PWM: если арбитр не обновлял команду дольше timeout_ms, выход должен быть отключён (Hi-Z).
 * Аппаратный таймер сам этого не сделает, поэтому порт вызывает pwm_guard_ok() часто (например, из SysTick). */
#ifndef PWM_GUARD_H
#define PWM_GUARD_H
#include <stdint.h>

typedef struct { uint32_t last_ms; uint16_t timeout_ms; uint8_t fed; } pwm_guard_t;

void pwm_guard_init(pwm_guard_t *g, uint16_t timeout_ms);
void pwm_guard_feed(pwm_guard_t *g, uint32_t now_ms);   /* вызывает цикл арбитра при каждой новой команде */
int  pwm_guard_ok(const pwm_guard_t *g, uint32_t now_ms); /* 1 = выход разрешён */
#endif
