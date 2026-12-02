# OMNILINK-EDGE

> 面向工业互联与边缘控制的高可靠嵌入式固件框架 (基于 STM32H563RIV6 / ARM Cortex-M33)

---

## 📖 项目简介

**OMNILINK-EDGE** 是一套专为工业互联控制终端打造的模块化、跨平台嵌入式底层固件工程。项目依托 ST 高性能微控制器 **STM32H563RIV6**（Cortex-M33 @ 250MHz），结合现代 **Modern CMake** 构建体系与分层解耦架构，提供从硬件外设驱动、工业总线协议到实时任务调度的全套标准底座。

---

## ⚡ 核心特性

- **跨平台构建**：基于现代分层 CMake + Ninja，统一配置 `cmake/arm-none-eabi.cmake`，无缝支持 macOS、Linux 与 Windows 开发环境。
- **高性能硬件平台**：针对 STM32H563RIV6（250 MHz Cortex-M33，单精度硬件浮点 FPU `fpv5-sp-d16`，DSP 指令集，TrustZone 安全机制，2MB Dual-Bank Flash）。
- **工业级 RS485 总线**：
  - 基于芯片原生 **硬件 Driver Enable (DE)** 半双工流控，消除软件延时翻转 GPIO 引起的时钟抖动与冲突；
  - 采用 **UART + DMA + IDLE 空闲中断** 配合通用环形缓冲，实现高吞吐、零丢失的数据接收。
- **务实的 RTOS 演化路线**：
  - 首期采用 **FreeRTOS 原生 API**（Task Notification、Queue 等），发挥轻量与速度优势；
  - 架构上实现业务纯 C 逻辑与调度胶水层分离，后期可通过 Git 分支无痛演进至 **ThreadX (Azure RTOS)**。
- **模块化解耦设计**：
  - `core`: 芯片级初始化、中断服务与启动胶水代码（CubeMX 友好）；
  - `drivers`: ARM CMSIS 标准层、STM32H5 HAL 库及 BSP 板级外设；
  - `components`: 独立于硬件的通用轮子（高效环形缓冲区 `ringbuffer`、工业分级彩色日志 `log`）；
  - `middlewares`: 实时操作系统及工业通信协议（Modbus RTU 等）；
  - `application`: 业务逻辑与 RTOS 任务调度；
  - `tests`: 单元测试与板载硬件在环测试模块。

---

## 📁 工程目录结构

```text
OMNILINK-EDGE/
├── CMakeLists.txt              # 顶层 CMake 构建入口
├── cmake/                      # 交叉编译工具链与 CPU 编译选项
├── target/                     # 汇编启动文件 (startup) 与链接脚本 (linker)
├── drivers/                    # CMSIS 标准头文件、HAL 驱动库与 BSP
├── core/                       # MCU 系统级核心代码 (main, it, msp, hal_conf)
├── middlewares/                # FreeRTOS 源码与工业协议栈 (Modbus)
├── components/                 # 纯 C 通用基础组件 (ringbuffer, log)
├── application/                # 业务逻辑与任务调度
├── tests/                      # 单元测试 (unit) 与硬件在环测试 (target)
└── docs/                       # 架构与开发规范文档
```

---

## 🚀 快速上手

### 环境依赖

1. **交叉编译工具链**：[GNU Arm Embedded Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) (`arm-none-eabi-gcc` 15.3.1 或更新版本)
2. **构建系统**：[CMake](https://cmake.org/) (>= 3.22) 与 [Ninja](https://ninja-build.org/) 或 Make

### 编译与构建

```bash
# 1. 生成构建目录
cmake -B build

# 2. 编译通用组件库验证
cmake --build build --target components

# 3. 启用并编译测试套件
cmake -DENABLE_TESTS=ON -B build
cmake --build build --target unit_tests

# 4. 全工程编译 (生成 .elf, .hex, .bin 及内存占用统计)
cmake --build build
```

---

## 📚 详细文档

更多详细的软硬件设计决策、总线时序考量以及库文件放置规范，请参阅：
👉 [**工程设计规范文档 (`docs/project_architecture.md`)**](docs/project_architecture.md)

---

## 📄 开源许可证

本项目遵循 [MIT License](LICENSE) 协议。
