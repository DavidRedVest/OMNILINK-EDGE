# FreeRTOS middleware target
file(GLOB_RECURSE FREERTOS_SOURCES "*.c")

if(FREERTOS_SOURCES)
    add_library(freertos STATIC ${FREERTOS_SOURCES})
    target_include_directories(freertos PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/portable/GCC/ARM_CM33_NTZ/non_secure
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(freertos PUBLIC
        mcu_core_headers
        stm32_cmsis
    )
else()
    add_library(freertos INTERFACE)
    target_include_directories(freertos INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
endif()
