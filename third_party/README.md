# third_party：厂商代码（只读）

规则（D-10）：

- 这里只放从官方下载的原始代码，**不修改**，并**保留官方原始目录大小写**（D-40）。需要修改的模板文件（启动文件、`system_*.c`、`*_hal_conf.h`、`FreeRTOSConfig.h` 等）复制到 `board/` 后再改。
- 每个目录下放一个 `VERSION` 文件，记录来源和版本，例如：

  ```text
  source:  https://github.com/STMicroelectronics/stm32h5xx-hal-driver
  version: v1.5.0
  date:    2026-12-02
  ```

## 目录与 CMake 期望的内容

CMake 按下列路径查找文件，缺少时会在配置阶段报错并给出路径。

| 目录 | 放入的内容 | 官方来源 | CMake 检查的文件 |
|---|---|---|---|
| `cmsis-core/` | CMSIS Core 的 `Include/` 整个目录（CMSIS 5 或 6 均可） | ARM `CMSIS_6` 仓库的 `CMSIS/Core/Include/`，或 STM32CubeH5 包中的 `Drivers/CMSIS/Include/` | `cmsis-core/Include/cmsis_compiler.h` |
| `cmsis-device-h5/` | STM32H5 器件文件：`Include/`、`Source/` | `STMicroelectronics/cmsis-device-h5` 仓库，或 STM32CubeH5 包中的 `Drivers/CMSIS/Device/ST/STM32H5xx/` | `cmsis-device-h5/Include/stm32h5xx.h` |
| `stm32h5xx-hal-driver/` | HAL 驱动：`Inc/`、`Src/` | `STMicroelectronics/stm32h5xx-hal-driver` 仓库，或 STM32CubeH5 包中的 `Drivers/STM32H5xx_HAL_Driver/` | `stm32h5xx-hal-driver/Inc/stm32h5xx_hal.h` |
| `freertos/kernel/` | FreeRTOS 内核：`*.c`、`include/`、`portable/GCC/ARM_CM33_NTZ/non_secure/`、`portable/MemMang/heap_4.c` | FreeRTOS LTS 官方发布包（`FreeRTOSv202604.01-LTS.zip` / Kernel V11.3.1） | `freertos/kernel/include/FreeRTOS.h` |

> **CMSIS Core 的头文件互相包含，不能随意挑选。** STM32H563 需要的最小集合是 5 个文件：`cmsis_compiler.h`、`cmsis_gcc.h`、`cmsis_version.h`、`core_cm33.h`、`mpu_armv8.h`（D-36）。
> `stm32h563xx.h` 包含的是 `core_cm33.h`；`core_cm33.h` 在芯片带 MPU 时包含 `mpu_armv8.h`（不是 `mpu_armv7.h`）。`core_armv8mml.h`、`mpu_armv7.h`、`tz_context.h` 都用不到。

放好后的结构：

```text
third_party/
├── cmsis-core/
│   ├── Include/                 # cmsis_compiler.h、core_cm33.h、m-profile/ …
│   └── VERSION
├── cmsis-device-h5/
│   ├── Include/                 # stm32h5xx.h、stm32h563xx.h、system_stm32h5xx.h
│   ├── Source/Templates/        # system_stm32h5xx.c、gcc/startup_stm32h563xx.s（模板，复制到 boards 使用）
│   └── VERSION
├── stm32h5xx-hal-driver/
│   ├── Inc/
│   ├── Src/
│   └── VERSION
└── freertos/
    ├── VERSION
    └── kernel/
        ├── include/
        ├── portable/
        │   ├── GCC/ARM_CM33_NTZ/non_secure/
        │   └── MemMang/heap_4.c
        └── *.c
```

下一步加入：`usbx/`（USB CDC ACM on FreeRTOS，见 `board/README.md` 第 3.4 节）。
