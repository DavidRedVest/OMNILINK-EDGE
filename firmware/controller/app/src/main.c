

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

  board_init();


  /* Infinite loop */
  while (1)
  {
    bsp_led_toggle();
    board_delay(1000);
  }
}
