# Target Configuration

本目录存放与具体芯片型号及编译链接密切相关的文件：

- `startup/`: 存放 GCC 汇编启动文件
  - `startup_stm32h563xx.s`（来自 ST 官方 Cube 固件包中的 Drivers/CMSIS/Device/ST/STM32H5xx/Source/Templates/gcc/）
- `linker/`: 存放链接脚本
  - `STM32H563RIVX_FLASH.ld`（来自 ST 官方或 CubeMX 生成的 GCC 链接脚本）
