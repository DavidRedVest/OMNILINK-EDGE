# Application layer & Final firmware output target
file(GLOB_RECURSE APP_SOURCES "src/*.c")

set(TARGET_ELF "${PROJECT_NAME}.elf")

# Include startup assembly file if present
set(STARTUP_SRC "")
if(EXISTS "${STARTUP_FILE}")
    set(STARTUP_SRC "${STARTUP_FILE}")
endif()

# Check if application has sources or if core has main
if(APP_SOURCES OR STARTUP_SRC)
    add_executable(${TARGET_ELF}
        ${APP_SOURCES}
        ${STARTUP_SRC}
    )

    target_include_directories(${TARGET_ELF} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
    )

    target_link_libraries(${TARGET_ELF} PRIVATE
        mcu_core
        bsp
        components
        protocols
        freertos
        stm32_hal
        stm32_cmsis
    )

    # Linker script configuration
    if(EXISTS "${LINKER_SCRIPT}")
        target_link_options(${TARGET_ELF} PRIVATE
            -T${LINKER_SCRIPT}
            -Wl,-Map=${PROJECT_BINARY_DIR}/${PROJECT_NAME}.map
        )
    endif()

    # Post-build generation: .hex, .bin and memory size display
    add_custom_command(TARGET ${TARGET_ELF} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O ihex   ${TARGET_ELF} ${PROJECT_NAME}.hex
        COMMAND ${CMAKE_OBJCOPY} -O binary ${TARGET_ELF} ${PROJECT_NAME}.bin
        COMMAND ${CMAKE_SIZE} --format=berkeley ${TARGET_ELF}
        COMMENT "Generating ${PROJECT_NAME}.hex, ${PROJECT_NAME}.bin and calculating memory footprints..."
    )
endif()
