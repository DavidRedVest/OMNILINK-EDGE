# Arm GNU Toolchain (arm-none-eabi-gcc) 通用交叉编译工具链配置
#
# 只负责定位编译器与二进制工具，不含具体 CPU 参数（所有 Cortex-M 芯片共用）。
# 查找顺序：1. -DARM_TOOLCHAIN_DIR=...  2. 环境变量 ARM_TOOLCHAIN_DIR  3. 系统 PATH

set(CMAKE_SYSTEM_NAME      Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

if(NOT ARM_TOOLCHAIN_DIR AND DEFINED ENV{ARM_TOOLCHAIN_DIR})
    set(ARM_TOOLCHAIN_DIR "$ENV{ARM_TOOLCHAIN_DIR}")
endif()
set(ARM_TOOLCHAIN_DIR "${ARM_TOOLCHAIN_DIR}" CACHE PATH "Arm GNU Toolchain root directory (optional)")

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

# 裸机无法在宿主机运行可执行程序，编译器自检只编译为静态库
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# 查找外部程序走宿主机，查找库和头文件只走交叉工具链
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
