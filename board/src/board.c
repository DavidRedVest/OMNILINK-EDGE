#include "board.h"


#include "stm32h5xx_hal.h"

#include "bsp_led.h"
#include "spi_lcd.h"
#include "draw.h"
#include "bsp_lcd.h"
#include "bsp_uart.h"
#include "gpdma.h"
#include "board_handles.h" 

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

static SemaphoreHandle_t s_lcd_mutex = NULL;

static void SystemClock_Config(void);

void board_init(void)
{
    HAL_Init();

    /* Configure the System clock to have a frequency of 240 MHz */
    SystemClock_Config();

    /*.preipherals init */
    bsp_led_init();

    bsp_lcd_init();

    //init lcd function
    LCD_Init(1);
    Draw_Init();
    Draw_Clear(0);
    //test lcd
    //bsp_test_lcd();

    //uart dma init
    MX_GPDMA1_Init();
    MX_USART2_UART_Init();
    MX_UART4_Init();

    /* 必须在所有 HAL 外设初始化完成后再创建 FreeRTOS 对象：
     * 调度器启动前调用 FreeRTOS API 会将 BASEPRI 置为 MAX_SYSCALL 优先级，
     * 会屏蔽低优先级的 TIM6 HAL 时基中断，直到 vTaskStartScheduler() 启动。 */
    s_lcd_mutex = xSemaphoreCreateMutex();
}

void board_delay(uint32_t time_ms)
{
    HAL_Delay(time_ms);
}

void board_led_on(void)
{
  bsp_led_on();
}
void board_led_off(void)
{
  bsp_led_off();
}
void board_led_toggle(void)
{
  bsp_led_toggle();
}

void board_uart2_dma_sendbyte(uint8_t *c)
{
  HAL_UART_Transmit_DMA(&huart2, c, 1);
}
void board_uart4_dma_sendbyte(uint8_t *c)
{
  HAL_UART_Transmit_DMA(&huart4, c, 1);
}

static void lcd_lock(void)
{
    if (s_lcd_mutex && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        xSemaphoreTake(s_lcd_mutex, portMAX_DELAY);
    }
}

static void lcd_unlock(void)
{
    if (s_lcd_mutex && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        xSemaphoreGive(s_lcd_mutex);
    }
}

void board_lcd_draw_string(uint32_t x, uint32_t y, const char *str, uint32_t front_color, uint32_t back_color)
{
    lcd_lock();
    Draw_String(x, y, (char *)str, front_color, back_color);
    lcd_unlock();
}


static void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);
  while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /* HSE = 25 MHz -> VCI = 5 MHz -> VCO = 480 MHz -> SYSCLK = 240 MHz, PLL1Q = 48 MHz */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource  = RCC_PLL1_SOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM       = 5;
  RCC_OscInitStruct.PLL.PLLN       = 96;
  RCC_OscInitStruct.PLL.PLLP       = 2;
  RCC_OscInitStruct.PLL.PLLQ       = 10;
  RCC_OscInitStruct.PLL.PLLR       = 2;
  RCC_OscInitStruct.PLL.PLLRGE     = RCC_PLL1_VCIRANGE_2;    /* 4 ~ 8 MHz */
  RCC_OscInitStruct.PLL.PLLVCOSEL  = RCC_PLL1_VCORANGE_WIDE; /* 192 ~ 836 MHz */
  RCC_OscInitStruct.PLL.PLLFRACN   = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                   | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2
                                   | RCC_CLOCKTYPE_PCLK3;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }

  __HAL_FLASH_SET_PROGRAM_DELAY(FLASH_PROGRAMMING_DELAY_2);

  /* 选择 PLL1Q (48 MHz) 作为 USB 时钟源（内部会自动使能 PLL1Q 输出） */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USB;
  PeriphClkInitStruct.UsbClockSelection    = RCC_USBCLKSOURCE_PLL1Q;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
}
void Error_Handler(void)
{
  /* User may add here some code to deal with this error */
  while(1)
  {
  }
}


