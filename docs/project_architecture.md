# OMNILINK-EDGE 工业互联控制终端工程设计规范文档

## 一、 项目背景与总体目标

本项目基于 **STM32H563RIV6** 芯片，面向**工业互联与自动化控制**场景，构建一套标准、跨平台、高可靠的嵌入式底层固件工程体系。

### 核心设计原则
1. **跨平台兼容**：基于 CMake 构建体系与 `arm-none-eabi-gcc` 工具链，支持在 macOS、Linux、Windows 平台下进行无差别编译。
2. **多级模块化解耦**：采用 Modern CMake（基于 Target 机制），各层级驱动、中间件与业务逻辑独立管理，杜绝巨型单文件与隐式依赖。
3. **原生高效体验**：拒绝低效的第三方抹平层，前期充分发挥 FreeRTOS 原生 API 的性能与轻量优势，后续无缝演进至 ThreadX。
4. **工业总线健壮性**：以 RS485 工业总线为核心通信骨干，结合芯片原生硬件流控（DE 引脚）与 DMA 环形缓冲，保障恶劣工况下的通信零丢帧。

---

## 二、 硬件平台与编译工具链

### 1. 核心硬件特性
* **芯片型号**：STM32H563RIV6
* **内核架构**：ARM Cortex-M33（带硬件单精度浮点单元 FPU `fpv5-sp-d16`、DSP 指令扩展、TrustZone）
* **主频最高**：250 MHz
* **存储资源**：2 MB Dual-Bank Flash，640 KB SRAM
* **通信接口**：USART/UART（支持硬件 RS485 驱动使能流控）、以太网 MAC (RMII)、FDCAN、SPI/I2C

### 2. 软件构建环境
* **交叉编译器**：`arm-none-eabi-gcc` (GNU 15.3.1 或更高)
* **构建系统**：CMake (>= 3.22) + Ninja / Make
* **编译优化与参数**：
  * CPU 指令：`-mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb`
  * 代码段优化：`-fdata-sections -ffunction-sections -Wl,--gc-sections`
  * 标准库：`-specs=nano.specs -specs=nosys.specs`

---

## 三、 关键架构决策与技术路线

### 1. RTOS 演化策略（模式 2：Git 分支演进模式）
* **前期开发（FreeRTOS 原生 API）**：
  * 采用 FreeRTOS 原生 API（如 Task Notification、Event Groups、Queue）开发，兼顾快速验证与极致内存/速度开销。
  * 业务逻辑与算法采用纯 C 状态机编写，与 RTOS 调度解耦，仅在任务胶水层调用 RTOS API。
* **后期演进（ThreadX 生产迁移）**：
  * 在通信时序和硬件外设跑通后，建立 Git 标签 `git tag v1.0-freertos` 并拉取分支 `feat/threadx-migration`。
  * 在同一工程底座内，替换 RTOS 源码目录并针对性调整任务创建函数，充分享受 ThreadX 的抢占阈值（Preemption-Threshold）与内存块池（Block Pool）等高级特性。

### 2. RS485 工业通信总线设计
* **硬件级半双工流控**：
  * 利用 STM32H5 的 USART 硬件 Driver Enable (DE) 功能，由硬件外设自动、精准控制 RS485 收发芯片的使能引脚，消除软件延时翻转 GPIO 引起的时钟漂移和总线冲突。
* **零拷贝/低 CPU 占用接收**：
  * 采用 `UART + DMA + IDLE (空闲中断)` 架构，配合 `components/ringbuffer` 环形缓冲，实现工业协议（如 Modbus RTU）的定长/不定长帧高可靠捕获。

---

## 四、 完整工程目录结构与职责说明

```text
OMNILINK-EDGE/
├── .gitignore                      # 忽略构建输出 (build/, *.elf, *.hex, *.bin 等)
├── CMakeLists.txt                  # 顶层 CMake 入口 (全局宏定义、链接脚本与子目录引入)
├── cmake/                          # 构建辅助脚本
│   ├── arm-none-eabi.cmake         # 交叉编译工具链定义 (自动查找 GCC/Objcopy/Size)
│   └── cortex-m33.cmake            # Cortex-M33 架构专用编译与链接参数
│
├── target/                         # 芯片专属底层硬件配置文件
│   ├── README.md                   # 放置指引
│   ├── startup/                    # 汇编启动文件 (startup_stm32h563xx.s)
│   └── linker/                     # 链接脚本 (STM32H563RIVX_FLASH.ld)
│
├── drivers/                        # 硬件驱动层
│   ├── CMakeLists.txt
│   ├── cmsis/                      # ARM CMSIS 核心头文件与 ST 芯片寄存器定义
│   │   ├── README.md
│   │   ├── include/                # core_cm33.h 等
│   │   └── device/                 # stm32h5xx.h, stm32h563xx.h, system_stm32h5xx.h
│   ├── hal/                        # STM32H5xx HAL 官方驱动库源码与头文件
│   │   ├── README.md
│   │   ├── Inc/                    # stm32h5xx_hal_*.h
│   │   └── Src/                    # stm32h5xx_hal_*.c
│   └── bsp/                        # 板级硬件抽象包
│       ├── rs485/                  # RS485 硬件 DE 流控驱动
│       └── led/                    # 系统状态指示灯
│
├── core/                           # MCU 底层系统胶水层 (CubeMX 友好)
│   ├── README.md
│   ├── inc/                        # stm32h5xx_hal_conf.h, stm32h5xx_it.h, main.h
│   └── src/                        # main.c, stm32h5xx_it.c, stm32h5xx_hal_msp.c, system_stm32h5xx.c
│
├── middlewares/                    # 中间件与通信协议层
│   ├── rtos/FreeRTOS/              # FreeRTOS 源码及 FreeRTOSConfig.h
│   └── protocols/modbus/           # Modbus RTU / 工业通信协议栈
│
├── components/                     # 通用可复用纯 C 组件 (平台无关)
│   ├── ringbuffer/                 # 工业级环形缓冲区 (已集成)
│   └── log/                        # 工业分级日志宏系统 (已集成)
│
├── application/                    # 业务控制应用层
│   ├── inc/
│   └── src/                        # FreeRTOS 任务实现 (RS485 采集任务、业务监控任务)
│
├── tests/                          # 自动化测试与硬件自测模块
│   ├── README.md                   # 测试分层与运行说明
│   ├── CMakeLists.txt
│   ├── unit/                       # 纯 C 算法/协议单元测试 (ringbuffer, modbus codec 等)
│   └── target/                     # 板载硬件在环测试 (RS485 回环、DMA 压测等)
│
└── docs/                           # 项目架构与设计文档
    └── project_architecture.md     # 本文档
```

---

## 五、 构建与编译指令

### 1. 配置项目
```bash
# 默认配置（不包含测试用例，面向发布固件）
cmake -B build

# 开启测试套件配置
cmake -DENABLE_TESTS=ON -B build
```

### 2. 编译组件、固件与测试套件
```bash
# 单独编译组件模块
cmake --build build --target components

# 编译测试套件
cmake --build build --target unit_tests

# 全工程编译 (生成 .elf, .bin, .hex 并打印 Flash/RAM 占用)
cmake --build build
```
