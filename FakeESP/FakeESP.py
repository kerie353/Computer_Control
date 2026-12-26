"""Ubuntu 串口控制台。电脑和 ESP32 共用相同的命令与状态帧。"""
import argparse
import csv
import os
import select
import struct
import sys
import termios
import time
import tty
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CONFIG = ROOT / "core/driver/config.h"


def read_settings():
    settings = {}
    for line in CONFIG.read_text(encoding="utf-8").splitlines():
        if line.startswith(("#define HOST_", "#define TELEMETRY_SCALE ",
                            "#define COMMAND_HEADER ", "#define STATUS_HEADER ")):
            _, name, value = line.split(maxsplit=2)
            settings[name] = value.partition('//')[0].strip().strip('"')
    return settings


SETTINGS = read_settings()
BAUD_RATE = int(SETTINGS["HOST_BAUD_RATE"])
SEND_PERIOD = int(SETTINGS["HOST_SEND_MS"]) / 1000
DISPLAY_MS = int(SETTINGS["HOST_DISPLAY_MS"])
SCALE = int(SETTINGS["TELEMETRY_SCALE"])

COMMAND_HEADER = int(SETTINGS["COMMAND_HEADER"], 0)
STATUS_HEADER = struct.pack("<H", int(SETTINGS["STATUS_HEADER"], 0))
STATUS = struct.Struct("<HIHHHHhhBB")
FIELDS = ("time_ms", "target_deg", "target_b_deg", "a_deg", "b_deg", "pwm_a", "pwm_b", "flags")


def angle_packet(angle):
    value = (angle + 180) % 360 - 180
    packet = struct.pack("<HBh", COMMAND_HEADER, 3, round(value * SCALE))
    return packet + bytes([sum(packet) & 0xff])


def stop_packet():
    packet = struct.pack("<HBh", COMMAND_HEADER, 1, 0)
    return packet + bytes([sum(packet) & 0xff])


def read_frames(buffer):
    while len(buffer) >= STATUS.size:
        if not buffer.startswith(STATUS_HEADER):
            del buffer[0]
            continue
        checksum = sum(buffer[:STATUS.size - 1]) & 0xff
        if checksum != buffer[STATUS.size - 1]:
            del buffer[0]
            continue
        _, time_ms, target, target_b, a, b, pwm_a, pwm_b, flags, _ = STATUS.unpack_from(buffer)
        del buffer[:STATUS.size]
        yield time_ms, target / SCALE, target_b / SCALE, a / SCALE, b / SCALE, pwm_a, pwm_b, flags


def run(port, output):
    pending = bytearray()
    writer = csv.writer(output)
    writer.writerow(FIELDS)
    print("输入角度（°），如 30。持续发送该角度，STOP 停机。")
    print("ms  target_A  target_B  A  B  PWM_A  PWM_B  flags")
    last_display = -DISPLAY_MS
    packet = None
    next_send = 0.0
    while True:
        timeout = max(0, next_send - time.monotonic()) if packet else None
        ready, _, _ = select.select([port, sys.stdin], [], [], timeout)
        if sys.stdin in ready:
            line = sys.stdin.readline()
            if not line:
                return
            if line.strip().upper() == "STOP":
                packet = None
                os.write(port, stop_packet())
            elif line.strip():
                try:
                    packet = angle_packet(float(line))
                except (ValueError, OverflowError, struct.error):
                    print("请输入角度（°）或 STOP")
                else:
                    next_send = time.monotonic()

        now = time.monotonic()
        if packet and now >= next_send:
            os.write(port, packet)
            next_send = now + SEND_PERIOD

        if port in ready:
            data = os.read(port, 512)
            if not data:
                raise OSError("串口已断开")
            pending.extend(data)
            for row in read_frames(pending):
                writer.writerow(row)
                if row[0] < last_display or row[0] - last_display >= DISPLAY_MS:
                    last_display = row[0]
                    target_a = row[1] if row[7] & 4 else "--"
                    target_b = row[2] if row[7] & 16 else "--"
                    print(row[0], target_a, target_b, *row[3:])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("port", nargs="?", default=SETTINGS["HOST_PORT"])
    output_dir = ROOT / "output"
    filename = datetime.now().strftime("main_control_%Y%m%d_%H%M%S.csv")
    parser.add_argument("--output", type=Path, default=output_dir / filename)
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    print(f"记录文件 {args.output}")
    port = os.open(args.port, os.O_RDWR | os.O_NOCTTY)
    saved = termios.tcgetattr(port)
    try:
        tty.setraw(port)
        settings = termios.tcgetattr(port)
        settings[4] = settings[5] = getattr(termios, f"B{BAUD_RATE}")
        settings[2] &= ~(termios.CRTSCTS | termios.CSTOPB | termios.PARENB)
        termios.tcsetattr(port, termios.TCSANOW, settings)
        with args.output.open("x", newline="", buffering=1) as output:
            try:
                run(port, output)
            except KeyboardInterrupt:
                pass
            finally:
                os.write(port, stop_packet())
                termios.tcdrain(port)
    finally:
        termios.tcsetattr(port, termios.TCSANOW, saved)
        os.close(port)


if __name__ == "__main__":
    main()
