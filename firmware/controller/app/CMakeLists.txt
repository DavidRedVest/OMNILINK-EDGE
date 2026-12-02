# 中控 app
#
# P1 阶段还没有 bootloader，app 直接链接到 Flash 起始地址独立运行。
# P5 阶段加入 bootloader 后关闭 APP_STANDALONE，改为分别链接到 SLOT_A、SLOT_B（app_a / app_b）。
option(APP_STANDALONE "Link app at flash start without bootloader (phase P1)" ON)

file(GLOB APP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")

if(APP_STANDALONE)
    add_firmware(app
        LINKER_TEMPLATE ${BOARD_LINKER_TEMPLATE}
        FLASH_ORIGIN    ${FLASH_BASE}
        FLASH_LENGTH    ${FLASH_SIZE}
        SOURCES         ${APP_SOURCES}
        INCLUDES        ${CMAKE_CURRENT_SOURCE_DIR}/include
        LIBRARIES       board
    )
else()
    message(FATAL_ERROR "A/B 链接在 P5 阶段实现")
endif()
