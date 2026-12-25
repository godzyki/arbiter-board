/* Автомат арбитра по docs/arbiter-spec.md. Без зависимостей от HAL.
 * Время во всех вызовах: uint32_t миллисекунды (возможен переход через 0). */
#ifndef ARBITER_H
#define ARBITER_H
#include <stdint.h>
#include <stdbool.h>

typedef enum { SRC_MAIN = 0, SRC_SUB1 = 1, SRC_SUB2 = 2, SRC_COUNT = 3 } src_id_t;
typedef enum { ST_INIT = 0, ST_MAIN, ST_SUB1, ST_SUB2, ST_STOP } arb_state_t;
typedef enum { LED_OFF = 0, LED_ON, LED_BLINK_1HZ, LED_BLINK_4HZ } led_mode_t;

typedef struct {
    uint16_t t_main_lost_ms;     /* 200 */
    uint16_t t_sub1_lost_ms;     /* 100 */
    uint16_t t_sub2_lost_ms;     /* 100 */
    uint16_t t_up_ms;            /* 2000 */
    uint16_t init_ms;            /* 1000: STOP не менее 1 с после старта */
    uint16_t neutral_window_us;  /* 80 (±8 % полного хода 1000 мкс) */
    uint16_t request_thr_us;     /* 1800 */
    uint16_t slew_us_per_s;      /* 2000: полный ход 1000 мкс за 0,5 с */
    uint8_t  lq_lost_pct;        /* 50 */
    uint8_t  lq_back_pct;        /* 70 */
    uint16_t lq_avg_ms;          /* 500 */
    uint16_t sw_high_us;         /* порог «вверх»  (На усмотрение разработчика) */
    uint16_t sw_low_us;          /* порог «вниз»   (На усмотрение разработчика) */
} arb_config_t;

typedef struct {
    arb_state_t state;
    bool        pwm_enable;      /* false = Hi-Z (только INIT) */
    uint16_t    left_us, right_us;
    led_mode_t  led[SRC_COUNT];
    bool        led_stop;
} arb_output_t;

typedef struct {
    arb_config_t cfg;
    arb_output_t out;
    arb_state_t  state;
    bool         entering;       /* источник выбран, но газ ещё не в нейтрали: выход 1500 */
    bool         slew_active;
    uint32_t     start_ms; bool started;
    uint32_t     last_tick_ms; bool ticked;
    uint16_t     out_l, out_r;
    /* main */
    bool main_seen; uint32_t main_frame_ms, main_cnt_ms; uint16_t main_cnt;
    uint16_t main_l, main_r, main_req;
    /* sub1 */
    bool s1_seen; uint32_t s1_frame_ms; uint16_t s1_l, s1_r;
    bool s1_sw_valid, s1_sw_high, s1_excluded;
    bool lq_seen; uint32_t lq_ms; int32_t lq_avg_x16; bool lq_ok;
    /* sub2 */
    bool s2_seen; uint32_t s2_frame_ms; uint16_t s2_l, s2_r;
    /* производные */
    bool alive[SRC_COUNT], cand[SRC_COUNT];
    uint32_t cand_since[SRC_COUNT];
} arbiter_t;

void arb_default_config(arb_config_t *c);
void arb_init(arbiter_t *a, const arb_config_t *cfg);

/* Каждый вызов = один валидный кадр. Значения каналов уже в мкс (1000..2000). */
void arb_on_main_frame(arbiter_t *a, uint32_t now, uint16_t left_us, uint16_t right_us,
                       uint16_t request_us, uint16_t counter);
void arb_on_sub1_frame(arbiter_t *a, uint32_t now, uint16_t left_us, uint16_t right_us, uint16_t sw_us);
void arb_on_sub1_lq(arbiter_t *a, uint32_t now, uint8_t lq_pct);
/* failsafe_or_lost: флаги SBUS; такой кадр связью не считается. */
void arb_on_sub2_frame(arbiter_t *a, uint32_t now, uint16_t left_us, uint16_t right_us, bool failsafe_or_lost);

/* Вызывать периодически (например, каждые 5 мс). Результат в a->out. */
void arb_tick(arbiter_t *a, uint32_t now);
#endif
