cmake_minimum_required(VERSION 3.22)

# Set toolchain file if not provided via command line (-DCMAKE_TOOLCHAIN_FILE=...)
if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/arm-none-eabi.cmake")
endif()

project(OMNILINK-EDGE C CXX ASM)

# STM32H563 Architecture definitions and compiler/linker flags
include(cmake/cortex-m33.cmake)

# Global Preprocessor Definitions
add_compile_definitions(
    STM32H563xx
    USE_HAL_DRIVER
)

# Startup file & Linker script paths
set(LINKER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/target/linker/STM32H563RIVX_FLASH.ld")
set(STARTUP_FILE  "${CMAKE_CURRENT_SOURCE_DIR}/target/startup/startup_stm32h563xx.s")

# Modular subdirectories
add_subdirectory(drivers)
add_subdirectory(core)
add_subdirectory(components)
add_subdirectory(middlewares)
add_subdirectory(application)

# Test suite option (Default OFF)
option(ENABLE_TESTS "Enable building test suites" OFF)
if(ENABLE_TESTS)
    add_subdirectory(tests)
endif()
