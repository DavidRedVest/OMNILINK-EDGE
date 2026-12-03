# 固件镜像构建辅助函数
#
# 用法：
#   add_firmware(<镜像名>
#       FLASH_ORIGIN    <Flash 起始地址，如 0x08000000>
#       FLASH_LENGTH    <Flash 大小，如 2048K>
#       SOURCES         <源文件列表...>
#       [LINKER_TEMPLATE <链接脚本模板，默认使用根 CMakeLists.txt 中的 LINKER_TEMPLATE>]
#       [INCLUDES       <私有头文件目录...>]
#       [DEFINES        <私有宏定义...>]
#       [LIBRARIES      <依赖库，如 board>]
#   )
#
# 自动完成：生成链接脚本 → 编译链接 .elf → 输出 .bin/.hex/.map → 打印段大小 → 创建 flash-<镜像名> 目标

set(FW_OUTPUT_DIR "${CMAKE_BINARY_DIR}/out")

find_program(JLINK_EXE
    NAMES JLinkExe JLink
    HINTS
        "/Applications/SEGGER/JLink"
        "/opt/SEGGER/JLink"
        "C:/Program Files/SEGGER/JLink"
        "C:/Program Files (x86)/SEGGER/JLink"
    DOC "SEGGER J-Link Commander"
)

function(add_firmware name)
    cmake_parse_arguments(FW "" "LINKER_TEMPLATE;FLASH_ORIGIN;FLASH_LENGTH" "SOURCES;INCLUDES;DEFINES;LIBRARIES" ${ARGN})

    if(NOT FW_LINKER_TEMPLATE)
        set(FW_LINKER_TEMPLATE "${LINKER_TEMPLATE}")
    endif()
    foreach(arg LINKER_TEMPLATE FLASH_ORIGIN FLASH_LENGTH SOURCES)
        if(NOT FW_${arg})
            message(FATAL_ERROR "add_firmware(${name})：缺少必需参数 ${arg}")
        endif()
    endforeach()

    # 1. 根据分区地址从模板生成本镜像专用链接脚本
    set(FLASH_ORIGIN "${FW_FLASH_ORIGIN}")
    set(FLASH_LENGTH "${FW_FLASH_LENGTH}")
    set(ld_script "${CMAKE_CURRENT_BINARY_DIR}/${name}.ld")
    configure_file("${FW_LINKER_TEMPLATE}" "${ld_script}" @ONLY)

    # 2. 定义可执行目标 (.elf)
    add_executable(${name} ${FW_SOURCES})
    set_target_properties(${name} PROPERTIES
        SUFFIX ".elf"
        RUNTIME_OUTPUT_DIRECTORY "${FW_OUTPUT_DIR}"
        LINK_DEPENDS "${ld_script}"
    )
    target_include_directories(${name} PRIVATE ${FW_INCLUDES})
    target_compile_definitions(${name} PRIVATE ${FW_DEFINES})
    target_compile_options(${name} PRIVATE $<$<COMPILE_LANGUAGE:C>:${PROJECT_WARNINGS}>)
    target_link_libraries(${name} PRIVATE ${FW_LIBRARIES})
    target_link_options(${name} PRIVATE
        -T${ld_script}
        -Wl,-Map=${FW_OUTPUT_DIR}/${name}.map
        -Wl,--gc-sections
        -Wl,--print-memory-usage
        -Wl,--no-warn-rwx-segments
        -specs=nano.specs
        -specs=nosys.specs
    )

    # 3. 链接后自动生成 .bin / .hex，并简洁打印段大小
    set(elf "$<TARGET_FILE:${name}>")
    set(bin "${FW_OUTPUT_DIR}/${name}.bin")
    set(hex "${FW_OUTPUT_DIR}/${name}.hex")
    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary "${elf}" "${bin}"
        COMMAND ${CMAKE_OBJCOPY} -O ihex   "${elf}" "${hex}"
        COMMAND ${CMAKE_COMMAND} -E echo "Output: ${elf}"
        COMMAND ${CMAKE_SIZE} --format=berkeley "${name}.elf"
        WORKING_DIRECTORY "${FW_OUTPUT_DIR}"
        COMMENT "生成 ${name}.bin / ${name}.hex"
        VERBATIM
    )

    # 4. 生成 J-Link 烧录脚本及 flash-<name> 目标
    set(JLINK_BIN  "${bin}")
    set(JLINK_ADDR "${FW_FLASH_ORIGIN}")
    set(jlink_script "${CMAKE_CURRENT_BINARY_DIR}/flash-${name}.jlink")
    configure_file("${PROJECT_SOURCE_DIR}/tools/jlink/flash.jlink.in" "${jlink_script}" @ONLY)

    if(JLINK_EXE)
        add_custom_target(flash-${name}
            COMMAND "${JLINK_EXE}"
                -device ${JLINK_DEVICE} -if SWD -speed ${JLINK_SPEED}
                -autoconnect 1 -NoGui 1 -ExitOnError 1
                -CommandFile "${jlink_script}"
            DEPENDS ${name}
            COMMENT "J-Link 烧录 ${name}.bin → ${FW_FLASH_ORIGIN}"
            USES_TERMINAL
            VERBATIM
        )
    else()
        add_custom_target(flash-${name}
            COMMAND ${CMAKE_COMMAND} -E echo "未找到 J-Link（JLinkExe），请安装或通过 -DJLINK_EXE=<路径> 指定"
            COMMAND ${CMAKE_COMMAND} -E false
            VERBATIM
        )
    endif()
endfunction()
