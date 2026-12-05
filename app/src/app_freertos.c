#include "FreeRTOS.h"
#include "task.h"
#include "board.h"

static void StartDefaultTask(void *argument);
static void StartLogTask(void *argument);

/* 栈溢出检测钩子函数 */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    while (1)
    {
    }
}

void MX_FREERTOS_Init(void)
{
    xTaskCreate(
        StartDefaultTask,
        "LedTask",
        256,
        NULL,
        tskIDLE_PRIORITY + 2,
        NULL);

    xTaskCreate(
        StartLogTask,
        "LogTask",
        512,
        NULL,
        tskIDLE_PRIORITY + 1,
        NULL);
}

static void StartDefaultTask(void *argument)
{
    (void)argument;
    while (1)
    {
        board_led_toggle();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

static void StartLogTask(void *argument)
{
    uint8_t c = 0;
    float sum = 3.141592654f;
    (void)argument;

    while (1)
    {
        board_uart4_dma_sendbyte(&c);
        rt_kprintf("UART CNT:%d %lf\r\n", c, sum);
        c++;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
