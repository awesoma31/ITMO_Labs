#ifndef RING_BUF_H
#define RING_BUF_H

#include <stdbool.h>
#include <stdint.h>

#ifndef RING_BUF_SIZE
#define RING_BUF_SIZE 128u
#endif

typedef struct
{
    uint8_t  data[RING_BUF_SIZE];
    uint16_t head;
    uint16_t count;
} ring_buf_t;

void     ring_buf_clear(ring_buf_t *buf);
bool     ring_buf_put(ring_buf_t *buf, uint8_t item);
bool     ring_buf_get(ring_buf_t *buf, uint8_t *item);
bool     ring_buf_is_empty(const ring_buf_t *buf);
bool     ring_buf_is_full(const ring_buf_t *buf);
uint16_t ring_buf_count(const ring_buf_t *buf);

#endif /* RING_BUF_H */
