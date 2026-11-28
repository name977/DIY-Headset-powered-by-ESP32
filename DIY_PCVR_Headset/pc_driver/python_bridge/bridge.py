#!/usr/bin/env python3
"""
DIY PCVR Python Bridge
Alternative to C++ driver - uses OpenVR Python bindings or direct SteamVR IPC
For testing and development without compiling C++
"""

import sys
import os
import time
import serial
import serial.tools.list_ports
import struct
import threading
import argparse
from dataclasses import dataclass
from typing import Optional, Callable, List
from enum import IntEnum

# Try to import openvr
try:
    import openvr
    OPENVR_AVAILABLE = True
except ImportError:
    OPENVR_AVAILABLE = False
    print("Warning: openvr not available. Install with: pip install openvr")


# ============================================================================
# Packet Definitions (match firmware)
# ============================================================================

class PacketType(IntEnum):
    HMD_IMU = 0x01
    HMD_BUTTON = 0x02
    HMD_STATUS = 0x03
    CTRL_IMU = 0x10
    CTRL_INPUT = 0x11
    CTRL_BATTERY = 0x12
    CTRL_STATUS = 0x13


@dataclass
class HMDData:
    sequence: int
    timestamp_us: int
    qw: float
    qx: float
    qy: float
    qz: float
    buttons: int


@dataclass
class ControllerData:
    controller_id: int  # 0x02=L, 0x03=R
    sequence: int
    timestamp_us: int
    qw: float = 1.0
    qx: float = 0.0
    qy: float = 0.0
    qz: float = 0.0
    imu_accuracy: int = 0
    thumbstick_x: int = 0
    thumbstick_y: int = 0
    trigger: int = 0
    buttons: int = 0
    battery_mv: int = 0
    battery_percent: int = 0
    charging: bool = False
    rssi: int = 0
    fw_version: str = "0.0.0"
    packet_rate: int = 0


# ============================================================================
# Serial Transport
# ============================================================================

class SerialTransport:
    def __init__(self, port: str, baud: int = 115200):
        self.port = port
        self.baud = baud
        self.serial: Optional[serial.Serial] = None
        self.running = False
        self.read_thread: Optional[threading.Thread] = None
        self.packet_callback: Optional[Callable[[bytes], None]] = None
        self.buffer = bytearray()
        self.sync_byte = 0xAA

    def open(self) -> bool:
        try:
            self.serial = serial.Serial(
                port=self.port,
                baudrate=self.baud,
                timeout=0.01,  # Non-blocking
                write_timeout=0.1
            )
            time.sleep(0.1)  # Let port settle
            self.serial.reset_input_buffer()
            return True
        except Exception as e:
            print(f"Failed to open {self.port}: {e}")
            return False

    def close(self):
        self.running = False
        if self.read_thread:
            self.read_thread.join(timeout=1.0)
        if self.serial and self.serial.is_open:
            self.serial.close()

    def start_reading(self, callback: Callable[[bytes], None]):
        self.packet_callback = callback
        self.running = True
        self.read_thread = threading.Thread(target=self._read_loop, daemon=True)
        self.read_thread.start()

    def _read_loop(self):
        while self.running and self.serial and self.serial.is_open:
            try:
                data = self.serial.read(512)
                if data:
                    self.buffer.extend(data)
                    self._process_buffer()
            except Exception as e:
                print(f"Read error: {e}")
                time.sleep(0.01)

    def _process_buffer(self):
        while len(self.buffer) >= 2:
            # Find sync byte
            try:
                sync_idx = self.buffer.index(self.sync_byte)
            except ValueError:
                self.buffer.clear()
                return

            if sync_idx > 0:
                self.buffer = self.buffer[sync_idx:]

            if len(self.buffer) < 2:
                return

            pkt_type = self.buffer[1]
            expected_len = self._get_expected_length(pkt_type)

            if expected_len == 0:
                # Unknown type, skip sync byte
                self.buffer = self.buffer[1:]
                continue

            if len(self.buffer) < expected_len:
                return

            # Verify checksum
            packet = self.buffer[:expected_len]
            if self._verify_checksum(packet):
                if self.packet_callback:
                    self.packet_callback(bytes(packet))
            else:
                print(f"Checksum error: type=0x{pkt_type:02X}")

            self.buffer = self.buffer[expected_len:]

    def _get_expected_length(self, pkt_type: int) -> int:
        lengths = {
            PacketType.HMD_IMU: 26,
            PacketType.HMD_BUTTON: 8,
            PacketType.HMD_STATUS: 16,
            PacketType.CTRL_IMU: 28,
            PacketType.CTRL_INPUT: 16,
            PacketType.CTRL_BATTERY: 12,
            PacketType.CTRL_STATUS: 16,
        }
        return lengths.get(pkt_type, 0)

    def _verify_checksum(self, data: bytes) -> bool:
        if len(data) < 2:
            return False
        checksum = 0
        for b in data[1:-1]:  # Skip sync byte
            checksum ^= b
        return checksum == data[-1]

    def send(self, data: bytes) -> bool:
        if self.serial and self.serial.is_open:
            try:
                self.serial.write(data)
                return True
            except Exception as e:
                print(f"Write error: {e}")
        return False


# ============================================================================
# Packet Parser
# ============================================================================

class PacketParser:
    def __init__(self):
        self.hmd_callback: Optional[Callable[[HMDData], None]] = None
        self.controller_callback: Optional[Callable[[ControllerData], None]] = None
        self.status_callback: Optional[Callable[[str], None]] = None

        self.latest_hmd: Optional[HMDData] = None
        self.controllers = {0x02: ControllerData(controller_id=0x02),
                           0x03: ControllerData(controller_id=0x03)}

    def parse(self, data: bytes):
        if len(data) < 2 or data[0] != 0xAA:
            return

        pkt_type = data[1]

        try:
            if pkt_type == PacketType.HMD_IMU:
                self._parse_hmd_imu(data)
            elif pkt_type == PacketType.HMD_STATUS:
                self._parse_hmd_status(data)
            elif pkt_type == PacketType.CTRL_IMU:
                self._parse_ctrl_imu(data)
            elif pkt_type == PacketType.CTRL_INPUT:
                self._parse_ctrl_input(data)
            elif pkt_type == PacketType.CTRL_BATTERY:
                self._parse_ctrl_battery(data)
            elif pkt_type == PacketType.CTRL_STATUS:
                self._parse_ctrl_status(data)
        except Exception as e:
            print(f"Parse error: {e}")

    def _parse_hmd_imu(self, data: bytes):
        # struct: sync, type, seq(u16), ts(u32), qw,qx,qy,qz(f4), btn(u8), chk(u8)
        fmt = '<H I f f f f B B'
        vals = struct.unpack(fmt, data[2:])
        hmd = HMDData(
            sequence=vals[0],
            timestamp_us=vals[1],
            qw=vals[2], qx=vals[3], qy=vals[4], qz=vals[5],
            buttons=vals[6]
        )
        self.latest_hmd = hmd
        if self.hmd_callback:
            self.hmd_callback(hmd)

    def _parse_hmd_status(self, data: bytes):
        fmt = '<H I B B B B I H B B'
        vals = struct.unpack(fmt, data[2:])
        if self.status_callback:
            self.status_callback(f"HMD: FW v{vals[3]}.{vals[4]}.{vals[5]}, Rate: {vals[7]}Hz, IMU: {'OK' if vals[8]==0 else 'ERR'}")

    def _parse_ctrl_imu(self, data: bytes):
        fmt = '<B B I f f f f B b B'
        vals = struct.unpack(fmt, data[2:])
        ctrl_id = vals[0]
        if ctrl_id in self.controllers:
            ctrl = self.controllers[ctrl_id]
            ctrl.sequence = vals[1]
            ctrl.timestamp_us = vals[2]
            ctrl.qw, ctrl.qx, ctrl.qy, ctrl.qz = vals[3], vals[4], vals[5], vals[6]
            ctrl.imu_accuracy = vals[7]
            ctrl.rssi = vals[8]
            if self.controller_callback:
                self.controller_callback(ctrl)

    def _parse_ctrl_input(self, data: bytes):
        fmt = '<B B I h h H B b B'
        vals = struct.unpack(fmt, data[2:])
        ctrl_id = vals[0]
        if ctrl_id in self.controllers:
            ctrl = self.controllers[ctrl_id]
            ctrl.sequence = vals[1]
            ctrl.timestamp_us = vals[2]
            ctrl.thumbstick_x = vals[3]
            ctrl.thumbstick_y = vals[4]
            ctrl.trigger = vals[5]
            ctrl.buttons = vals[6]
            ctrl.rssi = vals[7]
            if self.controller_callback:
                self.controller_callback(ctrl)

    def _parse_ctrl_battery(self, data: bytes):
        fmt = '<B B I H B B b B'
        vals = struct.unpack(fmt, data[2:])
        ctrl_id = vals[0]
        if ctrl_id in self.controllers:
            ctrl = self.controllers[ctrl_id]
            ctrl.sequence = vals[1]
            ctrl.timestamp_us = vals[2]
            ctrl.battery_mv = vals[3]
            ctrl.battery_percent = vals[4]
            ctrl.charging = bool(vals[5])
            ctrl.rssi = vals[6]

    def _parse_ctrl_status(self, data: bytes):
        fmt = '<B B I B B B I H B b B'
        vals = struct.unpack(fmt, data[2:])
        ctrl_id = vals[0]
        if ctrl_id in self.controllers:
            ctrl = self.controllers[ctrl_id]
            ctrl.sequence = vals[1]
            ctrl.timestamp_us = vals[2]
            ctrl.fw_version = f"{vals[3]}.{vals[4]}.{vals[5]}"
            ctrl.packet_rate = vals[7]
            ctrl.rssi = vals[9]
            if self.status_callback:
                self.status_callback(f"Controller {('L' if ctrl_id==0x02 else 'R')}: FW v{ctrl.fw_version}, Rate: {ctrl.packet_rate}Hz, RSSI: {ctrl.rssi}dBm")


# ============================================================================
# OpenVR Integration
# ============================================================================

class OpenVRBridge:
    def __init__(self):
        self.vr_system = None
        self.vr_compositor = None
        self.initialized = False
        self.hmd_index = openvr.k_unTrackedDeviceIndexInvalid
        self.left_index = openvr.k_unTrackedDeviceIndexInvalid
        self.right_index = openvr.k_unTrackedDeviceIndexInvalid

    def init(self) -> bool:
        if not OPENVR_AVAILABLE:
            print("OpenVR not available")
            return False

        try:
            err = openvr.EVRInitError()
            self.vr_system = openvr.init(err, openvr.VRApplication_Other)
            if err != openvr.VRInitError_None:
                print(f"OpenVR init failed: {err}")
                return False

            self.vr_compositor = openvr.VRCompositor()
            self.initialized = True
            print("OpenVR initialized successfully")
            return True
        except Exception as e:
            print(f"OpenVR init exception: {e}")
            return False

    def shutdown(self):
        if self.initialized:
            openvr.shutdown()
            self.initialized = False

    def update_hmd(self, hmd: HMDData):
        if not self.initialized:
            return

        # Convert to OpenVR pose
        pose = openvr.TrackedDevicePose_t()
        pose.poseTimeOffset = -0.01  # Estimated latency

        # Quaternion
        q = openvr.HmdQuaternion_t(hmd.qw, hmd.qx, hmd.qy, hmd.qz)
        pose.qWorldFromDriverRotation = q
        pose.qDriverFromHeadRotation = openvr.HmdQuaternion_t(1, 0, 0, 0)

        # Position (0,0,0 - optical tracking provides position)
        pose.vecPosition = openvr.HmdVector3_t(0, 0, 0)

        pose.eTrackingResult = openvr.TrackingResult_Running_OK
        pose.bPoseIsValid = True
        pose.bDeviceIsConnected = True

        # This is a simplified version - real driver needs ITrackedDeviceServerDriver
        print(f"HMD Pose: q={hmd.qw:.3f},{hmd.qx:.3f},{hmd.qy:.3f},{hmd.qz:.3f}")

    def update_controller(self, ctrl: ControllerData, is_left: bool):
        if not self.initialized:
            return

        pose = openvr.TrackedDevicePose_t()
        pose.poseTimeOffset = -0.01

        q = openvr.HmdQuaternion_t(ctrl.qw, ctrl.qx, ctrl.qy, ctrl.qz)
        pose.qWorldFromDriverRotation = q
        pose.qDriverFromHeadRotation = openvr.HmdQuaternion_t(1, 0, 0, 0)
        pose.vecPosition = openvr.HmdVector3_t(0, 0, 0)

        pose.eTrackingResult = openvr.TrackingResult_Running_OK
        pose.bPoseIsValid = True
        pose.bDeviceIsConnected = True

        print(f"{'L' if is_left else 'R'} Controller: q={ctrl.qw:.3f},{ctrl.qx:.3f},{ctrl.qy:.3f},{ctrl.qz:.3f} "
              f"TS=({ctrl.thumbstick_x},{ctrl.thumbstick_y}) Trig={ctrl.trigger} Btn=0x{ctrl.buttons:X}")


# ============================================================================
# Main Application
# ============================================================================

def find_ports() -> List[str]:
    ports = serial.tools.list_ports.comports()
    return [p.device for p in ports]


def auto_find_port() -> Optional[str]:
    ports = serial.tools.list_ports.comports()
    for p in ports:
        # ESP32-S3 typically shows as Silicon Labs or Espressif
        if 'CP210' in p.description or 'CH340' in p.description or 'ESP32' in p.description.upper():
            return p.device
        # Generic USB Serial
        if 'USB' in p.description or 'ACM' in p.device:
            return p.device
    return None


def run_bridge(port: str, standalone: bool = False):
    print(f"=== DIY PCVR Python Bridge ===")
    print(f"Port: {port}")
    print(f"Mode: {'Standalone' if standalone else 'OpenVR'}")

    # Open serial
    transport = SerialTransport(port)
    if not transport.open():
        return 1

    # Parser
    parser = PacketParser()

    # OpenVR bridge
    vr_bridge = None
    if not standalone and OPENVR_AVAILABLE:
        vr_bridge = OpenVRBridge()
        if not vr_bridge.init():
            print("Failed to initialize OpenVR, running in standalone mode")
            standalone = True

    # Callbacks
    def on_hmd(hmd: HMDData):
        if vr_bridge:
            vr_bridge.update_hmd(hmd)
        else:
            print(f"\rHMD: q=[{hmd.qw:.3f}, {hmd.qx:.3f}, {hmd.qy:.3f}, {hmd.qz:.3f}] "
                  f"seq={hmd.sequence} btn=0x{hmd.buttons:02X}", end='', flush=True)

    def on_ctrl(ctrl: ControllerData):
        is_left = (ctrl.controller_id == 0x02)
        if vr_bridge:
            vr_bridge.update_controller(ctrl, is_left)
        else:
            side = 'L' if is_left else 'R'
            print(f"\n[{side}] q=[{ctrl.qw:.3f},{ctrl.qx:.3f},{ctrl.qy:.3f},{ctrl.qz:.3f}] "
                  f"TS=({ctrl.thumbstick_x},{ctrl.thumbstick_y}) Trig={ctrl.trigger} "
                  f"Btn=0x{ctrl.buttons:02X} Bat={ctrl.battery_percent}% RSSI={ctrl.rssi}dBm")

    def on_status(msg: str):
        print(f"\n[STATUS] {msg}")

    parser.hmd_callback = on_hmd
    parser.controller_callback = on_ctrl
    parser.status_callback = on_status

    # Start reading
    transport.start_reading(parser.parse)

    print("\nRunning... Press Ctrl+C to exit")
    try:
        while True:
            time.sleep(0.1)
    except KeyboardInterrupt:
        print("\nShutting down...")
    finally:
        transport.close()
        if vr_bridge:
            vr_bridge.shutdown()

    return 0


def main():
    parser = argparse.ArgumentParser(description='DIY PCVR Python Bridge')
    parser.add_argument('--port', '-p', help='Serial port (auto-detect if not specified)')
    parser.add_argument('--standalone', '-s', action='store_true', help='Run without OpenVR')
    parser.add_argument('--list-ports', '-l', action='store_true', help='List available ports and exit')
    parser.add_argument('--baud', '-b', type=int, default=115200, help='Baud rate')

    args = parser.parse_args()

    if args.list_ports:
        ports = find_ports()
        print("Available serial ports:")
        for p in ports:
            print(f"  {p}")
        return 0

    port = args.port
    if not port:
        port = auto_find_port()
        if not port:
            print("No serial port found. Use --port to specify.")
            print("Available ports:")
            for p in find_ports():
                print(f"  {p}")
            return 1
        print(f"Auto-detected port: {port}")

    return run_bridge(port, args.standalone)


if __name__ == '__main__':
    sys.exit(main())