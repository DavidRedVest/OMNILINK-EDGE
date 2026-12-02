# MCU Core 系统级胶水层

本目录存放 CubeMX 生成或开发者维护的核心启动与中断适配文件：

- `inc/`:
  - `stm32h5xx_hal_conf.h` (HAL 外设驱动模块开关裁剪)
  - `stm32h5xx_it.h` (系统异常与中断服务声明)
  - `main.h` (主头文件)
- `src/`:
  - `main.c` (系统初始化入口)
  - `system_stm32h5xx.c` (系统时钟与中断向量偏移配置)
  - `stm32h5xx_hal_msp.c` (HAL 底层硬件引脚、时钟、NVIC 回调实现)
  - `stm32h5xx_it.c` (外设中断服务入口函数)
