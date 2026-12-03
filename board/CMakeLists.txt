# 板级代码：启动文件、时钟、中断、MSP、外设 BSP
#
# 使用 OBJECT 库（而非 STATIC）：
# 启动文件中定义了弱符号中断入口（如 SysTick_Handler），若打包为静态库，
# 链接器可能不会提取 stm32h5xx_it.c 中的强符号实现；OBJECT 库会把所有 .o
# 直接交给链接器，保证强符号一定生效。

file(GLOB BOARD_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/startup/*.s"
    "${CMAKE_CURRENT_SOURCE_DIR}/startup/*.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
)
if(NOT BOARD_SOURCES)
    message(FATAL_ERROR "未找到板级代码：${CMAKE_CURRENT_SOURCE_DIR}/startup 或 src")
endif()

add_library(board OBJECT ${BOARD_SOURCES})

target_include_directories(board PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"   # 对外仅暴露 board.h / bsp_*.h
)

target_compile_options(board PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${PROJECT_WARNINGS}>
)

target_link_libraries(board PUBLIC stm32_hal)
