/* Привязка к плате: пины и расклад каналов. Распиновка: docs/pinout.md. */
#ifndef BOARD_H
#define BOARD_H
#include "stm32g4xx_hal.h"

/* --- UART входы (только RX). TX-пины зарезервированы и не настраиваются --- */
/* main (Pi):    USART1, PA10 RX (AF7), CRSF 420000 8N1 */
/* sub1 (ELRS):  USART2, PA3  RX (AF7), CRSF 420000 8N1 */
/* sub2 (HotRC): USART3, PB11 RX (AF7), SBUS 100000 8E2, RXINV */

/* --- PWM: TIM3, PA6 = CH1 (левый борт), PA7 = CH2 (правый борт), AF2 --- */
#define PWM_PRESCALER     169u      /* 170 МГц / 170 = 1 МГц, тик 1 мкс */
#define PWM_PERIOD_TICKS  20000u    /* 50 Гц */
#define PWM_GUARD_MS      100u      /* нет новой команды дольше этого: выходы в Hi-Z */

/* --- Светодиоды: GPIOE pins 2..6 --- */
#define LED_PORT          GPIOE
#define LED_ACTIVE_HIGH   1
#define LED_PIN_MAIN      GPIO_PIN_2
#define LED_PIN_SUB1      GPIO_PIN_3
#define LED_PIN_SUB2      GPIO_PIN_4
#define LED_PIN_STOP      GPIO_PIN_5
#define LED_PIN_DEBUG     GPIO_PIN_6

/* --- Расклад каналов (индекс с нуля). Определяет разработчик, значения по умолчанию --- */
#define MAIN_CH_LEFT      0u
#define MAIN_CH_RIGHT     1u
#define MAIN_CH_REQUEST   4u        /* запрос управления */
#define MAIN_CH_COUNTER   15u       /* счётчик живости Pi */
#define SUB1_CH_LEFT      0u
#define SUB1_CH_RIGHT     1u
#define SUB1_CH_SWITCH    9u        /* канал 10: исключение sub1 */
#define SUB2_CH_LEFT      0u        /* проверить на стенде */
#define SUB2_CH_RIGHT     1u

/* --- Цикл арбитра и watchdog --- */
#define ARB_TICK_MS       5u
#define IWDG_TIMEOUT_MS   50u
#endif
