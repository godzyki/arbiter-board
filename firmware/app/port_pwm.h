#ifndef PORT_PWM_H
#define PORT_PWM_H
#include <stdint.h>
#include <stdbool.h>

void port_pwm_init(void);                       /* таймер идёт, выводы в Hi-Z */
void port_pwm_set_us(uint16_t left_us, uint16_t right_us);
void port_pwm_output(bool enable);              /* true: импульсы на выводах, false: Hi-Z */
void port_pwm_feed(uint32_t now_ms);            /* свежая команда получена (вызывает основной цикл) */
void port_pwm_guard_poll(uint32_t now_ms);      /* из SysTick: нет свежей команды > PWM_GUARD_MS -> Hi-Z */
#endif
