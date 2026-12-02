# Test Module Configuration

# Unit tests (pure C logic: ringbuffer, modbus codec, state machines)
add_subdirectory(unit)

# Target tests (on-board hardware peripherals: RS485 loopback, GPIO, DMA)
add_subdirectory(target)
