# components：与硬件无关的组件

纯 C 实现，不依赖 HAL 和 RTOS，可以在主机上做单元测试（R-14）。按阶段加入：

| 组件 | 用途 | 阶段 |
|---|---|---|
| `crc/` | CRC16（Modbus）、CRC32（镜像校验） | P4 |
| `ringbuffer/` | 环形缓冲区（串口 DMA 接收） | P4 |
| `kvconfig/` | 掉电安全的配置区（追加记录式） | P4 |
| `fwpkg/` | 升级包、镜像头格式定义与解析 | P4 |
| `bootctl/` | A/B 槽位选择与镜像校验 | P4 |
| `modbus/` | 自研 Modbus RTU 主站 + 从站 | P6 |
