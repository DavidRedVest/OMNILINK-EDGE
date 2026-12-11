/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file    ux_device_cdc_acm.c
 * @author  MCD Application Team
 * @brief   USBX Device CDC ACM applicative source file
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2023 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "ux_device_cdc_acm.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "FreeRTOS.h"
#include "task.h"
#include "stream_buffer.h"
#include "semphr.h"

#include "device_manager.h"
#include "board.h"
/* USER CODE END Includes */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define USB_CDC_RX_STREAM_SIZE   (1024U)
#define MIN_BAUDRATE             (9600U)
/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
static UX_SLAVE_CLASS_CDC_ACM *volatile s_cdc_acm = UX_NULL;
static volatile UINT s_tx_status = UX_SUCCESS;

static SemaphoreHandle_t    s_usbx_lock  = NULL;
static SemaphoreHandle_t    s_tx_mutex   = NULL;
static SemaphoreHandle_t    s_tx_sem     = NULL;
static StreamBufferHandle_t s_rx_stream  = NULL;

static UX_SLAVE_CLASS_CDC_ACM_LINE_CODING_PARAMETER CDC_VCP_LineCoding =
{
  115200, /* baud rate */
  0x00,   /* stop bits-1 */
  0x00,   /* parity - none */
  0x08    /* nb. of bits 8 */
};
/* USER CODE END PV */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

void ux_device_cdc_acm_sync_init(void)
{
  if (!s_usbx_lock)
  {
    s_usbx_lock = xSemaphoreCreateMutex();
  }
  if (!s_tx_mutex)
  {
    s_tx_mutex = xSemaphoreCreateMutex();
  }
  if (!s_tx_sem)
  {
    s_tx_sem = xSemaphoreCreateBinary();
  }
  if (!s_rx_stream)
  {
    s_rx_stream = xStreamBufferCreate(USB_CDC_RX_STREAM_SIZE, 1);
  }
}

void ux_device_cdc_acm_lock(void)
{
  if (s_usbx_lock && (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING))
  {
    (void)xSemaphoreTake(s_usbx_lock, portMAX_DELAY);
  }
}

void ux_device_cdc_acm_unlock(void)
{
  if (s_usbx_lock && (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING))
  {
    (void)xSemaphoreGive(s_usbx_lock);
  }
}

static UINT ux_device_class_cdc_acm_write_callback(struct UX_SLAVE_CLASS_CDC_ACM_STRUCT *cdc_acm_inst,
                                                   UINT status,
                                                   ULONG length)
{
  UX_PARAMETER_NOT_USED(cdc_acm_inst);
  UX_PARAMETER_NOT_USED(length);

  s_tx_status = status;
  if (s_tx_sem)
  {
    (void)xSemaphoreGive(s_tx_sem);
  }
  return UX_SUCCESS;
}

static UINT ux_device_class_cdc_acm_read_callback(struct UX_SLAVE_CLASS_CDC_ACM_STRUCT *cdc_acm_inst,
                                                  UINT status,
                                                  UCHAR *data_pointer,
                                                  ULONG length)
{
  UX_PARAMETER_NOT_USED(cdc_acm_inst);

  if ((status == UX_SUCCESS) && (data_pointer != UX_NULL) && (length > 0UL) && (s_rx_stream != NULL))
  {
    (void)xStreamBufferSend(s_rx_stream, data_pointer, (size_t)length, 0);
  }
  return UX_SUCCESS;
}

/* USER CODE END 0 */

/**
 * @brief  USBD_CDC_ACM_Activate
 *         This function is called when insertion of a CDC ACM device.
 * @param  cdc_acm_instance: Pointer to the cdc acm class instance.
 * @retval none
 */
VOID USBD_CDC_ACM_Activate(VOID *cdc_acm_instance)
{
  /* USER CODE BEGIN USBD_CDC_ACM_Activate */
  UX_SLAVE_CLASS_CDC_ACM_CALLBACK_PARAMETER parameter;

  ux_device_cdc_acm_sync_init();

  /* Save the CDC instance */
  s_cdc_acm = (UX_SLAVE_CLASS_CDC_ACM *)cdc_acm_instance;

  parameter.ux_device_class_cdc_acm_parameter_write_callback = ux_device_class_cdc_acm_write_callback;
  parameter.ux_device_class_cdc_acm_parameter_read_callback  = ux_device_class_cdc_acm_read_callback;
  (void)ux_device_class_cdc_acm_ioctl(s_cdc_acm,
                                      UX_SLAVE_CLASS_CDC_ACM_IOCTL_TRANSMISSION_START,
                                      (VOID *)&parameter);
  /* USER CODE END USBD_CDC_ACM_Activate */
}

/**
 * @brief  USBD_CDC_ACM_Deactivate
 *         This function is called when extraction of a CDC ACM device.
 * @param  cdc_acm_instance: Pointer to the cdc acm class instance.
 * @retval none
 */
VOID USBD_CDC_ACM_Deactivate(VOID *cdc_acm_instance)
{
  /* USER CODE BEGIN USBD_CDC_ACM_Deactivate */
  UX_PARAMETER_NOT_USED(cdc_acm_instance);

  /* Reset the cdc acm instance */
  s_cdc_acm = UX_NULL;

  /* Wake any task blocked on TX completion so it does not wait until timeout */
  s_tx_status = UX_ERROR;
  if (s_tx_sem)
  {
    (void)xSemaphoreGive(s_tx_sem);
  }
  /* USER CODE END USBD_CDC_ACM_Deactivate */
}

/**
 * @brief  USBD_CDC_ACM_ParameterChange
 *         This function is invoked to manage the CDC ACM class requests.
 * @param  cdc_acm_instance: Pointer to the cdc acm class instance.
 * @retval none
 */
VOID USBD_CDC_ACM_ParameterChange(VOID *cdc_acm_instance)
{
  /* USER CODE BEGIN USBD_CDC_ACM_ParameterChange */
  UX_SLAVE_CLASS_CDC_ACM *inst = (UX_SLAVE_CLASS_CDC_ACM *)cdc_acm_instance;
  ULONG request;
  UX_SLAVE_TRANSFER *transfer_request;
  UX_SLAVE_DEVICE *device;

  if (inst == UX_NULL)
  {
    return;
  }

  /* Get the pointer to the device. */
  device = &_ux_system_slave->ux_system_slave_device;

  /* Get the pointer to the transfer request associated with the control endpoint. */
  transfer_request = &device->ux_slave_device_control_endpoint.ux_slave_endpoint_transfer_request;

  request = *(transfer_request->ux_slave_transfer_request_setup + UX_SETUP_REQUEST);

  switch (request)
  {
    case UX_SLAVE_CLASS_CDC_ACM_SET_LINE_CODING:
      if (ux_device_class_cdc_acm_ioctl(inst,
                                        UX_SLAVE_CLASS_CDC_ACM_IOCTL_GET_LINE_CODING,
                                        &CDC_VCP_LineCoding) != UX_SUCCESS)
      {
        Error_Handler();
      }

      if (CDC_VCP_LineCoding.ux_slave_class_cdc_acm_parameter_baudrate < MIN_BAUDRATE)
      {
        CDC_VCP_LineCoding.ux_slave_class_cdc_acm_parameter_baudrate = MIN_BAUDRATE;
      }
      break;

    case UX_SLAVE_CLASS_CDC_ACM_GET_LINE_CODING:
      if (ux_device_class_cdc_acm_ioctl(inst,
                                        UX_SLAVE_CLASS_CDC_ACM_IOCTL_SET_LINE_CODING,
                                        &CDC_VCP_LineCoding) != UX_SUCCESS)
      {
        Error_Handler();
      }
      break;

    case UX_SLAVE_CLASS_CDC_ACM_SET_CONTROL_LINE_STATE:
    default:
      break;
  }
  /* USER CODE END USBD_CDC_ACM_ParameterChange */
}

/* USER CODE BEGIN 1 */

static int ux_device_cdc_acm_send(const uint8_t *datas, uint32_t len, int timeout)
{
  if (!datas)
  {
    return -1;
  }
  if (len == 0U)
  {
    return 0;
  }
  if (!s_tx_mutex || !s_tx_sem)
  {
    return -1;
  }

  TickType_t ticks = (timeout < 0) ? portMAX_DELAY : pdMS_TO_TICKS((uint32_t)timeout);

  /* 互斥保护：防止多任务并发发起 USB CDC 发送 */
  if (xSemaphoreTake(s_tx_mutex, ticks) != pdTRUE)
  {
    return -1;
  }

  /* 清空可能残留的完成信号量 */
  (void)xSemaphoreTake(s_tx_sem, 0);
  s_tx_status = UX_ERROR;

  UINT ux_ret = UX_ERROR;
  ux_device_cdc_acm_lock();
  if (s_cdc_acm != UX_NULL)
  {
    ux_ret = ux_device_class_cdc_acm_write_with_callback(s_cdc_acm, (UCHAR *)datas, (ULONG)len);
  }
  ux_device_cdc_acm_unlock();

  if (ux_ret != UX_SUCCESS)
  {
    (void)xSemaphoreGive(s_tx_mutex);
    return -1;
  }

  int ret = 0;
  if (xSemaphoreTake(s_tx_sem, ticks) != pdTRUE)
  {
    /* 发送超时：中止 IN 端点传输并清除 scheduled_write，防止后台任务继续访问已失效缓冲 */
    ux_device_cdc_acm_lock();
    if (s_cdc_acm != UX_NULL)
    {
      s_cdc_acm->ux_slave_class_cdc_acm_scheduled_write = UX_FALSE;
      (void)ux_device_class_cdc_acm_ioctl(s_cdc_acm,
                                          UX_SLAVE_CLASS_CDC_ACM_IOCTL_ABORT_PIPE,
                                          (VOID *)UX_SLAVE_CLASS_CDC_ACM_ENDPOINT_XMIT);
    }
    ux_device_cdc_acm_unlock();
    (void)xSemaphoreTake(s_tx_sem, 0);
    ret = -1;
  }
  else if (s_tx_status != UX_SUCCESS)
  {
    ret = -1;
  }

  (void)xSemaphoreGive(s_tx_mutex);
  return ret;
}

static int ux_device_cdc_acm_getchar(uint8_t *pData, int timeout)
{
  if (!pData || !s_rx_stream)
  {
    return -1;
  }

  TickType_t ticks = (timeout < 0) ? portMAX_DELAY : pdMS_TO_TICKS((uint32_t)timeout);

  if (xStreamBufferReceive(s_rx_stream, pData, 1, ticks) == 1U)
  {
    return 0;
  }
  return -1;
}

static int ux_device_cdc_acm_flush(void)
{
  if (!s_rx_stream)
  {
    return 0;
  }

  int cnt = 0;
  uint8_t tmp[64];
  size_t n;

  while ((n = xStreamBufferReceive(s_rx_stream, tmp, sizeof(tmp), 0)) > 0U)
  {
    cnt += (int)n;
  }
  return cnt;
}

/******************************************************************************/
/* Dev_Mgmt 统一串口设备接口封装                                                 */
/******************************************************************************/

static int USBSerial_Init(struct Dev_Mgmt *pDev, int baud, char parity, int data_bit, int stop_bit)
{
  (void)pDev;
  (void)baud;
  (void)parity;
  (void)data_bit;
  (void)stop_bit;

  ux_device_cdc_acm_sync_init();
  if (!s_usbx_lock || !s_tx_mutex || !s_tx_sem || !s_rx_stream)
  {
    return -1;
  }
  return 0;
}

static int USBSerial_Send(struct Dev_Mgmt *pDev, const uint8_t *datas, uint32_t len, int timeout)
{
  (void)pDev;
  return ux_device_cdc_acm_send(datas, len, timeout);
}

static int USBSerial_GetData(struct Dev_Mgmt *pDev, uint8_t *data, int timeout)
{
  (void)pDev;
  return ux_device_cdc_acm_getchar(data, timeout);
}

static int USBSerial_Flush(struct Dev_Mgmt *pDev)
{
  (void)pDev;
  return ux_device_cdc_acm_flush();
}

Dev_Mgmt g_usbserial_dev =
{
  "usb",
  USBSerial_Init,
  USBSerial_Send,
  USBSerial_GetData,
  USBSerial_Flush,
  NULL
};

/* USER CODE END 1 */
