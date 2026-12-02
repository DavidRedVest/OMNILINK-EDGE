# OMNILINK-EDGE 固件工程需求与方案

> 本文档是工程的需求、架构方案与决策记录。每次方案调整都要更新本文档，并在文末「决策记录」或「变更记录」中留痕。

- 创建日期：2026-12-02
- 状态：方案讨论中（尚未开始实施）

---

## 1. 项目概述

### 1.1 系统组成

```text
上位机 ──USB CDC──► 中控 ──RS485 / Modbus──► 传感器 1..N
```

| 设备 | 芯片 | 内核 | 固件组成 | 升级方式 |
|---|---|---|---|---|
| 中控 | STM32H563RIV6（2 MB Flash 双 Bank，扇区 8 KB；640 KB SRAM） | Cortex-M33，带 FPU | bootloader + app | 双备份，纯软件实现 |
| 传感器 | STM32F030（具体型号待定，见 Q-12） | Cortex-M0，无 FPU，无 VTOR | bootloader + app | bootloader 直接覆盖旧 app，不做备份 |

### 1.2 开发环境

| 项 | 内容 |
|---|---|
| 编译器 | Arm GNU Toolchain `arm-none-eabi-gcc` 15.3（两种芯片共用一套） |
| 构建 | CMake（≥ 3.25，使用 Presets）+ Ninja |
| 辅助脚本 | Python 3（只用标准库，不依赖 pip 包） |
| 烧录/调试 | SEGGER J-Link（`JLinkExe` 烧录，`JLinkGDBServer` 调试） |
| 开发主机 | macOS / Linux / Windows |

## 2. 目标

1. 建立一套**工程化程度高、可长期复用的 STM32 固件模板**，新项目以此为起点。
2. 在一个仓库里维护中控和传感器的全部固件，共用协议、组件和构建体系。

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
| R-07 | 同一套构建体系支持多个芯片系列（第一批：STM32H5、STM32F0） |

### 3.2 代码组织

| 编号 | 需求 |
|---|---|
| R-10 | 厂商代码（HAL、CMSIS 等）手动下载后放进 `third_party/`，只读，记录来源与版本 |
| R-11 | 不使用 CubeMX 生成的代码，全部手写 |
| R-12 | HAL 要求用户提供的文件（`hal_conf.h`、中断、MSP、时钟、启动文件、链接脚本）放在 `boards/<板名>/` |
| R-13 | bootloader 和 app 只通过 `board.h` 访问硬件，原则上不直接 include HAL 头文件 |
| R-14 | 与硬件无关的组件（ringbuffer、crc、modbus、升级包解析等）能在主机上进行单元测试 |
| R-15 | 编译警告只作用于项目自己的代码，不作用于厂商代码 |

### 3.3 Bootloader 与 App（两种板子通用）

| 编号 | 需求 |
|---|---|
| R-20 | bootloader 和 app 是同一仓库中的两个独立镜像，分别链接到各自的分区 |
| R-21 | 共享 HAL、CMSIS、board、components，不复制代码 |
| R-22 | Flash 分区只在 `board.cmake` 中定义一次，链接脚本、烧录地址、C 代码中的地址常量都从这里生成 |
| R-23 | 支持单独烧录 bootloader、单独烧录 app、一次烧录全部 |
| R-24 | 输出生产用的合并镜像（`factory.hex`） |
| R-25 | app 带镜像头（magic、目标类型、版本、长度、CRC32），bootloader 校验通过后才跳转 |

### 3.4 中控升级

| 编号 | 需求 |
|---|---|
| R-30 | 中控自身升级采用双备份方式，**纯软件实现**，不使用 Bank Swap 等硬件特性 |
| R-31 | 升级过程中任何时刻断电，重新上电后都能启动到一个可用的固件 |
| R-32 | Flash 尾部有一个配置区，保存启动标志、升级状态和设备参数；写入过程要能承受断电 |
| R-33 | 中控没有外部 Flash；传感器固件的暂存也使用内部 Flash |

### 3.5 传感器升级

| 编号 | 需求 |
|---|---|
| R-40 | 传感器 bootloader 直接擦除并覆盖旧 app，不做备份 |
| R-41 | 因为升级时 app 会被擦掉，**传感器 bootloader 本身必须能通过 RS485/Modbus 接收固件** |
| R-42 | 升级中断电后，传感器停留在 bootloader，等待中控重新下发 |

### 3.6 通信与升级链路

| 编号 | 需求 |
|---|---|
| R-50 | 上位机通过 USB CDC 虚拟串口与中控通信 |
| R-51 | 用户在上位机选择固件包下发给中控；中控按包头的「目标类型」判断：给自己的固件走双备份升级；给传感器的固件转发到对应传感器 |
| R-52 | 传感器固件采用「中控完整接收并校验后，再通过 RS485 转发」的方式 |
| R-53 | 升级进度和结果回报给上位机 |
| R-54 | 中控与传感器之间使用 Modbus RTU，升级使用自定义功能码 |
| R-55 | 自行实现轻量的 Modbus 协议栈，替代 libmodbus（详见第 6 节） |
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

### 4.2 目录结构（草案）

```text
OMNILINK-EDGE/
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/
│   ├── toolchain/arm-none-eabi-gcc.cmake   # 只负责找编译器，不含 CPU 参数
│   ├── mcu/
│   │   ├── stm32h5.cmake                    # Cortex-M33 参数，定义 H5 的 HAL/CMSIS target
│   │   └── stm32f0.cmake                    # Cortex-M0 参数，定义 F0 的 HAL/CMSIS target
│   └── firmware.cmake                       # add_firmware()：bin/hex/size/map/flash/pkg
├── third_party/                             # 只读厂商代码；每个目录附 VERSION 文件
│   ├── CMSIS_6/
│   ├── cmsis-device-h5/
│   ├── cmsis-device-f0/
│   ├── stm32h5xx-hal-driver/
│   └── stm32f0xx-hal-driver/
├── boards/
│   ├── controller_h563/
│   │   ├── board.cmake          # MCU、宏定义、Flash 分区、J-Link 器件名
│   │   ├── config/              # stm32h5xx_hal_conf.h
│   │   ├── linker/              # 链接脚本模板（分区由 CMake 填入）
│   │   ├── startup/
│   │   ├── include/board.h
│   │   └── src/                 # clock、it、msp、bsp_led、bsp_rs485、bsp_usb、bsp_flash…
│   └── sensor_f030/
│       └── …                    # 结构同上
├── firmware/
│   ├── controller/
│   │   ├── bootloader/
│   │   └── app/
│   └── sensor/
│       ├── bootloader/
│       └── app/
├── components/                  # 与硬件无关、可主机测试
│   ├── ringbuffer/
│   ├── crc/
│   ├── modbus/                  # 自研 Modbus RTU（主站 + 从站）
│   ├── fwpkg/                   # 升级包/镜像头的格式定义与解析（固件与 Python 共用同一份定义）
│   └── kvconfig/                # 掉电安全的配置区（追加记录式）
├── tests/                       # 主机单元测试（ctest）
├── tools/
│   ├── jlink/                   # J-Link 脚本模板
│   ├── fw_merge.py              # 生成 factory.hex
│   └── fw_pack.py               # 生成 .pkg、填写镜像头 CRC
└── docs/
```

### 4.3 一个构建目录对应一块板子

不同芯片的编译参数不同（M33 硬浮点 / M0 软浮点），HAL 也不同。因此：

- 每次配置只选一块板子：`cmake --preset controller-debug` 或 `cmake --preset sensor-debug`；
- 一个构建目录编译该板子的 bootloader 和 app；
- CPU 参数挂在 target 上，不用全局的 `add_compile_options`；
- `components/` 会针对每块板子各编译一次，代码只有一份。

### 4.4 依赖关系

```text
firmware/<产品>/<镜像>  ──►  board.h (boards/<板名>)  ──►  hal  ──►  cmsis
        │                                                   │
        └──────────►  components                             └──►  hal_config（board 提供 hal_conf.h）
```

- 依赖只能向下。
- `hal_conf.h` 由 board 通过 INTERFACE target `hal_config` 注入 HAL。
- board 和镜像代码编译为 **OBJECT 库**，因为启动文件中的中断函数和 HAL 的 MSP 回调都是弱符号，放在静态库里不会被链接进来。

---

## 5. 中控（STM32H563）Bootloader 与 App

### 5.1 双备份的两种软件实现

| | 方案 A：下载区 + 运行区（**提议**） | 方案 B：A/B 两区轮流运行 |
|---|---|---|
| 原理 | app 永远在运行区执行；新固件写入下载区，校验通过后由 bootloader 复制到运行区 | 两个区都能运行，新固件写入非当前区，校验后切换启动区 |
| app 编译次数 | 一次 | 两次（分别链接到两个区，上位机或中控要选对版本） |
| 断电安全 | 是：复制中断电，下载区里的新固件还在，重新上电后继续复制 | 是 |
| 回滚到旧版本 | 不能（复制后旧版本被覆盖）；可以靠复制前的完整校验来保证新固件完整 | 能 |
| 传感器固件暂存 | **可以复用下载区** | 非当前区里保存着旧版本备份，暂存传感器固件会破坏备份，要另找空间 |
| 复杂度 | 低 | 中 |

提议采用方案 A，理由：只编译一次、实现简单，并且下载区可以兼作传感器固件的暂存区，正好解决中控没有外部 Flash 的问题。待用户确认（Q-13）。

### 5.2 Flash 分区（方案 A，草案）

利用双 Bank 的「读写并行」特性：app 在 Bank1 运行时擦写 Bank2，CPU 不会因为 Flash 擦写而停顿。

| 分区 | 起始地址 | 大小 | 所在 Bank | 说明 |
|---|---|---|---|---|
| BOOT | `0x0800_0000` | 64 KB | Bank1 | bootloader |
| APP | `0x0801_0000` | 960 KB | Bank1 | 运行区，开头是镜像头 |
| DL | `0x0810_0000` | 960 KB | Bank2 | 下载区：中控新固件或传感器固件的暂存 |
| RESERVED | `0x081F_0000` | 48 KB | Bank2 | 保留 |
| CONFIG | `0x081F_C000` | 16 KB（2 × 8 KB 扇区） | Bank2 | 配置区，两个扇区交替使用 |

### 5.3 升级流程（中控自身）

1. app 通过 USB 接收升级包，写入 DL 区，边收边算 CRC。
2. 接收完毕后校验包头和 CRC；通过后，在 CONFIG 区写入「待更新」标志并复位。
3. bootloader 发现标志 → 再次校验 DL → 擦除 APP → 复制 → 校验 APP → 清除标志 → 跳转。
4. 第 3 步中任意时刻断电：标志仍在，DL 完好，上电后从头再复制一遍。
5. **中控 bootloader 不需要 USB 和 RS485 驱动**，只做校验、复制和跳转，保持很小。

### 5.4 配置区（CONFIG）

- H5 的 Flash 最小写入单位是 16 字节（带 ECC），同一位置写过之后不能再改写。因此配置区采用**追加记录**的方式：每次修改都在后面追加一条带序号和 CRC 的新记录，读取时取最后一条有效记录；一个扇区写满后，整理到另一个扇区再擦除旧扇区。
- 写入一半时断电，未写完的 16 字节在读取时可能触发 ECC 错误（NMI）。读取配置区的代码要能处理这种情况（实施时对照 RM0481 确认处理方法）。
- bootloader 和 app 都要读写配置区，所以这部分代码放在 `components/kvconfig`，Flash 读写接口由 board 提供。

### 5.5 跳转要点

- bootloader 跳转前：关中断，反初始化外设和时钟，关 SysTick，清除挂起中断，设置 MSP，跳转到 app 复位向量。
- app 启动时设置 `SCB->VTOR` 为自己的向量表地址（取自链接脚本符号）。

---

## 6. 传感器（STM32F030）Bootloader 与 App

### 6.1 Cortex-M0 没有 VTOR

F030 的 Cortex-M0 内核不能通过 VTOR 移动向量表。app 放在偏移地址上运行时，必须：

1. app 的链接脚本在 SRAM 开头预留向量表空间（48 个向量，192 字节）；
2. app 启动时把自己的向量表复制到 SRAM 起始地址；
3. 设置 `SYSCFG_CFGR1.MEM_MODE`，把 SRAM 映射到地址 0。

### 6.2 Flash 分区（待定，取决于具体型号）

F030 的 Flash 页大小为 1 KB（F030x4/x6/x8）或 2 KB（F030xC），最小写入单位是半字（16 位）。

| 分区 | 说明 |
|---|---|
| BOOT | bootloader，包含 RS485 驱动和精简版 Modbus 从站；目标是 12 ~ 16 KB 以内 |
| APP | 应用程序，开头是镜像头 |
| CONFIG | 末尾 1 ~ 2 页：Modbus 地址、校准参数等 |

### 6.3 升级流程（传感器）

1. 中控在 app 中通过自定义功能码通知传感器「进入升级」，传感器写标志并复位进入 bootloader。
2. bootloader 应答后，中控分块发送固件；bootloader 擦除 APP 并按块写入，每块带序号，每块应答。
3. 全部写完后校验整体 CRC，通过后写入有效标志并跳转。
4. 中途断电或校验失败：APP 无有效标志，上电后停留在 bootloader 等待。

---

## 7. 自研 Modbus 协议栈（重点讨论项，细节后续确定）

不用 libmodbus 的原因：

- 它面向 Linux / Windows 等有操作系统的主机设计，依赖 POSIX 接口，不适合单片机；
- 许可证是 LGPL，静态链接进固件有额外的合规要求；
- F030 bootloader 只有十几 KB 空间，需要一个很小的从站实现。

初步设想：

- 放在 `components/modbus/`，纯 C，不依赖硬件，可以在主机上测试；
- 底层通过接口函数访问串口发送、接收和定时器，由 board 实现；
- 主站（中控）和从站（传感器）共用帧编解码与 CRC16；
- 编译开关可以裁剪，让传感器 bootloader 只带最少的功能；
- 升级使用 Modbus 规范允许的用户自定义功能码（65–72、100–110）。

待讨论：帧间隔（3.5 字符时间）的检测方式、主站轮询与超时重试、广播、上位机与中控之间的 USB 通信是否沿用同一种帧格式。

---

## 8. 输出文件

每块板子编译后生成：

| 文件 | 内容 | 用途 |
|---|---|---|
| `bootloader.bin/.hex`、`app.bin/.hex` | 各自单独 | 开发调试，分别烧录 |
| `factory.hex` | bootloader + app 按地址合并 | 工厂生产，一次烧录 |
| `<产品>-app-<版本>.pkg` | 升级包头 + app | 上位机下发升级 |

- bin 文件不带地址，hex 文件每行自带地址。合并就是把两段内容按各自的地址放进同一个文件，生产烧录优先用 hex。
- 合并和打包由 Python 脚本完成；CMake 中的 `factory`、`pkg` 目标依赖 bootloader 和 app 两个目标，编译完成后自动调用脚本。

### 升级包头（草案）

| 字段 | 说明 |
|---|---|
| magic | 固定值，识别升级包 |
| header_version | 包头格式版本 |
| target_type | 目标类型：中控 / 传感器类型 X…，中控据此决定自己升级还是转发 |
| hw_compat | 适用的硬件版本 |
| fw_version | 固件版本 |
| image_size | 固件长度 |
| image_crc32 | 固件 CRC32 |
| reserved | 预留给以后的签名等字段 |
| header_crc32 | 包头自身的 CRC |

---

## 9. 构建与烧录

```sh
cmake --preset controller-debug
cmake --build --preset controller-debug                     # 编译中控 bootloader + app
cmake --build --preset controller-debug --target flash-all  # 烧录
cmake --build --preset controller-debug --target factory    # 生成 factory.hex
cmake --build --preset controller-debug --target pkg        # 生成升级包
ctest --preset host-test                                    # 主机单元测试
```

传感器板子把 `controller` 换成 `sensor` 即可。

---

## 10. 实施阶段

| 阶段 | 内容 | 验收标准 |
|---|---|---|
| P1 | 构建体系、中控 board、中控 app 点灯、`flash-app` | 中控板上 LED 按 `HAL_Delay` 闪烁 |
| P2 | 加入 F0 系列、传感器 board、传感器 app 点灯 | 同一套构建体系编译、烧录两种板子 |
| P3 | 两种板子的 bootloader、分区、跳转、镜像头、`factory`、`pkg`、Python 脚本 | 上电后 bootloader 校验通过并跳转到 app |
| P4 | components（crc、ringbuffer、kvconfig、fwpkg）、主机单元测试、CI | CI 通过 |
| P5 | 自研 Modbus 协议栈、RS485 驱动 | 中控与传感器能正常读写寄存器 |
| P6 | USB CDC、中控自身升级 | 上位机下发后完成升级，断电测试通过 |
| P7 | 传感器固件转发与升级 | 上位机经中控升级传感器 |

---

## 11. 待讨论事项

| 编号 | 问题 | 当前状态 |
|---|---|---|
| Q-1 | 是否用 CubeMX 生成代码 | 已定（D-09）：不用 |
| Q-2 | 模板复用范围 | 已定：至少支持 H5 和 F0 |
| Q-3 | 厂商代码的管理方式 | 已定（D-10）：直接放进仓库 |
| Q-4 | 是否启用 TrustZone | 不启用 |
| Q-9 | 能否依赖 Python | 已定（D-15）：可以 |
| Q-12 | F030 的具体型号（Flash 容量）？传感器有几种，是否各用不同固件？ | 待确认 |
| Q-13 | 双备份采用方案 A（下载区 + 运行区）还是方案 B（A/B 轮流运行）？是否必须能回滚到旧版本？ | 倾向方案 A |
| Q-14 | USB 协议栈：TinyUSB 还是 ST 的协议栈？ | 倾向 TinyUSB（见下注） |
| Q-15 | 中控 app 是否使用 RTOS？ | 待确认；传感器默认裸机 |
| Q-16 | 多个传感器的升级方式：逐个升级，还是同类型广播？ | 待确认 |
| Q-17 | 上位机 ↔ 中控的 USB 通信协议：沿用 Modbus 帧，还是另定义带长度字段的帧？ | 待讨论（USB CDC 没有字符间隔，Modbus RTU 依靠时间间隔分帧的方式不适用） |
| Q-18 | Modbus 协议栈细节 | 后续重点讨论 |

> Q-14 注：ST 为 H5 提供的官方 USB 方案是 USBX（Azure RTOS 的一部分），体量较大，而且与 CubeMX 绑定较深。TinyUSB 支持 STM32H5，MIT 许可，纯 C，容易集成进 CMake。

---

## 12. 决策记录

| 编号 | 日期 | 决策 | 原因 | 状态 |
|---|---|---|---|---|
| D-01 | 2026-12-02 | 放弃旧工程结构，从零搭建；旧代码保留在 git 历史中（`224eb86` 及之前） | 重新规划 | 已确定 |
| D-02 | 2026-12-02 | CMake + Presets + Ninja + arm-none-eabi-gcc | 跨平台，不依赖 IDE | 已确定 |
| D-03 | 2026-12-02 | 不设 `core/`，拆分为 `boards/<板名>/` 和 `firmware/<产品>/<镜像>/` | 按变化原因分离 | 提议 |
| D-04 | 2026-12-02 | board 和镜像代码使用 OBJECT 库 | 避免弱符号覆盖失效 | 提议 |
| D-05 | 2026-12-02 | `hal_conf.h` 由 board 通过 `hal_config` 注入 HAL | 消除反向依赖 | 提议 |
| D-06 | 2026-12-02 | bootloader 与 app：同一仓库、两个独立镜像、共享底层库 | 链接地址在链接时确定，不能在烧录时更改 | 提议 |
| D-07 | 2026-12-02 | 烧录作为 CMake 目标，J-Link 脚本自动生成 | 参数单一来源 | 提议 |
| D-08 | 2026-12-02 | 中控自身升级采用双备份 | 断电安全 | 已确定 |
| D-09 | 2026-12-02 | 不使用 CubeMX 代码 | 用户决定 | 已确定 |
| D-10 | 2026-12-02 | 厂商代码直接放进仓库并记录版本 | 用户决定 | 已确定 |
| D-11 | 2026-12-02 | 签名与防回滚暂缓，包头预留字段 | 用户决定 | 已确定 |
| D-12 | 2026-12-02 | 传感器固件先完整接收、校验，再转发 | USB 与 RS485 速率差异大 | 提议 |
| D-13 | 2026-12-02 | ~~双备份使用 H563 Bank Swap~~ → 改为纯软件实现，不用 Bank Swap | 用户要求尽量不用复杂的硬件功能 | 已确定（取代 D-08 中的 Bank Swap 提议） |
| D-14 | 2026-12-02 | 传感器（STM32F030）也在本仓库维护，同样分 bootloader 和 app；传感器不做备份，bootloader 直接覆盖 | 用户决定；共用协议与构建体系 | 已确定 |
| D-15 | 2026-12-02 | 辅助脚本使用 Python 3，只用标准库 | 用户允许；只用标准库可以避免额外安装 | 已确定 |
| D-16 | 2026-12-02 | USB 采用 CDC 虚拟串口 | 各平台免驱 | 已确定 |
| D-17 | 2026-12-02 | RS485 使用 Modbus RTU，升级用自定义功能码；自研轻量协议栈替代 libmodbus | 用户决定；libmodbus 不适合单片机 | 已确定（细节待讨论） |
| D-18 | 2026-12-02 | 配置区放在 Flash 尾部，采用追加记录、双扇区交替 | 掉电安全；适配 H5 每 16 字节只能写一次的限制 | 提议 |
| D-19 | 2026-12-02 | 一个构建目录对应一块板子，通过 Preset 选择 | 不同芯片的编译参数和 HAL 不同 | 提议 |

## 13. 变更记录

| 日期 | 变更 |
|---|---|
| 2026-12-02 | 创建文档，记录初版需求与方案 |
| 2026-12-02 | 加入系统组成与升级链路、双备份 Bank Swap 方案、输出文件说明；记录 D-08 ~ D-12 |
| 2026-12-02 | 重构文档：加入传感器（F030）；双备份改为纯软件实现，Bank Swap 方案作废；新增配置区、自研 Modbus、升级包头、F0 无 VTOR 的处理；目录结构改为多板子、多产品；记录 D-13 ~ D-19 |
