# 厂商只读代码：CMSIS + STM32 HAL
# 后续接入 FreeRTOS、USBX 等第三方中间件时，也在此处添加静态库目标。

set(CMSIS_CORE_DIR   "${CMAKE_CURRENT_SOURCE_DIR}/cmsis-core")
set(CMSIS_DEVICE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmsis-device-h5")
set(HAL_DIR          "${CMAKE_CURRENT_SOURCE_DIR}/stm32h5xx-hal-driver")

# 收集 HAL 驱动源码（排除 *_template.c；未启用的模块编译为空，链接时由 --gc-sections 裁掉）
file(GLOB HAL_SOURCES CONFIGURE_DEPENDS "${HAL_DIR}/src/*.c")
list(FILTER HAL_SOURCES EXCLUDE REGEX "_template\\.c$")
if(NOT HAL_SOURCES)
    message(FATAL_ERROR "未找到 HAL 源文件：${HAL_DIR}/src/*.c")
endif()

add_library(stm32_hal STATIC ${HAL_SOURCES})

# SYSTEM 标记可避免第三方头文件在业务代码中产生警告
target_include_directories(stm32_hal SYSTEM PUBLIC
    "${CMSIS_CORE_DIR}/include"
    "${CMSIS_DEVICE_DIR}/include"
    "${HAL_DIR}/inc"
    "${PROJECT_SOURCE_DIR}/board/config"    # stm32h5xx_hal_conf.h
)

target_compile_definitions(stm32_hal PUBLIC
    ${MCU_DEFINE}
    USE_HAL_DRIVER
)

target_compile_options(stm32_hal
    PUBLIC  ${COMMON_COMPILE_OPTIONS}
    PRIVATE -w                              # 厂商代码不报警告
)

target_link_options(stm32_hal PUBLIC ${MCU_FLAGS})
