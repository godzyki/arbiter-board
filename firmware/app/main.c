/* Арбитр управления: главный цикл. Вся логика выбора источника в core/arbiter.c. */
#include "stm32g4xx_hal.h"
#include "board.h"
#include "port_uart.h"
#include "port_pwm.h"
#include "arbiter.h"
#include "crsf.h"
#include "sbus.h"
#include "rc_convert.h"

static IWDG_HandleTypeDef hiwdg;
static arbiter_t arb;
static crsf_parser_t crsf_main, crsf_sub1;
static sbus_parser_t sbus_sub2;

static void Error_Handler(void) { for (;;) { } }

/* HSE 8 МГц -> PLL -> 170 МГц (режим Boost). */
static void clock_config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM = RCC_PLLM_DIV2;      /* 8 / 2 = 4 МГц */
    osc.PLL.PLLN = 85;                 /* 4 * 85 = 340 МГц */
    osc.PLL.PLLP = RCC_PLLP_DIV2;
    osc.PLL.PLLQ = RCC_PLLQ_DIV2;
    osc.PLL.PLLR = RCC_PLLR_DIV2;      /* 340 / 2 = 170 МГц */
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();

    clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_8) != HAL_OK) Error_Handler();
}

static void leds_init(void)
{
    __HAL_RCC_GPIOE_CLK_ENABLE();
    GPIO_InitTypeDef g = {0};
    g.Pin = LED_PIN_MAIN | LED_PIN_SUB1 | LED_PIN_SUB2 | LED_PIN_STOP | LED_PIN_DEBUG;
    g.Mode = GPIO_MODE_OUTPUT_PP; g.Pull = GPIO_NOPULL; g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &g);
    HAL_GPIO_WritePin(LED_PORT, g.Pin, LED_ACTIVE_HIGH ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static void led_write(uint16_t pin, bool on)
{
    HAL_GPIO_WritePin(LED_PORT, pin, (on == (LED_ACTIVE_HIGH != 0)) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static bool led_state(led_mode_t m, uint32_t now)
{
    switch (m) {
    case LED_ON:         return true;
    case LED_BLINK_1HZ:  return ((now / 500u) & 1u) == 0u;
    case LED_BLINK_4HZ:  return ((now / 125u) & 1u) == 0u;
    default:             return false;
    }
}

static void leds_update(uint32_t now)
{
    led_write(LED_PIN_MAIN, led_state(arb.out.led[SRC_MAIN], now));
    led_write(LED_PIN_SUB1, led_state(arb.out.led[SRC_SUB1], now));
    led_write(LED_PIN_SUB2, led_state(arb.out.led[SRC_SUB2], now));
    led_write(LED_PIN_STOP, arb.out.led_stop);
    led_write(LED_PIN_DEBUG, ((now / 500u) & 1u) == 0u);   /* признак работающего цикла */
}

/* --- обработка принятых байт --- */
static void poll_main(uint32_t now)
{
    uint8_t b;
    while (port_uart_get(UART_MAIN, &b)) {
        if (crsf_feed(&crsf_main, b) && crsf_main.type == CRSF_TYPE_RC_CHANNELS
            && crsf_main.payload_len == CRSF_RC_PAYLOAD_LEN) {
            uint16_t ch[16];
            crsf_unpack_channels(crsf_main.payload, ch);
            arb_on_main_frame(&arb, now, rc_raw_to_us(ch[MAIN_CH_LEFT]), rc_raw_to_us(ch[MAIN_CH_RIGHT]),
                              rc_raw_to_us(ch[MAIN_CH_REQUEST]), ch[MAIN_CH_COUNTER]);
        }
    }
}

static void poll_sub1(uint32_t now)
{
    uint8_t b;
    while (port_uart_get(UART_SUB1, &b)) {
        if (!crsf_feed(&crsf_sub1, b)) continue;
        if (crsf_sub1.type == CRSF_TYPE_RC_CHANNELS && crsf_sub1.payload_len == CRSF_RC_PAYLOAD_LEN) {
            uint16_t ch[16];
            crsf_unpack_channels(crsf_sub1.payload, ch);
            arb_on_sub1_frame(&arb, now, rc_raw_to_us(ch[SUB1_CH_LEFT]), rc_raw_to_us(ch[SUB1_CH_RIGHT]),
                              rc_raw_to_us(ch[SUB1_CH_SWITCH]));
        } else if (crsf_sub1.type == CRSF_TYPE_LINK_STATS) {
            int lq = crsf_link_stats_lq(crsf_sub1.payload, crsf_sub1.payload_len);
            if (lq >= 0) arb_on_sub1_lq(&arb, now, (uint8_t)(lq > 100 ? 100 : lq));
        }
    }
}

static void poll_sub2(uint32_t now)
{
    uint8_t b;
    while (port_uart_get(UART_SUB2, &b)) {
        if (sbus_feed(&sbus_sub2, b)) {
            uint16_t ch[16];
            sbus_unpack_channels(sbus_sub2.buf, ch);
            bool bad = (sbus_flags(sbus_sub2.buf) & (SBUS_FLAG_FRAME_LOST | SBUS_FLAG_FAILSAFE)) != 0u;
            arb_on_sub2_frame(&arb, now, rc_raw_to_us(ch[SUB2_CH_LEFT]), rc_raw_to_us(ch[SUB2_CH_RIGHT]), bad);
        }
    }
}

static void arbiter_step(uint32_t now)
{
    arb_tick(&arb, now);
    port_pwm_set_us(arb.out.left_us, arb.out.right_us);
    port_pwm_feed(now);                       /* свежая команда: защита PWM не сработает */
    port_pwm_output(arb.out.pwm_enable);
    leds_update(now);
}

int main(void)
{
    HAL_Init();
    clock_config();

    port_pwm_init();                          /* выходы остаются в Hi-Z */
    leds_init();
    port_uart_init();

    crsf_init(&crsf_main);
    crsf_init(&crsf_sub1);
    sbus_init(&sbus_sub2);
    arb_config_t cfg;
    arb_default_config(&cfg);
    arb_init(&arb, &cfg);

    hiwdg.Instance = IWDG;
    hiwdg.Init.Prescaler = IWDG_PRESCALER_32;          /* LSI 32 кГц / 32 = 1 кГц */
    hiwdg.Init.Window = IWDG_WINDOW_DISABLE;
    hiwdg.Init.Reload = IWDG_TIMEOUT_MS;               /* 1 мс на тик */
    if (HAL_IWDG_Init(&hiwdg) != HAL_OK) Error_Handler();
#ifdef DEBUG
    __HAL_DBGMCU_FREEZE_IWDG();
#endif

    uint32_t next = HAL_GetTick();
    for (;;) {
        uint32_t now = HAL_GetTick();
        poll_main(now);
        poll_sub1(now);
        poll_sub2(now);
        if ((int32_t)(now - next) >= 0) {
            next = now + ARB_TICK_MS;
            arbiter_step(now);
            HAL_IWDG_Refresh(&hiwdg);         /* только после полного прохода цикла */
        }
    }
}
