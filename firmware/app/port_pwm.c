#include "port_pwm.h"
#include "board.h"
#include "pwm_guard.h"

#define PWM_PINS_MODER_MASK ((3u << (6u * 2u)) | (3u << (7u * 2u)))   /* PA6, PA7 */
#define PWM_PINS_MODER_AF   ((2u << (6u * 2u)) | (2u << (7u * 2u)))
#define PWM_PINS_MODER_ANA  ((3u << (6u * 2u)) | (3u << (7u * 2u)))

static TIM_HandleTypeDef htim3;
static pwm_guard_t guard;

static void pins_hiz(void)    /* аналоговый режим = Hi-Z; ISR вызывает без блокировки, основной цикл с PRIMASK */
{
    GPIOA->MODER |= PWM_PINS_MODER_ANA;
}

static void pins_af(void)
{
    GPIOA->MODER = (GPIOA->MODER & ~PWM_PINS_MODER_MASK) | PWM_PINS_MODER_AF;
}

void port_pwm_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_TIM3_CLK_ENABLE();

    /* Выводы PA6, PA7: AF2 (TIM3), но режим аналоговый (Hi-Z) до разрешения выхода. */
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_6 | GPIO_PIN_7; g.Mode = GPIO_MODE_AF_PP; g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW; g.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOA, &g);
    pins_hiz();

    pwm_guard_init(&guard, PWM_GUARD_MS);

    htim3.Instance = TIM3;
    htim3.Init.Prescaler = PWM_PRESCALER;
    htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim3.Init.Period = PWM_PERIOD_TICKS - 1u;
    htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim3) != HAL_OK) { for (;;) { } }

    TIM_OC_InitTypeDef oc = {0};
    oc.OCMode = TIM_OCMODE_PWM1; oc.Pulse = 1500u; oc.OCPolarity = TIM_OCPOLARITY_HIGH; oc.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &oc, TIM_CHANNEL_1) != HAL_OK) { for (;;) { } }
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &oc, TIM_CHANNEL_2) != HAL_OK) { for (;;) { } }
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
}

void port_pwm_set_us(uint16_t l, uint16_t r)
{
    if (l < 1000u) { l = 1000u; }
    if (l > 2000u) { l = 2000u; }
    if (r < 1000u) { r = 1000u; }
    if (r > 2000u) { r = 2000u; }
    TIM3->CCR1 = l;      /* значение подхватится на границе периода (preload) */
    TIM3->CCR2 = r;
}

void port_pwm_output(bool enable)
{
    uint32_t pm = __get_PRIMASK();
    __disable_irq();
    if (enable) pins_af(); else pins_hiz();
    __set_PRIMASK(pm);
}

void port_pwm_feed(uint32_t now_ms) { pwm_guard_feed(&guard, now_ms); }

void port_pwm_guard_poll(uint32_t now_ms)
{
    if (!pwm_guard_ok(&guard, now_ms)) pins_hiz();
}
