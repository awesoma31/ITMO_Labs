#ifndef UART_DRV_H
#define UART_DRV_H

#include <stdbool.h>
#include <stdint.h>

#ifndef UART_USE_HAL
#define UART_USE_HAL 0
#endif

#ifndef UART_BAUD_RATE
#define UART_BAUD_RATE 57600u
#endif

typedef enum
{
    UART_MODE_POLLING = 0,
    UART_MODE_INTERRUPT
} uart_mode_t;

typedef void (*uart_rx_callback_t)(void);

void        uart_init(uart_mode_t mode);
void        uart_set_mode(uart_mode_t mode);
uart_mode_t uart_get_mode(void);

void uart_task(void);

bool uart_read(uint8_t *byte);
bool uart_write(uint8_t byte);
bool uart_write_string(const char *text);

void     uart_set_rx_callback(uart_rx_callback_t callback);
uint16_t uart_tx_free(void);

bool     uart_rx_available(void);
bool     uart_tx_busy(void);
uint32_t uart_get_baud_rate(void);

#endif
