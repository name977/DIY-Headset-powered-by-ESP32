#!/usr/bin/env python3
"""
DIY PCVR Calibration Tool
Interactive calibration for HMD and Controllers
"""

import sys
import time
import json
import argparse
import serial
import serial.tools.list_ports
import struct
import threading
from dataclasses import dataclass, asdict
from typing import Optional, List, Dict, Any
from enum import IntEnum

# Packet types (match firmware)
class PacketType(IntEnum):
    HMD_IMU = 0x01
    HMD_BUTTON = 0x02
    HMD_STATUS = 0x03
    CMD_RECENTER = 0x01
    CMD_SET_IR_BRIGHTNESS = 0x02
    CMD_GET_STATUS = 0x03
    CMD_CALIBRATE_START = 0x04
    CMD_CALIBRATE_STOP = 0x05
    CMD_FACTORY_RESET = 0x06
    CMD_GET_VERSION = 0x07

SYNC_BYTE = 0xAA

@dataclass
class CalibrationData:
    device: str = ""
    firmware_version: str = ""
    calibration_date: str = ""
    temperature_c: float = 0.0
    accelerometer: Dict = None
    gyroscope: Dict = None
    magnetometer: Dict = None
    thumbstick: Dict = None
    trigger: Dict = None
    battery: Dict = None

    def __post_init__(self):
        if self.accelerometer is None:
            self.accelerometer = {}
        if self.gyroscope is None:
            self.gyroscope = {}
        if self.magnetometer is None:
            self.magnetometer = {}
        if self.thumbstick is None:
            self.thumbstick = {}
        if self.trigger is None:
            self.trigger = {}
        if self.battery is None:
            self.battery = {}

class CalibrationTool:
    def __init__(self, port: str, baud: int = 115200):
        self.port = port
        self.baud = baud
        self.serial: Optional[serial.Serial] = None
        self.running = False
        self.read_thread: Optional[threading.Thread] = None
        self.latest_quat = None
        self.latest_buttons = 0
        self.sequence = 0
        self.data_lock = threading.Lock()
        self.cal_data = CalibrationData()

    def connect(self) -> bool:
        try:
            self.serial = serial.Serial(
                port=self.port,
                baudrate=self.baud,
                timeout=0.1,
                write_timeout=0.1
            )
            time.sleep(0.5)
            self.serial.reset_input_buffer()
            self.running = True
            self.read_thread = threading.Thread(target=self._read_loop, daemon=True)
            self.read_thread.start()
            print(f"Connected to {self.port} @ {self.baud} baud")
            return True
        except Exception as e:
            print(f"Connection failed: {e}")
            return False

    def disconnect(self):
        self.running = False
        if self.read_thread:
            self.read_thread.join(timeout=1.0)
        if self.serial and self.serial.is_open:
            self.serial.close()

    def _read_loop(self):
        buffer = bytearray()
        while self.running and self.serial and self.serial.is_open:
            try:
                data = self.serial.read(512)
                if data:
                    buffer.extend(data)
                    self._process_buffer(buffer)
            except Exception as e:
                print(f"Read error: {e}")
                time.sleep(0.01)

    def _process_buffer(self, buffer: bytearray):
        while len(buffer) >= 2:
            try:
                sync_idx = buffer.index(SYNC_BYTE)
            except ValueError:
                buffer.clear()
                return

            if sync_idx > 0:
                buffer[:] = buffer[sync_idx:]

            if len(buffer) < 2:
                return

            pkt_type = buffer[1]
            expected_len = self._get_expected_length(pkt_type)

            if expected_len == 0:
                buffer.pop(0)
                continue

            if len(buffer) < expected_len:
                return

            packet = bytes(buffer[:expected_len])
            if self._verify_checksum(packet):
                self._handle_packet(packet)
            else:
                print(f"Checksum error: type=0x{pkt_type:02X}")

            del buffer[:expected_len]

    def _get_expected_length(self, pkt_type: int) -> int:
        lengths = {
            PacketType.HMD_IMU: 26,
            PacketType.HMD_BUTTON: 8,
            PacketType.HMD_STATUS: 16,
        }
        return lengths.get(pkt_type, 0)

    def _verify_checksum(self, data: bytes) -> bool:
        if len(data) < 2:
            return False
        checksum = 0
        for b in data[1:-1]:
            checksum ^= b
        return checksum == data[-1]

    def _handle_packet(self, data: bytes):
        pkt_type = data[1]
        with self.data_lock:
            if pkt_type == PacketType.HMD_IMU:
                fmt = '<H I f f f f B B'
                vals = struct.unpack(fmt, data[2:])
                self.latest_quat = (vals[2], vals[3], vals[4], vals[5])  # qw, qx, qy, qz
                self.latest_buttons = vals[6]
            elif pkt_type == PacketType.HMD_STATUS:
                fmt = '<H I B B B B I H B B'
                vals = struct.unpack(fmt, data[2:])
                self.cal_data.firmware_version = f"{vals[3]}.{vals[4]}.{vals[5]}"

    def send_command(self, cmd: int, param1: int = 0, param2: int = 0) -> bool:
        if not self.serial or not self.serial.is_open:
            return False

        # Build command packet: [SYNC][TYPE][SEQ][CMD][PARAM1][PARAM2][CHECKSUM]
        pkt = bytearray([SYNC_BYTE, PacketType.CMD_RECENTER])  # Using CMD type
        # Actually, commands use PKT_TYPE_COMMAND = 0xF0
        pkt = bytearray([SYNC_BYTE, 0xF0, self.sequence & 0xFF, cmd, param1, param2])
        self.sequence = (self.sequence + 1) & 0xFF

        # Checksum
        checksum = 0
        for b in pkt[1:]:
            checksum ^= b
        pkt.append(checksum)

        try:
            self.serial.write(pkt)
            self.serial.flush()
            return True
        except Exception as e:
            print(f"Send failed: {e}")
            return False

    def wait_for_quaternion(self, timeout: float = 5.0) -> Optional[tuple]:
        start = time.time()
        while time.time() - start < timeout:
            with self.data_lock:
                if self.latest_quat is not None:
                    q = self.latest_quat
                    self.latest_quat = None
                    return q
            time.sleep(0.01)
        return None

    # ========================================================================
    # Calibration Procedures
    # ========================================================================

    def calibrate_accelerometer_6pos(self) -> bool:
        print("\n=== Accelerometer 6-Position Calibration ===")
        print("Place device in each position and press ENTER when stable.")
        print("Hold perfectly still for 3 seconds during capture.\n")

        positions = [
            ("Face UP", "Place device flat, face up"),
            ("Face DOWN", "Place device flat, face down"),
            ("Left SIDE", "Place on left side"),
            ("Right SIDE", "Place on right side"),
            ("TOP (strap down)", "Place on top, strap down"),
            ("BOTTOM (strap up)", "Place on bottom, strap up"),
        ]

        offsets = []
        scales = []

        for name, instruction in positions:
            print(f"\nPosition: {name}")
            print(f"  {instruction}")
            input("  Press ENTER when ready...")

            print("  Capturing... (hold still)")
            samples = []
            for i in range(100):
                q = self.wait_for_quaternion(0.1)
                if q:
                    samples.append(q)
                time.sleep(0.02)

            if len(samples) < 50:
                print(f"  WARNING: Only {len(samples)} samples captured")
                continue

            # Average quaternion (simplified - real calibration needs accel data)
            avg_w = sum(s[0] for s in samples) / len(samples)
            avg_x = sum(s[1] for s in samples) / len(samples)
            avg_y = sum(s[2] for s in samples) / len(samples)
            avg_z = sum(s[3] for s in samples) / len(samples)

            print(f"  Captured {len(samples)} samples")
            print(f"  Avg quat: [{avg_w:.4f}, {avg_x:.4f}, {avg_y:.4f}, {avg_z:.4f}]")

        print("\nAccelerometer calibration complete!")
        print("Note: Full calibration requires raw accel data from BNO085.")
        print("This tool captures quaternion reference positions.")
        return True

    def calibrate_gyroscope_bias(self) -> bool:
        print("\n=== Gyroscope Bias Calibration ===")
        print("Place device PERFECTLY STILL on a stable surface.")
        print("Do NOT touch or move during calibration.\n")

        input("Press ENTER to start 10-second capture...")

        print("Capturing gyro bias... (10 seconds)")
        samples = []
        start = time.time()
        while time.time() - start < 10:
            q = self.wait_for_quaternion(0.1)
            if q:
                samples.append(q)
            time.sleep(0.01)

        if len(samples) < 100:
            print(f"WARNING: Only {len(samples)} samples")
            return False

        # Calculate variance (proxy for bias stability)
        var_w = sum((s[0] - samples[0][0])**2 for s in samples) / len(samples)
        var_x = sum((s[1] - samples[0][1])**2 for s in samples) / len(samples)
        var_y = sum((s[2] - samples[0][2])**2 for s in samples) / len(samples)
        var_z = sum((s[3] - samples[0][3])**2 for s in samples) / len(samples)

        print(f"Samples: {len(samples)}")
        print(f"Variance: W={var_w:.6f}, X={var_x:.6f}, Y={var_y:.6f}, Z={var_z:.6f}")

        self.cal_data.gyroscope = {
            "bias_x": float(samples[0][1]),
            "bias_y": float(samples[0][2]),
            "bias_z": float(samples[0][3]),
            "variance_w": float(var_w),
            "variance_x": float(var_x),
            "variance_y": float(var_y),
            "variance_z": float(var_z),
        }
        return True

    def calibrate_thumbstick(self) -> bool:
        print("\n=== Thumbstick Calibration ===")
        print("This requires controller firmware with thumbstick calibration commands.")
        print("Not implemented in this tool version - use controller firmware menu.")
        return False

    def calibrate_trigger(self) -> bool:
        print("\n=== Trigger Calibration ===")
        print("This requires controller firmware with trigger calibration commands.")
        return False

    def save_calibration(self, filename: str) -> bool:
        import datetime
        self.cal_data.device = "hmd"
        self.cal_data.calibration_date = datetime.datetime.utcnow().isoformat() + "Z"
        self.cal_data.temperature_c = 22.0  # TODO: read from sensor

        try:
            with open(filename, 'w') as f:
                json.dump(asdict(self.cal_data), f, indent=2)
            print(f"Calibration saved to {filename}")
            return True
        except Exception as e:
            print(f"Save failed: {e}")
            return False

    def load_calibration(self, filename: str) -> bool:
        try:
            with open(filename, 'r') as f:
                data = json.load(f)
            self.cal_data = CalibrationData(**data)
            print(f"Calibration loaded from {filename}")
            return True
        except Exception as e:
            print(f"Load failed: {e}")
            return False

    def send_calibration_to_device(self) -> bool:
        print("Sending calibration to device...")
        # This would send the calibration data via vendor-specific commands
        # Not implemented - requires firmware support
        return False


def find_port() -> Optional[str]:
    ports = serial.tools.list_ports.comports()
    for p in ports:
        if 'CP210' in p.description or 'CH340' in p.description or 'ESP32' in p.description.upper():
            return p.device
        if 'USB' in p.description or 'ACM' in p.device:
            return p.device
    return None


def main():
    parser = argparse.ArgumentParser(description='DIY PCVR Calibration Tool')
    parser.add_argument('--port', '-p', help='Serial port (auto-detect if not specified)')
    parser.add_argument('--baud', '-b', type=int, default=115200, help='Baud rate')
    parser.add_argument('--device', '-d', choices=['hmd', 'controller'], default='hmd',
                        help='Device type')
    parser.add_argument('--calibrate-accel', action='store_true', help='Calibrate accelerometer (6-position)')
    parser.add_argument('--calibrate-gyro', action='store_true', help='Calibrate gyroscope bias')
    parser.add_argument('--calibrate-thumbstick', action='store_true', help='Calibrate thumbstick (controller)')
    parser.add_argument('--calibrate-trigger', action='store_true', help='Calibrate trigger (controller)')
    parser.add_argument('--calibrate-all', action='store_true', help='Run all calibrations')
    parser.add_argument('--save', action='store_true', help='Save calibration to file')
    parser.add_argument('--load', action='store_true', help='Load calibration from file')
    parser.add_argument('--export', help='Export calibration to JSON file')
    parser.add_argument('--import-file', help='Import calibration from JSON file')
    parser.add_argument('--send-to-device', action='store_true', help='Send calibration to device')
    parser.add_argument('--list-ports', '-l', action='store_true', help='List available ports')

    args = parser.parse_args()

    if args.list_ports:
        ports = serial.tools.list_ports.comports()
        print("Available serial ports:")
        for p in ports:
            print(f"  {p.device}: {p.description}")
        return 0

    port = args.port
    if not port:
        port = find_port()
        if not port:
            print("No serial port found. Use --port to specify.")
            return 1
        print(f"Auto-detected port: {port}")

    tool = CalibrationTool(port, args.baud)
    if not tool.connect():
        return 1

    try:
        if args.import_file:
            tool.load_calibration(args.import_file)

        if args.calibrate_all or args.calibrate_accel:
            tool.calibrate_accelerometer_6pos()

        if args.calibrate_all or args.calibrate_gyro:
            tool.calibrate_gyroscope_bias()

        if args.calibrate_thumbstick:
            tool.calibrate_thumbstick()

        if args.calibrate_trigger:
            tool.calibrate_trigger()

        if args.export:
            tool.save_calibration(args.export)

        if args.send_to_device:
            tool.send_calibration_to_device()

    finally:
        tool.disconnect()

    return 0


if __name__ == '__main__':
    sys.exit(main())