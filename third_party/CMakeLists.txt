# 厂商只读代码：CMSIS + STM32 HAL + FreeRTOS
# 后续接入 ThreadX、USBX 等第三方中间件时，也在此处添加独立静态库目标。

set(CMSIS_CORE_DIR   "${CMAKE_CURRENT_SOURCE_DIR}/cmsis-core")
set(CMSIS_DEVICE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmsis-device-h5")
set(HAL_DIR          "${CMAKE_CURRENT_SOURCE_DIR}/stm32h5xx-hal-driver")
set(FREERTOS_DIR     "${CMAKE_CURRENT_SOURCE_DIR}/freertos/kernel")
set(USBX_DIR     "${CMAKE_CURRENT_SOURCE_DIR}/usbx")

# =============================================================================
# 1. STM32 HAL 静态库
# =============================================================================
# 收集 HAL 驱动源码（排除 *_template.c；未启用的模块编译为空，链接时由 --gc-sections 裁掉）
file(GLOB HAL_SOURCES CONFIGURE_DEPENDS "${HAL_DIR}/Src/*.c")
list(FILTER HAL_SOURCES EXCLUDE REGEX "_template\\.c$")

if(NOT HAL_SOURCES)
    message(FATAL_ERROR "未找到 HAL 源文件：${HAL_DIR}/Src/*.c")
endif()

add_library(stm32_hal STATIC ${HAL_SOURCES})

# SYSTEM 标记可避免第三方头文件在业务代码中产生警告
target_include_directories(stm32_hal SYSTEM PUBLIC
    "${CMSIS_CORE_DIR}/Include"
    "${CMSIS_DEVICE_DIR}/Include"
    "${HAL_DIR}/Inc"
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

# =============================================================================
# 2. FreeRTOS 静态库（独立目标，后续按 R-08 切换 ThreadX 时不影响 HAL）
# =============================================================================
set(FREERTOS_PORT_DIR "${FREERTOS_DIR}/portable/GCC/ARM_CM33_NTZ/non_secure")

file(GLOB FREERTOS_SOURCES CONFIGURE_DEPENDS
    "${FREERTOS_DIR}/*.c"
    "${FREERTOS_PORT_DIR}/*.c"
)
list(APPEND FREERTOS_SOURCES
    "${FREERTOS_DIR}/portable/MemMang/heap_4.c"
)

if(NOT FREERTOS_SOURCES)
    message(FATAL_ERROR "未找到 FreeRTOS 源文件：${FREERTOS_DIR}")
endif()

add_library(freertos STATIC ${FREERTOS_SOURCES})

target_include_directories(freertos
    SYSTEM PUBLIC
        "${FREERTOS_DIR}/include"
        "${FREERTOS_PORT_DIR}"
        "${PROJECT_SOURCE_DIR}/board/config"    # FreeRTOSConfig.h
    PRIVATE
        "${CMSIS_CORE_DIR}/Include"             # FreeRTOSConfig.h 引用 stm32h5xx.h（仅 CMSIS，不拉入 HAL）
        "${CMSIS_DEVICE_DIR}/Include"
)

target_compile_definitions(freertos PRIVATE
    ${MCU_DEFINE}
)

target_compile_options(freertos
    PUBLIC  ${COMMON_COMPILE_OPTIONS}
    PRIVATE -w                              # 厂商代码不报警告
)

target_link_options(freertos PUBLIC ${MCU_FLAGS})

# =============================================================================
# 3. USBX 静态库
# =============================================================================
set(USBX_COMMON_DIR "${USBX_DIR}/common")
set(USBX_PORTS_DIR "${USBX_DIR}/ports/cortex_m33/gnu/inc")

file(GLOB USBX_SOURCES CONFIGURE_DEPENDS
    "${USBX_COMMON_DIR}/core/src/*.c"
    "${USBX_COMMON_DIR}/usbx_device_classes/src/*.c"
    "${USBX_COMMON_DIR}/usbx_stm32_device_controllers/*.c"
)

if(NOT USBX_SOURCES)
    message(FATAL_ERROR "未找到 USBX 源文件：${USBX_DIR}")
endif()


add_library(usbx STATIC ${USBX_SOURCES})

target_include_directories(usbx
    SYSTEM PUBLIC
        "${USBX_COMMON_DIR}/core/inc"
        "${USBX_COMMON_DIR}/usbx_device_classes/inc"   
        "${USBX_COMMON_DIR}/usbx_stm32_device_controllers" 
        "${USBX_PORTS_DIR}" 
        "${PROJECT_SOURCE_DIR}/board/usb"
)

target_compile_definitions(usbx PRIVATE
    ${MCU_DEFINE}
PUBLIC
    UX_INCLUDE_USER_DEFINE_FILE
)


target_compile_options(usbx
    PUBLIC  ${COMMON_COMPILE_OPTIONS}
    PRIVATE -w                              # 厂商代码不报警告
)

target_link_options(usbx PUBLIC ${MCU_FLAGS})
target_link_libraries(usbx PUBLIC stm32_hal)
