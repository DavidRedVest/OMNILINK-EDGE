#ifndef BOARD_H_
#define BOARD_H_

#include <stdint.h>
#include "bsp_led.h"


void board_init(void);
void board_delay(uint32_t time_ms);
void Error_Handler(void);

#endif
