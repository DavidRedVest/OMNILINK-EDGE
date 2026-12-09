# 中控板 controller_h563（STM32H563RIV6）

## 1. 硬件信息（已实板核对）

| 项 | 内容 |
|---|---|
| 芯片 | STM32H563RIV6：2 MB Flash（双 Bank）、640 KB SRAM（`0x2000_0000` 起连续） |
| 外部晶振（HSE） | 25 MHz |
| LED | PC12（**低电平点亮**，高电平熄灭） |
| LCD（SPI2） | MOSI = PC1、MISO = PC2、SCK = PB10（AF5，SPI2 时钟源 `PLL1Q`）；控制脚 CS = PD11、RS = PD12、RESET = PB4、PWM/背光 = PB11 |
| USART2 | TX = PA2、RX = PA3（AF7，115200 8N1；GPDMA1 Ch0 TX / Ch2 RX；中断优先级 5；当前 `rt_kprintf` 输出到 USART2） |
| UART4 | TX = PA0、RX = PA1（AF8，115200 8N1；GPDMA1 Ch3 TX / Ch1 RX；中断优先级 5） |
| USB | USB FS 设备（DM = PA11、DP = PA12，芯片固定引脚；P7 阶段接入） |
| 调试/烧录 | SWD，J-Link 器件名 `STM32H563RI` |

待补充：RS485 收发芯片对应的串口及 DE/RE 控制引脚（P6 阶段确认）。

引脚复用功能（AF 编号）以数据手册 DS14258 的复用功能表为准。

## 2. 时钟方案（已落地：方案 A）

USB FS 需要精确的 48 MHz。H563 的 USB 时钟（`RCC_CCIPR4.USBSEL`）可独立选择 `PLL1Q`、`PLL3Q` 或 `HSI48`。

| 方案 | PLL 配置（HSE = 25 MHz） | SYSCLK | USB 48 MHz | 状态 |
|---|---|---|---|---|
| **A：单 PLL（当前采用）** | PLL1：M=5（VCI 5 MHz，`VCIRANGE_2`）、N=96（VCO 480 MHz，`VCORANGE_WIDE`）、P=2、Q=10 | **240 MHz** | **PLL1Q = 48 MHz** | **已实现并验证** |
| B：双 PLL | PLL1：M=5、N=100、P=2；PLL3：M=5、N=96、Q=10 | 250 MHz | PLL3Q = 48 MHz | 备选 |
| C：HSI48 + CRS | PLL1 任意配置 | 任意 | HSI48 + CRS | 备选 |

已落实的关键配置（`board/src/board.c`）：
- `HSE_VALUE = 25000000UL`（`board/config/stm32h5xx_hal_conf.h`）；
- `PWR_REGULATOR_VOLTAGE_SCALE0` + `FLASH_LATENCY_5` + `FLASH_PROGRAMMING_DELAY_2`；
- `HAL_RCCEx_PeriphCLKConfig()` 选择 `RCC_USBCLKSOURCE_PLL1Q`（自动使能 `PLL1Q` 输出，SPI2 也共用 `PLL1Q`）；
- P7 启用 USB 外设前需补充 `HAL_PWREx_EnableVddUSB()`。

## 3. 阶段状态与移植清单

### 3.1 P1：裸机基础与外设验证（已完成，2026-12-04）

- [x] 扁平标准 `CMakeLists.txt` 工程模板（`debug` / `release` 预设、零警告编译）
- [x] 240 MHz 系统时钟 + 48 MHz `PLL1Q` + PC12 LED 闪烁实板验证
- [x] SPI2 LCD 底层与图形/字库显示（`board/lcd/`；**为满足 LCD 汉字显示动态内存需求**，链接脚本 `board/linker/STM32H563xx_FLASH.ld.in` 中 `_Min_Heap_Size` 已由 `0x200` 调整为 `0x2000` / 8 KB）
- [x] USART2 / UART4 + GPDMA1（Ch0~Ch3）+ `rt_kprintf` + `syscalls.c`（`board/uart/`）
- [x] 板级私有外设句柄隔离至 `board/src/board_handles.h`（`board/CMakeLists.txt` 设为 `PRIVATE` include，不暴露给 `app/`）

### 3.2 当前板级文件布局

- `board/config/stm32h5xx_hal_conf.h`：纯净 HAL 配置（`HSE_VALUE = 25000000UL`）
- `board/config/FreeRTOSConfig.h`：FreeRTOS 内核配置（`#include "stm32h5xx.h"` 提供 `__NVIC_PRIO_BITS` 与 `SystemCoreClock`，`heap_4` 堆 256 KB）
- `board/include/board.h`：对 `app/` 暴露的统一接口（不含 HAL 头）
- `board/src/board_handles.h`：板级内部私有外设句柄声明（`hspi2`、`huart2/4`、`handle_GPDMA1_Channel0~3`、`htim6`）
- `board/src/board.c`、`bsp_led.c`、`stm32h5xx_hal_timebase_tim.c`（TIM6 1 kHz HAL 时基）、`stm32h5xx_it.c`、`stm32h5xx_hal_msp.c`、`system_stm32h5xx.c`
- `board/lcd/`：SPI2 LCD 与绘图/字库（对外在 `board.h` 提供 `board_lcd_draw_string()`）
- `board/uart/`：USART2/UART4 + GPDMA1 + `device_manager.h/.c`（`Dev_Mgmt` 统一串口设备接口，TX：`txMutex` + DMA + `TxCplt` 二值信号量 + 超时 `Abort`；RX：`ReceiveToIdle_DMA` + `StreamBuffer` 整块搬运 + 错误自恢复）+ `rt_kprintf` + `syscalls.c`

### 3.3 P3：FreeRTOS 移植清单（编译已通过，待实板验证）

1. **放入源码（`third_party/freertos/`）并更新 `third_party/CMakeLists.txt`**：
   - [x] 放入 FreeRTOSv202604.01-LTS（Kernel V11.3.1）并添加 `third_party/freertos/VERSION`；
   - [x] 在 `third_party/CMakeLists.txt` 新增独立 `freertos` 静态库（`PRIVATE -w`），使用 `portable/GCC/ARM_CM33_NTZ/non_secure/` 与 `portable/MemMang/heap_4.c`，并由 `board/CMakeLists.txt` 链接；
   - [x] `target_include_directories(freertos SYSTEM PUBLIC ... "${PROJECT_SOURCE_DIR}/board/config")`，并以 `SYSTEM PRIVATE` 仅引入 CMSIS 头文件（不拉入 HAL）。
2. **新增 `board/config/FreeRTOSConfig.h`**：
   - [x] 通过 `#if !defined(__ASSEMBLER__)` 引入 `stm32h5xx.h`，直接使用 `__NVIC_PRIO_BITS` 与 `configCPU_CLOCK_HZ = SystemCoreClock`（240 MHz）；
   - [x] `configENABLE_FPU = 1`、`configENABLE_MPU = 0`、`configENABLE_TRUSTZONE = 0`、`configRUN_FREERTOS_SECURE_ONLY = 1`（STM32H5 TZEN=0）；
   - [x] `configLIBRARY_LOWEST_INTERRUPT_PRIORITY = 15`、`configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5`（与 USART2/UART4/GPDMA1 的 NVIC 优先级 `5` 对齐）；
   - [x] `ARM_CM33_NTZ/non_secure` 移植层已直接实现 `SVC_Handler` / `PendSV_Handler` / `SysTick_Handler`，无需宏映射。
3. **迁移 HAL 时基到 TIM6（避免与 FreeRTOS SysTick 冲突）**：
   - [x] 新增 `board/src/stm32h5xx_hal_timebase_tim.c`，使用 **TIM6**（1 kHz，中断优先级最低 15）；
   - [x] 在 `board/src/board_handles.h` 声明 `extern TIM_HandleTypeDef htim6;`；
   - [x] 在 `board/src/stm32h5xx_it.c` 启用 `TIM6_IRQHandler`，屏蔽裸机 `SVC_Handler`、`PendSV_Handler`、`SysTick_Handler`。
4. **异步串口驱动（`Dev_Mgmt` + DMA + IDLE + `StreamBuffer`）**：
   - [x] 新增 `board/uart/device_manager.h/.c`，以 `Dev_Mgmt` 统一封装 `uart2` / `uart4`；
   - [x] TX 采用 `txMutex` + `HAL_UART_Transmit_DMA` + `TxCplt` 二值信号量 + 超时 `HAL_UART_AbortTransmit`；
   - [x] RX 采用 `HAL_UARTEx_ReceiveToIdle_DMA` + 每串口独立 `old_pos` + 512 B FreeRTOS `StreamBuffer` 整块搬运 + `HAL_UART_ErrorCallback` 轻量清标志重启接收；所有 ISR 回调补全 `portYIELD_FROM_ISR`。
5. **验收**：
   - [x] 在 `app/src/app_freertos.c` 创建 `LedTask`（500 ms）+ `ch1_uart2_tx_task`（512 words）+ `ch2_uart4_rx_task`（512 words，收包后 LCD 显示），`debug` / `release` 编译零警告且 `.map` 确认全部中断向量正确链接；
   - [ ] 烧录至实板验证多任务与 USART2/UART4 收发并发运行；
   - 注意排查 `board_delay()` 在调度器启动前（`HAL_Delay`）与启动后（`vTaskDelay`）的区分，以及后续恢复 `rt_kprintf` 时接回 `myputstr`（调度器前轮询、启动后走异步发送）；
   - 注意 LCD 汉字显示使用标准 C 库堆（链接脚本 `_Min_Heap_Size = 0x2000`），与 FreeRTOS `heap_4.c` 独立；多任务下若并发调用 LCD 汉字绘制需加锁保护（或后续由 LVGL 统一管理）。

## 4. 编译与烧录

```sh
cmake --preset debug
cmake --build --preset debug                      # 输出到 build/debug/out/
cmake --build --preset debug --target flash-app   # J-Link 烧录 app.bin
```

## 5. Flash 分区

定义在根目录 `CMakeLists.txt`（全工程唯一定义处），说明见 `docs/requirements.md` 5.3 节。P1–P3 阶段没有 bootloader，app 直接链接到 `0x0800_0000`。
