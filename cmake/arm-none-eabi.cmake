# Cross-compilation toolchain for arm-none-eabi
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Toolchain prefix (can be overridden via environment or CMake cache)
if(NOT DEFINED TOOLCHAIN_PREFIX)
    set(TOOLCHAIN_PREFIX arm-none-eabi-)
endif()

# Find toolchain programs
find_program(ARM_GCC     ${TOOLCHAIN_PREFIX}gcc REQUIRED)
find_program(ARM_GXX     ${TOOLCHAIN_PREFIX}g++ REQUIRED)
find_program(ARM_OBJCOPY ${TOOLCHAIN_PREFIX}objcopy REQUIRED)
find_program(ARM_OBJDUMP ${TOOLCHAIN_PREFIX}objdump REQUIRED)
find_program(ARM_SIZE    ${TOOLCHAIN_PREFIX}size REQUIRED)

# Specify compilers
set(CMAKE_C_COMPILER   ${ARM_GCC})
set(CMAKE_CXX_COMPILER ${ARM_GXX})
set(CMAKE_ASM_COMPILER ${ARM_GCC})

set(CMAKE_OBJCOPY      ${ARM_OBJCOPY} CACHE INTERNAL "objcopy tool")
set(CMAKE_OBJDUMP      ${ARM_OBJDUMP} CACHE INTERNAL "objdump tool")
set(CMAKE_SIZE         ${ARM_SIZE}    CACHE INTERNAL "size tool")

# Skip compiler testing for bare-metal target
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
