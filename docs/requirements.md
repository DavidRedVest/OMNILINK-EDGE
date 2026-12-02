# OMNILINK-EDGE 固件工程需求与方案

> 本文档是工程的需求、架构方案与决策记录。每次方案调整都要更新本文档，并在文末「决策记录」或「变更记录」中留痕。

- 创建日期：2026-12-02
- 状态：方案讨论中（尚未开始实施）

---

## 1. 项目概述

| 项 | 内容 |
|---|---|
| 芯片 | STM32H563RIV6（Cortex-M33，FPU `fpv5-sp-d16`，最高 250 MHz） |
| 存储 | 2 MB Flash（双 Bank，各 1 MB，扇区 8 KB）、640 KB SRAM |
| 编译器 | Arm GNU Toolchain `arm-none-eabi-gcc` 15.3 |
| 构建 | CMake（≥ 3.25，使用 Presets）+ Ninja |
| 烧录/调试 | SEGGER J-Link（`JLinkExe` 烧录 bin，`JLinkGDBServer` 调试） |
| 开发主机 | macOS / Linux / Windows 均需支持 |
| 固件组成 | Bootloader + Application 两个镜像 |

## 2. 目标

建立一套**工程化程度高、可长期复用的 STM32 固件模板**，以后的新项目在此基础上开始，不需要重新搭建。

## 3. 需求清单

### 3.1 构建与平台

| 编号 | 需求 |
|---|---|
| R-01 | 只用 CMake + 交叉编译链构建，不依赖任何 IDE 工程文件 |
| R-02 | macOS / Linux / Windows 上用同一组命令完成配置、编译和烧录 |
| R-03 | 提供 `CMakePresets.json`，至少包含 `debug`、`release`、`host-test` 三种配置 |
| R-04 | 编译产物包括 `.elf`、`.bin`、`.hex`、`.map`，编译后打印各段大小 |
| R-05 | 导出 `compile_commands.json`，供 clangd 做补全和跳转 |
| R-06 | 固件内嵌版本信息（由 `git describe` 生成） |

### 3.2 代码组织

| 编号 | 需求 |
|---|---|
| R-10 | 厂商代码（HAL、CMSIS、RTOS）只读存放，与项目代码物理隔离，可整体升级 |
| R-11 | HAL 要求用户提供的文件（`hal_conf.h`、中断文件、MSP、时钟配置、启动文件、链接脚本）有明确、固定的存放位置 |
| R-12 | 换板子时只新增/修改 `boards/<板名>/`，应用代码不改 |
| R-13 | 应用层只通过 `board.h` 访问硬件，原则上不直接 include HAL 头文件 |
| R-14 | 与硬件无关的组件（ringbuffer、log、crc 等）能在主机上进行单元测试 |
| R-15 | 编译警告（`-Wall -Wextra`，可选 `-Werror`）只作用于项目自己的代码，不作用于厂商代码 |

### 3.3 Bootloader 与 Application

| 编号 | 需求 |
|---|---|
| R-20 | Bootloader 和 Application 在同一个仓库中维护，作为两个独立的镜像分别编译 |
| R-21 | 两个镜像共享 HAL、CMSIS、board、components，不复制代码 |
| R-22 | Flash 分区（各镜像的起始地址和大小）只在一个地方定义，链接脚本和烧录地址都从这里生成 |
| R-23 | 支持单独烧录 bootloader、单独烧录 app，以及一次烧录两者 |
| R-24 | 生产烧录时可以输出 bootloader + app 合并后的单个镜像 |
| R-25 | App 镜像带镜像头（magic、版本、长度、CRC），bootloader 校验通过后才跳转 |
| R-26 | 中控自身升级采用双备份（A/B）方式：新固件写入备用区，校验通过后切换；升级过程中断电不会变砖 |
| R-27 | 新固件启动后需要确认；未确认（例如反复复位）时自动回滚到旧固件 |
| R-28 | 编译时生成升级包（固件 + 包头），供上位机下发 |

### 3.6 系统组成与升级链路

```text
上位机 ──USB──► 中控（本工程，STM32H563） ──RS485──► 传感器 1..N
```

| 编号 | 需求 |
|---|---|
| R-50 | 用户在上位机选择固件包，通过 USB 下发给中控 |
| R-51 | 中控根据包头中的「目标类型」判断：给自己的固件走双备份升级；给传感器的固件通过 RS485 转发到对应传感器 |
| R-52 | 转发传感器固件采用「先完整接收并校验，再转发」的方式（USB 快、RS485 慢，避免边收边发导致的超时和重传问题） |
| R-53 | 升级进度和结果要回报给上位机 |
| R-54 | 固件签名与防回滚：**暂不实现**，但包头预留字段 |

### 3.4 烧录与调试

| 编号 | 需求 |
|---|---|
| R-30 | 烧录是一个 CMake 目标（如 `flash-app`），J-Link 脚本由 CMake 自动生成，不手写 |
| R-31 | 器件名、烧录地址等参数从 board 配置读取 |
| R-32 | 提供 VS Code + Cortex-Debug 的调试配置 |

### 3.5 质量保障

| 编号 | 需求 |
|---|---|
| R-40 | 统一代码格式（`.clang-format`、`.editorconfig`） |
| R-41 | CI 自动编译固件，并运行主机单元测试 |

---

## 4. 架构方案

### 4.1 关于 CubeMX 的 `Core/` 目录

CubeMX 的 `Core/` 把两类变化原因不同的代码放在一起：

- **换板子时会改的**：`hal_conf.h`、时钟、`it.c`、`msp.c`、引脚、链接脚本、启动文件 → 放进 `boards/<板名>/`
- **换产品时会改的**：`main.c` 和业务逻辑 → 放进各镜像自己的目录（`bootloader/`、`app/`）

因此本模板**不设 `core/` 目录**。

### 4.2 目录结构（草案）

```text
OMNILINK-EDGE/
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/
│   ├── toolchain/arm-none-eabi-gcc.cmake
│   ├── mcu/stm32h5.cmake          # 芯片系列层：内核参数、HAL/CMSIS target
│   └── firmware.cmake             # add_firmware()：bin/hex/size/map/flash 目标
├── third_party/                   # 只读厂商代码，直接放进仓库；每个目录附 VERSION 文件记录来源与版本
│   ├── CMSIS_6/
│   ├── cmsis-device-h5/
│   ├── stm32h5xx-hal-driver/
│   └── FreeRTOS-Kernel/           # 第三阶段加入
├── boards/
│   └── omnilink_h563/
│       ├── board.cmake            # 芯片型号、宏、Flash 分区、J-Link 器件名
│       ├── config/                # stm32h5xx_hal_conf.h 等
│       ├── linker/                # 链接脚本模板（分区地址由 CMake 填入）
│       ├── startup/
│       ├── include/board.h        # 板级对外接口
│       └── src/                   # clock.c、stm32h5xx_it.c、stm32h5xx_hal_msp.c、bsp_*.c
├── components/                    # 与硬件无关的纯 C 组件
├── bootloader/
│   └── src/
├── app/
│   └── src/
├── tests/                         # 主机单元测试（ctest）
├── tools/jlink/                   # J-Link 脚本模板
└── docs/
```

### 4.3 依赖关系

```text
bootloader / app  ──►  board.h (boards/<板名>)  ──►  stm32_hal  ──►  cmsis
        │                                              │
        └──────────►  components                        └──►  hal_config（由 board 提供 hal_conf.h）
```

- **依赖只能向下**，不能反向依赖。
- `hal_conf.h` 由 board 通过一个 INTERFACE target（`hal_config`）提供给 HAL。这样 HAL 拿到了配置文件，却不依赖项目的其他代码。
- **board、bootloader、app 编译为 OBJECT 库，而不是 STATIC 库。** 原因：启动文件中的中断函数和 HAL 中的 `HAL_MspInit` 都是弱符号，链接器不会为了覆盖弱符号去静态库里提取目标文件，导致用户写的中断函数不生效，例如 SysTick 不工作，`HAL_Delay` 卡死。

---

## 5. Bootloader 与 Application 方案

### 5.1 结论：同一仓库，两个独立镜像

**不采用**「同一份代码编译一次，烧录时改地址」的方式，原因如下：

1. 程序的运行地址是**链接时**确定的。向量表、函数指针、常量地址都按链接地址写进了 bin。bin 文件本身不带地址信息，烧到另一个地址上程序会跑飞。
2. Bootloader 和 App 的功能、大小、外设使用都不同，本来就不是同一个程序。

**也不采用**两个完全独立的仓库，因为 HAL、board、components 都会重复一份，后续维护不同步。

**采用的方案：** 一个仓库，一个 CMake 工程，生成两个 ELF。

| | bootloader | app |
|---|---|---|
| 源码 | `bootloader/src/` | `app/src/` |
| 链接地址 | 分区 BOOT | 分区 APP |
| 共享 | HAL、CMSIS、board、components | 同左 |
| 产物 | `bootloader.elf/.bin/.hex` | `app.elf/.bin/.hex` |
| 烧录目标 | `flash-boot` | `flash-app` |

另外提供 `flash-all`，以及合并镜像 `firmware-full.hex`。

### 5.2 双备份方案：利用 H563 的 Bank Swap（提议）

H563 的 2 MB Flash 分为两个 1 MB 的 Bank。选项字节 `SWAP_BANK` 可以交换两个 Bank 的地址映射：

- 当前运行的 Bank **总是**映射在 `0x0800_0000`；
- 备用 Bank **总是**映射在 `0x0810_0000`。

由此得到的方案：

1. 每个 Bank 的布局完全相同：`[bootloader | app | 参数]`。
2. **App 只需链接一次，链接地址固定**，A、B 两个槽位用的是同一个 bin。如果不用 Bank Swap，就得为 A、B 槽位分别链接两个版本的 app。
3. 升级流程：先把 bootloader 复制到备用 Bank，再把新 app 写入备用 Bank → 校验 CRC → 翻转 `SWAP_BANK` → 复位 → 从新 Bank 启动。
4. 回滚：新固件在规定次数内没有确认自己，bootloader 就把 `SWAP_BANK` 翻回去。启动计数存放在备份寄存器或 BKPSRAM 中（具体位置待定）。
5. 代价：每个槽位最多 1 MB，扣除 bootloader 和参数区后，留给 app 的空间约 900 KB 多。

> 实施前需对照 RM0481 确认的细节：交换后 Flash 擦写寄存器中的 Bank 选择（BKSEL）对应的是物理 Bank 还是逻辑 Bank、选项字节修改流程、交换生效的时机。

### 5.3 Flash 分区（草案，待定）

分区只在 `board.cmake` 中定义一次，由 CMake 生成链接脚本，同时用于烧录地址。两个 Bank 的布局相同，下表是从 `0x0800_0000` 看到的当前运行 Bank：

| 分区 | 起始地址 | 大小 | 说明 |
|---|---|---|---|
| BOOT | `0x0800_0000` | 64 KB（8 个扇区） | bootloader |
| APP | `0x0801_0000` | 约 896 KB | 应用程序（开头是镜像头） |
| PARAM | 待定 | 待定 | 参数区（Bank 切换后是否跟随，待定） |
| 传感器固件缓存 | 待定 | 待定 | 见 Q-7 |

### 5.4 跳转与启动要点

- Bootloader 跳转前：关闭中断，反初始化外设和时钟（`HAL_DeInit`），关闭 SysTick，清除挂起中断，设置 MSP，再跳转到 App 的复位向量。
- App 启动时把 `SCB->VTOR` 设为自己的向量表地址。地址取自链接脚本符号，不要在代码里写死。
- App 镜像头位于 APP 分区开头，由编译后的步骤（脚本）计算并填入长度和 CRC。

### 5.5 三种输出文件

一次编译会生成三类文件，用途不同：

| 输出 | 内容 | 用途 | 烧录方式 |
|---|---|---|---|
| `bootloader.bin`、`app.bin` | 各自单独一个 | 开发调试 | `flash-boot` / `flash-app`，分别烧到各自地址 |
| `factory.hex`（及 `factory.bin`） | bootloader + app 按地址合并 | 工厂生产 | 一次烧录到 `0x0800_0000` |
| `app.pkg` | 包头 + app.bin | 现场升级 | 上位机通过 USB 下发 |

**合并的原理：** bin 文件不带地址，内容就是从某个地址开始的连续字节。把 bootloader 放在 `0x0800_0000`、app 放在 `0x0801_0000`，中间没用完的部分填 `0xFF`（Flash 擦除后的值），拼成一个从 `0x0800_0000` 开始的连续文件，就是合并后的 bin。hex 文件每行自带地址，合并时不用填充，所以生产优先用 hex。合并文件**不会**根据需要选择烧哪一段，而是把整块 Flash 的初始内容一次性写进去。

合并由 CMake 中的一个目标（`factory`）完成。它依赖 bootloader 和 app 两个目标，在两者编译完成后调用合并工具。

### 5.6 待决定

- 合并、打包、计算 CRC 所用的工具（见 Q-9）
- Bootloader 是否使用一份更精简的 `hal_conf.h`。默认先与 App 共用一份，未用到的代码由 `--gc-sections` 去掉。

---

## 6. 构建与烧录

```sh
cmake --preset debug                            # 配置
cmake --build --preset debug                    # 编译 bootloader 和 app
cmake --build --preset debug --target flash-app # 只烧录 app
cmake --build --preset debug --target flash-all # 烧录全部
ctest --preset host-test                        # 主机单元测试
```

- J-Link 脚本由 `tools/jlink/*.jlink.in` 模板生成，器件名、bin 路径、烧录地址都来自 board 配置。
- `JLinkExe` 的路径通过 `find_program` 查找，也可以用缓存变量 `JLINK_EXE` 手动指定。

---

## 7. 实施阶段

| 阶段 | 内容 | 验收标准 |
|---|---|---|
| P1 | 工具链、Presets、厂商代码、board、app 点灯程序、`flash-app` | 板上 LED 按 `HAL_Delay` 节奏闪烁 |
| P2 | bootloader 镜像、Flash 分区、跳转、镜像头与校验、`flash-all`、合并镜像 | 上电后 bootloader 校验通过并跳转到 app |
| P3 | components、主机单元测试、CI、格式化配置 | CI 通过 |
| P4 | FreeRTOS（`ARM_CM33_NTZ`，HAL 时基改用 TIM） | 多任务运行 |
| P5 | 升级功能与业务（RS485 等） | 按升级策略验收 |

---

## 8. 待讨论事项

| 编号 | 问题 | 当前倾向 |
|---|---|---|
| Q-1 | 是否用 CubeMX 生成代码 | **已定（D-09）**：不用 |
| Q-2 | 模板复用范围：只做 H5，还是跨系列 | 结构上预留扩展点，第一版只实现 H5 |
| Q-3 | 厂商代码用 git submodule 还是直接放进仓库 | **已定（D-10）**：直接放进仓库 |
| Q-4 | 是否启用 TrustZone | 不启用 |
| Q-5 | Flash 分区大小与升级策略 | 升级策略已定（D-08），分区大小见 5.3 |
| Q-6 | 传感器使用什么 MCU？传感器固件是否也在本仓库中维护？有几种传感器？ | 待用户确认 |
| Q-7 | 中控是否有外部 Flash？传感器固件在中控上缓存到哪里？ | 待用户确认 |
| Q-8 | USB 用哪个设备类（CDC 虚拟串口 / HID / 自定义 Bulk）？上位机由谁开发、用什么语言？ | 倾向 CDC：各平台免驱 |
| Q-9 | 主机构建环境是否允许依赖 Python（用于合并、打包、计算 CRC）？ | 待用户确认 |
| Q-10 | RS485 协议：自定义协议还是 Modbus？传感器怎么编址？ | 待用户确认 |
| Q-11 | 传感器端的升级方式：单区 bootloader 还是同样双备份？ | 待用户确认 |

---

## 9. 决策记录

| 编号 | 日期 | 决策 | 原因 | 状态 |
|---|---|---|---|---|
| D-01 | 2026-12-02 | 放弃旧工程结构，从零按新方案搭建；旧代码保留在 git 历史中（`224eb86` 及之前） | 旧方案存在结构性问题，需要重新规划 | 已确定 |
| D-02 | 2026-12-02 | 构建方案：CMake + Presets + Ninja + arm-none-eabi-gcc | 跨平台，不依赖 IDE | 已确定 |
| D-03 | 2026-12-02 | 不设 `core/`，拆分为 `boards/<板名>/` 和各镜像目录 | 按变化原因分离，便于复用 | 提议 |
| D-04 | 2026-12-02 | board 和镜像代码使用 OBJECT 库 | 避免弱符号覆盖失效 | 提议 |
| D-05 | 2026-12-02 | `hal_conf.h` 由 board 通过 `hal_config` target 注入 HAL | 消除反向依赖 | 提议 |
| D-06 | 2026-12-02 | Bootloader 与 App：同一仓库、两个独立镜像、共享底层库 | 链接地址在链接时确定，不能在烧录时更改；同时避免代码重复 | 提议 |
| D-07 | 2026-12-02 | 烧录作为 CMake 目标，J-Link 脚本自动生成 | 参数单一来源，跨平台 | 提议 |
| D-08 | 2026-12-02 | 中控自身升级采用双备份方式；实现上提议使用 H563 的 Bank Swap | 断电安全、可回滚；Bank Swap 下 app 只需链接一次 | 双备份已确定，Bank Swap 为提议 |
| D-09 | 2026-12-02 | 不使用 CubeMX 生成的代码，全部手写 | 用户决定 | 已确定 |
| D-10 | 2026-12-02 | 厂商代码手动下载后直接放进仓库 `third_party/`，记录来源与版本 | 用户决定 | 已确定 |
| D-11 | 2026-12-02 | 固件签名与防回滚暂缓实现，包头预留字段 | 用户决定 | 已确定 |
| D-12 | 2026-12-02 | 传感器固件由中控先完整接收、校验后再经 RS485 转发 | USB 与 RS485 速率差异大 | 提议 |

## 10. 变更记录

| 日期 | 变更 |
|---|---|
| 2026-12-02 | 创建文档，记录初版需求与方案 |
| 2026-12-02 | 加入系统组成与升级链路（3.6）、双备份 Bank Swap 方案（5.2）、三种输出文件说明（5.5）；记录 D-08 ~ D-12，新增待讨论项 Q-6 ~ Q-11 |
