#!/usr/bin/env python3
"""USB CDC 虚拟串口收发回环与连续大包压测脚本（仅使用 Python 3 标准库）。

配合板端 app/src/app_freertos.c 中的 USB_Loopback_Task 使用。

用法示例:
    python3 tests/test_usb_cdc_loopback.py
    python3 tests/test_usb_cdc_loopback.py --port /dev/cu.usbmodemCDC0000000011
    python3 tests/test_usb_cdc_loopback.py --sizes 1,64,256,512,1024,2048 --rounds 10
"""

from __future__ import annotations

import argparse
import glob
import os
import select
import sys
import time

if os.name == "posix":
    import termios


def auto_detect_port() -> str | None:
    """自动查找中控板枚举出的 USB CDC 虚拟串口（macOS / Linux）。"""
    patterns = (
        "/dev/cu.usbmodemCDC*",
        "/dev/cu.usbmodem*",
        "/dev/ttyACM*",
    )
    for pattern in patterns:
        matches = sorted(glob.glob(pattern))
        if matches:
            return matches[0]
    return None


def open_serial_posix(port: str) -> int:
    """以 raw 模式打开 POSIX 串口并清空历史输入缓冲。"""
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0  # iflag: raw input
    attrs[1] = 0  # oflag: raw output
    attrs[2] = (
        (attrs[2] & ~(termios.PARENB | termios.CSTOPB | termios.CSIZE))
        | termios.CS8
        | termios.CLOCAL
        | termios.CREAD
    )
    attrs[3] = 0  # lflag: non-canonical, no echo
    attrs[6][termios.VMIN] = 0
    attrs[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    termios.tcflush(fd, termios.TCIOFLUSH)
    return fd


def write_all(fd: int, data: bytes, timeout_s: float) -> None:
    """在超时时间内将 data 全部写入串口。"""
    deadline = time.monotonic() + timeout_s
    view = memoryview(data)
    sent = 0
    total = len(data)
    while sent < total:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError(f"发送超时：已发送 {sent}/{total} 字节")
        _, writable, _ = select.select([], [fd], [], remaining)
        if not writable:
            continue
        try:
            n = os.write(fd, view[sent:])
        except BlockingIOError:
            continue
        if n <= 0:
            raise OSError("串口写入返回 0")
        sent += n


def read_exact(fd: int, expected: int, timeout_s: float) -> bytes:
    """在超时时间内读取精确长度字节。"""
    deadline = time.monotonic() + timeout_s
    rx = bytearray()
    while len(rx) < expected:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError(f"接收超时：已收到 {len(rx)}/{expected} 字节")
        readable, _, _ = select.select([fd], [], [], remaining)
        if not readable:
            continue
        try:
            chunk = os.read(fd, expected - len(rx))
        except BlockingIOError:
            continue
        if not chunk:
            raise OSError(f"串口被对端关闭：已收到 {len(rx)}/{expected} 字节")
        rx.extend(chunk)
    return bytes(rx)


def parse_sizes(raw: str) -> list[int]:
    sizes = [int(item.strip()) for item in raw.split(",") if item.strip()]
    if not sizes or any(s <= 0 for s in sizes):
        raise argparse.ArgumentTypeError("包长必须为正整数，如 1,64,256,512,1024,2048")
    return sizes


def run_test(port: str, sizes: list[int], rounds: int, timeout_s: float) -> int:
    if os.name != "posix":
        print("当前脚本使用 POSIX termios，Windows 请使用串口工具或 pyserial 测试。", file=sys.stderr)
        return 2

    print(f"打开串口: {port}")
    print(f"测试包长: {sizes}，轮数: {rounds}，单包超时: {timeout_s:.1f}s")

    fd = open_serial_posix(port)
    total_bytes = 0
    t_all_start = time.monotonic()

    try:
        for r in range(1, rounds + 1):
            for size in sizes:
                tx = bytes(((i * 7 + size + r) & 0xFF) for i in range(size))
                t0 = time.monotonic()
                write_all(fd, tx, timeout_s)
                rx = read_exact(fd, size, timeout_s)
                elapsed_ms = (time.monotonic() - t0) * 1000.0

                if rx != tx:
                    mismatch_idx = next(
                        (i for i, (a, b) in enumerate(zip(tx, rx)) if a != b),
                        min(len(tx), len(rx)),
                    )
                    print(
                        f"[FAIL] Round {r} len={size}: 首处不匹配偏移 {mismatch_idx} "
                        f"(tx=0x{tx[mismatch_idx]:02x}, rx=0x{rx[mismatch_idx]:02x})",
                        file=sys.stderr,
                    )
                    return 1

                total_bytes += size
                kbps = (size / 1024.0) / max(elapsed_ms / 1000.0, 1e-6)
                print(f"[ OK ] Round {r}/{rounds}  {size:5d} B  {elapsed_ms:7.2f} ms  ({kbps:6.1f} KB/s)")
    finally:
        os.close(fd)

    total_s = time.monotonic() - t_all_start
    print(f"\n全部通过：共回环校验 {total_bytes} 字节，耗时 {total_s:.2f}s")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="STM32H563 USBX CDC ACM 回环压测工具")
    parser.add_argument(
        "-p",
        "--port",
        default=None,
        help="串口设备路径（默认自动查找 /dev/cu.usbmodemCDC* 或 /dev/ttyACM*）",
    )
    parser.add_argument(
        "-s",
        "--sizes",
        type=parse_sizes,
        default=[1, 64, 256, 512, 1024, 2048],
        help="逗号分隔的测试包长列表（默认: 1,64,256,512,1024,2048）",
    )
    parser.add_argument(
        "-r",
        "--rounds",
        type=int,
        default=1,
        help="压测循环轮数（默认: 1）",
    )
    parser.add_argument(
        "-t",
        "--timeout",
        type=float,
        default=3.0,
        help="单次收发超时秒数（默认: 3.0）",
    )
    args = parser.parse_args()

    port = args.port or auto_detect_port()
    if not port:
        print("未自动检测到 USB CDC 设备，请通过 --port 指定设备路径。", file=sys.stderr)
        return 1

    return run_test(port, args.sizes, args.rounds, args.timeout)


if __name__ == "__main__":
    raise SystemExit(main())
