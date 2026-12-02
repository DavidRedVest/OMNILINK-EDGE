# Board Support Package (BSP) Drivers
file(GLOB_RECURSE BSP_SOURCES 
    "rs485/*.c"
    "led/*.c"
)

if(BSP_SOURCES)
    add_library(bsp STATIC ${BSP_SOURCES})
    target_include_directories(bsp PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/rs485
        ${CMAKE_CURRENT_SOURCE_DIR}/led
    )
    target_link_libraries(bsp PUBLIC
        stm32_hal
        stm32_cmsis
        mcu_core_headers
        components
    )
else()
    add_library(bsp INTERFACE)
    target_include_directories(bsp INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/rs485
        ${CMAKE_CURRENT_SOURCE_DIR}/led
    )
    target_link_libraries(bsp INTERFACE
        stm32_hal
        stm32_cmsis
        mcu_core_headers
        components
    )
endif()
