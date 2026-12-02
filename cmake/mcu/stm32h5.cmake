# STM32H5 系列：Cortex-M33，单精度 FPU
#
# 定义的目标：
#   mcu_flags   内核编译/链接参数（INTERFACE）
#   cmsis       CMSIS Core + STM32H5 器件头文件（INTERFACE）
#   stm32_hal   STM32H5 HAL 驱动（STATIC）
#
# 依赖由板子提供的 hal_config 目标（stm32h5xx_hal_conf.h 所在目录及芯片型号宏），见 D-05。

set(_cpu_flags
    -mcpu=cortex-m33
    -mthumb
    -mfpu=fpv5-sp-d16
    -mfloat-abi=hard
)

add_library(mcu_flags INTERFACE)
target_compile_options(mcu_flags INTERFACE ${_cpu_flags} -ffunction-sections -fdata-sections)
target_link_options(mcu_flags INTERFACE ${_cpu_flags})

# ---------------------------------------------------------------------------
# 厂商代码路径（目录内容由用户放入，见 third_party/README.md）
# ---------------------------------------------------------------------------
set(CMSIS_CORE_DIR      "${THIRD_PARTY_DIR}/cmsis-core")
set(H5_CMSIS_DEVICE_DIR "${THIRD_PARTY_DIR}/cmsis-device-h5")
set(H5_HAL_DIR          "${THIRD_PARTY_DIR}/stm32h5xx-hal-driver")

fw_require_path("${CMSIS_CORE_DIR}/Include/cmsis_compiler.h" "CMSIS Core 头文件")
fw_require_path("${H5_CMSIS_DEVICE_DIR}/Include/stm32h5xx.h"  "STM32H5 CMSIS 器件头文件")
fw_require_path("${H5_HAL_DIR}/Inc/stm32h5xx_hal.h"           "STM32H5 HAL 头文件")

# ---------------------------------------------------------------------------
# CMSIS
# ---------------------------------------------------------------------------
add_library(cmsis INTERFACE)
target_include_directories(cmsis SYSTEM INTERFACE
    "${CMSIS_CORE_DIR}/Include"
    "${H5_CMSIS_DEVICE_DIR}/Include"
)
target_link_libraries(cmsis INTERFACE mcu_flags)

# ---------------------------------------------------------------------------
# HAL：编译 Src/ 下全部源文件（排除 *_template.c）。
# 未在 stm32h5xx_hal_conf.h 中启用的模块会编译为空，最终由 --gc-sections 去除。
# ---------------------------------------------------------------------------
file(GLOB H5_HAL_SOURCES CONFIGURE_DEPENDS "${H5_HAL_DIR}/Src/*.c")
list(FILTER H5_HAL_SOURCES EXCLUDE REGEX "_template\\.c$")
if(NOT H5_HAL_SOURCES)
    message(FATAL_ERROR "HAL 源文件为空：${H5_HAL_DIR}/Src/*.c")
endif()

add_library(stm32_hal STATIC ${H5_HAL_SOURCES})
target_include_directories(stm32_hal SYSTEM PUBLIC "${H5_HAL_DIR}/Inc")
target_link_libraries(stm32_hal PUBLIC cmsis hal_config)
target_compile_options(stm32_hal PRIVATE -w)    # 厂商代码不报警告（R-15）
