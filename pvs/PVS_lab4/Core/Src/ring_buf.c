#include "ring_buf.h"
#include "stm32f4xx.h"

#include <stddef.h>

static uint32_t critical_enter(void)
{
    uint32_t pmask = __get_PRIMASK();

    __disable_irq();
    return pmask;
}

static void critical_exit(uint32_t pmask)
{
    __set_PRIMASK(pmask);
}

void ring_buf_clear(ring_buf_t *buf)
{
    uint32_t pmask;

    if (buf == NULL)
    {
        return;
    }

    pmask = critical_enter();
    buf->head  = 0u;
    buf->count = 0u;
    critical_exit(pmask);
}

bool ring_buf_put(ring_buf_t *buf, uint8_t item)
{
    uint32_t pmask;
    bool     done = false;

    if (buf == NULL)
    {
        return false;
    }

    pmask = critical_enter();

    if (buf->count < RING_BUF_SIZE)
    {
        buf->data[buf->head] = item;
        buf->head = (uint16_t)((buf->head + 1u) % RING_BUF_SIZE);
        buf->count++;
        done = true;
    }

    critical_exit(pmask);
    return done;
}

bool ring_buf_get(ring_buf_t *buf, uint8_t *item)
{
    uint32_t pmask;
    bool     done = false;

    if (buf == NULL || item == NULL)
    {
        return false;
    }

    pmask = critical_enter();

    if (buf->count > 0u)
    {
        uint16_t tail = (uint16_t)((buf->head + RING_BUF_SIZE - buf->count) % RING_BUF_SIZE);

        *item = buf->data[tail];
        buf->count--;
        done = true;
    }

    critical_exit(pmask);
    return done;
}

bool ring_buf_is_empty(const ring_buf_t *buf)
{
    return (buf == NULL) || (buf->count == 0u);
}

bool ring_buf_is_full(const ring_buf_t *buf)
{
    return (buf != NULL) && (buf->count >= RING_BUF_SIZE);
}

uint16_t ring_buf_count(const ring_buf_t *buf)
{
    return (buf != NULL) ? buf->count : 0u;
}
