# 嵌入式 USB 2.0 核心原理与实战知识手册

> 本文面向嵌入式固件开发者（尤其是基于 STM32 + USBX/TinyUSB/CubeUSB 的开发场景），从**硬件物理层 → 电气信号 → 协议帧格式 → 枚举与描述符 → CDC ACM 类协议 → 排障工具箱**建立完整的 USB 知识体系。

---

## 1. USB 精选学习资料

按「从入门到查规范、从理论到实战」推荐以下资料：

| 类别 | 资料名称 | 推荐理由 |
|---|---|---|
| **最佳入门读物** | *USB in a NutShell*（Beyond Logic） | 全球最经典的 USB 2.0 精简教程，把协议层、描述符、端点讲得极透彻，1~2 天可通读 |
| **中文经典书籍** | 《圈圈教你玩 USB》（刘荣） | 从硬件到抓包逐字节拆解枚举与各类设备，非常适合嵌入式入门 |
| **官方核心规范** | *USB 2.0 Specification*（usb.org） | 重点精读 **第 4 章（架构）、第 7 章（电气层）、第 8 章（协议层）、第 9 章（设备框架/描述符）** |
| **CDC 类规范** | *USB Class Definitions for Communications Devices (CDC 1.2)* & *PSTN Subclass* | 理解虚拟串口（ACM）功能描述符、`SET_LINE_CODING`、`SET_CONTROL_LINE_STATE` 的权威依据 |
| **芯片硬件手册** | ST **AN4879**（STM32 USB 硬件设计指南）& **RM0481**（STM32H5 参考手册 `USB_DRD_FS` 章节） | 查 Type-C 硬件设计、ESD/阻抗、VDDUSB 电源域、PMA/BTABLE 与寄存器行为 |
| **协议栈文档** | Eclipse ThreadX USBX 官方文档 & 源码 | 重点看 Device Stack、Standalone 模式与 `ux_dcd_stm32` 控制器驱动 |
| **抓包与分析工具** | **Wireshark + USBPcap**（Windows）、**Saleae Logic / 逻辑分析仪**（解码 FS/LS 波形）、**Bus Hound** | 抓包看实际枚举流程和错误包是定位 USB 问题最快的手段 |

---

## 2. USB 设备状态切换（Device States）

USB 2.0 规范 9.1.1 节定义了设备的 **6 种标准状态**，从上电插线到正常工作必须按顺序流转：

```mermaid
stateDiagram-v2
    [*] --> Attached: 插入 USB 线
    Attached --> Powered: 检测到 VBUS 供电
    Powered --> Default: 收到主机 Reset (SE0 >= 10ms)
    Default --> Address: 收到 SET_ADDRESS (地址 1~127)
    Address --> Configured: 收到 SET_CONFIGURATION (非 0)
    Configured --> Address: 收到 SET_CONFIGURATION (0)
    Address --> Default: 收到 Reset
    Configured --> Default: 收到 Reset
    Powered --> Suspended: 总线空闲 >= 3ms
    Default --> Suspended: 总线空闲 >= 3ms
    Address --> Suspended: 总线空闲 >= 3ms
    Configured --> Suspended: 总线空闲 >= 3ms
    Suspended --> Powered: Resume (回到挂起前状态)
    Suspended --> Default: Resume / Reset
    Suspended --> Address: Resume
    Suspended --> Configured: Resume
```

### 各状态含义与固件映射

| 状态 | 设备行为 | 对应 STM32 HAL / USBX 状态 |
|---|---|---|
| **Attached（已连接）** | 物理插上但尚未获得 VBUS 电源 | 未上电 |
| **Powered（已供电）** | 获得 5 V VBUS，设备可拉高 D+/D- 通知主机，但**尚未复位，不响应任何 USB 通信** | `HAL_PCD_Start()` 置位 `DPPU` 后 |
| **Default（默认态）** | 收到主机总线复位后进入；**只能通过默认地址 `0` 和控制端点 `EP0`** 响应主机请求 | `HAL_PCD_ResetCallback()` → `UX_DEVICE_ATTACHED` |
| **Address（地址态）** | 主机通过 `SET_ADDRESS` 分配了唯一地址（`1~127`）；此后只响应发往该地址的包，**除 EP0 外其它端点尚未启用** | `HAL_PCD_SetAddress()` → `UX_DEVICE_ADDRESSED` |
| **Configured（配置态）** | 主机发送 `SET_CONFIGURATION(非0)` 选中某个配置；**所有功能接口与端点（如 CDC 的 EP1/EP2）激活**，设备正式可收发业务数据 | `USBD_CDC_ACM_Activate()` → `UX_DEVICE_CONFIGURED` |
| **Suspended（挂起态）** | 总线持续空闲（无 SOF/数据）≥ 3 ms，设备须在 10 ms 内进入低功耗（总线供电电流 ≤ 2.5 mA），收到 Resume 信号后恢复到挂起前的原状态 | `HAL_PCD_SuspendCallback()` / `HAL_PCD_ResumeCallback()` |

> **关键理解**：任何时候只要主机发起 **Reset**，设备无论处于 Address 还是 Configured，都会立刻退回 **Default（地址 0）** 并注销已激活的类接口。

---

## 3. 硬件线路设计要点

### 3.1 USB 2.0 四线定义

| 引脚 | 颜色（标准线） | 作用 |
|---|---|---|
| **VBUS** | 红 | 5 V 电源（4.75 V ~ 5.25 V，普通端口最大 500 mA） |
| **D- (DM)** | 白 | 差分数据负端（STM32H563 固定 `PA11`） |
| **D+ (DP)** | 绿 | 差分数据正端（STM32H563 固定 `PA12`） |
| **GND** | 黑 | 电源与信号参考地 |

### 3.2 PCB 与外围电路关键点

1. **差分阻抗与等长**：D+ / D- 必须按 **90 Ω ± 10% 差分阻抗**走线，尽量短、紧耦合、少打过孔，参考完整地平面（Full-Speed 建议线长差 < 1~2 mm，High-Speed 更严）。
2. **ESD 防护**：在接口附近紧贴 D+/D-/VBUS 放低结电容（**C_j < 1~3 pF**，推荐如 `USBLC6-2SC6`）的 TVS 阵列，避免电容过大把边沿拖垮。
3. **串联匹配电阻**：老款芯片常串 22 Ω 电阻，但 **STM32H5 等新一代芯片内部已集成终端匹配电阻**（参考 ST AN4879），D+/D- 通常直连即可，不要盲目串联大阻值电阻。
4. **独立 `VDDUSB` 供电（STM32H5 必查）**：STM32H5 的 USB PHY 由独立的 `VDDUSB` 引脚供电（3.0~3.6 V），即使芯片主电源 `VDD` 正常，若 `VDDUSB` 悬空或软件未调 `HAL_PWREx_EnableVddUSB()`，USB 收发器完全不工作。
5. **USB Type-C 接口两大常见坑**：
   - **CC1 / CC2 下拉电阻**：作为纯 Device（UFP）的 Type-C 母座，**CC1 和 CC2 必须各自独立接一颗 5.1 kΩ 电阻到 GND**（切勿把 CC1/CC2 短接共用一颗电阻，否则遇到带 eMarker 的 C-to-C 线会异常）。没有 5.1 kΩ 下拉时，MacBook 等标准 Type-C 主机**根本不会输出 5 V VBUS，也不会触发枚举**！
   - **正反插 D+/D- 合并**：Type-C 母座有两对 D+/D-（`A6/B6` 接在一起到 DP，`A7/B7` 接在一起到 DM），合并走线时 stub（分支残桩）越短越好。

---

## 4. 电子信号（物理层电平与总线状态）

USB 2.0 在 **Low-Speed (1.5 Mbps) / Full-Speed (12 Mbps)** 采用 **3.3 V 电压驱动的半双工差分信号**，在 **High-Speed (480 Mbps)** 采用 **400 mV 电流驱动差分信号**。

### 4.1 LS / FS 总线物理状态表

| 总线状态 | 电平条件（D+ / D-） | FS（全速）含义 | LS（低速）含义 | 说明 |
|---|---|---|---|---|
| **Differential 1** | $V_{D+} - V_{D-} > +200\text{ mV}$（典型 `D+ = 3.3 V, D- = 0 V`） | **J 态（Idle 空闲态）** | **K 态** | 差分抗共模干扰 |
| **Differential 0** | $V_{D+} - V_{D-} < -200\text{ mV}$（典型 `D+ = 0 V, D- = 3.3 V`） | **K 态** | **J 态（Idle 空闲态）** | 与 J 态极性相反 |
| **SE0**（单端 0） | `D+` 与 `D-` 均 $< 0.8\text{ V}$ | **SE0** | **SE0** | 用于 **EOP（包结束）、Reset（复位）、Disconnect（断开）** |
| **SE1**（单端 1） | `D+` 与 `D-` 均 $> 2.0\text{ V}$ | **非法态** | **非法态** | 正常通信绝不出现，硬件/线路故障特征 |

> **一句话记牢 J / K 态**：**J 态永远等于该速率下的总线空闲态（Idle）**，**K 态永远与 J 态极性相反**。因此 FS 和 LS 的 J/K 极性刚好互换！

---

## 5. 设备连接与断开检测机制

主机端口的 `D+` 和 `D-` 上**各自固定接了一颗 15 kΩ 下拉电阻到 GND**；设备内部（或外部）有一颗 **1.5 kΩ 上拉电阻**接到 3.3 V。

```text
         主机 (Host)                           设备 (Device, FS)
   ┌──────────────────┐                  ┌────────────────────────┐
   │      D+ ─────────┼──────────────────┼─────────┬──── D+       │
   │       │          │                  │       [1.5kΩ] (软控开关)│
   │    [15kΩ]        │                  │         │              │
   │       │          │                  │        3.3V (VDDUSB)   │
   │      GND         │                  │                        │
   │      D- ─────────┼──────────────────┼────────────── D-       │
   │       │          │                  │                        │
   │    [15kΩ]        │                  │                        │
   │       │          │                  │                        │
   │      GND         │                  │                        │
   └──────────────────┘                  └────────────────────────┘
```

1. **未插入设备**：主机侧 `D+`、`D-` 被两颗 15 kΩ 下拉到 0 V → 总线处于 **SE0**。
2. **设备插入（Connect）**：
   - 设备上电并准备好后，通过软件闭合内部 1.5 kΩ 上拉（STM32H5 `HAL_PCD_Start()` 置位 `USB_DRD_FS->BCDR.DPPU`）。
   - `1.5 kΩ` 与主机 `15 kΩ` 分压：
     $$V_{D+} = 3.3\text{ V} \times \frac{15}{15 + 1.5} \approx 3.0\text{ V}$$
   - 主机检测到 `D+`（或 `D-`）持续高电平 ≥ 2.5 µs（并经 ~100 ms 去抖），即判定**有新设备插入**！
3. **设备断开（Disconnect）**：
   - 物理拔线或设备关闭 `DPPU`（软件模拟重连）后，主机 15 kΩ 下拉电阻将 `D+`、`D-` 重新拉回 0 V。
   - 主机检测到 **SE0 持续 ≥ 2.5 µs**，即判定**设备已拔出**，销毁对应设备节点。
4. **切忌外部死接 1.5 kΩ 上拉**：现代 STM32 内置可软件控制的 `DPPU`，如果板子外部再焊死一颗 1.5 kΩ 上拉，芯片还没跑完初始化主机就开始枚举，必然导致枚举失败。

---

## 6. 总线复位（Reset）

当主机确认新设备稳定插入后，第一步操作就是发 **USB Reset**：

1. **物理信号**：主机强行将 `D+` 和 `D-` 同时拉低（驱动 **SE0**），并持续 **≥ 10 ms**（常见 PC 根集线器通常持续 10~50 ms；设备端检测到 SE0 ≥ 2.5 µs 即可识别为 Reset）。
2. **设备响应**：
   - 硬件将设备地址清零（`DADDR = 0`），关闭除 EP0 外的所有端点；
   - STM32H5 触发 `USB_ISTR_RESET` 中断 → `HAL_PCD_IRQHandler()` → `HAL_PCD_ResetCallback()`；
   - 协议栈重新打开控制端点 `EP0 OUT (0x00)` 和 `EP0 IN (0x80)`，设备进入 **Default 状态**，准备接收主机的第一个 `GET_DESCRIPTOR` 请求。
3. **为什么要二次复位？**
   - 很多主机（尤其是 Windows）在第一次 Reset 后只读设备描述符前 8 字节（为了获知 `bMaxPacketSize0`），随后立刻发起**第二次 Reset**，再正式分配地址并读完整描述符。所以固件在 `HAL_PCD_ResetCallback()` 中**必须能干净地重复响应多次 Reset**。

---

## 7. 设备速率识别（Speed Detection）

| 速率等级 | 标称速率 | 硬件识别机制 |
|---|---|---|
| **Low-Speed (LS)** | 1.5 Mbps | 设备在 **`D-`** 接 1.5 kΩ 上拉 → 主机见 `D-` 为高、`D+` 为低，直接判定为低速设备 |
| **Full-Speed (FS)** | 12 Mbps | 设备在 **`D+`** 接 1.5 kΩ 上拉 → 主机见 `D+` 为高、`D-` 为低，判定为全速（或待协商的高速）设备 |
| **High-Speed (HS)** | 480 Mbps | **先按 FS 方式在 `D+` 接 1.5 kΩ 上拉**；在主机发出 Reset（SE0）期间，HS 设备发送 **Chirp K** 脉冲，支持 HS 的主机回应交替的 **Chirp K-J-K-J-K-J** 序列；握手成功后，设备断开 1.5 kΩ 上拉并切入 45 Ω 终端匹配 + 400 mV 电流驱动模式，升速为 480 Mbps；若主机不回应 Chirp，设备保持在 FS (12 Mbps) 向下兼容 |
| **SuperSpeed (SS / USB 3.x)** | 5 / 10 / 20 Gbps | 通过独立的高速全双工差分对（`SSTX±` / `SSRX±`）做接收端端接检测（Rx Termination Detection）与 LFPS 握手识别，与 USB 2.0 `D+/D-` 相互独立 |

> STM32H563 的 `USB_DRD_FS` 仅支持 **FS (12 Mbps)**（以及 Host 模式下的 LS/FS），因此直接通过 `D+` 内部 1.5 kΩ 上拉即可被主机稳定识别为 12 Mbps 全速设备。

---

## 8. 数据信号编码（NRZI、位填充、SYNC 与 EOP）

USB 2.0 只有两根数据线（`D+`、`D-`），**没有单独的时钟线**，接收端必须从数据跳变沿中恢复采样时钟（CDR / DPLL），因此引入了 3 项关键机制：

### 8.1 传输位序：LSB First
USB 所有字段与数据字节都按 **最低有效位（LSB）先发** 的顺序在总线上串行发送。

### 8.2 NRZI 编码（Non-Return-to-Zero Inverted）
- 遇到逻辑 **`0`**：总线电平**翻转**（`J → K` 或 `K → J`）；
- 遇到逻辑 **`1`**：总线电平**保持不变**。

```text
原始比特流 (LSB→MSB):   0   1   1   0   0   1   0
初始空闲态 (J) ──►      K   K   K   J   K   K   J
                       (翻)(保)(保)(翻)(翻)(保)(翻)
```

### 8.3 位填充（Bit Stuffing）
- **问题**：如果数据中出现一长串连续的 `1`（如 `0xFF, 0xFF`），按 NRZI 规则电平会长时间不翻转，接收端采样时钟会漂移丢步！
- **规则**：发送端每连续发出 **6 个逻辑 `1`**，就强制插入 **1 个逻辑 `0`**（迫使总线产生一次翻转）；接收端检测到连续 6 个 `1` 后，自动丢弃紧随其后的那个填充 `0`。

### 8.4 包头（SYNC）与包尾（EOP）
- **SYNC（同步域）**：FS/LS 为 8 bit（数据 `00000001`，经 NRZI 编码后线上呈现 `K-J-K-J-K-J-K-K`，让接收端锁相，最后连续两个 `K` 标志 SYNC 结束，紧接着就是 PID）。
- **EOP（包结束）**：发送端驱动 **2 个位宽的 SE0** + **1 个位宽的 J 态**，然后释放总线回到空闲态（Idle = J）。

```text
|<──── SYNC (8 bit) ────>|<── PID + Payload + CRC (NRZI + 位填充) ──>|<── EOP ──>|
  K  J  K  J  K  J  K  K    ...                                       SE0 SE0 J
```

---

## 9. USB 协议层数据格式（四层金字塔）

USB 协议的数据组织是一个非常清晰的四层结构（自底向上）：

```text
域 (Field)  ──►  包 (Packet)  ──►  事务 (Transaction)  ──►  传输 (Transfer)
```

### 9.1 第一层：包（Packet）与 PID

每个包的结构为：`SYNC + PID(8 bit) + [地址/端点/帧号/数据] + [CRC] + EOP`。

其中 **PID（Packet Identifier，8 bit）** 由 **低 4 位类型码 + 高 4 位按位取反校验码** 组成（防传输误码），共 4 大类：

| 包类别 | PID 名称 | 4-bit 编码 (`b3..b0`) | 完整字节 | 作用 |
|---|---|---:|---:|---|
| **Token（令牌包）**<br>*(仅主机发)* | `OUT` | `0001` | `0xE1` | 通知设备：主机要向指定端点**写数据** |
| | `IN` | `1001` | `0x69` | 通知设备：主机要从指定端点**读数据** |
| | `SETUP` | `1101` | `0x2D` | 通知设备：开始一次**控制传输的建立阶段**（后跟 8 B Setup 数据） |
| | `SOF` | `0101` | `0xA5` | 帧起始包（FS 每 **1 ms** 广播一次，带 11 位帧号） |
| **Data（数据包）** | `DATA0` / `DATA1` | `0011` / `1011` | `0xC3` / `0x4B` | 承载有效载荷，**交替翻转**实现丢包/重传去重同步 |
| | `DATA2` / `MDATA` | `0111` / `1111` | `0x87` / `0x0F` | 仅高速高带宽同步/分割事务使用 |
| **Handshake（握手包）** | `ACK` | `0010` | `0xD2` | 接收方成功收到正确数据 |
| | `NAK` | `1010` | `0x5A` | **设备**通知主机：暂时忙/没数据/缓冲满，请稍后重试（**主机永不发 NAK**） |
| | `STALL` | `1110` | `0x1E` | **设备**通知主机：不支持该请求，或端点出错挂起需清除 |
| | `NYET` | `0110` | `0x96` | 仅 HS：本次收到但下次可能没空，提示主机用 `PING` 试探 |
| **Special（特殊包）** | `PRE` / `SPLIT` / `PING` | — | — | Hub 低速前导、高速分割事务、HS OUT 缓冲探询 |

#### 4 种包的二进制格式

```text
1. 令牌包 (IN / OUT / SETUP):
   | SYNC | PID (8b) | ADDR (7b) | ENDP (4b) | CRC5 (5b) | EOP |

2. 帧起始包 (SOF):
   | SYNC | PID (8b) | Frame Number (11b) | CRC5 (5b) | EOP |

3. 数据包 (DATA0 / DATA1):
   | SYNC | PID (8b) | Data (0 ~ 1024 Bytes) | CRC16 (16b) | EOP |

4. 握手包 (ACK / NAK / STALL):
   | SYNC | PID (8b) | EOP |
```

> 注意 USB 是严格**主从轮询（Host-Centric）**协议：**设备永远不能主动向总线发数据**！连设备“上报数据”都是由主机不断发送 `IN` 令牌包来轮询，设备有数据就回 `DATA0/1`，没数据就回 `NAK`。

---

### 9.2 第二层：事务（Transaction）

一次完整的原子通信称为一个**事务**，通常由 **Token + Data + Handshake** 三个包组成：

- **IN 事务（主机读设备）**：
  - 正常：`Host ──IN──► Device` → `Device ──DATA0/1──► Host` → `Host ──ACK──► Device`
  - 设备无数据：`Host ──IN──► Device` → `Device ──NAK──► Host`
- **OUT 事务（主机写设备）**：
  - 正常：`Host ──OUT──► Device` → `Host ──DATA0/1──► Device` → `Device ──ACK──► Host`
  - 设备缓冲满：`Host ──OUT──► Device` → `Host ──DATA0/1──► Device` → `Device ──NAK──► Host`（主机自动重发！）
- **SETUP 事务（控制传输建立阶段）**：
  - `Host ──SETUP──► Device` → `Host ──DATA0 (固定 8 B)──► Device` → `Device ──ACK──► Host`（SETUP 阶段**禁止回 NAK/STALL**，设备必须收下）

> **为什么需要 `DATA0` / `DATA1` 交替翻转（Data Toggle）？**
> 假设主机发 `DATA0`，设备收到了并回 `ACK`，但这个 `ACK` 在线上被干扰丢了。主机以为设备没收到，会用**同一个 `DATA0`** 重发；设备期待的是 `DATA1`，看到又来了一个 `DATA0`，就知道这是重传包——直接丢弃重复数据并再补回一个 `ACK`，完美实现不重不漏！

---

### 9.3 第三层：四种传输类型（Transfer Types）

| 传输类型 | 方向 | 错误重传 | 带宽/延迟保证 | FS 最大包长 | 典型应用 |
|---|---|---|---|---:|---|
| **控制传输 (Control)** | 双向（EP0） | 有（CRC+ACK） | 保证最小预留带宽 | 8 / 16 / 32 / 64 B | **枚举、读取描述符、CDC 设波特率** |
| **批量传输 (Bulk)** | 单向（IN 或 OUT） | 有（CRC+ACK） | 无固定延迟保证，总线空闲时吞吐最高 | 8 / 16 / 32 / 64 B | **USB CDC 虚拟串口数据、U 盘、固件升级** |
| **中断传输 (Interrupt)** | 单向（主轮询） | 有（CRC+ACK） | 保证最大轮询间隔 `bInterval`（1~255 ms） | 1 ~ 64 B | 键盘/鼠标、**CDC 状态通知端点（CMD IN）** |
| **同步传输 (Isochronous)** | 单向 | **无握手、不重传** | 严格保证实时固定带宽 | 0 ~ 1023 B | USB 音频（UAC）、摄像头（UVC） |

#### 控制传输的三阶段与 8 字节 Setup 包

任何一次控制传输都分 **3 个阶段**：
1. **Setup Stage**：固定 1 个 SETUP 事务，主机发送 8 字节标准请求结构：
   | 偏移 | 字段 | 大小 | 说明 |
   |---:|---|---:|---|
   | 0 | `bmRequestType` | 1 B | D7 方向（`0`=Out, `1`=In）；D6..5 类型（`0`=标准, `1`=类, `2`=厂商）；D4..0 接收者（`0`=设备, `1`=接口, `2`=端点） |
   | 1 | `bRequest` | 1 B | 请求码（如 `0x06` = `GET_DESCRIPTOR`, `0x05` = `SET_ADDRESS`, `0x09` = `SET_CONFIGURATION`） |
   | 2 | `wValue` | 2 B | 请求参数（如读描述符时高字节为描述符类型、低字节为索引） |
   | 4 | `wIndex` | 2 B | 索引或语言 ID / 接口号 / 端点号 |
   | 6 | `wLength` | 2 B | Data 阶段要传输的字节数（为 0 则无 Data 阶段） |
2. **Data Stage**（可选）：若 `wLength > 0`，由 1 个或多个 IN/OUT 事务组成（首包固定 `DATA1`）。
3. **Status Stage**：方向与 Data Stage **相反**，传输一个 **0 字节 `DATA1` 包**确认整个控制请求执行成功（例如 `GET_DESCRIPTOR` 的 Data 是 IN，则 Status 是 OUT 0 字节；`SET_ADDRESS` 无 Data，则 Status 是 IN 0 字节）。

#### 短包与 ZLP（Zero Length Packet，零长包）

主机如何判断一笔多包 Bulk/Control 传输结束了？只有两种结束标志：
1. 收满主机请求的全部字节数；
2. 收到一个 **长度小于端点最大包长（`wMaxPacketSize`，如 64 B）的短包**。

**推论**：如果设备要发送的数据长度**恰好是 64 B 的整数倍**（如 64 B、128 B、512 B），且主机并不知道精确长度（例如串口流数据），设备必须在发完最后一个 64 B 包后**补发一个 0 字节的 ZLP**，主机才能立刻把这批数据向上层应用交付而不会卡等超时！这就是我们在 `ux_user.h` 中开启 `UX_DEVICE_CLASS_CDC_ACM_WRITE_AUTO_ZLP` 的根本原因。

---

## 10. USB 描述符（Descriptors）

描述符就是设备的“自报家门简历”，以树状层次组织，主机通过 `GET_DESCRIPTOR` 读取它们后即可决定加载哪个驱动以及分配哪些端点：

```text
Device Descriptor（设备描述符，18 B，每个设备唯一）
 └─ Configuration Descriptor（配置描述符，9 B，含 wTotalLength 覆盖整棵配置树）
     ├─ [可选] IAD (Interface Association Descriptor，8 B，将多接口绑成一个功能，复合设备必需)
     ├─ Interface Descriptor 0（接口 0：CDC Control，Class=0x02, SubClass=0x02）
     │   ├─ CDC Header Functional Descriptor (5 B)
     │   ├─ CDC Call Management Functional Descriptor (5 B)
     │   ├─ CDC ACM Functional Descriptor (4 B)
     │   ├─ CDC Union Functional Descriptor (5 B：声明 Master=IF0, Slave=IF1)
     │   └─ Endpoint Descriptor（EP2 IN 0x82，Interrupt，8 B，bInterval=5 ms）
     └─ Interface Descriptor 1（接口 1：CDC Data，Class=0x0A）
         ├─ Endpoint Descriptor（EP1 OUT 0x01，Bulk，64 B）
         └─ Endpoint Descriptor（EP1 IN  0x81，Bulk，64 B）

String Descriptors（字符串描述符，独立按索引读取）
 ├─ Index 0：Language ID（如 0x0409 = English US）
 ├─ Index 1：厂商名（iManufacturer，UTF-16LE）
 ├─ Index 2：产品名（iProduct，UTF-16LE）
 └─ Index 3：序列号（iSerialNumber，如 "CDC000000001"，macOS 会拼进 /dev/cu.usbmodem*）
```

### 核心描述符关键字段速查

1. **Device Descriptor（18 B）**
   - `bcdUSB`：`0x0200`（USB 2.0）
   - `bDeviceClass / SubClass / Protocol`：
     - 纯 CDC 可填 `0x02 / 0x02 / 0x00`；
     - 复合设备（带 IAD，如 CDC + HID）必须填 **`0xEF / 0x02 / 0x01`**（Miscellaneous / Common Class / IAD）；
     - 若由各接口自行定义类则填 `0x00 / 0x00 / 0x00`。
   - `bMaxPacketSize0`：EP0 最大包长（FS 通常 `64`）。
   - `idVendor (VID)` / `idProduct (PID)`：厂商 ID / 产品 ID（ST VCP 常用 `0x0483 / 0x5740`）。
2. **Configuration Descriptor（9 B）**
   - `wTotalLength`：**整套配置描述符树的总字节数**（Config + 所有 IAD/Interface/Class/Endpoint），算错一个字节都会导致枚举失败！
   - `bNumInterfaces`：该配置下接口总数（CDC ACM 为 `2`）。
   - `bmAttributes`：Bit 7 固定为 1；Bit 6 = Self-Powered（自供电）；Bit 5 = Remote Wakeup。
   - `bMaxPower`：最大耗电，单位 **2 mA**（如 `50` 表示 100 mA，`250` 表示 500 mA）。
3. **Endpoint Descriptor（7 B）**
   - `bEndpointAddress`：Bit 7 为方向（`0`=OUT, `1`=IN），Bit 3..0 为端点号（`1~15`）。如 `0x81` = EP1 IN，`0x01` = EP1 OUT。
   - `bmAttributes`：Bit 1..0 表示类型（`00`=Control, `01`=Iso, `10`=Bulk, `11`=Interrupt）。
   - `wMaxPacketSize`：单包最大字节数（FS Bulk 最大 64 B）。
   - `bInterval`：中断/同步端点的轮询周期（FS 单位为 1 ms）。

---

## 11. 补充实战（一）：一次完整的 USB 枚举时序

把前面所有知识点串起来，设备插上电脑到出现虚拟串口，总线上实际发生的就是下面这一套精确交互：

```mermaid
sequenceDiagram
    participant Host as 主机 (Windows / macOS)
    participant Dev as 设备 (STM32H563 + USBX)

    Dev->>Host: 1. 打开内部 1.5kΩ 上拉 (DP=3.3V)
    Note over Host: 检测到 D+ 拉高，判定 FS 设备插入
    Host->>Dev: 2. Reset (SE0 >= 10ms)
    Note over Dev: 进 HAL_PCD_ResetCallback，地址=0，打开 EP0
    Host->>Dev: 3. GET_DESCRIPTOR(Device, len=64 或 8) [Addr=0]
    Dev-->>Host: 返回 Device Descriptor（主机获知 bMaxPacketSize0=64）
    Host->>Dev: 4. 再次 Reset (SE0 >= 10ms)
    Host->>Dev: 5. SET_ADDRESS(addr=N) [Addr=0]
    Dev-->>Host: Status IN 0字节 ACK（随后硬件写入地址 N）
    Host->>Dev: 6. GET_DESCRIPTOR(Device, len=18) [Addr=N]
    Dev-->>Host: 返回完整 18 B 设备描述符
    Host->>Dev: 7. GET_DESCRIPTOR(Config, len=9) [Addr=N]
    Dev-->>Host: 返回前 9 B（主机获知 wTotalLength）
    Host->>Dev: 8. GET_DESCRIPTOR(Config, len=wTotalLength) [Addr=N]
    Dev-->>Host: 返回完整配置/接口/CDC功能/端点描述符树
    Host->>Dev: 9. GET_DESCRIPTOR(String 0/1/2/3) [Addr=N]
    Dev-->>Host: 返回语言 ID 及 UTF-16LE 厂商/产品/序列号
    Host->>Dev: 10. SET_CONFIGURATION(cfg=1) [Addr=N]
    Note over Dev: 激活 EP1/EP2，回调 USBD_CDC_ACM_Activate()
    Dev-->>Host: Status IN 0字节 ACK
    Note over Host,Dev: 主机加载系统免驱 CDC 驱动，生成 COM / /dev/cu.usbmodem*
    Host->>Dev: 11. 类请求 GET/SET_LINE_CODING, SET_CONTROL_LINE_STATE
    Dev-->>Host: ACK（此后 EP1 Bulk IN/OUT 自由收发数据）
```

---

## 12. 补充实战（二）：端点、管道与 STM32H5 `USB_DRD_FS` 硬件映射

理解协议概念如何落到芯片寄存器，能避免绝大多数底层踩坑：

1. **端点（Endpoint）与管道（Pipe）**
   - **端点**是设备硬件上实际存在的收发缓冲单元（EP0 双向，EP1~EP7 最多支持 8 组物理端点）；
   - **管道**是主机软件抽象出来的逻辑通道，把「主机内存缓冲区」和「设备某个端点」连接起来。
2. **STM32H5 `USB_DRD_FS` 的两个核心硬件约束**：
   - **PMA（2048 B 专用 RAM）与 BTABLE**：PMA 开头 `0x00 ~ 0x3F`（8 端点 × 8 B）固定作为硬件缓冲区描述符表（BTABLE），端点收发缓冲必须从 **`0x40`** 之后按 4 字节对齐分配，绝不可重叠。
   - **同号端点共用 `UTYPE`**：每个端点控制寄存器 `CHEPnR` 只有一个传输类型字段（Control/Bulk/Interrupt/Iso），因此**同一端点号的 IN 和 OUT 必须是同一种传输类型**（例如 EP1 同时作 Bulk IN `0x81` 和 Bulk OUT `0x01` 可以，但把 Interrupt IN `0x81` 和 Bulk OUT `0x01` 放在同一 EP1 上就会互相覆盖类型）。

---

## 13. 补充实战（三）：CDC ACM 虚拟串口类协议速览

1. **为什么 CDC ACM 要占 2 个接口、3 个端点？**
   - **接口 0（Communication Class, `0x02`）**：管理串口控制命令（`SET_LINE_CODING` 设波特率/校验位、`SET_CONTROL_LINE_STATE` 设 DTR/RTS），以及一个低频 **Interrupt IN 端点**向主机上报串口状态变化（如载波检测/断线）。
   - **接口 1（Data Class, `0x0A`）**：纯数据通道，带一对 **Bulk IN / Bulk OUT 端点**高速收发字节流。
2. **“波特率”在纯 USB 通信中有效吗？**
   - **不影响 USB 实际传输速率！** USB Bulk 永远以 12 Mbps 总线速率跑（实测可达数百 KB/s）。上位机打开串口时设定的 `115200 8N1` 只会通过 `SET_LINE_CODING` 通知 MCU；如果 MCU 是做 USB 转真实 UART 桥接才需要拿它重配 UART 外设，如果是 MCU 内部直接消费数据（如 Modbus RTU over USB CDC），仅保存并返回参数即可。
3. **为什么 USB CDC 上跑 Modbus RTU 不能用 3.5 字符静默时间分帧？**
   - 物理串口靠恒定波特率按字节匀速发送，3.5 字符间隔是精确的物理时间；
   - 而 USB CDC 经操作系统驱动缓冲、64 B 分包、1 ms 帧调度，一帧数据可能被拆成多包间隔到达，也可能把两笔数据拼在同一个 64 B 包里。因此 **USB CDC 上必须按协议头部/功能码长度 + CRC + 接收超时来分帧**。

---

## 14. 补充实战（四）：嵌入式 USB 调试排障速查表

| 现象 | 高概率原因 | 快速验证手段 |
|---|---|---|
| **插上电脑毫无反应（无提示音、设备树无节点）** | 1. Type-C 缺少 CC1/CC2 5.1 kΩ 下拉（MacBook 尤甚）<br>2. `VDDUSB` 无 3.3 V 或未调 `HAL_PWREx_EnableVddUSB()`<br>3. 未调 `HAL_PCD_Start()` 或卡死在初始化前 | 万用表测 `PA12 (DP)` 是否为 ~3.0 V；换 A-to-C 线经扩展坞测；读 `PWR->VMSR.USB33RDY` 与 `USB_DRD_FS->BCDR.DPPU` |
| **Windows 提示「未知 USB 设备（设备描述符请求失败）」** | 1. USB 48 MHz 时钟不准或选错源（如错切未开的 `HSI48`）<br>2. 未实现 `USB_DRD_FS_IRQHandler` 或 NVIC 未开<br>3. 静态库弱符号覆盖失败，`HAL_PCD_SetupStageCallback` 仍是空函数<br>4. Standalone 模式下 `ux_system_tasks_run()` 没跑或频率太低 | 查 `.map` 文件确认回调链接来源；在 `USB_DRD_FS_IRQHandler` 和 `HAL_PCD_SetupStageCallback` 打断点 |
| **枚举能读到设备描述符，但在配置阶段失败 / 感叹号** | 1. 配置描述符 `wTotalLength` 计算错误<br>2. PMA 偏移覆盖了 BTABLE 或端点缓冲互相重叠<br>3. 同号端点混用了不同传输类型（如 EP1 既 Intr 又 Bulk）<br>4. 复合设备缺 IAD 或 `bDeviceClass` 不匹配 | 用 Wireshark + USBPcap 看卡在哪条 `GET_DESCRIPTOR` 或 `SET_CONFIGURATION`；核对 PMA 地址表与描述符字节数 |
| **能枚举出串口，但发 64 字节整数倍数据时上位机卡住收不到** | 未补发 ZLP（零长包） | 开启 `UX_DEVICE_CLASS_CDC_ACM_WRITE_AUTO_ZLP` 或在业务层显式补发 0 字节包 |
| **大包连续压测时丢包或死机** | 1. RX 缓冲太小（如逐字节小队列）溢出<br>2. `USBX_Core_Task` 优先级低于刷屏/业务任务被饿死<br>3. 多任务并发调 `write` 踩坏 Standalone 内部状态机<br>4. 发送超时未清 `scheduled_write` 导致访问已失效栈内存 | 改用 ≥ 1 KB `StreamBuffer` 整块写入；提高 USB 轮询任务优先级；加 `txMutex` + 栈访问锁 + 超时 `ABORT_PIPE` |
