# OMNILINK-EDGE 固件工程需求与方案

> 本文档是工程的需求、架构方案与决策记录。每次方案调整都要更新本文档，并在文末「决策记录」或「变更记录」中留痕。

- 创建日期：2026-12-02
- 最后更新：2026-12-13
- 状态：实施中 — P1、P3 与 **P7 前置 USBX（USB CDC ACM on FreeRTOS `UX_STANDALONE`）移植**均已完成实板验收（枚举、回环与连续大包压测全部通过，详情见 `board/README.md` 第 3.4 节）

---

## 1. 项目概述

### 1.1 系统组成

```text
上位机 ──USB CDC / Modbus RTU──► 中控 ──RS485 / Modbus RTU──► 传感器 1..N
```

| 设备 | 芯片 | 资源 | 内核 | 固件组成 | 升级方式 |
|---|---|---|---|---|---|
| 中控 | STM32H563RIV6 | 2 MB Flash（双 Bank 各 1 MB，扇区 8 KB，写入单位 16 B）、640 KB SRAM | Cortex-M33，带 FPU | bootloader + app | 双备份：A/B 两区轮流运行 |
| 传感器 | STM32F030CCT6 | 256 KB Flash（页 2 KB，写入单位 2 B）、32 KB SRAM | Cortex-M0，无 FPU，无 VTOR | bootloader + app | bootloader 直接覆盖 app，不做备份 |

- 所有传感器使用同一款 CPU，硬件上只有采集部分不同。
- 每个传感器通过软件分配唯一 ID，只有 ID 匹配的设备才响应。

### 1.2 开发环境与软件栈

| 项 | 内容 |
|---|---|
| 编译器 | Arm GNU Toolchain `arm-none-eabi-gcc` 15.3（两种芯片共用） |
| 构建 | CMake（≥ 3.25，使用 Presets）+ Ninja |
| 辅助脚本 | Python 3，只用标准库 |
| 烧录/调试 | SEGGER J-Link |
| RTOS | FreeRTOS（中控和传感器的 bootloader、app 都用）；是否迁移到 ThreadX 以后再定 |
| USB | USBX（CDC ACM 设备类），运行在 FreeRTOS 上；用户已完成移植并验证可用 |
| 通信协议 | Modbus RTU（USB 和 RS485 两段都用），协议栈自研 |
| 开发主机 | macOS / Linux / Windows |

### 1.3 中控板硬件

| 项 | 内容 |
|---|---|
| 外部晶振 | 25 MHz（单 PLL 方案：SYSCLK = 240 MHz，PLL1Q = 48 MHz，已实板验证） |
| LED | PC12（低电平点亮，已验证） |
| LCD（SPI2） | MOSI = PC1，MISO = PC2，SCK = PB10（AF5，时钟源 PLL1Q）；控制脚 CS = PD11，RS = PD12，RESET = PB4，PWM/背光 = PB11（已验证；为支持汉字显示，链接脚本 `_Min_Heap_Size` 由 `0x200` 调整为 `0x2000`） |
| USART2 | TX = PA2，RX = PA3（AF7，115200 8N1，GPDMA1 Ch0 TX / Ch2 RX；当前 `rt_kprintf` 输出到 USART2） |
| UART4 | TX = PA0，RX = PA1（AF8，115200 8N1，GPDMA1 Ch3 TX / Ch1 RX） |
| USB | USB FS 设备（DM = PA11，DP = PA12），时钟 48 MHz 由 PLL1Q 提供；详见 `board/README.md` 第 2 节 |

## 2. 目标

1. 建立一套**工程化程度高、可长期复用的 STM32 固件模板**，新项目以此为起点。
2. 中控和传感器**各用一个独立仓库**（D-35）。两个仓库使用相同的模板结构；本仓库只包含中控固件。

## 3. 需求清单

### 3.1 构建与平台

| 编号 | 需求 |
|---|---|
| R-01 | 只用 CMake + 交叉编译链构建，不依赖任何 IDE 工程文件 |
| R-02 | macOS / Linux / Windows 上用同一组命令完成配置、编译和烧录 |
| R-03 | 用 `CMakePresets.json` 按「板子 × 编译类型」提供配置，另提供 `host-test` |
| R-04 | 编译产物包括 `.elf`、`.bin`、`.hex`、`.map`，编译后打印各段大小 |
| R-05 | 导出 `compile_commands.json` |
| R-06 | 固件内嵌版本信息（由 `git describe` 生成） |
| R-07 | 构建体系保留按芯片系列扩展的结构（`cmake/mcu/`、`boards/`），新项目复制模板后只需加入自己的芯片系列和板子 |
| R-08 | RTOS 可以从 FreeRTOS 切换到 ThreadX，切换时不改构建体系的结构 |

### 3.2 代码组织

| 编号 | 需求 |
|---|---|
| R-10 | 厂商代码（HAL、CMSIS、FreeRTOS、ThreadX、USBX）手动下载后放进 `third_party/`，只读，记录来源与版本 |
| R-11 | 不使用 CubeMX 生成的代码，全部手写 |
| R-12 | HAL 要求用户提供的文件放在 `boards/<板名>/` |
| R-13 | bootloader 和 app 只通过 `board.h` 访问硬件，原则上不直接 include HAL 头文件 |
| R-14 | 与硬件无关的组件能在主机上进行单元测试 |
| R-15 | 编译警告只作用于项目自己的代码，不作用于厂商代码 |

### 3.3 Bootloader 与 App（两种板子通用）

| 编号 | 需求 |
|---|---|
| R-20 | bootloader 和 app 是同一仓库中的独立镜像，分别链接到各自的分区 |
| R-21 | 共享 HAL、CMSIS、board、components，不复制代码 |
| R-22 | Flash 分区只在 `board.cmake` 中定义一次，链接脚本、烧录地址、C 代码中的地址常量都从这里生成 |
| R-23 | 支持单独烧录 bootloader、单独烧录 app、一次烧录全部 |
| R-24 | 输出生产用的合并镜像（`factory.hex`） |
| R-25 | 镜像带镜像头（magic、目标类型、版本、长度、CRC32），bootloader 校验通过后才跳转 |

### 3.4 中控升级（A/B 双备份）

| 编号 | 需求 |
|---|---|
| R-30 | 两个 app 槽位（A、B）轮流运行；新固件写入非当前槽位，校验通过后切换启动槽位，**纯软件实现**，不使用 Bank Swap |
| R-31 | 升级过程中任何时刻断电，重新上电后都能启动到一个可用的固件 |
| R-32 | 新固件整体校验通过后才切换启动槽位；所选槽位无效时，bootloader 自动启动另一个槽位。不做自检和自动回滚 |
| R-33 | Flash 尾部有一个配置区，保存启动槽位、试运行状态、设备参数；写入要能承受断电 |
| R-34 | 中控没有外部 Flash；传感器固件不暂存在中控 Flash 中，由中控直接转发给目标传感器（D-39） |

### 3.5 传感器升级

| 编号 | 需求 |
|---|---|
| R-40 | 传感器 bootloader 直接擦除并覆盖旧 app，不做备份 |
| R-41 | 升级时 app 会被擦掉，所以**传感器 bootloader 本身必须能通过 RS485/Modbus 接收固件** |
| R-42 | 升级中断电后，传感器停留在 bootloader，等待中控重新下发 |
| R-43 | bootloader 与 app 使用同一个设备 ID（存放在传感器的配置区），升级过程中只有 ID 匹配的设备响应 |

### 3.6 通信与升级链路

| 编号 | 需求 |
|---|---|
| R-50 | 上位机与中控通过 USB CDC 虚拟串口通信，协议为 Modbus RTU，上位机为主站 |
| R-51 | 中控与传感器通过 RS485 通信，协议为 Modbus RTU，中控为主站 |
| R-52 | 用户在上位机选择固件下发：给中控自身的固件走 A/B 升级；给传感器的固件由中控直接转发到 RS485，不经过中控本地处理与存储 |
| R-53 | 传感器固件升级由中控透传/转发（不做完整缓存与 Flash 暂存），并将目标传感器的应答返回上位机 |
| R-54 | 升级进度和结果由上位机轮询查询（Modbus 从站不能主动上报） |
| R-55 | 自研轻量 Modbus RTU 协议栈，替代 libmodbus（详见第 7 节） |
| R-56 | 固件签名与防回滚**暂不实现**，包头预留字段 |

### 3.7 烧录、调试与质量

| 编号 | 需求 |
|---|---|
| R-60 | 烧录是 CMake 目标（`flash-boot`、`flash-app`、`flash-all`），J-Link 脚本由 CMake 生成 |
| R-61 | 提供 VS Code + Cortex-Debug 的调试配置 |
| R-62 | 统一代码格式（`.clang-format`、`.editorconfig`） |
| R-63 | CI 自动编译所有板子的固件，并运行主机单元测试 |

---

## 4. 架构方案

### 4.1 不设 `core/` 目录

CubeMX 的 `Core/` 把两类代码放在一起：换板子时要改的（`hal_conf.h`、时钟、中断、MSP、链接脚本、启动文件）和换产品时要改的（`main.c`、业务逻辑）。本模板把前者放进 `boards/<板名>/`，后者放进 `firmware/<产品>/<镜像>/`。

### 4.2 目录结构

> 经 D-35（中控与传感器拆分为独立仓库）与 D-37（扁平标准 `CMakeLists.txt` 精简），每个仓库只对应一块板子，目录扁平且全部采用标准 `CMakeLists.txt`，不再设置 `boards/<板名>/`、`firmware/<产品>/`、`cmake/mcu/` 和 `hal_config` 反向注入。

```text
OMNILINK-EDGE/
├── CMakeLists.txt                   # 总入口：芯片参数、Flash 分区表、编译选项、加载子模块
├── CMakePresets.json                # debug / release（后续加 host-test）
├── cmake/
│   ├── toolchain.cmake              # 通用 arm-none-eabi-gcc 工具链（不含 CPU 参数）
│   └── firmware.cmake               # add_firmware()：.ld/bin/hex/size/map/flash
├── third_party/                     # 只读厂商代码；每个目录附 VERSION 文件
│   ├── CMakeLists.txt               # 定义 stm32_hal、freertos、usbx（后续可选 threadx）
│   ├── cmsis-core/
│   ├── cmsis-device-h5/
│   ├── stm32h5xx-hal-driver/
│   ├── freertos/kernel/             # FreeRTOSv202604.01-LTS（Kernel V11.3.1，ARM_CM33_NTZ + heap_4）
│   └── usbx/                        # Eclipse ThreadX USBX v6.5.2.202603（UX_STANDALONE + Device CDC ACM）
├── board/                           # 板级代码（时钟、中断、MSP、外设 BSP）
│   ├── CMakeLists.txt               # 定义 board OBJECT 库
│   ├── config/                      # stm32h5xx_hal_conf.h、FreeRTOSConfig.h
│   ├── linker/                      # 链接脚本模板（分区由 CMake 填入）
│   ├── startup/
│   ├── include/                     # board.h、bsp_led.h、app_usbx.h、stm32h5xx_it.h…
│   ├── src/                         # board.c、bsp_led.c、app_usbx.c、timebase_tim、system、it、msp…
│   ├── lcd/                         # SPI2 LCD 底层与图形/字库
│   ├── uart/                        # USART2/UART4 GPDMA + Dev_Mgmt + rt_kprintf + syscalls
│   └── usb/                         # ux_user.h、ux_stm32_config.h、CDC ACM 描述符与异步驱动（Dev_Mgmt）
├── app/
│   ├── CMakeLists.txt
│   └── src/
├── bootloader/                      # P5 阶段启用
├── components/                      # 与硬件无关、可主机测试
│   ├── ringbuffer/
│   ├── crc/
│   ├── modbus/                      # 自研 Modbus RTU（主站 + 从站）
│   ├── fwpkg/                       # 升级包/镜像头格式（固件与 Python 脚本共用一份定义）
│   ├── bootctl/                     # A/B 槽位选择与镜像校验
│   └── kvconfig/                    # 掉电安全的配置区（追加记录式）
├── tests/                           # 主机单元测试（ctest）
├── tools/
│   ├── jlink/                       # J-Link 脚本模板
│   ├── fw_merge.py                  # 生成 factory.hex
│   └── fw_pack.py                   # 生成 .pkg、填写镜像头 CRC
└── docs/
    ├── requirements.md              # 需求、架构方案与决策记录
    └── usb_notes.md                 # USB 2.0 原理、枚举、描述符、CDC ACM 与排障手册
```

### 4.3 两个仓库之间的共享代码（D-35）

中控（主站）和传感器（从站）必须使用**完全一致**的以下定义，否则通信或升级会失败：

- Modbus 帧编解码与 CRC16；
- 升级用的自定义功能码、寄存器地址表；
- 升级包头和镜像头格式、CRC32 算法。

处理方式：这部分代码以本仓库（中控）为准，放在 `components/` 中；传感器仓库复制一份使用。协议头文件中定义 `PROTOCOL_VERSION`，传感器在寄存器中提供自己的协议版本，中控通信和升级前先检查，不一致就拒绝并报告上位机。以后如果同步变得频繁，再把这部分抽成一个独立的小仓库，用 git submodule 引入两边。

### 4.4 一个构建目录对应一块板子

- 每次配置只选一块板子：`cmake --preset controller-debug` 或 `cmake --preset sensor-debug`；
- 一个构建目录编译该板子的全部镜像；
- CPU 参数挂在 target 上，不用全局的 `add_compile_options`；
- RTOS 通过缓存变量 `RTOS=freertos|threadx` 选择。

### 4.5 依赖关系

```text
firmware/<产品>/<镜像>  ──►  board.h (boards/<板名>)  ──►  hal  ──►  cmsis
        │                                                   │
        ├──────────►  components                             └──►  hal_config（board 提供 hal_conf.h）
        └──────────►  rtos / usbx
```

- 依赖只能向下。
- `hal_conf.h` 由 board 通过 INTERFACE target `hal_config` 注入 HAL。`FreeRTOSConfig.h`、`ux_user.h` 用同样的方式注入。
- board 和镜像代码编译为 **OBJECT 库**，因为启动文件中的中断函数和 HAL 的 MSP 回调都是弱符号，放在静态库里不会被链接进来。

---

## 5. 中控（STM32H563）

### 5.1 A/B 轮流运行的工作方式

1. Flash 中事先划分好 A、B 两个槽位；配置区有一个参数 `boot_slot`，表示从哪个槽位启动。
2. 当前运行 A，就把新固件写入 B，反之亦然：A → B → A → B 轮流使用。
3. 新固件写完并校验通过后，修改 `boot_slot`，然后复位。
4. bootloader 读取 `boot_slot`，跳转到对应槽位运行。

### 5.2 为什么要编译出 `app_a` 和 `app_b` 两个镜像

一个 bin 文件不能同时在两个地址上运行。链接器会把**绝对地址**直接写进 bin：

| bin 中的内容 | 链接到 A（`0x0801_0000`）时的值 | 把这个 bin 放到 B（`0x0810_0000`）运行的结果 |
|---|---|---|
| 向量表里的 `Reset_Handler` 和各中断入口 | `0x0801_xxxx` | 复位和中断都跳回 A 区，执行的是 A 区里的另一个版本 |
| `.data` 初值的来源地址（`_sidata`） | A 区内 | 全局变量的初值从 A 区拷贝，数据错误 |
| 函数指针、回调表、RTOS 任务入口 | A 区内的地址 | 调用到 A 区 |
| 字符串和常量数组的地址（文字池） | A 区内的地址 | 读到 A 区的数据 |

另一种思路是编译成「位置无关代码」（`-fPIC`），让同一个 bin 能在任意地址运行。但这需要启动时自行修正全局偏移表，向量表也要另外处理，HAL 和 RTOS 都没有为此设计，复杂度远高于链接两次。

因此采用的做法是：

- **源码只有一份**，由 CMake 用两个链接脚本各链接一次，得到 `app_a.bin` 和 `app_b.bin`。这一步对开发者不可见，执行一次编译命令即可；
- 升级包**同时包含 A、B 两个镜像**。中控知道自己在哪个槽位运行，把另一个槽位对应的镜像写进去。上位机不需要关心槽位；
- 两个镜像的 `VTOR` 都取自各自链接脚本中的符号，代码里不写死地址。

用户的理解（一个参数决定写哪个区、bootloader 按参数跳转）与本方案完全一致，唯一的补充就是：写入 A 区的和写入 B 区的，必须是分别为 A、B 地址链接出来的镜像。

### 5.3 Flash 分区（草案）

传感器固件不经过中控 Flash 暂存（D-39），2 MB 内部 Flash 全部用于中控自身的 bootloader、A/B 双槽位、保留区与配置区：

| 分区 | 起始地址 | 大小 | 所在 Bank | 说明 |
|---|---|---|---|---|
| BOOT | `0x0800_0000` | 64 KB | Bank1 | bootloader |
| SLOT_A | `0x0801_0000` | 960 KB | Bank1 | app 槽位 A |
| SLOT_B | `0x0810_0000` | 960 KB | Bank2 | app 槽位 B |
| RESERVED | `0x081F_0000` | 48 KB | Bank2 | 保留（日志、数据等） |
| CONFIG | `0x081F_C000` | 16 KB（2 × 8 KB 扇区） | Bank2 | 配置区，两个扇区交替使用 |

说明：

- A、B 分处两个 Bank 且等大（各 960 KB，为 LVGL 界面与字库留足空间）：运行 A 时写 B，或运行 B 时写 A，CPU 都不会因为 Flash 擦写而停顿（读写并行）。
- 运行 B 时写 CONFIG（同在 Bank2），擦写期间 CPU 取指会停顿，单次擦除为毫秒级。USB 和 RS485 接收要有足够的缓冲（DMA + 环形缓冲）来承受这段停顿。

### 5.4 启动与升级流程

不做试运行和自动回滚（D-30），只保留以下几项检查，它们几乎不增加复杂度：

1. app（运行于槽位 X）接收升级包，把槽位 Y 对应的镜像写入 Y，边收边算 CRC。
2. **整体校验通过后才修改 `boot_slot=Y`**，然后复位。校验失败就不切换，继续运行旧固件，上位机可以重新下发。
3. bootloader 读取 `boot_slot`，校验该槽位的镜像头和 CRC：通过就跳转；不通过（例如 Flash 损坏）就改为启动另一个槽位。
4. 任何时刻断电：`boot_slot` 只在校验通过后才修改，而且配置记录带 CRC，写入要么完整生效、要么无效，上电后总能启动到一个完整的固件。
5. 可选：提供一条上位机命令，把 `boot_slot` 切回另一个槽位，用作**手动回滚**。旧版本本来就完整保存在另一个槽位，实现只需几行代码。

### 5.5 配置区（CONFIG）

- H5 的 Flash 每次写 16 字节（带 ECC），同一位置写过之后不能再改写。因此采用**追加记录**：每次修改追加一条带序号和 CRC 的记录，读取时取最后一条有效记录；一个扇区写满后，把最新数据整理到另一个扇区，再擦除旧扇区。
- 写入一半时断电，未写完的 16 字节在读取时可能触发 ECC 错误（NMI），读取代码要能处理（实施时对照 RM0481 确认）。
- bootloader 和 app 都要读写配置区，代码放在 `components/kvconfig`，Flash 读写接口由 board 提供。

### 5.6 Bootloader 使用 RTOS（技术难点，实施时重点关注）

决定：中控和传感器的 bootloader 都使用 RTOS（D-27）。

**风险：** 跳转到 app 前，CPU 必须处于接近复位后的状态。RTOS 运行后，CPU 处于线程模式并使用 PSP 栈，SysTick 和 PendSV 处于工作状态，可能还有中断挂起。如果直接从任务里跳转，app 可能在启动时就进入异常。

**规避方法：「复位后快速跳转」。** 永远不从 RTOS 内部直接跳转：

```c
int main(void)
{
    if (boot_should_jump_to_app()) {   // 只读 Flash 中的配置和镜像头，不初始化任何外设
        boot_jump_to_app();            // 此时 RTOS 还没启动，CPU 状态与复位后相同
    }
    board_init();
    rtos_start();                       // 只有需要停留在 bootloader 时才启动 RTOS
}

// 在 RTOS 任务中决定要进入 app 时：
config_write(...);                      // 写入标志
NVIC_SystemReset();                     // 复位，由上面的快速路径跳转
```

- 中控 bootloader：上电 → 快速路径直接跳转。只有两个槽位都无效时，才启动 RTOS 进入等待状态（例如点灯报错，或者以后增加 USB 救援功能）。
- 传感器 bootloader：没有升级标志并且 APP 有效 → 快速路径跳转；否则启动 RTOS 进入升级模式。升级完成后写标志并复位。
- 快速路径的跳转步骤：关中断，关 SysTick，清除挂起中断，设置 `VTOR`（F0 无此寄存器，由 app 自行处理），设置 MSP，跳转到 app 复位向量。
- app 一侧也不要假设 CPU 处于复位状态：时钟、中断优先级等全部由 app 自己重新初始化。

---

## 6. 传感器（STM32F030CCT6）

> 传感器固件在独立仓库中实现（D-35）。本节保留的是系统层面的设计约定，传感器仓库应遵循。

### 6.1 Cortex-M0 没有 VTOR

app 放在偏移地址运行时必须：

1. app 的链接脚本在 SRAM 开头预留向量表空间（F030xC 共 48 个向量，192 字节）；
2. app 启动时把自己的向量表复制到 SRAM 起始地址；
3. 设置 `SYSCFG_CFGR1.MEM_MODE`，把 SRAM 映射到地址 0。

RTOS 的 SysTick 和 PendSV 中断也通过这张复制到 SRAM 的向量表分发，所以复制和映射必须在 RTOS 启动之前完成。

### 6.2 Flash 分区（草案）

| 分区 | 起始地址 | 大小 | 说明 |
|---|---|---|---|
| BOOT | `0x0800_0000` | 32 KB | bootloader（RS485 + Modbus 从站 + 写 Flash） |
| APP | `0x0800_8000` | 220 KB | 应用程序，开头是镜像头 |
| CONFIG | `0x0803_F000` | 4 KB（2 页） | 设备 ID、校准参数、升级标志，两页交替使用 |

32 KB SRAM 由 bootloader 和 app 分时使用；app 使用 RTOS 时要注意控制任务栈和堆的大小。

### 6.3 升级流程

1. 中控通过自定义功能码通知目标 ID 的传感器「进入升级」，传感器在 CONFIG 写入升级标志并复位。
2. bootloader 看到升级标志后留在升级模式并应答；中控分块发送，bootloader 擦除 APP 后按块写入，每块带序号、每块应答。
3. 全部写完后校验整体 CRC，通过后清除升级标志并复位，由快速路径跳转到 app（见 5.6）。
4. 中途断电或校验失败：升级标志仍在或 APP 无效，上电后停留在 bootloader，中控重新下发即可（不做备份，D-14）。
5. 升级只擦除 APP 区，**不擦除 CONFIG 区**，设备 ID 和校准参数在升级后保留。

### 6.4 多种传感器（D-28）

三种传感器只有应用层的采集部分不同，底层完全相同：

- 用一个宏 `SENSOR_TYPE` 区分，CMake 通过 `target_compile_definitions` 传入；
- 一次编译同时生成三种 app：`sensor_app_<类型>`，共用 `firmware/sensor/app/common/`，只有 `sensors/<类型>/` 不同；
- **bootloader 只有一个**，三种传感器共用；
- 升级包头的 `target_type` 标明传感器类型。转发前，中控先读取目标传感器的类型寄存器，类型不符就拒绝升级，防止把温度传感器的固件刷进压力传感器。传感器类型在出厂时写入 CONFIG，bootloader 和 app 都能读到。

### 6.5 设备 ID 与类型（D-29、D-32）

当前做法（不做可配置，以后再考虑）：

- **传感器类型**：由宏 `SENSOR_TYPE` 写死在代码里，跟着固件走，这是合理的；
- **设备 ID**：1–247，直接作为 Modbus 从站地址，目前也写死在代码里。

**ID 写死在代码里有一个副作用：** 升级时，新固件里的 ID 会覆盖传感器原来的 ID。用一个 ID=3 的固件去升级 ID=5 的传感器，升级完成后它就变成了 3，和总线上已有的 3 号冲突。因此在当前做法下，每个 ID 都要单独编译一个固件、单独打一个升级包。

**低成本的改进（待用户确认，见 Q-23）：** ID 不编译进 app，而是在烧录时写到 CONFIG 页的一个固定地址（CMake 提供 `flash-id ID=5` 目标，由 J-Link 直接写入一个字）。bootloader 和 app 都从这个地址读取 ID，升级只擦除 APP 区，ID 保持不变。这样所有同类型传感器共用一个固件和升级包，而且不需要做配置界面。

其他说明：

- 两个传感器的 ID 相同会造成总线冲突；以后可以提供「扫描总线」功能检查漏配或错配；
- 自动分配（利用芯片的 96 位 UID）暂不实现。

---

## 7. 自研 Modbus RTU 协议栈（重点讨论项，细节后续确定）

不用 libmodbus 的原因：

- 它面向 Linux / Windows 等有操作系统的主机设计，依赖 POSIX 接口，不适合单片机；
- 许可证是 LGPL，静态链接进固件有额外的合规要求；
- 传感器 bootloader 只有 32 KB，需要一个很小的从站实现。

初步设想：

- 放在 `components/modbus/`，纯 C，不依赖硬件和 RTOS，可以在主机上测试；
- 底层通过接口函数访问串口收发和定时器，由 board 实现；
- 主站（中控对传感器）和从站（传感器；中控对上位机）共用帧编解码与 CRC16；
- 编译开关可以裁剪，传感器 bootloader 只带最少的功能；
- 升级使用 Modbus 规范允许的用户自定义功能码（65–72、100–110）；
- Modbus RTU 的 PDU 最大 253 字节，固件按块传输，每块约 200 多字节。

### 7.1 USB CDC 上的分帧

RS485 上的 Modbus RTU 靠 3.5 字符的静默时间分帧。USB CDC 没有这种时间间隔：数据按 64 字节 USB 包传输，主机系统还会缓存和合并数据。因此 USB 这一段**不能依赖时间间隔分帧**，改为：

- 根据功能码计算帧的预期长度，收满后校验 CRC；
- 再加一个接收超时作为兜底，超时后丢弃不完整的帧；
- 上位机作为主站，同一时刻只有一个未完成的请求，保证这种分帧方式可靠。

### 7.2 待讨论

帧间隔的检测方式（RS485 段）、主站轮询与超时重试、设备 ID 分配流程（Q-20）、升级功能码的具体定义。

---

## 8. 输出文件

| 板子 | 开发调试 | 工厂生产 | 现场升级 |
|---|---|---|---|
| 中控 | `bootloader`、`app_a`、`app_b`（elf/bin/hex） | `factory.hex` = bootloader + app_a + 初始 CONFIG | `controller-<版本>.pkg`（包含 A、B 两个镜像） |
| 传感器 | `bootloader`、`app_<类型>` × 3（elf/bin/hex） | `factory_<类型>.hex` = bootloader + app_<类型> | `sensor-<类型>-<版本>.pkg` |

- bin 不带地址，hex 每行自带地址。合并就是把各段内容按各自的地址放进同一个文件，生产烧录优先用 hex。
- 合并和打包由 Python 脚本完成；CMake 中的 `factory`、`pkg` 目标在各镜像编译完成后自动调用。

### 升级包格式（草案）

```text
包头
  magic / header_version / header_crc32
  target_type      中控 / 传感器类型 X…（中控据此决定自己升级还是转发）
  hw_compat        适用的硬件版本
  fw_version
  image_count      中控包为 2，传感器包为 1
  reserved         预留给签名等字段
镜像表（image_count 项）
  slot / load_addr / size / crc32 / offset
镜像数据
```

---

## 9. 构建与烧录

```sh
cmake --preset debug
cmake --build --preset debug                     # 编译全部镜像
cmake --build --preset debug --target flash-app  # 烧录 app（P5 阶段补齐 flash-boot / flash-all）
cmake --build --preset debug --target factory    # 生成 factory.hex（P5）
cmake --build --preset debug --target pkg        # 生成升级包（P5）
ctest --preset host-test                         # 主机单元测试（P4）
```

Release 构建将 `debug` 替换为 `release` 即可；传感器独立仓库使用完全相同的命令。

---

## 10. 实施阶段

| 阶段 | 内容 | 验收标准 | 当前状态 |
|---|---|---|---|
| P1 | 扁平标准 `CMakeLists.txt` 模板重构、240 MHz/USB 48 MHz 时钟、LED、SPI2 LCD、USART2/UART4 GPDMA、`rt_kprintf` + `syscalls.c` | Debug/Release 零警告编译通过，实板烧录与外设验证通过 | **已完成**（`bc1aa48`） |
| P2 | （移到传感器仓库）复制本仓库模板，加入 F0 系列和传感器板 | 传感器仓库独立完成编译、烧录 | 延后（传感器独立仓库） |
| P3 | 中控接入 FreeRTOS（Cortex-M33 NTZ 移植层 + TIM6 HAL 时基 + 异步 DMA 串口 + LCD 门面锁，清单见 `board/README.md` 第 3.3 节） | 多任务正常运行（LED + USART2/UART4 收发 + LCD 显示） | **已完成**（`ccb73a7`） |
| P4 | components（crc、ringbuffer、kvconfig、fwpkg、bootctl）、主机单元测试、CI | CI 通过 | 未开始 |
| P5 | bootloader（含 RTOS 与快速跳转路径）、分区、A/B 双链接、`factory`、`pkg` | 中控能按 `boot_slot` 从 A、B 启动 | 未开始 |
| P6 | 自研 Modbus 协议栈、RS485 驱动 | 中控与传感器能正常读写寄存器 | 未开始 |
| P7 | USB CDC（USBX `UX_STANDALONE` + FreeRTOS）、中控自身升级 | USB CDC 枚举收发正常；上位机下发后完成 A/B 切换；升级中断电测试通过 | **进行中（USB CDC 枚举与大包回环压测已通过，待 P4/P5/P6 后接 A/B 升级）** |
| P8 | 传感器固件转发与升级、类型检查、总线扫描 | 上位机经中控按 ID 升级传感器 | 未开始 |
| P9 | （待定）迁移到 ThreadX | 是否迁移、何时迁移后续再定 | 待定 |

---

## 11. 待讨论事项

| 编号 | 问题 | 当前状态 |
|---|---|---|
| Q-12 | 多种传感器的固件组织 | 已定（D-28）：一个宏区分，一次编译生成三种 app |
| Q-13 | 双备份方案 | 已定（D-20）：A/B 轮流运行，按 `boot_slot` 选择 |
| Q-14 | USB 协议栈 | 已定（D-25）：USBX + FreeRTOS，用户已有验证过的移植代码，集成前提交代码审查 |
| Q-15 | RTOS 路线 | 已定（D-26）：先用 FreeRTOS；是否迁移 ThreadX 以后再定 |
| Q-16 | 传感器升级方式 | 已定（D-23）：按 ID 逐个升级 |
| Q-17 | USB 段的通信协议 | 已定（D-24）：Modbus RTU，分帧方式见 7.1 |
| Q-19 | bootloader 是否运行 RTOS | 已定（D-27）：都运行 RTOS，用「复位后快速跳转」规避风险（见 5.6） |
| Q-20 | 设备 ID 分配 | 已定（D-29）：手动分配 1–247（见 6.5） |
| Q-21 | RS485 波特率 | 已定：默认 115200（传输 220 KB 固件约需 20 ~ 30 秒） |
| Q-22 | 新固件自检与自动回滚 | 已定（D-30）：不做；保留切换前的 CRC 校验和可选的手动回滚 |
| Q-23 | 传感器 ID：继续写死在代码里（每个 ID 单独编译和打包），还是烧录时写到 CONFIG 页（见 6.5）？ | 待确认；类型已定为写死在代码里 |
| Q-18 | Modbus 协议栈细节 | 后续重点讨论 |

> 注 1（Q-14，已关闭）：USBX 原生面向 ThreadX，没有官方的 FreeRTOS 适配。用户已自行完成 FreeRTOS 上的移植并验证可用，因此继续使用 USBX。集成到本工程前，先审查这部分移植代码。
>
> 注 2：LVGL 本身不依赖任何 RTOS，只需要一个时基和一把互斥锁，在 FreeRTOS 和 ThreadX 上都能运行。因此 LVGL 不会成为将来迁移 RTOS 的障碍。

---

## 12. 决策记录

| 编号 | 日期 | 决策 | 原因 | 状态 |
|---|---|---|---|---|
| D-01 | 2026-12-02 | 放弃旧工程结构，从零搭建；旧代码保留在 git 历史中（`224eb86` 及之前） | 重新规划 | 已确定 |
| D-02 | 2026-12-02 | CMake + Presets + Ninja + arm-none-eabi-gcc | 跨平台，不依赖 IDE | 已确定 |
| D-03 | 2026-12-02 | 不设 `core/`，拆分为 `boards/<板名>/` 和 `firmware/<产品>/<镜像>/` | 按变化原因分离 | 提议 |
| D-04 | 2026-12-02 | board 和镜像代码使用 OBJECT 库 | 避免弱符号覆盖失效 | 提议 |
| D-05 | 2026-12-02 | 配置头文件（`hal_conf.h` 等）由 board 通过 INTERFACE target 注入 | 消除反向依赖 | 提议 |
| D-06 | 2026-12-02 | bootloader 与 app：同一仓库、独立镜像、共享底层库 | 链接地址在链接时确定 | 提议 |
| D-07 | 2026-12-02 | 烧录作为 CMake 目标，J-Link 脚本自动生成 | 参数单一来源 | 提议 |
| D-08 | 2026-12-02 | 中控自身升级采用双备份 | 断电安全 | 已确定 |
| D-09 | 2026-12-02 | 不使用 CubeMX 代码 | 用户决定 | 已确定 |
| D-10 | 2026-12-02 | 厂商代码直接放进仓库并记录版本 | 用户决定 | 已确定 |
| D-11 | 2026-12-02 | 签名与防回滚暂缓，包头预留字段 | 用户决定 | 已确定 |
| D-12 | 2026-12-02 | ~~传感器固件先完整接收、校验，再转发~~ | USB 与 RS485 速率差异大 | 已作废（由 D-39 取代） |
| D-13 | 2026-12-02 | 双备份纯软件实现，不用 Bank Swap | 用户要求尽量不用复杂的硬件功能 | 已确定 |
| D-14 | 2026-12-02 | ~~传感器（F030）也在本仓库维护~~；传感器不做备份，bootloader 直接覆盖 | 用户决定 | 已确定（仓库部分由 D-35 取代） |
| D-15 | 2026-12-02 | 辅助脚本使用 Python 3，只用标准库 | 用户允许 | 已确定 |
| D-16 | 2026-12-02 | USB 采用 CDC 虚拟串口 | 各平台免驱 | 已确定 |
| D-17 | 2026-12-02 | 自研轻量 Modbus RTU 协议栈替代 libmodbus，升级用自定义功能码 | libmodbus 不适合单片机 | 已确定（细节待讨论） |
| D-18 | 2026-12-02 | 配置区放在 Flash 尾部，追加记录、双扇区交替 | 掉电安全；适配 H5 每 16 字节只能写一次的限制 | 提议 |
| D-19 | 2026-12-02 | 一个构建目录对应一块板子，通过 Preset 选择 | 不同芯片的编译参数和 HAL 不同 | 提议 |
| D-20 | 2026-12-02 | 中控双备份采用 A/B 两区轮流运行，由配置参数 `boot_slot` 决定启动槽位 | 用户决定 | 已确定（试运行和自动回滚已由 D-30 取消） |
| D-21 | 2026-12-02 | 中控 app 同时链接 A、B 两个版本，升级包携带两者，由中控选择写入 | A/B 地址不同，必须链接两次；对上位机透明 | 提议 |
| D-22 | 2026-12-02 | ~~传感器固件暂存区独立于 A/B 槽位（STAGE，240 KB）~~ | A/B 方案中非当前槽位保存着旧版本，不能挪作他用 | 已作废（由 D-39 取代） |
| D-23 | 2026-12-02 | 传感器芯片为 STM32F030CCT6；所有传感器同一 CPU，按唯一 ID 逐个升级 | 用户决定 | 已确定 |
| D-24 | 2026-12-02 | USB 与 RS485 两段都使用 Modbus RTU；USB 段按功能码计算长度 + CRC 分帧 | 用户决定；USB CDC 没有字符间隔 | 已确定 |
| D-25 | 2026-12-02 | USB 协议栈使用 USBX，运行在 FreeRTOS 上 | 用户已有验证过的 FreeRTOS 移植 | 已确定（集成前审查移植代码） |
| D-26 | 2026-12-02 | 中控与传感器都使用 RTOS，先用 FreeRTOS；是否迁移 ThreadX 以后再定 | 用户已有 FreeRTOS 项目经验，便于验证和排查；LVGL 界面计划配合 FreeRTOS | 已确定 |
| D-27 | 2026-12-02 | 中控和传感器的 bootloader 都使用 RTOS；跳转只走「复位后、RTOS 启动前」的快速路径 | 用户决定；快速路径可以规避从 RTOS 中跳转的风险 | 已确定（实施时重点关注） |
| D-28 | 2026-12-02 | 三种传感器用宏 `SENSOR_TYPE` 区分，一次编译生成三种 app，bootloader 共用；中控转发前检查类型 | 底层完全相同，只有采集部分不同 | 已确定 |
| D-29 | 2026-12-02 | 传感器 ID 手动分配，1–247，直接作为 Modbus 地址，保存在 CONFIG，升级时不擦除 | 简单够用 | 已确定 |
| D-30 | 2026-12-02 | 不做新固件自检和自动回滚；保留「切换前 CRC 校验」「槽位无效时启动另一个槽位」，手动回滚作为可选功能 | 用户要求简单；保留的几项检查几乎不增加复杂度，却能避免变砖 | 已确定 |
| D-32 | 2026-12-02 | 传感器类型和 ID 暂时写死在代码中，不做可配置 | 这些功能不重要，先不投入时间 | 已确定（ID 的存放位置见 Q-23） |
| D-33 | 2026-12-02 | 中控时钟：USB 48 MHz 由 PLL1Q / PLL3Q / HSI48 提供，不强制 CPU 降频；推荐单 PLL 方案（SYSCLK 240 MHz，PLL1Q 48 MHz） | USB 时钟源可独立选择；单 PLL 最简单，且两路时钟都由晶振精确分频 | 提议（用户移植时核对） |
| D-34 | 2026-12-02 | P1 阶段 app 直接链接到 Flash 起始地址（`APP_STANDALONE=ON`），P5 阶段改为 A/B 链接 | 先跑通最小系统 | 已确定 |
| D-35 | 2026-12-02 | 中控和传感器拆分为两个独立仓库，使用相同的模板结构；本仓库只含中控；共享的协议代码以本仓库为准，传感器仓库复制，并通过协议版本号检查一致性 | 用户认为放在一起太乱、没有必要；两种芯片之间可共享的只有协议部分 | 已确定 |
| D-36 | 2026-12-02 | CMSIS Core 只放 H563 需要的 5 个原版文件（`cmsis_compiler.h`、`cmsis_gcc.h`、`cmsis_version.h`、`core_cm33.h`、`mpu_armv8.h`），不用自写的 `core_cm33.h` 包装 `core_armv8mml.h` | 两种方法都实测可编译；原版文件不需要自写代码，符合 third_party 只放官方文件的约定 | 已确定 |
| D-37 | 2026-12-03 | 精简重构为扁平标准 `CMakeLists.txt` 模板：目录收拢为 `board/`、`app/`、`bootloader/`、`third_party/`，每个模块使用标准 `CMakeLists.txt`；取消 `boards/<板名>/`、`firmware/<产品>/`、`cmake/mcu/` 及 `hal_config` 反向注入；预设统一为 `debug` / `release` | 拆仓（D-35）后每仓仅对应一块板子，原多板子/多芯片间接层过重、理解成本高；扁平标准结构更适合作为新项目模板复用 | 已确定（取代 D-05、D-19 中多板子切换部分） |
| D-38 | 2026-12-04 | 板级内部 HAL 外设句柄（`hspi2`、`huart2/4`、`handle_GPDMA1_Channel0~3`）集中声明在私有头文件 `board/src/board_handles.h`，通过 `board/CMakeLists.txt` 的 `PRIVATE` include 仅对 `board/` 内部可见 | 避免塞进 `stm32h5xx_hal_conf.h` 导致每次新增外设触发全部 120+ HAL 文件重编，同时在编译期阻止 `app/` 直接访问 HAL 句柄（R-13） | 已确定 |
| D-39 | 2026-12-04 | 取消中控内部 Flash 的 `STAGE` 传感器固件暂存区；中控仅转发传感器固件数据，不在本地处理或存储；原空间并入 A/B 槽位（`SLOT_A`、`SLOT_B` 各 960 KB） | 传感器固件不经过中控处理，无需占中控 Flash；扩大 A/B 槽位也能更好容纳后续 LVGL 界面与字库 | 已确定（取代 D-12、D-22） |
| D-40 | 2026-12-05 | 路径大小写规则：`third_party/` 保留官方包原始大小写（如 `Include`/`Inc`/`Src`、`portable/GCC/ARM_CM33_NTZ`），自研目录全小写；`CMakeLists.txt` 严格按 Git 索引实际大小写书写 | 避免 macOS 大小写不敏感掩盖 Linux/CI 路径报错（R-02/R-63），同时以后升级厂商库可直接解压覆盖无需改名 | 已确定 |
| D-41 | 2026-12-09 | 串口异步驱动统一采用面向对象 `Dev_Mgmt` 抽象（纳管 USART2/UART4）：TX 为 `txMutex` + `HAL_UART_Transmit_DMA` + `TxCplt` 二值信号量 + 超时 `Abort`；RX 为 `HAL_UARTEx_ReceiveToIdle_DMA`（独立 `old_pos`）+ FreeRTOS `StreamBuffer` 整块搬运 + 轻量错误自恢复 | 兼顾多任务线程安全、零额外 TX 任务栈开销、不定长帧接收与高吞吐，直接作为后续 P6 Modbus RTU/RS485 底层基础 | 已确定 |
| D-42 | 2026-12-12 | USBX 在 FreeRTOS 上采用官方 `UX_STANDALONE` + `UX_DEVICE_SIDE_ONLY` 模式运行（由 `USBX_Core_Task` 1 ms 周期调用 `board_usb_tasks_run()`，提供 `_ux_utility_time_get` 与 `PRIMASK` 关/开中断钩子），CDC ACM 通过 `TRANSMISSION_START` 异步回调 + 1024 B `StreamBuffer` + `txMutex`/`s_usbx_lock` + 超时 `ABORT_PIPE` 接入 `Dev_Mgmt`（`"usb"`） | 免去维护非官方 ThreadX-to-FreeRTOS OSAL 模拟层的复杂度与隐蔽风险，且与串口共用统一 `Dev_Mgmt` 抽象，直接复用至 P7 Modbus RTU over USB CDC | 已确定 |
| D-31 | 2026-12-02 | A/B 的 app 镜像由同一份源码链接两次得到，不使用位置无关代码 | bin 中含有绝对地址，无法在两个地址上运行；位置无关代码与 HAL、RTOS 配合复杂 | 已确定（对 D-21 的补充说明） |

## 13. 变更记录

| 日期 | 变更 |
|---|---|
| 2026-12-02 | 创建文档，记录初版需求与方案 |
| 2026-12-02 | 加入系统组成与升级链路、Bank Swap 方案、输出文件说明；记录 D-08 ~ D-12 |
| 2026-12-02 | 加入传感器（F030）；双备份改为纯软件实现；新增配置区、自研 Modbus、升级包头；记录 D-13 ~ D-19 |
| 2026-12-02 | 双备份确定为 A/B 轮流运行（含 app 双链接、试运行与回滚、独立暂存区）；确定 F030CCT6 并给出分区；USB 改用 USBX；全部使用 RTOS；USB 段使用 Modbus RTU 及分帧方式；记录 D-20 ~ D-26，新增 Q-19 ~ Q-22 |
| 2026-12-02 | 解释 A/B 必须链接两次的原因（5.2）；取消试运行和自动回滚，保留 CRC 校验和槽位兜底；bootloader 使用 RTOS 及快速跳转路径（5.6）；三种传感器用宏区分（6.4）；手动分配 ID（6.5）；RTOS 改为先用 FreeRTOS，USB 协议栈重新讨论；记录 D-27 ~ D-31 |
| 2026-12-02 | USB 确定为 USBX + FreeRTOS（用户已有移植）；传感器类型和 ID 暂时写死在代码里，并记录 ID 写死带来的升级副作用（6.5）；记录 D-32 |
| 2026-12-02 | 记录中控板硬件信息（1.3）；P1 构建体系完成；记录 D-33（USB 时钟方案）、D-34 |
| 2026-12-02 | 中控与传感器拆分为两个仓库（D-35）：删除本仓库中的传感器目录，新增 4.3 共享代码处理方式，P2 移到传感器仓库 |
| 2026-12-02 | 原工程的 HAL、CMSIS、启动文件、链接脚本、配置与中断文件、main 放入新结构，实测编译通过；记录 D-36 |
| 2026-12-03 | 完成 P1 实板 240 MHz/USB 48 MHz 时钟与 PC12 LED 闪烁验收；精简重构为扁平标准 `CMakeLists.txt` 模板（`board/`、`app/`、`bootloader/`、`debug`/`release` 预设），优化 `size` 输出格式；记录 D-37 |
| 2026-12-04 | 集成 SPI2 LCD 驱动（`board/lcd/`）与 USART2/UART4 GPDMA + `rt_kprintf` + `syscalls.c`（`board/uart/`）；抽出板级私有句柄头 `board/src/board_handles.h`（D-38）；Debug/Release 零警告编译通过；更新进度表与 P3（FreeRTOS 移植）交接清单 |
| 2026-12-04 | 取消中控 Flash `STAGE` 暂存区，明确传感器固件仅由中控透传/转发、不暂存中控 Flash，A/B 槽位扩大至各 960 KB；同步更新 `CMakeLists.txt` 分区表并记录 D-39 |
| 2026-12-04 | 补充记录链接脚本 `_Min_Heap_Size` 由 `0x200` 调大至 `0x2000`（8 KB）的原因（支持 LCD 汉字显示），并在 P3 交接清单中备注 C 库堆与 FreeRTOS `heap_4` 的并发注意事项 |
| 2026-12-05 | 集成 FreeRTOSv202604.01-LTS（Kernel V11.3.1，`ARM_CM33_NTZ/non_secure` + `heap_4.c`，独立静态库 `freertos`）；新增 `board/config/FreeRTOSConfig.h`、迁移 HAL 时基至 TIM6（`board/src/stm32h5xx_hal_timebase_tim.c`）；新增 `app/src/app_freertos.c` 双任务（`LedTask` + `LogTask`）并接入 `main.c`；对齐 `third_party/` 与 `CMakeLists.txt` 的跨平台大小写（D-40）；Debug/Release 零警告编译通过 |
| 2026-12-09 | 完成 USART2/UART4 异步高效串口驱动（`board/uart/device_manager.h/.c` + `bsp_uart.c`）：抽象 `Dev_Mgmt` 统一接口，实现 TX（`txMutex` + DMA + `TxCplt` 二值信号量 + 超时 `AbortTransmit`）、RX（`HAL_UARTEx_ReceiveToIdle_DMA` + 每串口独立 `old_pos` + 512 B `StreamBuffer` 整块搬运 + `ErrorCallback` 清标志自恢复）及 ISR `portYIELD_FROM_ISR` 立即调度；`board.h` 新增 `board_lcd_draw_string()`，`app_freertos.c` 搭建 `LedTask` + `ch1_uart2_tx_task` + `ch2_uart4_rx_task`（LCD 显示）测试任务；记录 D-41，Debug/Release 零警告编译通过 |
| 2026-12-09 | 将 LCD FreeRTOS 互斥锁上移至 `board/src/board.c` 门面层（`s_lcd_mutex` 在 `board_init()` 末尾创建），`board/lcd/draw.c` 保持纯裸机无 RTOS 依赖（`5066c03`）；将 `uart2/uart4` 的 `Init()` 统一前移至 `MX_FREERTOS_Init()` 并通过 `pvParameters` 传入任务（`ccb73a7`）；整理并补充下一步 USBX（USB CDC ACM on FreeRTOS）移植交接清单 |
| 2026-12-12 | 完成 USBX v6.5.2.202603（`UX_STANDALONE` + `UX_DEVICE_SIDE_ONLY`）在 FreeRTOS 上的移植与加固：`third_party/CMakeLists.txt` 新增独立 `usbx` 静态库（链接 `stm32_hal`），`board/usb/` 落地纯 CDC ACM 描述符（EP1 Bulk + EP2 Intr，避开 STM32H5 `CHEPnR.UTYPE` 冲突）、Standalone 钩子（`UX_PERIODIC_RATE = 1000`）与 `Dev_Mgmt` 异步驱动（1024 B `StreamBuffer` + `s_tx_mutex`/`s_usbx_lock` + 超时 `ABORT_PIPE` + 拔线唤醒）；`board/src/app_usbx.c` 补齐 VDDUSB 电源使能、PMA `0x40` 起分配与 `USB_DRD_FS_IRQHandler`（优先级 5），通过 `board.h` 暴露 `board_usb_start()`/`board_usb_tasks_run()`（R-13）；记录 D-42；`app_freertos.c` 新增 `USB_Loopback_Task`；Debug/Release 零警告通过，Windows 与 macOS（`/dev/cu.usbmodemCDC0000000011`）实板免驱枚举及连续大包回环压测全部通过 |
| 2026-12-13 | 新增嵌入式 USB 2.0 核心原理与排障参考手册 `docs/usb_notes.md`，同步更新根 `README.md`、`board/README.md` 与本文档目录索引 |
