#include "ringbuffer.h"

void ringbuffer_init(ringbuffer_t *rb, uint8_t *buffer, size_t size) {
    if (!rb || !buffer || size == 0) return;
    rb->buffer = buffer;
    rb->size   = size;
    rb->head   = 0;
    rb->tail   = 0;
}

void ringbuffer_reset(ringbuffer_t *rb) {
    if (!rb) return;
    rb->head = 0;
    rb->tail = 0;
}

bool ringbuffer_is_full(const ringbuffer_t *rb) {
    if (!rb) return false;
    return ((rb->head + 1) % rb->size) == rb->tail;
}

bool ringbuffer_is_empty(const ringbuffer_t *rb) {
    if (!rb) return true;
    return rb->head == rb->tail;
}

size_t ringbuffer_available_data(const ringbuffer_t *rb) {
    if (!rb) return 0;
    if (rb->head >= rb->tail) {
        return rb->head - rb->tail;
    }
    return rb->size - (rb->tail - rb->head);
}

size_t ringbuffer_available_space(const ringbuffer_t *rb) {
    if (!rb) return 0;
    return (rb->size - 1) - ringbuffer_available_data(rb);
}

bool ringbuffer_write_byte(ringbuffer_t *rb, uint8_t data) {
    if (!rb || ringbuffer_is_full(rb)) return false;
    rb->buffer[rb->head] = data;
    rb->head = (rb->head + 1) % rb->size;
    return true;
}

bool ringbuffer_read_byte(ringbuffer_t *rb, uint8_t *data) {
    if (!rb || !data || ringbuffer_is_empty(rb)) return false;
    *data = rb->buffer[rb->tail];
    rb->tail = (rb->tail + 1) % rb->size;
    return true;
}

size_t ringbuffer_write(ringbuffer_t *rb, const uint8_t *data, size_t length) {
    if (!rb || !data || length == 0) return 0;
    size_t written = 0;
    while (written < length && !ringbuffer_is_full(rb)) {
        rb->buffer[rb->head] = data[written++];
        rb->head = (rb->head + 1) % rb->size;
    }
    return written;
}

size_t ringbuffer_read(ringbuffer_t *rb, uint8_t *data, size_t max_length) {
    if (!rb || !data || max_length == 0) return 0;
    size_t bytes_read = 0;
    while (bytes_read < max_length && !ringbuffer_is_empty(rb)) {
        data[bytes_read++] = rb->buffer[rb->tail];
        rb->tail = (rb->tail + 1) % rb->size;
    }
    return bytes_read;
}
