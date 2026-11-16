#include "uart_drv.h"

#if !UART_USE_HAL

#include "ring_buf.h"
#include "gpio_drv.h"

#include "stm32f4xx.h"

#include <stddef.h>

#define UART_REGS          USART6
#define UART_IRQ           USART6_IRQn
#define UART_GPIO_PORT     GPIOC
#define UART_TX_PIN        6u
#define UART_RX_PIN        7u
#define UART_GPIO_MASK     ((1u << UART_TX_PIN) | (1u << UART_RX_PIN))
#define UART_GPIO_AF       8u

#define UART_POLL_RX_PER_TASK 16u
#define UART_POLL_TX_PER_TASK 16u
#define UART_TXE_SPIN_LIMIT   100000u
#define UART_IRQ_PRIO         6u

static uart_mode_t                 current_mode;
static ring_buf_t                  rx_buf;
static ring_buf_t                  tx_buf;
static volatile uart_rx_callback_t rx_callback;

static uint32_t uart_pclk2(void)
{
    static const uint8_t shift_table[8] = { 0u, 0u, 0u, 0u, 1u, 2u, 3u, 4u };
    uint32_t ppre2 = (RCC->CFGR & RCC_CFGR_PPRE2) >> RCC_CFGR_PPRE2_Pos;

    return SystemCoreClock >> shift_table[ppre2 & 0x7u];
}

static void uart_configure_pins(void)
{
    static const gpio_drv_config_t config =
    {
        .mode          = GPIO_DRV_MODE_ALTERNATE,
        .otype         = GPIO_DRV_OTYPE_PUSH_PULL,
        .speed         = GPIO_DRV_SPEED_VERY_HIGH,
        .pull          = GPIO_DRV_PULL_NONE,
        .alternate     = UART_GPIO_AF,
        .initial_level = false
    };

    gpio_drv_init(UART_GPIO_PORT, UART_GPIO_MASK, &config);
}

static void uart_configure_regs(void)
{
    uint32_t pclk = uart_pclk2();

    RCC->APB2ENR |= RCC_APB2ENR_USART6EN;
    (void)RCC->APB2ENR;

    UART_REGS->CR1 = 0u;
    UART_REGS->CR2 = 0u;
    UART_REGS->CR3 = 0u;
    UART_REGS->BRR = (pclk + (UART_BAUD_RATE / 2u)) / UART_BAUD_RATE;
    UART_REGS->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

static void uart_enable_interrupts(void)
{
    NVIC_SetPriority(UART_IRQ, UART_IRQ_PRIO);
    NVIC_ClearPendingIRQ(UART_IRQ);
    NVIC_EnableIRQ(UART_IRQ);
    UART_REGS->CR1 |= USART_CR1_RXNEIE;

    if (!ring_buf_is_empty(&tx_buf))
    {
        UART_REGS->CR1 |= USART_CR1_TXEIE;
    }
}

static void uart_disable_interrupts(void)
{
    UART_REGS->CR1 &= ~(USART_CR1_RXNEIE | USART_CR1_TXEIE);
    NVIC_DisableIRQ(UART_IRQ);
    NVIC_ClearPendingIRQ(UART_IRQ);
}

void USART6_IRQHandler(void)
{
    uint32_t status = UART_REGS->SR;
    uint8_t  byte;

    if ((status & USART_SR_RXNE) != 0u)
    {
        byte = (uint8_t)(UART_REGS->DR & 0xFFu);
        (void)ring_buf_put(&rx_buf, byte);

        if (rx_callback != NULL)
        {
            rx_callback();
        }
    }

    if ((status & USART_SR_ORE) != 0u)
    {
        (void)UART_REGS->DR;
    }

    if (((status & USART_SR_TXE) != 0u) && ((UART_REGS->CR1 & USART_CR1_TXEIE) != 0u))
    {
        if (ring_buf_get(&tx_buf, &byte))
        {
            UART_REGS->DR = byte;
        }
        else
        {
            UART_REGS->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}

void uart_init(uart_mode_t mode)
{
    ring_buf_clear(&rx_buf);
    ring_buf_clear(&tx_buf);

    uart_configure_pins();
    uart_configure_regs();
    uart_disable_interrupts();
    current_mode = UART_MODE_POLLING;

    uart_set_mode(mode);
}

void uart_set_mode(uart_mode_t mode)
{
    if (mode == current_mode)
    {
        return;
    }

    if (mode == UART_MODE_INTERRUPT)
    {
        current_mode = UART_MODE_INTERRUPT;
        uart_enable_interrupts();
    }
    else
    {
        uart_disable_interrupts();
        current_mode = UART_MODE_POLLING;
    }
}

uart_mode_t uart_get_mode(void)
{
    return current_mode;
}

static void uart_poll_receive(void)
{
    for (uint8_t i = 0u; i < UART_POLL_RX_PER_TASK; i++)
    {
        uint32_t status = UART_REGS->SR;

        if ((status & USART_SR_RXNE) == 0u)
        {
            return;
        }

        (void)ring_buf_put(&rx_buf, (uint8_t)(UART_REGS->DR & 0xFFu));
    }
}

static void uart_poll_transmit(void)
{
    uint8_t byte;

    for (uint8_t i = 0u; i < UART_POLL_TX_PER_TASK; i++)
    {
        uint32_t spin = 0u;

        if (ring_buf_is_empty(&tx_buf))
        {
            return;
        }

        while ((UART_REGS->SR & USART_SR_TXE) == 0u)
        {
            if (++spin >= UART_TXE_SPIN_LIMIT)
            {
                return;
            }
        }

        if (ring_buf_get(&tx_buf, &byte))
        {
            UART_REGS->DR = byte;
        }
    }
}

void uart_task(void)
{
    if (current_mode == UART_MODE_POLLING)
    {
        uart_poll_receive();
        uart_poll_transmit();
    }
}

bool uart_read(uint8_t *byte)
{
    return ring_buf_get(&rx_buf, byte);
}

bool uart_write(uint8_t byte)
{
    bool done = ring_buf_put(&tx_buf, byte);

    if (done && current_mode == UART_MODE_INTERRUPT)
    {
        UART_REGS->CR1 |= USART_CR1_TXEIE;
    }

    return done;
}

bool uart_write_string(const char *text)
{
    bool done = true;

    if (text == NULL)
    {
        return false;
    }

    while (*text != '\0')
    {
        done = uart_write((uint8_t)*text) && done;
        text++;
    }

    return done;
}

void uart_set_rx_callback(uart_rx_callback_t callback)
{
    rx_callback = callback;
}

uint16_t uart_tx_free(void)
{
    return (uint16_t)(RING_BUF_SIZE - ring_buf_count(&tx_buf));
}

bool uart_rx_available(void)
{
    return !ring_buf_is_empty(&rx_buf);
}

bool uart_tx_busy(void)
{
    return !ring_buf_is_empty(&tx_buf) || ((UART_REGS->SR & USART_SR_TC) == 0u);
}

uint32_t uart_get_baud_rate(void)
{
    return UART_BAUD_RATE;
}

#endif
