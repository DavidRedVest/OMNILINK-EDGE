# OMNILINK-EDGE 固件工程需求与方案

> 本文档是工程的需求、架构方案与决策记录。每次方案调整都要更新本文档，并在文末「决策记录」或「变更记录」中留痕。

- 创建日期：2026-12-02
- 状态：方案讨论中（尚未开始实施）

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
| RTOS | 先用 FreeRTOS，后续迁移到 ThreadX（中控和传感器都用 RTOS） |
| USB | USBX（CDC ACM 设备类） |
| 通信协议 | Modbus RTU（USB 和 RS485 两段都用），协议栈自研 |
| 开发主机 | macOS / Linux / Windows |

## 2. 目标

1. 建立一套**工程化程度高、可长期复用的 STM32 固件模板**，新项目以此为起点。
2. 在一个仓库中维护中控和传感器的全部固件，共用协议、组件和构建体系。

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
| R-32 | 新固件以「试运行」状态启动，需要 app 自己确认；连续若干次启动都没有确认时，自动回滚到旧槽位 |
| R-33 | Flash 尾部有一个配置区，保存启动槽位、试运行状态、设备参数；写入要能承受断电 |
| R-34 | 中控没有外部 Flash；传感器固件暂存在内部 Flash 的独立暂存区，不占用 A/B 槽位 |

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
| R-52 | 用户在上位机选择固件包下发给中控；中控按包头的「目标类型」判断：给自己的固件走 A/B 升级，给传感器的固件转发 |
| R-53 | 传感器固件由中控完整接收并校验后，再按 ID 逐个转发给对应传感器 |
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

### 4.2 目录结构（草案）

```text
OMNILINK-EDGE/
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/
│   ├── toolchain/arm-none-eabi-gcc.cmake   # 只负责找编译器，不含 CPU 参数
│   ├── mcu/
│   │   ├── stm32h5.cmake                    # Cortex-M33 参数，H5 的 HAL/CMSIS target
│   │   └── stm32f0.cmake                    # Cortex-M0 参数，F0 的 HAL/CMSIS target
│   ├── rtos/
│   │   ├── freertos.cmake                   # 按内核选择移植层（ARM_CM33_NTZ / ARM_CM0）
│   │   └── threadx.cmake
│   └── firmware.cmake                       # add_firmware()：bin/hex/size/map/flash/pkg
├── third_party/                             # 只读厂商代码；每个目录附 VERSION 文件
│   ├── CMSIS_6/
│   ├── cmsis-device-h5/  cmsis-device-f0/
│   ├── stm32h5xx-hal-driver/  stm32f0xx-hal-driver/
│   ├── FreeRTOS-Kernel/
│   ├── threadx/                             # 迁移阶段加入
│   └── usbx/
├── boards/
│   ├── controller_h563/
│   │   ├── board.cmake          # MCU、宏定义、Flash 分区、J-Link 器件名
│   │   ├── config/              # stm32h5xx_hal_conf.h、FreeRTOSConfig.h、ux_user.h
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
│           ├── common/          # 所有传感器类型共用的部分
│           └── sensors/         # 各传感器类型的采集代码（组织方式见 Q-12）
├── components/                  # 与硬件无关、可主机测试
│   ├── ringbuffer/
│   ├── crc/
│   ├── modbus/                  # 自研 Modbus RTU（主站 + 从站）
│   ├── fwpkg/                   # 升级包/镜像头格式（固件与 Python 脚本共用一份定义）
│   ├── bootctl/                 # A/B 启动状态机（槽位选择、试运行计数、回滚）
│   └── kvconfig/                # 掉电安全的配置区（追加记录式）
├── tests/                       # 主机单元测试（ctest）
├── tools/
│   ├── jlink/                   # J-Link 脚本模板
│   ├── fw_merge.py              # 生成 factory.hex
│   └── fw_pack.py               # 生成 .pkg、填写镜像头 CRC
└── docs/
```

### 4.3 一个构建目录对应一块板子

- 每次配置只选一块板子：`cmake --preset controller-debug` 或 `cmake --preset sensor-debug`；
- 一个构建目录编译该板子的全部镜像；
- CPU 参数挂在 target 上，不用全局的 `add_compile_options`；
- RTOS 通过缓存变量 `RTOS=freertos|threadx` 选择。

### 4.4 依赖关系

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

### 5.1 A/B 方案的关键：app 要链接两次

程序的运行地址在链接时确定，所以槽位 A 和槽位 B 需要两个不同的 app 镜像：

- 同一份 app 源码（OBJECT 库）用两个链接脚本分别链接，得到 `app_a.elf` 和 `app_b.elf`；
- 升级包里**同时包含 A、B 两个镜像**。中控知道自己正在运行哪个槽位，写入另一个槽位对应的镜像。上位机不用关心槽位，只管发包；
- 两个镜像的 `VTOR` 都取自各自链接脚本中的符号，代码里不写死地址。

### 5.2 Flash 分区（草案）

传感器 app 最大约 220 KB（见 6.2），暂存区按 240 KB 预留。

| 分区 | 起始地址 | 大小 | 所在 Bank | 说明 |
|---|---|---|---|---|
| BOOT | `0x0800_0000` | 64 KB | Bank1 | bootloader |
| SLOT_A | `0x0801_0000` | 768 KB | Bank1 | app 槽位 A |
| RESERVED | `0x080D_0000` | 192 KB | Bank1 | 保留（日志、数据等） |
| SLOT_B | `0x0810_0000` | 768 KB | Bank2 | app 槽位 B |
| STAGE | `0x081C_0000` | 240 KB | Bank2 | 传感器固件暂存区 |
| CONFIG | `0x081F_C000` | 16 KB（2 × 8 KB 扇区） | Bank2 | 配置区，两个扇区交替使用 |

说明：

- A、B 分处两个 Bank：运行 A 时写 B，或运行 B 时写 A，CPU 都不会因为 Flash 擦写而停顿（读写并行）。
- 运行 B 时写 STAGE 或 CONFIG（同在 Bank2），擦写期间 CPU 取指会停顿，单次擦除为毫秒级。USB 和 RS485 接收要有足够的缓冲（DMA + 环形缓冲）来承受这段停顿。

### 5.3 启动与升级流程

1. app（运行于槽位 X）接收升级包，把另一槽位 Y 对应的镜像写入 Y，边收边算 CRC。
2. 校验通过 → 在 CONFIG 写入记录 `{boot_slot=Y, state=TRIAL, tries=0}` → 复位。
3. bootloader 读取 CONFIG：
   - `state=TRIAL`：`tries+1` 并写回；如果 `tries` 超过上限（默认 3 次），回滚为 `{boot_slot=X, state=CONFIRMED}`；
   - 校验目标槽位的镜像头和 CRC，失败则切换到另一个槽位；
   - 跳转。
4. 新 app 完成自检（RTOS 正常运行、USB 和 RS485 初始化成功等，具体条件见 Q-22）后，写入 `state=CONFIRMED`。
5. 任何时刻断电：CONFIG 的每条记录带 CRC，写入要么完整生效、要么无效，上电后总能得到上一个有效状态。

### 5.4 配置区（CONFIG）

- H5 的 Flash 每次写 16 字节（带 ECC），同一位置写过之后不能再改写。因此采用**追加记录**：每次修改追加一条带序号和 CRC 的记录，读取时取最后一条有效记录；一个扇区写满后，把最新数据整理到另一个扇区，再擦除旧扇区。
- 写入一半时断电，未写完的 16 字节在读取时可能触发 ECC 错误（NMI），读取代码要能处理（实施时对照 RM0481 确认）。
- bootloader 和 app 都要读写配置区，代码放在 `components/kvconfig`，Flash 读写接口由 board 提供。

### 5.5 Bootloader 的形态

见 Q-19。原则：**bootloader 判断要不要跳转的这一步，必须在 RTOS 启动之前完成**。

- 中控 bootloader 只负责选槽位、校验、跳转，不需要通信，建议做成裸机程序；
- 跳转前：关中断，反初始化外设和时钟，关 SysTick，清除挂起中断，设置 MSP，跳转到 app 复位向量。

---

## 6. 传感器（STM32F030CCT6）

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
3. 全部写完后校验整体 CRC，通过后清除升级标志并跳转。
4. 中途断电或校验失败：升级标志仍在或 APP 无效，上电后停留在 bootloader 等待。

### 6.4 多种传感器

所有传感器使用同一块 CPU 板设计，只有采集部分不同。组织方式见 Q-12：

- **编译时区分**：每种传感器编译一个固件，包头的 `target_type` 区分类型；
- **运行时区分**：一个固件包含所有采集驱动，按配置或硬件识别脚判断类型。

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
| 传感器 | `bootloader`、`app`（elf/bin/hex） | `factory.hex` = bootloader + app | `sensor-<类型>-<版本>.pkg` |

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
cmake --preset controller-debug
cmake --build --preset controller-debug                     # 编译中控全部镜像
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
| P1 | 构建体系、中控 board、中控 app 点灯、`flash-app` | 中控板 LED 按 `HAL_Delay` 闪烁 |
| P2 | 加入 F0 系列、传感器 board、传感器 app 点灯 | 同一套构建体系编译、烧录两种板子 |
| P3 | 两种板子接入 FreeRTOS | 多任务运行 |
| P4 | components（crc、ringbuffer、kvconfig、fwpkg、bootctl）、主机单元测试、CI | CI 通过 |
| P5 | 两种板子的 bootloader、分区、跳转、A/B 双链接、`factory`、`pkg` | 中控能从 A、B 两个槽位启动；传感器 bootloader 能跳转到 app |
| P6 | 自研 Modbus 协议栈、RS485 驱动 | 中控与传感器能正常读写寄存器 |
| P7 | USBX CDC、中控自身升级 | 上位机下发后完成 A/B 切换；断电与回滚测试通过 |
| P8 | 传感器固件转发与升级 | 上位机经中控按 ID 升级传感器 |
| P9 | 迁移到 ThreadX | 功能回归测试通过 |

---

## 11. 待讨论事项

| 编号 | 问题 | 当前状态 |
|---|---|---|
| Q-12 | 多种传感器：每种编译一个固件，还是一个固件运行时识别类型？ | 待确认 |
| Q-13 | 双备份方案 | 已定（D-20）：A/B 轮流运行 |
| Q-14 | USB 协议栈 | 已定（D-21）：USBX |
| Q-15 | RTOS 路线：先 FreeRTOS 后迁 ThreadX，还是中控直接从 ThreadX 开始？传感器是否也迁移？ | 待确认（建议见下注 1） |
| Q-16 | 传感器升级方式 | 已定（D-23）：按 ID 逐个升级 |
| Q-17 | USB 段的通信协议 | 已定（D-24）：Modbus RTU，分帧方式见 7.1 |
| Q-19 | bootloader 是否运行 RTOS？ | 待确认（建议见下注 2） |
| Q-20 | 设备唯一 ID 怎么分配？与 Modbus 地址（1–247）是什么关系？一条总线最多挂几个传感器？ | 待确认 |
| Q-21 | RS485 波特率？ | 待确认（以 115200 估算，传输 220 KB 固件约需 20 ~ 30 秒） |
| Q-22 | 新固件「确认自己正常」的条件，以及回滚前允许的启动次数 | 默认 3 次，条件待定 |
| Q-18 | Modbus 协议栈细节 | 后续重点讨论 |

> 注 1（Q-15）：USBX 原生运行在 ThreadX 上，没有官方的 FreeRTOS 适配。在 FreeRTOS 下只能使用 USBX 的独立模式（`UX_STANDALONE`），在一个任务里循环调用 `ux_system_tasks_run()`；迁移到 ThreadX 后再改回 RTOS 模式。这意味着 USB 部分要集成两次。既然最终要用 ThreadX，建议中控直接从 ThreadX 开始。ThreadX 现为 Eclipse ThreadX，MIT 许可，也支持 Cortex-M0。
>
> 注 2（Q-19）：bootloader 要在跳转前把 CPU 恢复到干净状态。如果 RTOS 已经启动，就要停止调度、把栈从 PSP 切回 MSP、清理 SysTick 和 PendSV，容易出问题。建议：
> - 中控 bootloader 不需要通信，做成裸机；
> - 传感器 bootloader 在 `main()` 一开始、启动 RTOS 之前判断：没有升级标志并且 app 有效 → 立即跳转；只有进入升级模式时才启动 RTOS。如果升级完成后要进入 app，先写标志再复位，由复位后的这条「快速路径」跳转，不从 RTOS 内部直接跳转。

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
| D-12 | 2026-12-02 | 传感器固件先完整接收、校验，再转发 | USB 与 RS485 速率差异大 | 提议 |
| D-13 | 2026-12-02 | 双备份纯软件实现，不用 Bank Swap | 用户要求尽量不用复杂的硬件功能 | 已确定 |
| D-14 | 2026-12-02 | 传感器（F030）也在本仓库维护；传感器不做备份，bootloader 直接覆盖 | 用户决定 | 已确定 |
| D-15 | 2026-12-02 | 辅助脚本使用 Python 3，只用标准库 | 用户允许 | 已确定 |
| D-16 | 2026-12-02 | USB 采用 CDC 虚拟串口 | 各平台免驱 | 已确定 |
| D-17 | 2026-12-02 | 自研轻量 Modbus RTU 协议栈替代 libmodbus，升级用自定义功能码 | libmodbus 不适合单片机 | 已确定（细节待讨论） |
| D-18 | 2026-12-02 | 配置区放在 Flash 尾部，追加记录、双扇区交替 | 掉电安全；适配 H5 每 16 字节只能写一次的限制 | 提议 |
| D-19 | 2026-12-02 | 一个构建目录对应一块板子，通过 Preset 选择 | 不同芯片的编译参数和 HAL 不同 | 提议 |
| D-20 | 2026-12-02 | 中控双备份采用 A/B 两区轮流运行（方案 B），支持试运行与自动回滚 | 用户决定 | 已确定 |
| D-21 | 2026-12-02 | 中控 app 同时链接 A、B 两个版本，升级包携带两者，由中控选择写入 | A/B 地址不同，必须链接两次；对上位机透明 | 提议 |
| D-22 | 2026-12-02 | 传感器固件暂存区独立于 A/B 槽位（STAGE，240 KB） | A/B 方案中非当前槽位保存着旧版本，不能挪作他用 | 提议 |
| D-23 | 2026-12-02 | 传感器芯片为 STM32F030CCT6；所有传感器同一 CPU，按唯一 ID 逐个升级 | 用户决定 | 已确定 |
| D-24 | 2026-12-02 | USB 与 RS485 两段都使用 Modbus RTU；USB 段按功能码计算长度 + CRC 分帧 | 用户决定；USB CDC 没有字符间隔 | 已确定 |
| D-25 | 2026-12-02 | USB 协议栈使用 USBX | 用户决定；与最终的 ThreadX 路线一致 | 已确定 |
| D-26 | 2026-12-02 | 中控与传感器的 app 都使用 RTOS：先 FreeRTOS，后迁移到 ThreadX | 用户决定 | 已确定（迁移时机见 Q-15） |

## 13. 变更记录

| 日期 | 变更 |
|---|---|
| 2026-12-02 | 创建文档，记录初版需求与方案 |
| 2026-12-02 | 加入系统组成与升级链路、Bank Swap 方案、输出文件说明；记录 D-08 ~ D-12 |
| 2026-12-02 | 加入传感器（F030）；双备份改为纯软件实现；新增配置区、自研 Modbus、升级包头；记录 D-13 ~ D-19 |
| 2026-12-02 | 双备份确定为 A/B 轮流运行（含 app 双链接、试运行与回滚、独立暂存区）；确定 F030CCT6 并给出分区；USB 改用 USBX；全部使用 RTOS；USB 段使用 Modbus RTU 及分帧方式；记录 D-20 ~ D-26，新增 Q-19 ~ Q-22 |
