cmake_minimum_required(VERSION 3.25)

# 未通过 Preset 或 -DCMAKE_TOOLCHAIN_FILE 指定时，使用默认的交叉编译工具链
if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/cmake/toolchain/arm-none-eabi-gcc.cmake")
endif()

project(OMNILINK-EDGE VERSION 0.1.0 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)      # gnu11：HAL 和 CMSIS 使用了 GNU 扩展

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# 各编译类型的优化参数。Release 保留 -g：调试信息只在 elf 中，不进入 bin
set(CMAKE_C_FLAGS_DEBUG     "-O0 -g3 -DDEBUG")
set(CMAKE_C_FLAGS_RELEASE   "-O2 -g -DNDEBUG")
set(CMAKE_ASM_FLAGS_DEBUG   "-g3")
set(CMAKE_ASM_FLAGS_RELEASE "-g")

# ---------------------------------------------------------------------------
# 板子选择：每个构建目录只对应一块板子（docs/requirements.md D-19）
# ---------------------------------------------------------------------------
set(BOARD "" CACHE STRING "Target board, a directory name under boards/ (e.g. controller_h563)")
if(NOT BOARD)
    message(FATAL_ERROR "未指定板子。请使用 Preset，例如：cmake --preset controller-debug")
endif()

set(BOARD_DIR       "${CMAKE_CURRENT_LIST_DIR}/boards/${BOARD}")
set(THIRD_PARTY_DIR "${CMAKE_CURRENT_LIST_DIR}/third_party")
if(NOT EXISTS "${BOARD_DIR}/board.cmake")
    message(FATAL_ERROR "找不到板子配置：${BOARD_DIR}/board.cmake")
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")
include(firmware)               # add_firmware()、fw_require_path() 等公共函数

# 项目自己的代码使用的警告选项（不作用于 HAL 等厂商代码，R-15）
add_library(project_warnings INTERFACE)
target_compile_options(project_warnings INTERFACE
    $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wno-unused-parameter>
)

# 板子配置：设置 BOARD_PRODUCT、Flash 分区，引入芯片系列，定义 hal_config 和 board 目标
include("${BOARD_DIR}/board.cmake")

add_subdirectory(firmware/${BOARD_PRODUCT})
