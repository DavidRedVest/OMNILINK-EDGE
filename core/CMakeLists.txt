# Core MCU layer
add_library(mcu_core_headers INTERFACE)
target_include_directories(mcu_core_headers INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/inc
)

file(GLOB_RECURSE CORE_SOURCES "src/*.c")

if(CORE_SOURCES)
    add_library(mcu_core STATIC ${CORE_SOURCES})
    target_include_directories(mcu_core PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
    )
    target_link_libraries(mcu_core PUBLIC
        mcu_core_headers
        stm32_hal
        stm32_cmsis
    )
else()
    add_library(mcu_core INTERFACE)
    target_link_libraries(mcu_core INTERFACE mcu_core_headers)
endif()
