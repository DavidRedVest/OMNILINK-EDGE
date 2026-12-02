# Components layer (Ringbuffer, Log, etc.)
file(GLOB_RECURSE COMPONENT_SOURCES
    "ringbuffer/*.c"
    "log/*.c"
)

if(COMPONENT_SOURCES)
    add_library(components STATIC ${COMPONENT_SOURCES})
    target_include_directories(components PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/ringbuffer
        ${CMAKE_CURRENT_SOURCE_DIR}/log
    )
    target_link_libraries(components PUBLIC
        mcu_core_headers
    )
else()
    add_library(components INTERFACE)
    target_include_directories(components INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/ringbuffer
        ${CMAKE_CURRENT_SOURCE_DIR}/log
    )
endif()
