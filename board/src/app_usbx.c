/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file    app_usbx.c
 * @author  MCD Application Team
 * @brief   USBX applicative file
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2025 STMicroelectronics.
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
#include "app_usbx.h"
#include "board.h"
#include "ux_port.h"
#include "ux_device_descriptors.h"
#include "ux_device_cdc_acm.h"
#include "ux_dcd_stm32.h"

PCD_HandleTypeDef hpcd_USB_DRD_FS;

/**
 * @brief  Application USBX Initialization.
 * @param  memory_ptr: unused in standalone mode
 * @retval status
 */
UINT MX_USBX_Init(VOID *memory_ptr)
{
  UX_PARAMETER_NOT_USED(memory_ptr);

  if (MX_USBX_Device_Init() != UX_SUCCESS)
  {
    Error_Handler();
  }

  /* STM32H563 独立 VDDUSB 电源：先使能电压检测器，再使能 VDDUSB 隔离解除 */
  HAL_PWREx_EnableUSBVoltageDetector();
  HAL_PWREx_EnableVddUSB();

  hpcd_USB_DRD_FS.Instance = USB_DRD_FS;
  hpcd_USB_DRD_FS.Init.dev_endpoints = 8;
  hpcd_USB_DRD_FS.Init.speed = USBD_FS_SPEED;
  hpcd_USB_DRD_FS.Init.phy_itface = PCD_PHY_EMBEDDED;
  hpcd_USB_DRD_FS.Init.Sof_enable = DISABLE;
  hpcd_USB_DRD_FS.Init.low_power_enable = DISABLE;
  hpcd_USB_DRD_FS.Init.lpm_enable = DISABLE;
  hpcd_USB_DRD_FS.Init.battery_charging_enable = DISABLE;
  hpcd_USB_DRD_FS.Init.vbus_sensing_enable = DISABLE;
  hpcd_USB_DRD_FS.Init.bulk_doublebuffer_enable = DISABLE;
  hpcd_USB_DRD_FS.Init.iso_singlebuffer_enable = DISABLE;
  if (HAL_PCD_Init(&hpcd_USB_DRD_FS) != HAL_OK)
  {
    Error_Handler();
  }

  /* 跳过前 64 B (0x00~0x3F) 的 8 端点 BTABLE，从 0x40 起按 4 B 对齐分配 PMA 缓冲 */
  HAL_PCDEx_PMAConfig(&hpcd_USB_DRD_FS, 0x00,                     PCD_SNG_BUF, 0x40);  /* EP0 OUT: 0x40 ~ 0x7F (64 B) */
  HAL_PCDEx_PMAConfig(&hpcd_USB_DRD_FS, 0x80,                     PCD_SNG_BUF, 0x80);  /* EP0 IN : 0x80 ~ 0xBF (64 B) */
  HAL_PCDEx_PMAConfig(&hpcd_USB_DRD_FS, USBD_CDCACM_EPINCMD_ADDR, PCD_SNG_BUF, 0xC0);  /* EP2 IN : 0xC0 ~ 0xFF (MPS=8 B) */
  HAL_PCDEx_PMAConfig(&hpcd_USB_DRD_FS, USBD_CDCACM_EPOUT_ADDR,   PCD_SNG_BUF, 0x100); /* EP1 OUT: 0x100 ~ 0x13F (64 B) */
  HAL_PCDEx_PMAConfig(&hpcd_USB_DRD_FS, USBD_CDCACM_EPIN_ADDR,    PCD_SNG_BUF, 0x140); /* EP1 IN : 0x140 ~ 0x17F (64 B) */

  if (ux_dcd_stm32_initialize((ULONG)USB_DRD_FS, (ULONG)&hpcd_USB_DRD_FS) != UX_SUCCESS)
  {
    Error_Handler();
  }

  return UX_SUCCESS;
}

void board_usb_start(void)
{
  ux_device_cdc_acm_sync_init();
  if (HAL_PCD_Start(&hpcd_USB_DRD_FS) != HAL_OK)
  {
    Error_Handler();
  }
}

void board_usb_tasks_run(void)
{
  ux_device_cdc_acm_lock();
  ux_system_tasks_run();
  ux_device_cdc_acm_unlock();
}

void HAL_PCD_MspInit(PCD_HandleTypeDef *pcdHandle)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  if (pcdHandle->Instance == USB_DRD_FS)
  {
    /* USB 48 MHz 时钟源已在 SystemClock_Config() 配置为 PLL1Q，此处不重复修改 */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**USB GPIO Configuration
    PA11     ------> USB_DM
    PA12     ------> USB_DP
    */
    GPIO_InitStruct.Pin = GPIO_PIN_11 | GPIO_PIN_12;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF10_USB;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USB_DRD_FS clock enable */
    __HAL_RCC_USB_CLK_ENABLE();

    /* USB_DRD_FS interrupt Init（优先级 5，与 FreeRTOS MAX_SYSCALL 对齐） */
    HAL_NVIC_SetPriority(USB_DRD_FS_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(USB_DRD_FS_IRQn);
  }
}

void HAL_PCD_MspDeInit(PCD_HandleTypeDef *pcdHandle)
{
  if (pcdHandle->Instance == USB_DRD_FS)
  {
    /* Peripheral clock disable */
    __HAL_RCC_USB_CLK_DISABLE();

    /**USB GPIO Configuration
    PA11     ------> USB_DM
    PA12     ------> USB_DP
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_11 | GPIO_PIN_12);

    /* USB_DRD_FS interrupt Deinit */
    HAL_NVIC_DisableIRQ(USB_DRD_FS_IRQn);
  }
}
