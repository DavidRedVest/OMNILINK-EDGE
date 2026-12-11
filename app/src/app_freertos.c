#include "FreeRTOS.h"
#include "task.h"
#include "board.h"
#include "device_manager.h"
#include <string.h>
#include <stdio.h>

static void StartDefaultTask(void *argument);
// static void StartLogTask(void *argument);

static void CH1_UART2_TxTaskFunction(void *pvParameters);
static void CH2_UART4_RxTaskFunction(void *pvParameters);

static void USBX_Core_Task(void *argument);
static void USB_Loopback_Task(void *pvParameters);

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
    /*1.在创建任务前统一初始化串口设备
     * 创建 StreamBUffer/信号量/互斥锁 并启动DMA接收
     */
    PDev_Mgmt pUart2 = GetUARTDevice("uart2");
    PDev_Mgmt pUart4 = GetUARTDevice("uart4");
    PDev_Mgmt pUsb   = GetUARTDevice("usb");
    if (!pUart2 || pUart2->Init(pUart2, 115200, 'N', 8, 1) != 0)
    {
        Error_Handler();
    }
    if (!pUart4 || pUart4->Init(pUart4, 115200, 'N', 8, 1) != 0)
    {
        Error_Handler();
    }
    if (!pUsb || pUsb->Init(pUsb, 115200, 'N', 8, 1) != 0)
    {
        Error_Handler();
    }

    xTaskCreate(
        StartDefaultTask,
        "LedTask",
        200,
        NULL,
        tskIDLE_PRIORITY + 2,
        NULL);
#if 0
    xTaskCreate(
        StartLogTask,
        "LogTask",
        200,
        NULL,
        tskIDLE_PRIORITY + 1,
        NULL);
#endif
    xTaskCreate(
        CH1_UART2_TxTaskFunction,
        "ch1_uart2_tx_task",
        512,
        pUart2,
        tskIDLE_PRIORITY + 2,
        NULL);

    xTaskCreate(
        CH2_UART4_RxTaskFunction,
        "ch2_uart4_rx_task",
        512,
        pUart4,
        tskIDLE_PRIORITY + 2,
        NULL);

    xTaskCreate(
        USBX_Core_Task,
        "USBX_Core_Task",
        512,
        NULL,
        tskIDLE_PRIORITY + 3,
        NULL);

    xTaskCreate(
        USB_Loopback_Task,
        "usb_loopback_task",
        512,
        pUsb,
        tskIDLE_PRIORITY + 2,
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
#if 0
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
#endif

static void CH1_UART2_TxTaskFunction(void *pvParameters)
{
    uint8_t c = 0;
    struct Dev_Mgmt *pdev = (PDev_Mgmt)pvParameters;

    while (1)
    {
        /* send data */
        pdev->Send(pdev, &c, 1, 100);
        vTaskDelay(500);
        c++;
    }
}

static void CH2_UART4_RxTaskFunction(void *pvParameters)
{
    uint8_t c = 0;
    int cnt = 0;
    char buf[50];
    int err;

    struct Dev_Mgmt *pdev = (PDev_Mgmt)pvParameters;

    while (1)
    {
        /* 接收数据 */
        err = pdev->RecvByte(pdev, &c, 200);

        if (err == 0)
        {
            // sprintf(buf, "Recv : 0x%02x, Cnt : %d", c, cnt++);
            snprintf(buf, sizeof(buf), "Recv : 0x%02x, Cnt : %d", c, cnt++);
            board_lcd_draw_string(0, 0, buf, 0x0000ff00, 0);
        }
        else
        {
            // HAL_UART_DMAStop(&huart4);
        }
    }
}

static void USBX_Core_Task(void *argument)
{
    (void)argument;

    /* 调度器与任务均已就绪后再开启 USB DP 上拉，通知主机枚举 */
    board_usb_start();

    while (1)
    {
        board_usb_tasks_run();
        vTaskDelay(pdMS_TO_TICKS(1)); // 1~5ms 皆可
    }
}

static void USB_Loopback_Task(void *pvParameters)
{
    PDev_Mgmt pdev = (PDev_Mgmt)pvParameters;
    uint8_t buf[256];
    uint32_t total_rx = 0;
    uint32_t total_err = 0;
    char lcd_line[48];

    while (1)
    {
        uint8_t b = 0;
        /* 阻塞等待本批首字节 */
        if (pdev->RecvByte(pdev, &b, 500) != 0)
        {
            continue;
        }

        uint32_t len = 0;
        buf[len++] = b;

        /* 非阻塞合并 StreamBuffer 中已就绪字节，兼顾单字节回显与大包吞吐 */
        while ((len < sizeof(buf)) && (pdev->RecvByte(pdev, &b, 0) == 0))
        {
            buf[len++] = b;
        }

        if (pdev->Send(pdev, buf, len, 1000) == 0)
        {
            total_rx += len;
        }
        else
        {
            total_err++;
        }

        snprintf(lcd_line, sizeof(lcd_line), "USB RX:%lu E:%lu   ",
                 (unsigned long)total_rx, (unsigned long)total_err);
        board_lcd_draw_string(0, 24, lcd_line, 0x0000ffff, 0);
    }
}