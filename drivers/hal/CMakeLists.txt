# STM32H5 HAL Driver library
file(GLOB_RECURSE HAL_SOURCES "Src/*.c")

if(HAL_SOURCES)
    add_library(stm32_hal STATIC ${HAL_SOURCES})
    target_include_directories(stm32_hal PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Inc
        ${CMAKE_CURRENT_SOURCE_DIR}/Inc/Legacy
    )
    target_link_libraries(stm32_hal PUBLIC
        stm32_cmsis
        mcu_core_headers
    )
else()
    add_library(stm32_hal INTERFACE)
    target_include_directories(stm32_hal INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/Inc
        ${CMAKE_CURRENT_SOURCE_DIR}/Inc/Legacy
    )
    target_link_libraries(stm32_hal INTERFACE
        stm32_cmsis
        mcu_core_headers
    )
endif()
