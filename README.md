# OMNILINK-EDGE

基于 CMake + Arm GNU Toolchain 的跨平台 STM32 固件工程模板（当前为中控 STM32H563，支持 macOS / Linux / Windows）。

需求、架构与决策记录见 [docs/requirements.md](docs/requirements.md)；USB 2.0 原理与排障参考手册见 [docs/usb_notes.md](docs/usb_notes.md)。

## 环境

- Arm GNU Toolchain（`arm-none-eabi-gcc`），在 PATH 中，或设置环境变量 `ARM_TOOLCHAIN_DIR`
- CMake ≥ 3.25、Ninja
- SEGGER J-Link 软件包（`JLinkExe`）

## 快速开始

```sh
cmake --preset debug                              # 配置（Debug）
cmake --build --preset debug                      # 编译，产物在 build/debug/out/
cmake --build --preset debug --target flash-app   # J-Link 烧录 app.bin
```

Release 构建将 `debug` 替换为 `release` 即可。

## 目录结构

每个代码目录都采用标准的 `CMakeLists.txt`，根 [CMakeLists.txt](CMakeLists.txt) 按依赖从底向上串起全工程：

| 目录 / 文件 | 说明 |
|---|---|
| `CMakeLists.txt` | **总入口**：芯片型号、CPU 参数、Flash 分区表与子模块编排（新项目换芯片只需改这里顶部配置区） |
| `CMakePresets.json` | 统一的 `debug` / `release` 构建预设 |
| `cmake/toolchain.cmake` | 通用 `arm-none-eabi-gcc` 工具链配置（所有 Cortex-M 芯片共用） |
| `cmake/firmware.cmake` | `add_firmware()`：从 `.ld.in` 生成链接脚本、编 `.elf`/`.bin`/`.hex`/`.map`、打印大小、生成 J-Link 烧录目标 |
| `third_party/` | 厂商只读代码（CMSIS、HAL、FreeRTOS、USBX）及 `CMakeLists.txt` |
| `board/` | 当前板级硬件抽象：HAL 配置、启动文件、链接脚本模板、时钟、中断、外设 BSP |
| `app/` | 应用程序源码（只通过 `board.h` 访问硬件） |
| `bootloader/` | 引导程序（P5 阶段启用） |
| `components/` | 与硬件无关的纯 C 组件（可主机 `ctest` 单元测试） |
| `tests/` | 主机单元测试 |
| `tools/` | J-Link 脚本模板、固件合并/打包 Python 脚本 |
| `docs/` | 需求、设计文档与技术参考手册（`requirements.md`、`usb_notes.md`） |

## 基于此模板新建项目

1. 复制本仓库结构；
2. 替换 `third_party/` 中的器件头文件与 HAL，并同步更新 `third_party/CMakeLists.txt` 中的路径；
3. 替换 `board/` 中的启动文件、链接脚本模板、`hal_conf.h` 与板级驱动；
4. 修改根 `CMakeLists.txt` 顶部的「芯片与 Flash 分区配置」即可编译。
