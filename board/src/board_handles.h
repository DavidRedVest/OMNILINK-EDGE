#ifndef BOARD_HANDLES_H_
#define BOARD_HANDLES_H_

#include "stm32h5xx_hal.h"

// new add define
extern SPI_HandleTypeDef hspi2;
extern UART_HandleTypeDef huart4;
extern UART_HandleTypeDef huart2;

extern DMA_HandleTypeDef handle_GPDMA1_Channel3;
extern DMA_HandleTypeDef handle_GPDMA1_Channel1;
extern DMA_HandleTypeDef handle_GPDMA1_Channel2;
extern DMA_HandleTypeDef handle_GPDMA1_Channel0;
extern TIM_HandleTypeDef htim6;
extern PCD_HandleTypeDef hpcd_USB_DRD_FS;

#endif
