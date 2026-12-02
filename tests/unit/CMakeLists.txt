# Unit tests for algorithms, components and protocols
file(GLOB_RECURSE UNIT_TEST_SOURCES "*.c")

if(UNIT_TEST_SOURCES)
    add_library(unit_tests STATIC ${UNIT_TEST_SOURCES})
    target_include_directories(unit_tests PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(unit_tests PUBLIC
        components
        mcu_core_headers
    )
endif()
