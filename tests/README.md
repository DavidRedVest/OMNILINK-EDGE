# 自动化测试与硬件自测模块

本目录针对工业嵌入式控制系统划分为两个维度的测试：

## 1. `unit/` (单元测试)
- **定位**：纯 C 业务逻辑、协议解析、通用算法（如 `ringbuffer`、`modbus` 帧打包校验、CRC 算法）。
- **特点**：无需依赖具体的 MCU 引脚硬件，可以在编译时自测，也可以通过 Unity/CTest 快速在主机或模拟环境中批量执行。

## 2. `target/` (板载硬件在环测试)
- **定位**：针对真实硬件引脚与时序的测试用例。
  - RS485 回环与压测（TX/RX 短接测试数据帧完整性与 DMA 稳定性）
  - LED 闪烁及按键中断测试
  - 工业看门狗超时自复位测试

## 3. 启用与编译
测试模块在顶层 `CMakeLists.txt` 中默认处于关闭状态（不污染发布固件）：
```bash
# 开启测试模块构建
cmake -DENABLE_TESTS=ON -B build
cmake --build build --target unit_tests
```
