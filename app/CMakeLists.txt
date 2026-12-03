# 应用程序镜像
#
# P1 阶段直接链接到 Flash 起始地址独立运行；
# P5 阶段加入 bootloader 后，可改为分别调用 add_firmware(app_a ...) 与 add_firmware(app_b ...)。

file(GLOB APP_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
)

add_firmware(app
    FLASH_ORIGIN ${FLASH_BASE}
    FLASH_LENGTH ${FLASH_SIZE}
    SOURCES      ${APP_SOURCES}
    LIBRARIES    board
)
