#ifndef PORT_UART_H
#define PORT_UART_H
#include <stdint.h>
#include <stdbool.h>

typedef enum { UART_MAIN = 0, UART_SUB1, UART_SUB2, UART_COUNT } uart_id_t;

void     port_uart_init(void);
/* Берёт один принятый байт из кольцевого буфера; false, если буфер пуст. */
bool     port_uart_get(uart_id_t id, uint8_t *b);
/* Счётчики ошибок приёма (переполнение, кадр, шум, чётность) и потерянных байт. */
uint32_t port_uart_errors(uart_id_t id);
uint32_t port_uart_dropped(uart_id_t id);
#endif
