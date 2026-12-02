# Arm GNU Toolchain (arm-none-eabi-gcc) cross-compilation toolchain file.
#
# 只负责找到编译器和工具，不包含任何 CPU 参数（CPU 参数在 cmake/mcu/*.cmake 中按芯片系列设置）。
#
# 查找顺序：
#   1. CMake 缓存变量 ARM_TOOLCHAIN_DIR（-DARM_TOOLCHAIN_DIR=...）
#   2. 环境变量 ARM_TOOLCHAIN_DIR
#   3. 系统 PATH
# ARM_TOOLCHAIN_DIR 指向工具链根目录（其下有 bin/arm-none-eabi-gcc）。

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

if(NOT ARM_TOOLCHAIN_DIR AND DEFINED ENV{ARM_TOOLCHAIN_DIR})
    set(ARM_TOOLCHAIN_DIR "$ENV{ARM_TOOLCHAIN_DIR}")
endif()
set(ARM_TOOLCHAIN_DIR "${ARM_TOOLCHAIN_DIR}" CACHE PATH "Arm GNU Toolchain root directory (optional, PATH is used otherwise)")

set(_arm_hints "")
if(ARM_TOOLCHAIN_DIR)
    list(APPEND _arm_hints "${ARM_TOOLCHAIN_DIR}/bin")
endif()

find_program(ARM_GCC     arm-none-eabi-gcc     HINTS ${_arm_hints} REQUIRED)
get_filename_component(_arm_bin_dir "${ARM_GCC}" DIRECTORY)
find_program(ARM_OBJCOPY arm-none-eabi-objcopy HINTS ${_arm_bin_dir} REQUIRED)
find_program(ARM_SIZE    arm-none-eabi-size    HINTS ${_arm_bin_dir} REQUIRED)

set(CMAKE_C_COMPILER   "${ARM_GCC}")
set(CMAKE_ASM_COMPILER "${ARM_GCC}")
set(CMAKE_OBJCOPY      "${ARM_OBJCOPY}" CACHE FILEPATH "objcopy" FORCE)
set(CMAKE_SIZE         "${ARM_SIZE}"    CACHE FILEPATH "size"    FORCE)

# 裸机没有可运行的可执行文件，编译器检测只编译成静态库
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# 只在工具链目录中查找库和头文件，程序仍从主机查找
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
