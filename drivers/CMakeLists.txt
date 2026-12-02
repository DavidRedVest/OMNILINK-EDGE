# Drivers layer: CMSIS, HAL and BSP
add_subdirectory(hal)
add_subdirectory(bsp)

# CMSIS target (Header-only interface library)
add_library(stm32_cmsis INTERFACE)

target_include_directories(stm32_cmsis INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/cmsis/include
#    ${CMAKE_CURRENT_SOURCE_DIR}/cmsis/device
)
