

/* Includes ------------------------------------------------------------------*/
#include "board.h"

/* Private functions ---------------------------------------------------------*/

/**
  * @brief  Main program
  * @param  None
  * @retval None
  */
int main(void)
{
	uint8_t c = 0;
	float sum = 3.141592654;
  board_init();


  /* Infinite loop */
  while (1)
  {
    board_led_toggle();
    
    //board_uart2_dma_sendbyte(&c);
    board_uart4_dma_sendbyte(&c);
    rt_kprintf("UART CNT:%d %lf\r\n",c,sum);
    board_delay(500);
    c++;
  }
}
