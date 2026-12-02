# Compiler and Linker flags for STM32H563RIV6 (ARM Cortex-M33)
# Cortex-M33 with Single Precision FPU and DSP
set(ARM_CORE_FLAGS
    -mcpu=cortex-m33
    -mfpu=fpv5-sp-d16
    -mfloat-abi=hard
    -mthumb
)

# Global compilation options
add_compile_options(
    ${ARM_CORE_FLAGS}
    -fdata-sections
    -ffunction-sections
    -Wall
    -Wextra
    -Wno-unused-parameter
)

# Debug / Release specific flags
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-O0 -g3 -DDEBUG)
else()
    add_compile_options(-O2 -g -DNDEBUG)
endif()

# Global linker options
add_link_options(
    ${ARM_CORE_FLAGS}
    -Wl,--gc-sections
    -specs=nano.specs
    -specs=nosys.specs
)
