#include <stdio.h>
#include <string.h>
#include "arbiter.h"
#include "crsf.h"
#include "sbus.h"
#include "rc_convert.h"
#include "pwm_guard.h"

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* ---------- CRSF / SBUS ---------- */
static void test_crsf(void)
{
    static const uint8_t center[26] = {0xC8,0x18,0x16,0xE0,0x03,0x1F,0xF8,0xC0,0x07,0x3E,0xF0,0x81,0x0F,0x7C,
                                       0xE0,0x03,0x1F,0xF8,0xC0,0x07,0x3E,0xF0,0x81,0x0F,0x7C,0xAD};
    crsf_parser_t p; crsf_init(&p);
    int got = 0;
    for (int i = 0; i < 26; i++) got = crsf_feed(&p, center[i]);
    CHECK(got == 1);
    CHECK(p.type == CRSF_TYPE_RC_CHANNELS && p.payload_len == 22);
    uint16_t ch[16]; crsf_unpack_channels(p.payload, ch);
    for (int i = 0; i < 16; i++) CHECK(ch[i] == 992);
    CHECK(rc_raw_to_us(992) == 1500 && rc_raw_to_us(172) == 1000 && rc_raw_to_us(1811) == 2000);

    /* сборка кадра совпадает с эталоном */
    uint16_t c2[16]; for (int i = 0; i < 16; i++) c2[i] = 992;
    uint8_t f[26]; crsf_build_rc_frame(c2, f);
    CHECK(memcmp(f, center, 26) == 0);

    /* битый CRC отбрасывается, после него кадр разбирается */
    uint8_t bad[26]; memcpy(bad, center, 26); bad[25] ^= 0x55;
    crsf_init(&p); got = 0;
    for (int i = 0; i < 26; i++) got |= crsf_feed(&p, bad[i]);
    CHECK(got == 0);

    /* мусор перед кадром */
    crsf_init(&p); got = 0;
    static const uint8_t junk[] = {0x00, 0xFF, 0xC8, 0x01, 0x42};
    for (unsigned i = 0; i < sizeof junk; i++) crsf_feed(&p, junk[i]);
    for (int i = 0; i < 26; i++) got = crsf_feed(&p, center[i]);
    CHECK(got == 1);

    /* LINK_STATISTICS: LQ = третий байт */
    uint8_t ls[12] = {CRSF_SYNC, 10, CRSF_TYPE_LINK_STATS, 40, 41, 97, 10, 0, 3, 4, 90, 10};
    ls[11] = crsf_crc8(ls + 2, 9);
    crsf_init(&p); got = 0;
    for (int i = 0; i < 12; i++) got = crsf_feed(&p, ls[i]);
    CHECK(got == 1 && p.type == CRSF_TYPE_LINK_STATS && crsf_link_stats_lq(p.payload, p.payload_len) == 97);
}

static void test_sbus(void)
{
    /* кадр HotRC из дампа разработчика */
    static const uint8_t fr[25] = {0x0F,0xE0,0x03,0x1F,0xF8,0xC0,0x07,0x20,0x88,0x68,0x5A,0xD3,0x9A,0xD6,0x34,
                                   0,0,0,0,0,0,0,0,0,0};
    sbus_parser_t p; sbus_init(&p);
    int got = 0;
    for (int i = 0; i < 25; i++) got = sbus_feed(&p, fr[i]);
    CHECK(got == 1);
    uint16_t ch[16]; sbus_unpack_channels(p.buf, ch);
    static const uint16_t exp[16] = {992,992,992,992,512,272,1690,1690,1690,1690,0,0,0,0,0,0};
    for (int i = 0; i < 16; i++) CHECK(ch[i] == exp[i]);
    CHECK(sbus_flags(p.buf) == 0);

    /* рассинхронизация: два лишних байта впереди, 0x0F внутри данных */
    sbus_init(&p); got = 0;
    uint8_t stream[2 + 25 + 25];
    stream[0] = 0x0F; stream[1] = 0x55;
    memcpy(stream + 2, fr, 25); memcpy(stream + 27, fr, 25);
    int n = 0;
    for (unsigned i = 0; i < sizeof stream; i++) n += sbus_feed(&p, stream[i]);
    CHECK(n >= 1);
}

static void test_guard(void)
{
    pwm_guard_t g; pwm_guard_init(&g, 100);
    CHECK(!pwm_guard_ok(&g, 0));
    pwm_guard_feed(&g, 1000);
    CHECK(pwm_guard_ok(&g, 1100));
    CHECK(!pwm_guard_ok(&g, 1101));
    pwm_guard_feed(&g, 0xFFFFFFF0u);
    CHECK(pwm_guard_ok(&g, 0x20));   /* переход через 0 */
}

/* ---------- Арбитр: симулятор ---------- */
typedef struct {
    arbiter_t a; uint32_t now;
    bool m_on, m_cnt_run; uint16_t m_l, m_r, m_req, m_cnt;
    bool s1_on; uint16_t s1_l, s1_r, s1_sw;
    bool s2_on, s2_bad; uint16_t s2_l, s2_r;
    uint8_t lq;
} sim_t;

static void sim_init(sim_t *s)
{
    memset(s, 0, sizeof *s);
    arb_config_t c; arb_default_config(&c); arb_init(&s->a, &c);
    s->m_l = s->m_r = 1500; s->m_req = 1000; s->m_cnt_run = true;
    s->s1_l = s->s1_r = 1500; s->s1_sw = 2000; s->lq = 100;
    s->s2_l = s->s2_r = 1500;
}

static void sim_run(sim_t *s, uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        s->now += 5;
        if (s->now % 20 == 0) {
            if (s->m_on) { if (s->m_cnt_run) s->m_cnt++; arb_on_main_frame(&s->a, s->now, s->m_l, s->m_r, s->m_req, s->m_cnt); }
            if (s->s1_on) arb_on_sub1_frame(&s->a, s->now, s->s1_l, s->s1_r, s->s1_sw);
            if (s->s2_on) arb_on_sub2_frame(&s->a, s->now, s->s2_l, s->s2_r, s->s2_bad);
        }
        if (s->now % 100 == 0 && s->s1_on) arb_on_sub1_lq(&s->a, s->now, s->lq);
        arb_tick(&s->a, s->now);
    }
}
#define OUT(s) ((s)->a.out)

static void test_init_and_stop(void)
{
    sim_t s; sim_init(&s);
    sim_run(&s, 500);
    CHECK(OUT(&s).state == ST_INIT && !OUT(&s).pwm_enable && OUT(&s).led_stop);
    CHECK(OUT(&s).led[0] == LED_OFF && OUT(&s).led[1] == LED_OFF && OUT(&s).led[2] == LED_OFF);
    sim_run(&s, 600);
    CHECK(OUT(&s).state == ST_STOP && OUT(&s).pwm_enable);
    CHECK(OUT(&s).left_us == 1500 && OUT(&s).right_us == 1500);
}

static void test_main_takeover_and_slew(void)
{
    sim_t s; sim_init(&s);
    s.m_on = true; s.m_req = 2000;
    sim_run(&s, 1200);                         /* INIT закончился, T_up ещё нет */
    CHECK(OUT(&s).state == ST_STOP);
    CHECK(OUT(&s).led[SRC_MAIN] == LED_BLINK_4HZ);
    sim_run(&s, 1500);
    CHECK(OUT(&s).state == ST_MAIN);
    CHECK(OUT(&s).led[SRC_MAIN] == LED_ON && !OUT(&s).led_stop);
    /* после входа газ проходит напрямую */
    s.m_l = s.m_r = 2000;
    sim_run(&s, 100);
    CHECK(OUT(&s).left_us == 2000 && OUT(&s).right_us == 2000);
}

static void test_slew_on_up_transition(void)
{
    sim_t s; sim_init(&s);
    s.s1_on = true;
    sim_run(&s, 4000);
    s.s1_l = s.s1_r = 1900;
    sim_run(&s, 1000);
    CHECK(OUT(&s).left_us == 1900);
    s.m_on = true; s.m_req = 2000; s.m_l = s.m_r = 1500;   /* main в нейтрали, T_up пройдёт */
    sim_run(&s, 2100);
    CHECK(OUT(&s).state == ST_MAIN);
    uint16_t a1 = OUT(&s).left_us;
    CHECK(a1 < 1900 && a1 > 1500);                         /* идёт вниз к нейтрали, а не скачком */
    sim_run(&s, 100);
    uint16_t a2 = OUT(&s).left_us;
    CHECK(a1 - a2 <= 2 * 105 && a1 > a2);                  /* не быстрее 2 мкс/мс */
    sim_run(&s, 400);
    CHECK(OUT(&s).left_us == 1500);
}

static void test_neutral_required_to_enter(void)
{
    sim_t s; sim_init(&s);
    s.m_on = true; s.m_req = 2000; s.m_l = 1900; s.m_r = 1500;  /* газ не в нейтрали */
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_STOP);           /* до нейтрали не входим, сколько бы ни прошло */
    CHECK(OUT(&s).left_us == 1500 && OUT(&s).right_us == 1500);
    s.m_l = 1520;
    sim_run(&s, 200);
    CHECK(OUT(&s).state == ST_MAIN);
}

static void test_main_failure_to_sub1_with_neutral_wait(void)
{
    sim_t s; sim_init(&s);
    s.m_on = true; s.m_req = 2000; s.s1_on = true;
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_MAIN);
    s.m_l = s.m_r = 1800; sim_run(&s, 1000);
    s.s1_l = s.s1_r = 1700;                    /* газ sub1 не в нейтрали */
    s.m_on = false;                            /* main пропал */
    sim_run(&s, 300);
    CHECK(OUT(&s).state == ST_SUB1);
    CHECK(OUT(&s).left_us == 1500 && OUT(&s).right_us == 1500);
    CHECK(OUT(&s).led[SRC_SUB1] == LED_BLINK_4HZ && OUT(&s).led[SRC_MAIN] == LED_OFF);
    sim_run(&s, 5000);
    CHECK(OUT(&s).left_us == 1500);            /* неограниченно, пока не вернут в ноль */
    s.s1_l = s.s1_r = 1500;
    sim_run(&s, 100);
    CHECK(OUT(&s).led[SRC_SUB1] == LED_ON);
}

static void test_counter_freeze_means_lost(void)
{
    sim_t s; sim_init(&s);
    s.m_on = true; s.m_req = 2000;
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_MAIN);
    s.m_cnt_run = false;                       /* кадры идут, счётчик стоит */
    sim_run(&s, 300);
    CHECK(OUT(&s).state == ST_STOP);           /* кандидатов больше нет */
    CHECK(OUT(&s).left_us == 1500);
}

static void test_request_drop_and_return(void)
{
    sim_t s; sim_init(&s);
    s.m_on = true; s.m_req = 2000; s.s2_on = true;
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_MAIN);
    s.m_req = 1000;                            /* снят запрос управления */
    sim_run(&s, 100);
    CHECK(OUT(&s).state == ST_SUB2);
    CHECK(OUT(&s).led[SRC_MAIN] == LED_BLINK_1HZ);
    s.m_req = 2000;                            /* вернули запрос: возврат только через T_up */
    sim_run(&s, 1900);
    CHECK(OUT(&s).state == ST_SUB2);
    CHECK(OUT(&s).led[SRC_MAIN] == LED_BLINK_4HZ);
    sim_run(&s, 300);
    CHECK(OUT(&s).state == ST_MAIN);
}

static void test_main_only_without_request_gives_stop(void)
{
    sim_t s; sim_init(&s);
    s.m_on = true; s.m_req = 1000;             /* единственный живой источник, но без запроса */
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_STOP && OUT(&s).left_us == 1500);
    CHECK(OUT(&s).led[SRC_MAIN] == LED_BLINK_1HZ && OUT(&s).led_stop);
}

static void test_up_waits_for_neutral(void)
{
    sim_t s; sim_init(&s);
    s.s1_on = true;
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_SUB1);
    s.s1_l = s.s1_r = 1700;
    s.m_on = true; s.m_req = 2000; s.m_l = 1600; s.m_r = 1500;  /* main не в нейтрали */
    sim_run(&s, 5000);
    CHECK(OUT(&s).state == ST_SUB1 && OUT(&s).left_us == 1700); /* sub1 продолжает управлять */
    s.m_l = 1500;
    sim_run(&s, 100);
    CHECK(OUT(&s).state == ST_MAIN);
}

static void test_sub1_exclusion_switch(void)
{
    sim_t s; sim_init(&s);
    s.s1_on = true; s.s2_on = true; s.s1_sw = 2000;
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_SUB1);
    s.s1_sw = 1000;                            /* вверх -> вниз при активном sub1 */
    sim_run(&s, 100);
    CHECK(OUT(&s).state == ST_SUB2);
    CHECK(OUT(&s).led[SRC_SUB1] == LED_BLINK_1HZ);
    s.s1_sw = 2000;                            /* вниз -> вверх: исключение снято, возврат через T_up */
    sim_run(&s, 1900);
    CHECK(OUT(&s).state == ST_SUB2);
    sim_run(&s, 300);
    CHECK(OUT(&s).state == ST_SUB1);
}

static void test_sub1_takes_over_with_switch_down(void)
{
    sim_t s; sim_init(&s);
    s.m_on = true; s.m_req = 2000; s.s1_on = true; s.s1_sw = 1000;  /* переключатель «вниз» заранее */
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_MAIN);
    s.m_on = false;
    sim_run(&s, 400);
    CHECK(OUT(&s).state == ST_SUB1);           /* положение до активации не учитывается */
}

static void test_all_lost_immediate_stop(void)
{
    sim_t s; sim_init(&s);
    s.m_on = true; s.m_req = 2000; s.s1_on = true; s.s2_on = true;
    sim_run(&s, 4000);
    s.m_l = s.m_r = 1800;
    sim_run(&s, 1000);
    CHECK(OUT(&s).left_us == 1800);
    s.m_on = s.s1_on = s.s2_on = false;
    sim_run(&s, 250);
    CHECK(OUT(&s).state == ST_STOP && OUT(&s).left_us == 1500 && OUT(&s).right_us == 1500);
    CHECK(OUT(&s).led_stop);
}

static void test_sub1_low_lq(void)
{
    sim_t s; sim_init(&s);
    s.s1_on = true; s.lq = 30;
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_STOP);           /* LQ < 70 %: связи нет */
    s.lq = 100;
    sim_run(&s, 3000);
    CHECK(OUT(&s).state == ST_SUB1);
}

static void test_sub2_failsafe_flag(void)
{
    sim_t s; sim_init(&s);
    s.s2_on = true;
    sim_run(&s, 4000);
    CHECK(OUT(&s).state == ST_SUB2);
    s.s2_bad = true;
    sim_run(&s, 150);
    CHECK(OUT(&s).state == ST_STOP);
}

int main(void)
{
    test_crsf(); test_sbus(); test_guard();
    test_init_and_stop(); test_main_takeover_and_slew(); test_slew_on_up_transition(); test_neutral_required_to_enter();
    test_main_failure_to_sub1_with_neutral_wait(); test_counter_freeze_means_lost();
    test_request_drop_and_return(); test_main_only_without_request_gives_stop();
    test_up_waits_for_neutral(); test_sub1_exclusion_switch(); test_sub1_takes_over_with_switch_down();
    test_all_lost_immediate_stop(); test_sub1_low_lq(); test_sub2_failsafe_flag();
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
