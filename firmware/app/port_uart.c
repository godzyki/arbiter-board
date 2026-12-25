#include "port_uart.h"
#include "board.h"

#define RING_SIZE 256u   /* степень двойки */

typedef struct {
    volatile uint16_t head, tail;
    uint8_t buf[RING_SIZE];
    volatile uint32_t errors, dropped;
} ring_t;

static ring_t ring[UART_COUNT];
static USART_TypeDef *const inst[UART_COUNT] = { USART1, USART2, USART3 };

static void irq_common(uart_id_t id)
{
    USART_TypeDef *u = inst[id];
    ring_t *r = &ring[id];
    uint32_t isr = u->ISR;
    const uint32_t err = USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE;
    if (isr & err) {
        r->errors++;
        u->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF;
    }
    if (isr & USART_ISR_RXNE) {
        uint8_t b = (uint8_t)(u->RDR & 0xFFu);
        uint16_t next = (uint16_t)((r->head + 1u) & (RING_SIZE - 1u));
        if (next == r->tail) r->dropped++;
        else { r->buf[r->head] = b; r->head = next; }
    }
}

void USART1_IRQHandler(void) { irq_common(UART_MAIN); }
void USART2_IRQHandler(void) { irq_common(UART_SUB1); }
void USART3_IRQHandler(void) { irq_common(UART_SUB2); }

static void rx_pin(GPIO_TypeDef *port, uint32_t pin, uint32_t pull)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = pin; g.Mode = GPIO_MODE_AF_PP; g.Pull = pull; g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Alternate = GPIO_AF7_USART1;      /* AF7 общий для USART1..3 */
    HAL_GPIO_Init(port, &g);
}

static void uart_start(UART_HandleTypeDef *h, USART_TypeDef *u, uint32_t baud, bool sbus, IRQn_Type irq)
{
    h->Instance = u;
    h->Init.BaudRate = baud;
    h->Init.WordLength = sbus ? UART_WORDLENGTH_9B : UART_WORDLENGTH_8B;   /* 8 бит + чётность = 9 */
    h->Init.StopBits = sbus ? UART_STOPBITS_2 : UART_STOPBITS_1;
    h->Init.Parity = sbus ? UART_PARITY_EVEN : UART_PARITY_NONE;
    h->Init.Mode = UART_MODE_RX;
    h->Init.HwFlowCtl = UART_HWCONTROL_NONE;
    h->Init.OverSampling = UART_OVERSAMPLING_16;
    h->Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    h->Init.ClockPrescaler = UART_PRESCALER_DIV1;
    h->AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
    if (sbus) {
        h->AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_RXINVERT_INIT;
        h->AdvancedInit.RxPinLevelInvert = UART_ADVFEATURE_RXINV_ENABLE;   /* SBUS инвертирован */
    }
    if (HAL_UART_Init(h) != HAL_OK) { for (;;) { } }
    __HAL_UART_ENABLE_IT(h, UART_IT_RXNE);
    HAL_NVIC_SetPriority(irq, 1, 0);
    HAL_NVIC_EnableIRQ(irq);
}

void port_uart_init(void)
{
    static UART_HandleTypeDef h1, h2, h3;
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_USART3_CLK_ENABLE();

    /* Подтяжка: CRSF в простое высокий уровень, SBUS инвертирован (простой = низкий). */
    rx_pin(GPIOA, GPIO_PIN_10, GPIO_PULLUP);     /* main  USART1_RX */
    rx_pin(GPIOA, GPIO_PIN_3,  GPIO_PULLUP);     /* sub1  USART2_RX */
    rx_pin(GPIOB, GPIO_PIN_11, GPIO_PULLDOWN);   /* sub2  USART3_RX */

    uart_start(&h1, USART1, 420000u, false, USART1_IRQn);
    uart_start(&h2, USART2, 420000u, false, USART2_IRQn);
    uart_start(&h3, USART3, 100000u, true,  USART3_IRQn);
}

bool port_uart_get(uart_id_t id, uint8_t *b)
{
    ring_t *r = &ring[id];
    if (r->tail == r->head) return false;
    *b = r->buf[r->tail];
    r->tail = (uint16_t)((r->tail + 1u) & (RING_SIZE - 1u));
    return true;
}

uint32_t port_uart_errors(uart_id_t id)  { return ring[id].errors; }
uint32_t port_uart_dropped(uart_id_t id) { return ring[id].dropped; }
