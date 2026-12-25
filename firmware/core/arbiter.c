#include "arbiter.h"

static inline uint32_t age(uint32_t now, uint32_t t) { return (uint32_t)(now - t); }
static inline uint16_t absdiff(uint16_t a, uint16_t b) { return a > b ? (uint16_t)(a - b) : (uint16_t)(b - a); }

void arb_default_config(arb_config_t *c)
{
    c->t_main_lost_ms = 200; c->t_sub1_lost_ms = 100; c->t_sub2_lost_ms = 100;
    c->t_up_ms = 2000; c->init_ms = 1000;
    c->neutral_window_us = 80; c->request_thr_us = 1800; c->slew_us_per_s = 2000;
    c->lq_lost_pct = 50; c->lq_back_pct = 70; c->lq_avg_ms = 500;
    c->sw_high_us = 1700; c->sw_low_us = 1300;
}

void arb_init(arbiter_t *a, const arb_config_t *cfg)
{
    *a = (arbiter_t){0};
    a->cfg = *cfg;
    a->state = ST_INIT;
    a->out_l = a->out_r = 1500;
}

void arb_on_main_frame(arbiter_t *a, uint32_t now, uint16_t l, uint16_t r, uint16_t req, uint16_t cnt)
{
    if (!a->main_seen || cnt != a->main_cnt) { a->main_cnt = cnt; a->main_cnt_ms = now; }
    a->main_seen = true; a->main_frame_ms = now;
    a->main_l = l; a->main_r = r; a->main_req = req;
}

void arb_on_sub1_frame(arbiter_t *a, uint32_t now, uint16_t l, uint16_t r, uint16_t sw)
{
    bool high = a->s1_sw_high;
    if (!a->s1_sw_valid) {
        high = sw >= a->cfg.sw_high_us;
        a->s1_sw_valid = true;
    } else {
        if (sw >= a->cfg.sw_high_us) high = true;
        else if (sw <= a->cfg.sw_low_us) high = false;
    }
    if (a->s1_sw_high && !high && a->state == ST_SUB1) a->s1_excluded = true;   /* вверх -> вниз при активном sub1 */
    if (!a->s1_sw_high && high) a->s1_excluded = false;                          /* вниз -> вверх */
    a->s1_sw_high = high;
    a->s1_seen = true; a->s1_frame_ms = now; a->s1_l = l; a->s1_r = r;
}

void arb_on_sub1_lq(arbiter_t *a, uint32_t now, uint8_t lq)
{
    int32_t x = (int32_t)lq * 16;
    if (!a->lq_seen) { a->lq_avg_x16 = x; a->lq_seen = true; }
    else {
        int64_t dt = age(now, a->lq_ms);
        a->lq_avg_x16 += (int32_t)(((int64_t)(x - a->lq_avg_x16) * dt) / (a->cfg.lq_avg_ms + dt));
    }
    a->lq_ms = now;
    if (a->lq_ok && a->lq_avg_x16 < (int32_t)a->cfg.lq_lost_pct * 16) a->lq_ok = false;
    else if (!a->lq_ok && a->lq_avg_x16 >= (int32_t)a->cfg.lq_back_pct * 16) a->lq_ok = true;
}

void arb_on_sub2_frame(arbiter_t *a, uint32_t now, uint16_t l, uint16_t r, bool bad)
{
    if (bad) return;
    a->s2_seen = true; a->s2_frame_ms = now; a->s2_l = l; a->s2_r = r;
}

static bool neutral(const arbiter_t *a, uint16_t l, uint16_t r)
{
    return absdiff(l, 1500) <= a->cfg.neutral_window_us && absdiff(r, 1500) <= a->cfg.neutral_window_us;
}

static void src_values(const arbiter_t *a, src_id_t s, uint16_t *l, uint16_t *r)
{
    switch (s) {
    case SRC_MAIN: *l = a->main_l; *r = a->main_r; break;
    case SRC_SUB1: *l = a->s1_l;   *r = a->s1_r;   break;
    default:       *l = a->s2_l;   *r = a->s2_r;   break;
    }
}

static arb_state_t st_of(src_id_t s) { return (arb_state_t)(ST_MAIN + (int)s); }
static int src_of(arb_state_t st) { return (st >= ST_MAIN && st <= ST_SUB2) ? (int)(st - ST_MAIN) : -1; }

static uint16_t step_toward(uint16_t cur, uint16_t tgt, uint32_t step)
{
    if (cur < tgt) return ((uint32_t)(tgt - cur) <= step) ? tgt : (uint16_t)(cur + step);
    return ((uint32_t)(cur - tgt) <= step) ? tgt : (uint16_t)(cur - step);
}

void arb_tick(arbiter_t *a, uint32_t now)
{
    const arb_config_t *c = &a->cfg;
    if (!a->started) { a->started = true; a->start_ms = now; }
    uint32_t dt = a->ticked ? age(now, a->last_tick_ms) : 0;
    a->ticked = true; a->last_tick_ms = now;

    /* --- связь --- */
    a->alive[SRC_MAIN] = a->main_seen && age(now, a->main_frame_ms) <= c->t_main_lost_ms
                                       && age(now, a->main_cnt_ms) <= c->t_main_lost_ms;
    bool s1_frames = a->s1_seen && age(now, a->s1_frame_ms) <= c->t_sub1_lost_ms;
    if (!s1_frames) { a->lq_seen = false; a->lq_ok = false; a->s1_sw_valid = false; }
    a->alive[SRC_SUB1] = s1_frames && a->lq_ok;
    a->alive[SRC_SUB2] = a->s2_seen && age(now, a->s2_frame_ms) <= c->t_sub2_lost_ms;
    if (!a->alive[SRC_SUB1]) a->s1_excluded = false;           /* потеря связи снимает исключение */

    /* --- кандидаты и время непрерывной кандидатуры --- */
    bool main_req_ok = a->main_req >= c->request_thr_us;
    bool cand[SRC_COUNT] = {
        a->alive[SRC_MAIN] && main_req_ok,
        a->alive[SRC_SUB1] && !a->s1_excluded,
        a->alive[SRC_SUB2],
    };
    for (int i = 0; i < SRC_COUNT; i++) {
        if (cand[i] && !a->cand[i]) a->cand_since[i] = now;
        a->cand[i] = cand[i];
    }

    /* --- INIT --- */
    if (a->state == ST_INIT) {
        if (age(now, a->start_ms) >= c->init_ms) a->state = ST_STOP;
        else { a->out_l = a->out_r = 1500; goto fill; }
    }

    /* --- выбор источника --- */
    int desired = -1;
    for (int i = 0; i < SRC_COUNT; i++) if (cand[i]) { desired = i; break; }
    int cur = src_of(a->state);

    if (desired < 0) {
        a->state = ST_STOP; a->entering = false; a->slew_active = false;
    } else if (cur == desired) {
        /* без изменений */
    } else if (cur >= 0 && cand[cur]) {
        /* текущий жив, кандидат выше: возврат вверх только после T_up и при нейтрали газа */
        uint16_t l, r; src_values(a, (src_id_t)desired, &l, &r);
        if (age(now, a->cand_since[desired]) >= c->t_up_ms && neutral(a, l, r)) {
            a->state = st_of((src_id_t)desired); a->entering = false; a->slew_active = true;
        }
    } else {
        /* текущий потерян или исключён, либо STOP */
        bool down = (cur >= 0) && (desired > cur);
        uint16_t l, r; src_values(a, (src_id_t)desired, &l, &r);
        if (down) {
            /* вниз: состояние меняется сразу, выход 1500 до нейтрали газа нового источника */
            a->state = st_of((src_id_t)desired); a->entering = true; a->slew_active = false;
            a->out_l = a->out_r = 1500;
        } else if (age(now, a->cand_since[desired]) >= c->t_up_ms && neutral(a, l, r)) {
            /* из STOP (или после потери текущего, кандидат выше): T_up и нейтраль */
            a->state = st_of((src_id_t)desired); a->entering = false; a->slew_active = true;
            a->out_l = a->out_r = 1500;
        } else {
            a->state = ST_STOP; a->entering = false; a->slew_active = false;
        }
    }

    /* --- выход --- */
    cur = src_of(a->state);
    if (cur < 0) {
        a->out_l = a->out_r = 1500;
    } else {
        uint16_t l, r; src_values(a, (src_id_t)cur, &l, &r);
        if (a->entering) {
            a->out_l = a->out_r = 1500;
            if (neutral(a, l, r)) { a->entering = false; a->slew_active = true; }
        }
        if (!a->entering) {
            if (a->slew_active) {
                uint32_t step = (uint32_t)((uint64_t)c->slew_us_per_s * dt / 1000u);
                a->out_l = step_toward(a->out_l, l, step);
                a->out_r = step_toward(a->out_r, r, step);
                if (a->out_l == l && a->out_r == r) a->slew_active = false;
            } else { a->out_l = l; a->out_r = r; }
        }
    }

fill:
    a->out.state = a->state;
    a->out.pwm_enable = (a->state != ST_INIT);
    a->out.left_us = a->out_l; a->out.right_us = a->out_r;
    a->out.led_stop = (a->state == ST_STOP || a->state == ST_INIT);
    int act = src_of(a->state);
    int want = -1;
    for (int i = 0; i < SRC_COUNT; i++) if (cand[i]) { want = i; break; }
    for (int i = 0; i < SRC_COUNT; i++) {
        led_mode_t m = LED_OFF;
        if (a->state != ST_INIT && a->alive[i]) {
            bool excl = (i == SRC_MAIN) ? !main_req_ok : (i == SRC_SUB1 ? a->s1_excluded : false);
            if (i == act) m = a->entering ? LED_BLINK_4HZ : LED_ON;
            else if (excl) m = LED_BLINK_1HZ;
            else if (i == want) m = LED_BLINK_4HZ;   /* ждёт входа вверх: T_up и нейтраль газа */
            else m = LED_OFF;   /* живой резерв: в ТЗ не определено */
        }
        a->out.led[i] = m;
    }
}
