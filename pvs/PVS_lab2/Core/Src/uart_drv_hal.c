#include "uart_drv.h"

#if UART_USE_HAL

#include "ring_buf.h"

#include "stm32f4xx_hal.h"

#include <stddef.h>

#define UART_GPIO_PORT GPIOC
#define UART_GPIO_MASK (GPIO_PIN_6 | GPIO_PIN_7)

#define UART_POLL_RX_PER_TASK 16u
#define UART_POLL_TX_PER_TASK 16u
#define UART_POLL_TX_TIMEOUT  2u

static UART_HandleTypeDef huart6;
static uart_mode_t        current_mode;
static ring_buf_t         rx_buf;
static ring_buf_t         tx_buf;
static uint8_t            rx_byte;
static uint8_t            tx_byte;
static volatile bool      tx_active;

void HAL_UART_MspInit(UART_HandleTypeDef *handle)
{
    GPIO_InitTypeDef init = { 0 };

    if (handle->Instance != USART6)
    {
        return;
    }

    __HAL_RCC_USART6_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    init.Pin       = UART_GPIO_MASK;
    init.Mode      = GPIO_MODE_AF_PP;
    init.Pull      = GPIO_NOPULL;
    init.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    init.Alternate = GPIO_AF8_USART6;
    HAL_GPIO_Init(UART_GPIO_PORT, &init);

    HAL_NVIC_SetPriority(USART6_IRQn, 0, 0);
}

void USART6_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart6);
}

static void uart_arm_receive(void)
{
    (void)HAL_UART_Receive_IT(&huart6, &rx_byte, 1u);
}

static void uart_start_transmit(void)
{
    uint32_t pmask = __get_PRIMASK();

    __disable_irq();

    if (!tx_active && ring_buf_get(&tx_buf, &tx_byte))
    {
        tx_active = true;
        __set_PRIMASK(pmask);
        (void)HAL_UART_Transmit_IT(&huart6, &tx_byte, 1u);
        return;
    }

    __set_PRIMASK(pmask);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *handle)
{
    if (handle->Instance == USART6)
    {
        (void)ring_buf_put(&rx_buf, rx_byte);
        uart_arm_receive();
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *handle)
{
    if (handle->Instance != USART6)
    {
        return;
    }

    if (ring_buf_get(&tx_buf, &tx_byte))
    {
        (void)HAL_UART_Transmit_IT(&huart6, &tx_byte, 1u);
    }
    else
    {
        tx_active = false;
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *handle)
{
    if (handle->Instance == USART6 && current_mode == UART_MODE_INTERRUPT)
    {
        uart_arm_receive();
    }
}

void uart_init(uart_mode_t mode)
{
    ring_buf_clear(&rx_buf);
    ring_buf_clear(&tx_buf);
    tx_active = false;

    huart6.Instance          = USART6;
    huart6.Init.BaudRate     = UART_BAUD_RATE;
    huart6.Init.WordLength   = UART_WORDLENGTH_8B;
    huart6.Init.StopBits     = UART_STOPBITS_1;
    huart6.Init.Parity       = UART_PARITY_NONE;
    huart6.Init.Mode         = UART_MODE_TX_RX;
    huart6.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart6.Init.OverSampling = UART_OVERSAMPLING_16;
    (void)HAL_UART_Init(&huart6);

    HAL_NVIC_DisableIRQ(USART6_IRQn);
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
        tx_active    = false;
        HAL_NVIC_EnableIRQ(USART6_IRQn);
        uart_arm_receive();
        uart_start_transmit();
    }
    else
    {
        (void)HAL_UART_Abort(&huart6);
        HAL_NVIC_DisableIRQ(USART6_IRQn);
        tx_active    = false;
        current_mode = UART_MODE_POLLING;
    }
}

uart_mode_t uart_get_mode(void)
{
    return current_mode;
}

static void uart_poll_receive(void)
{
    uint8_t byte;

    for (uint8_t i = 0u; i < UART_POLL_RX_PER_TASK; i++)
    {
        if (HAL_UART_Receive(&huart6, &byte, 1u, 0u) != HAL_OK)
        {
            return;
        }

        (void)ring_buf_put(&rx_buf, byte);
    }
}

static void uart_poll_transmit(void)
{
    uint8_t byte;

    for (uint8_t i = 0u; i < UART_POLL_TX_PER_TASK; i++)
    {
        if (!ring_buf_get(&tx_buf, &byte))
        {
            return;
        }

        (void)HAL_UART_Transmit(&huart6, &byte, 1u, UART_POLL_TX_TIMEOUT);
    }
}

void uart_task(void)
{
    if (current_mode == UART_MODE_POLLING)
    {
        uart_poll_receive();
        uart_poll_transmit();
    }
    else
    {
        uart_start_transmit();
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
        uart_start_transmit();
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

bool uart_rx_available(void)
{
    return !ring_buf_is_empty(&rx_buf);
}

bool uart_tx_busy(void)
{
    return !ring_buf_is_empty(&tx_buf) || tx_active;
}

uint32_t uart_get_baud_rate(void)
{
    return UART_BAUD_RATE;
}

#endif /* UART_USE_HAL */
