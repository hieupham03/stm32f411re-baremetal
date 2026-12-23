#!/usr/bin/env python3
"""
STM32F411RE Bare-Metal UART OTA Firmware Updater
Matches bootloader/src/main.c protocol:
  1. Host -> MCU: 'U' (OTA Trigger)
  2. MCU  -> Host: 'R' (Ready)
  3. Host -> MCU: 4-byte little-endian firmware size
  4. MCU  -> Host: 'A' (App sectors erased, ready for data)
  5. Loop (64-byte chunks):
       Host -> MCU: <chunk bytes> + <1-byte XOR checksum>
       MCU  -> Host: 'A' (ACK) or 'N' (NACK -> retry)
  6. Host -> MCU: 4-byte little-endian IEEE CRC32
  7. MCU  -> Host: 'D' (Done, jumping to App) or 'E' (Error)

Usage:
  python tools/send_ota.py --port COM3 --baud 115200 --file build/app_ota.bin
"""

import argparse
import os
import struct
import sys
import time
import zlib

CHUNK_SIZE = 64
MAX_RETRIES = 5


def xor_checksum(data: bytes) -> int:
    acc = 0
    for b in data:
        acc ^= b
    return acc


def read_exact(ser, size: int, timeout_s: float = 5.0) -> bytes:
    deadline = time.monotonic() + timeout_s
    buf = bytearray()
    while len(buf) < size and time.monotonic() < deadline:
        chunk = ser.read(size - len(buf))
        if chunk:
            buf.extend(chunk)
    return bytes(buf)


def send_ota(port: str, baud: int, bin_path: str) -> int:
    try:
        import serial  # type: ignore
    except ImportError:
        print("Error: pyserial is not installed. Install it via: pip install pyserial", file=sys.stderr)
        return 1

    if not os.path.isfile(bin_path):
        print(f"Error: firmware file not found: {bin_path}", file=sys.stderr)
        return 1

    with open(bin_path, "rb") as f:
        fw_data = f.read()

    fw_size = len(fw_data)
    if fw_size == 0:
        print("Error: firmware file is empty.", file=sys.stderr)
        return 1

    crc32 = zlib.crc32(fw_data) & 0xFFFFFFFF
    print(f"[OTA] File: {bin_path} ({fw_size} bytes), CRC32: 0x{crc32:08X}")
    print(f"[OTA] Opening {port} @ {baud} baud...")

    with serial.Serial(port, baud, timeout=0.1) as ser:
        ser.reset_input_buffer()

        # 1. Send trigger 'U' until bootloader responds 'R' (ignore '[BOOT] ...' banner lines)
        print("[OTA] Sending trigger 'U' (press RESET on board now if not in boot mode)...")
        ready = False
        rx_log = bytearray()
        deadline = time.monotonic() + 10.0
        while time.monotonic() < deadline:
            ser.write(b"U")
            chunk = ser.read(128)
            if chunk:
                rx_log.extend(chunk)
                tail = chunk.split(b"\n")[-1]
                if b"R" in tail:
                    ready = True
                    break
        if not ready:
            print(f"[OTA] ERROR: Bootloader did not respond with 'R'. Received: {bytes(rx_log)!r}", file=sys.stderr)
            return 1
        ser.reset_input_buffer()
        print("[OTA] Bootloader READY.")

        # 2. Send 4-byte little-endian firmware size & wait for erase ACK ('A')
        ser.write(struct.pack("<I", fw_size))
        print("[OTA] Erasing Application Flash sectors...")
        rsp = read_exact(ser, 1, timeout_s=15.0)
        if rsp != b"A":
            print(f"[OTA] ERROR: Erase failed (response={rsp!r}).", file=sys.stderr)
            return 1

        # 3. Stream chunks with XOR checksum & retry on NACK
        sent = 0
        while sent < fw_size:
            chunk = fw_data[sent : sent + CHUNK_SIZE]
            cs = bytes([xor_checksum(chunk)])

            acked = False
            for attempt in range(1, MAX_RETRIES + 1):
                ser.write(chunk + cs)
                rsp = read_exact(ser, 1, timeout_s=3.0)
                if rsp == b"A":
                    acked = True
                    break
                print(f"\n[OTA] NACK/timeout at offset {sent} (attempt {attempt}/{MAX_RETRIES})")

            if not acked:
                print("\n[OTA] ERROR: Too many retries, aborting.", file=sys.stderr)
                return 1

            sent += len(chunk)
            pct = (sent * 100) // fw_size
            bar_len = 30
            filled = (bar_len * sent) // fw_size
            bar = "#" * filled + "-" * (bar_len - filled)
            print(f"\r[OTA] [{bar}] {pct:3d}% ({sent}/{fw_size} B)", end="", flush=True)

        print()

        # 4. Send IEEE CRC32 and wait for 'D'
        ser.write(struct.pack("<I", crc32))
        rsp = read_exact(ser, 1, timeout_s=5.0)
        if rsp != b"D":
            print(f"[OTA] ERROR: CRC verification failed on target (response={rsp!r}).", file=sys.stderr)
            return 1

        print("[OTA] SUCCESS! Firmware verified and Bootloader jumped to Application.")
        return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="STM32F411RE Bare-Metal UART OTA Tool")
    parser.add_argument("--port", required=True, help="Serial port (e.g., COM3 or /dev/ttyACM0)")
    parser.add_argument("--baud", type=int, default=115200, help="UART baudrate (default: 115200)")
    parser.add_argument("--file", required=True, help="Path to application .bin file (e.g., build/app_ota.bin)")
    args = parser.parse_args()
    return send_ota(args.port, args.baud, args.file)


if __name__ == "__main__":
    sys.exit(main())
