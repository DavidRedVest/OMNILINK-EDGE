# On-target hardware verification tests
file(GLOB_RECURSE TARGET_TEST_SOURCES "*.c")

if(TARGET_TEST_SOURCES)
    add_library(target_tests STATIC ${TARGET_TEST_SOURCES})
    target_include_directories(target_tests PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(target_tests PUBLIC
        bsp
        components
        stm32_hal
        mcu_core_headers
    )
endif()
