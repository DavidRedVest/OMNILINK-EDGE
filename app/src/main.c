/* Includes ------------------------------------------------------------------*/
#include "board.h"
#include "FreeRTOS.h"
#include "task.h"

void MX_FREERTOS_Init(void);

/**
  * @brief  Main program
  * @param  None
  * @retval None
  */
int main(void)
{
    board_init();

    MX_FREERTOS_Init();
    vTaskStartScheduler();

    /* 正常情况下不会执行到这里 */
    while (1)
    {
    }
}
