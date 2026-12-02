# Industrial Protocols (Modbus RTU, etc.)
file(GLOB_RECURSE PROTOCOL_SOURCES
    "modbus/*.c"
)

if(PROTOCOL_SOURCES)
    add_library(protocols STATIC ${PROTOCOL_SOURCES})
    target_include_directories(protocols PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/modbus
    )
    target_link_libraries(protocols PUBLIC
        components
        bsp
        mcu_core_headers
    )
else()
    add_library(protocols INTERFACE)
    target_include_directories(protocols INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/modbus
    )
endif()
