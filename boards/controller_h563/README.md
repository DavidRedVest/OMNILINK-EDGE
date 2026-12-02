# 中控板 controller_h563（STM32H563RIV6）

## 1. 硬件信息

| 项 | 内容 |
|---|---|
| 芯片 | STM32H563RIV6：2 MB Flash（双 Bank）、640 KB SRAM（`0x2000_0000` 起连续） |
| 外部晶振（HSE） | 25 MHz |
| LED | PC12 |
| USART2 | TX = PA2，RX = PA3 |
| UART4 | TX = PA0，RX = PA1 |
| USB | USB FS 设备（DM = PA11，DP = PA12，芯片固定引脚） |
| 调试/烧录 | SWD，J-Link 器件名 `STM32H563RI` |

待补充：LED 点亮电平（高/低有效）；USART2、UART4 哪个接 RS485、哪个用作调试串口；RS485 收发芯片的 DE/RE 引脚。

引脚复用功能（AF 编号）以数据手册 DS14258 的复用功能表为准。

## 2. 时钟方案（考虑 USB 48 MHz）

USB FS 需要精确的 48 MHz。H563 的 USB 时钟（`RCC_CCIPR4.USBSEL`）可以选择 **PLL1Q、PLL3Q 或 HSI48**，**不必和 CPU 共用同一个 PLL 输出**。因此 CPU 频率不一定要为了 USB 降低。

HSE = 25 MHz 时的三种可选方案（分频系数需与 RM0481 / CubeMX 时钟树工具核对）：

| 方案 | PLL 配置 | SYSCLK | USB 48 MHz | 特点 |
|---|---|---|---|---|
| **A：单 PLL（推荐）** | PLL1：M=5（5 MHz）、N=96（VCO 480 MHz）、P=2、Q=10 | 240 MHz | PLL1Q = 480/10 = 48 | 只配一个 PLL，最简单；CPU 比最高频率低 4% |
| B：双 PLL | PLL1：M=5、N=100（VCO 500 MHz）、P=2；PLL3：M=5、N=96、Q=10 | 250 MHz（最高） | PLL3Q = 48 | CPU 跑满，多配一个 PLL |
| C：HSI48 + CRS | PLL1 任意配置 | 任意 | HSI48，由 CRS 按 USB SOF 自动校准 | 不占 PLL；需要额外配置 CRS |

推荐方案 A，和你「CPU 不用最高频率」的想法一致，而且 240 MHz 和 48 MHz 都由晶振精确分出。配置要点：

- PLL1 输入 5 MHz，对应输入范围 `RCC_PLL1_VCIRANGE_2`（4–8 MHz）；VCO 480 MHz 使用宽范围 VCO（`RCC_PLL1_VCORANGE_WIDE`）；
- 确认 PLL1 的 Q 输出已使能（PLL1QEN），USB 时钟源选择 PLL1Q；
- 240 MHz 需要电压等级 VOS0 和 Flash 等待周期 `FLASH_LATENCY_5`（以 RM0481 为准）；
- USB 使用前还要调用 `HAL_PWREx_EnableVddUSB()` 使能 USB 供电（P7 阶段）。

## 3. 移植清单（P1：裸机点灯）

### 3.1 当前状态（2026-12-02）

文件已从原工程放入下表位置，可以编译通过（Debug / Release 均无警告）。以下内容仍是 ST Nucleo 例程的原样，**需要按本板子修改后才能在板子上正常运行**：

| 位置 | 现状 | 需要改成 |
|---|---|---|
| `config/stm32h5xx_hal_conf.h` | `HSE_VALUE` = 8 MHz；几乎启用了全部 HAL 模块 | `HSE_VALUE` = `25000000UL`；只启用用到的模块（可选，不影响正确性） |
| `firmware/controller/app/src/main.c` → `SystemClock_Config()` | `RCC_HSE_BYPASS_DIGITAL`（Nucleo 由 ST-LINK 提供 8 MHz 时钟），PLLM=4、PLLN=250 | 本板是 25 MHz 晶振：`RCC_HSE_ON`；PLL 参数按第 2 节方案 A（M=5、N=96、P=2、Q=10，`RCC_PLL1_VCIRANGE_2`） |
| `main.c` 主循环 | LED 代码被注释掉了（原来调用 Nucleo 的 BSP） | PC12 的 GPIO 初始化和翻转 |
| `SystemClock_Config()`、`Error_Handler()` | 在 `main.c` 中 | 建议移到 `src/board.c`，由 `board_init()` 调用（可选） |

不改 `HSE_BYPASS_DIGITAL` 的话，HSE 起振失败，程序会停在 `Error_Handler()` 的死循环里。

### 3.2 文件清单

CMake 会自动编译 `startup/` 下的 `.s` 和 `src/` 下的全部 `.c`，新增文件不需要改 CMake。

| 文件 | 来源 | 需要修改的地方 |
|---|---|---|
| `config/stm32h5xx_hal_conf.h` | HAL 的 `Inc/stm32h5xx_hal_conf_template.h` | 改名；`HSE_VALUE` 设为 `25000000UL`；只启用用到的模块（HAL、RCC、GPIO、CORTEX、FLASH、PWR，按需再加） |
| `startup/startup_stm32h563xx.s` | `cmsis-device-h5/Source/Templates/gcc/` | 一般不改 |
| `src/system_stm32h5xx.c` | `cmsis-device-h5/Source/Templates/` | 一般不改 |
| `linker/STM32H563xx_FLASH.ld.in` | STM32CubeH5 包中任意 H563 例程的 GCC 链接脚本（如 `STM32H563xx_FLASH.ld`） | 改名为 `.ld.in`；把 FLASH 一行改为 `FLASH (rx) : ORIGIN = @FLASH_ORIGIN@, LENGTH = @FLASH_LENGTH@`，地址由 CMake 按分区填入；RAM 为 `0x20000000`、`640K` |
| `src/stm32h5xx_it.c`、`include/stm32h5xx_it.h` | STM32CubeH5 包中 `Projects/.../Templates/` 例程 | `SysTick_Handler` 中调用 `HAL_IncTick()`；把 `#include "main.h"` 改为 `#include "stm32h5xx_hal.h"`（board 看不到 app 的头文件） |
| `src/stm32h5xx_hal_msp.c` | 同上 | 同上，去掉 `main.h` |
| `src/board.c`、`include/board.h` | 自己编写 | 提供 `board_init()`（`HAL_Init()`、时钟配置、LED GPIO 初始化）、`board_led_toggle()` 等接口；`Error_Handler()` 也放在这里 |
| `src/stm32h5xx_hal_timebase_tim.c` | HAL 的 `Src/stm32h5xx_hal_timebase_tim_template.c` | **P1 不要加**。P3 接入 FreeRTOS 后 SysTick 归 RTOS 使用，HAL 的时基改用一个 TIM，那时再复制过来并改名 |
| `src/syscalls.c`、`src/sysmem.c` | STM32CubeH5 包中 STM32CubeIDE 例程的 `Src/` 目录 | 一般不改。缺少时链接会出现 `_write/_read/_lseek is not implemented` 警告，不影响运行；以后用 `printf` 重定向到串口时需要 |
| `firmware/controller/app/src/main.c` | 自己编写 | `board_init()` 后循环调用 `board_led_toggle()` 和 `HAL_Delay(500)` |

验收：LED 按 `HAL_Delay` 节奏闪烁。`HAL_Delay` 依赖 `SysTick_Handler`，所以 LED 能闪就同时证明了中断文件被正确链接。

不需要的文件：`STM32H563xx_RAM.ld`（程序在 RAM 中运行时使用的链接脚本，本工程不用）。

## 4. 编译与烧录

```sh
cmake --preset controller-debug
cmake --build --preset controller-debug                      # 输出到 build/controller-debug/out/
cmake --build --preset controller-debug --target flash-app   # J-Link 烧录 app.bin
```

## 5. Flash 分区

定义在 `board.cmake`（全工程唯一定义处），说明见 `docs/requirements.md` 5.3 节。P1 阶段没有 bootloader，app 直接链接到 `0x0800_0000`（`APP_STANDALONE=ON`）。
