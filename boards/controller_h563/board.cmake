# 中控板：STM32H563RIV6
# 硬件信息与移植说明见同目录 README.md

set(BOARD_PRODUCT      controller)      # 对应 firmware/controller/
set(BOARD_MCU_FAMILY   stm32h5)         # 对应 cmake/mcu/stm32h5.cmake
set(BOARD_JLINK_DEVICE STM32H563RI)

# ---------------------------------------------------------------------------
# Flash 分区：全工程唯一的定义处（R-22，docs/requirements.md 5.3）
# 链接脚本、烧录地址都从这里取值。
# ---------------------------------------------------------------------------
set(FLASH_BASE           0x08000000)
set(FLASH_SIZE           2048K)

set(PART_BOOT_ORIGIN     0x08000000)
set(PART_BOOT_LENGTH     64K)
set(PART_SLOT_A_ORIGIN   0x08010000)
set(PART_SLOT_A_LENGTH   768K)
set(PART_SLOT_B_ORIGIN   0x08100000)
set(PART_SLOT_B_LENGTH   768K)
set(PART_STAGE_ORIGIN    0x081C0000)
set(PART_STAGE_LENGTH    240K)
set(PART_CONFIG_ORIGIN   0x081FC000)
set(PART_CONFIG_LENGTH   16K)

include(mcu/${BOARD_MCU_FAMILY})

# ---------------------------------------------------------------------------
# hal_config：向 HAL 注入 stm32h5xx_hal_conf.h 和芯片型号宏（D-05）
# ---------------------------------------------------------------------------
fw_require_path("${CMAKE_CURRENT_LIST_DIR}/config/stm32h5xx_hal_conf.h" "HAL 配置文件")

add_library(hal_config INTERFACE)
target_include_directories(hal_config INTERFACE "${CMAKE_CURRENT_LIST_DIR}/config")
target_compile_definitions(hal_config INTERFACE
    STM32H563xx
    USE_HAL_DRIVER
)

# ---------------------------------------------------------------------------
# board：启动文件 + 板级代码（时钟、中断、MSP、BSP）
# 使用 OBJECT 库，保证中断函数等强符号一定被链接，覆盖启动文件中的弱符号（D-04）
# ---------------------------------------------------------------------------
file(GLOB BOARD_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/startup/*.s"
    "${CMAKE_CURRENT_LIST_DIR}/startup/*.S"
    "${CMAKE_CURRENT_LIST_DIR}/src/*.c"
)
if(NOT BOARD_SOURCES)
    message(FATAL_ERROR "板级代码为空：${CMAKE_CURRENT_LIST_DIR}/startup、src")
endif()

add_library(board OBJECT ${BOARD_SOURCES})
target_include_directories(board PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include")
target_link_libraries(board
    PUBLIC  stm32_hal
    PRIVATE project_warnings
)

# 链接脚本模板（含 @FLASH_ORIGIN@、@FLASH_LENGTH@ 占位符）
set(BOARD_LINKER_TEMPLATE "${CMAKE_CURRENT_LIST_DIR}/linker/STM32H563xx_FLASH.ld.in")
