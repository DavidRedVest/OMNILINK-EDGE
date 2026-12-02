# OMNILINK-EDGE

中控（STM32H563）与传感器（STM32F030）固件工程，基于 CMake + Arm GNU Toolchain，支持 macOS / Linux / Windows。

需求、架构与决策记录见 [docs/requirements.md](docs/requirements.md)。

## 环境

- Arm GNU Toolchain（`arm-none-eabi-gcc`），在 PATH 中，或设置环境变量 `ARM_TOOLCHAIN_DIR`
- CMake ≥ 3.25、Ninja
- SEGGER J-Link 软件包（`JLinkExe`）

## 使用

```sh
cmake --preset controller-debug                              # 配置
cmake --build --preset controller-debug                      # 编译，输出在 build/controller-debug/out/
cmake --build --preset controller-debug --target flash-app   # 烧录
```

## 目录

| 目录 | 内容 |
|---|---|
| `cmake/` | 工具链、芯片系列参数、固件公共函数 |
| `third_party/` | 厂商代码（只读），见其中的 README |
| `boards/<板名>/` | 板级代码：HAL 配置、启动文件、链接脚本、时钟、中断、BSP |
| `firmware/<产品>/<镜像>/` | bootloader 与 app 的应用代码 |
| `components/` | 与硬件无关的组件 |
| `tests/` | 主机单元测试 |
| `tools/` | J-Link 脚本模板、打包脚本 |
| `docs/` | 文档 |
