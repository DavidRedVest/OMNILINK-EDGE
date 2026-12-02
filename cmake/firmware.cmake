# 固件镜像相关的公共函数：
#   fw_require_path()  检查必需的文件/目录，缺失时给出可读的错误提示
#   add_firmware()     生成链接脚本 → 链接 elf → 输出 bin/hex/map → 打印大小 → 创建 flash-<名称> 目标

# 所有镜像统一输出到 <构建目录>/out/
set(FW_OUTPUT_DIR "${CMAKE_BINARY_DIR}/out")

# ---------------------------------------------------------------------------
# J-Link
# ---------------------------------------------------------------------------
find_program(JLINK_EXE
    NAMES JLinkExe JLink
    HINTS
        "/Applications/SEGGER/JLink"
        "/opt/SEGGER/JLink"
        "C:/Program Files/SEGGER/JLink"
        "C:/Program Files (x86)/SEGGER/JLink"
    DOC "SEGGER J-Link Commander"
)
set(JLINK_SPEED 4000 CACHE STRING "J-Link SWD speed in kHz")

# ---------------------------------------------------------------------------
# fw_require_path(<路径> <说明>)
# ---------------------------------------------------------------------------
function(fw_require_path path what)
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "缺少 ${what}：\n  ${path}\n请参考对应目录的 README.md 放入文件。")
    endif()
endfunction()

# ---------------------------------------------------------------------------
# add_firmware(<名称>
#     LINKER_TEMPLATE <链接脚本模板 .ld.in>
#     FLASH_ORIGIN    <起始地址，如 0x08000000>
#     FLASH_LENGTH    <长度，如 64K>
#     SOURCES         <源文件...>
#     [INCLUDES       <头文件目录...>]
#     [DEFINES        <宏定义...>]
#     [LIBRARIES      <依赖目标...>])
#
# 链接脚本模板中的 @FLASH_ORIGIN@、@FLASH_LENGTH@ 会被替换为该镜像所在分区。
# 同一份模板可以生成 bootloader、app_a、app_b 各自的链接脚本（D-21、D-31）。
# ---------------------------------------------------------------------------
function(add_firmware name)
    cmake_parse_arguments(FW "" "LINKER_TEMPLATE;FLASH_ORIGIN;FLASH_LENGTH" "SOURCES;INCLUDES;DEFINES;LIBRARIES" ${ARGN})

    foreach(arg LINKER_TEMPLATE FLASH_ORIGIN FLASH_LENGTH)
        if(NOT FW_${arg})
            message(FATAL_ERROR "add_firmware(${name})：缺少参数 ${arg}")
        endif()
    endforeach()
    fw_require_path("${FW_LINKER_TEMPLATE}" "链接脚本模板")
    if(NOT FW_SOURCES)
        message(FATAL_ERROR "add_firmware(${name})：没有源文件，请检查 ${CMAKE_CURRENT_SOURCE_DIR}")
    endif()

    # 1. 由模板生成本镜像的链接脚本
    set(FLASH_ORIGIN "${FW_FLASH_ORIGIN}")
    set(FLASH_LENGTH "${FW_FLASH_LENGTH}")
    set(ld_script "${CMAKE_CURRENT_BINARY_DIR}/${name}.ld")
    configure_file("${FW_LINKER_TEMPLATE}" "${ld_script}" @ONLY)

    # 2. 可执行文件
    add_executable(${name} ${FW_SOURCES})
    set_target_properties(${name} PROPERTIES
        SUFFIX ".elf"
        RUNTIME_OUTPUT_DIRECTORY "${FW_OUTPUT_DIR}"
        LINK_DEPENDS "${ld_script}"
    )
    target_include_directories(${name} PRIVATE ${FW_INCLUDES})
    target_compile_definitions(${name} PRIVATE ${FW_DEFINES})
    target_link_libraries(${name} PRIVATE ${FW_LIBRARIES} project_warnings)
    target_link_options(${name} PRIVATE
        -T${ld_script}
        -Wl,-Map=${FW_OUTPUT_DIR}/${name}.map
        -Wl,--gc-sections
        -Wl,--print-memory-usage
        -Wl,--no-warn-rwx-segments
        -specs=nano.specs
        -specs=nosys.specs
    )

    # 3. 输出 bin / hex，并打印各段大小
    set(elf "$<TARGET_FILE:${name}>")
    set(bin "${FW_OUTPUT_DIR}/${name}.bin")
    set(hex "${FW_OUTPUT_DIR}/${name}.hex")
    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary ${elf} ${bin}
        COMMAND ${CMAKE_OBJCOPY} -O ihex   ${elf} ${hex}
        COMMAND ${CMAKE_SIZE} --format=berkeley ${elf}
        COMMENT "生成 ${name}.bin / ${name}.hex"
        VERBATIM
    )

    # 4. 烧录目标 flash-<名称>：J-Link 脚本由模板生成，地址取自分区定义（R-60）
    set(JLINK_BIN  "${bin}")
    set(JLINK_ADDR "${FW_FLASH_ORIGIN}")
    set(jlink_script "${CMAKE_CURRENT_BINARY_DIR}/flash-${name}.jlink")
    configure_file("${PROJECT_SOURCE_DIR}/tools/jlink/flash.jlink.in" "${jlink_script}" @ONLY)

    if(JLINK_EXE)
        add_custom_target(flash-${name}
            COMMAND ${JLINK_EXE}
                -device ${BOARD_JLINK_DEVICE} -if SWD -speed ${JLINK_SPEED}
                -autoconnect 1 -NoGui 1 -ExitOnError 1
                -CommandFile ${jlink_script}
            DEPENDS ${name}
            COMMENT "J-Link 烧录 ${name}.bin → ${FW_FLASH_ORIGIN}"
            USES_TERMINAL
            VERBATIM
        )
    else()
        add_custom_target(flash-${name}
            COMMAND ${CMAKE_COMMAND} -E echo "未找到 J-Link（JLinkExe），请安装或用 -DJLINK_EXE=<路径> 指定"
            COMMAND ${CMAKE_COMMAND} -E false
            VERBATIM
        )
    endif()
endfunction()
