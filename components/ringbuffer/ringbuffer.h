#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/**
 * @brief 工业嵌入式环形缓冲区结构体 (FIFO)
 */
typedef struct {
    uint8_t *buffer;
    size_t   size;
    size_t   head;
    size_t   tail;
} ringbuffer_t;

void   ringbuffer_init(ringbuffer_t *rb, uint8_t *buffer, size_t size);
void   ringbuffer_reset(ringbuffer_t *rb);
bool   ringbuffer_is_full(const ringbuffer_t *rb);
bool   ringbuffer_is_empty(const ringbuffer_t *rb);
size_t ringbuffer_available_data(const ringbuffer_t *rb);
size_t ringbuffer_available_space(const ringbuffer_t *rb);
bool   ringbuffer_write_byte(ringbuffer_t *rb, uint8_t data);
bool   ringbuffer_read_byte(ringbuffer_t *rb, uint8_t *data);
size_t ringbuffer_write(ringbuffer_t *rb, const uint8_t *data, size_t length);
size_t ringbuffer_read(ringbuffer_t *rb, uint8_t *data, size_t max_length);

#endif /* RINGBUFFER_H */
