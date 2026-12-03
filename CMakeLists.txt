cmake_minimum_required(VERSION 3.25)

# 未通过 Preset 指定工具链时，默认使用 Arm GNU 交叉编译链
if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/toolchain.cmake")
endif()

project(OMNILINK-EDGE VERSION 0.1.0 LANGUAGES C ASM)

# =============================================================================
# 1. 芯片与 Flash 分区配置（新项目换芯片时，只需修改这一段）
# =============================================================================
set(MCU_DEFINE    STM32H563xx)
set(JLINK_DEVICE  STM32H563RI)
set(JLINK_SPEED   4000 CACHE STRING "J-Link SWD speed (kHz)")

set(MCU_FLAGS
    -mcpu=cortex-m33
    -mthumb
    -mfpu=fpv5-sp-d16
    -mfloat-abi=hard
)

# Flash 分区表（全工程唯一定义处；链接脚本与 J-Link 烧录地址均从此取值）
set(FLASH_BASE           0x08000000)
set(FLASH_SIZE           2048K)

set(PART_BOOT_ORIGIN     0x08000000)
set(PART_BOOT_LENGTH     64K)
set(PART_SLOT_A_ORIGIN   0x08010000)
set(PART_SLOT_A_LENGTH   768K)
set(PART_SLOT_B_ORIGIN   0x08100000)
set(PART_SLOT_B_LENGTH   768K)
set(PART_STAGE_ORIGIN    0x081C0000)
set(PART_STAGE_LENGTH    240K)
set(PART_CONFIG_ORIGIN   0x081FC000)
set(PART_CONFIG_LENGTH   16K)

set(LINKER_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/board/linker/STM32H563xx_FLASH.ld.in")

# =============================================================================
# 2. 编译选项
# =============================================================================
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)                  # HAL / CMSIS 使用了 GNU 扩展

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Release 保留 -g（调试符号只在 .elf 中，不会进入 .bin）
set(CMAKE_C_FLAGS_DEBUG     "-O0 -g3 -DDEBUG")
set(CMAKE_C_FLAGS_RELEASE   "-O2 -g -DNDEBUG")
set(CMAKE_ASM_FLAGS_DEBUG   "-g3")
set(CMAKE_ASM_FLAGS_RELEASE "-g")

# 公共编译参数（每个函数/变量独立分段，配合 --gc-sections 自动裁剪未用代码）
set(COMMON_COMPILE_OPTIONS ${MCU_FLAGS} -ffunction-sections -fdata-sections)
# 仅作用于项目自研代码的警告选项，不作用于 third_party 厂商库
set(PROJECT_WARNINGS       -Wall -Wextra -Wno-unused-parameter)

# =============================================================================
# 3. 固件构建函数 & 子模块（按依赖从底向上顺序加载）
# =============================================================================
include(cmake/firmware.cmake)

add_subdirectory(third_party)               # 厂商只读代码：CMSIS + HAL（后续加 FreeRTOS / USBX）
add_subdirectory(board)                     # 板级代码：启动文件、时钟、中断、BSP
# add_subdirectory(components)              # P4 启用：与硬件无关的纯 C 组件
# add_subdirectory(bootloader)              # P5 启用：引导程序
add_subdirectory(app)                       # 应用程序
