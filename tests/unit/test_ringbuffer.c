#include "ringbuffer.h"
#include <assert.h>

/**
 * @brief 环形缓冲区基础入队出队自测
 */
int test_ringbuffer_basic(void) {
    uint8_t raw_buf[16];
    ringbuffer_t rb;

    ringbuffer_init(&rb, raw_buf, sizeof(raw_buf));

    if (!ringbuffer_is_empty(&rb)) return -1;
    if (ringbuffer_is_full(&rb))   return -2;

    // 写入单字节
    if (!ringbuffer_write_byte(&rb, 0xAB)) return -3;
    if (ringbuffer_is_empty(&rb))          return -4;

    // 读出单字节
    uint8_t val = 0;
    if (!ringbuffer_read_byte(&rb, &val))  return -5;
    if (val != 0xAB)                       return -6;
    if (!ringbuffer_is_empty(&rb))         return -7;

    return 0; // PASS
}
