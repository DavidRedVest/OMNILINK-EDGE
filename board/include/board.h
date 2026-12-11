#ifndef BOARD_H_
#define BOARD_H_

#include <stdint.h>
void rt_kprintf(const char *fmt, ...);

void board_init(void);
void board_delay(uint32_t time_ms);
void Error_Handler(void);

void board_led_on(void);
void board_led_off(void);
void board_led_toggle(void);
void board_uart2_dma_sendbyte(uint8_t *c);
void board_uart4_dma_sendbyte(uint8_t *c);

void board_lcd_draw_string(uint32_t x, uint32_t y, const char *str, uint32_t front_color, uint32_t back_color);

void board_usb_start(void);
void board_usb_tasks_run(void);

#endif
