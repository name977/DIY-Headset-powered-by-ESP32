#!/usr/bin/env python3
"""
DIY PCVR Firmware Flasher
Batch flash utility for HMD, Controllers, and Receiver
"""

import sys
import os
import subprocess
import argparse
import serial.tools.list_ports
from typing import List, Optional

class FirmwareFlasher:
    def __init__(self, project_root: str):
        self.project_root = project_root
        self.pio_cmd = "pio"

    def find_ports(self) -> List[str]:
        """Find all ESP32-S3 compatible serial ports"""
        ports = []
        for p in serial.tools.list_ports.comports():
            # ESP32-S3 typically uses CP210x, CH340, or native USB
            if any(x in p.description for x in ['CP210', 'CH340', 'ESP32', 'Silicon Labs', 'USB Serial']):
                ports.append(p.device)
        return ports

    def flash_hmd(self, port: str, environment: str = "esp32s3-devkitc-1") -> bool:
        """Flash HMD firmware"""
        firmware_dir = os.path.join(self.project_root, "firmware", "hmd")
        return self._flash(firmware_dir, port, environment, "HMD")

    def flash_controller(self, port: str, side: str, environment: str = "esp32s3-mini-1") -> bool:
        """Flash controller firmware (left or right)"""
        firmware_dir = os.path.join(self.project_root, "firmware", "controller")
        env_name = "left" if side.lower() == "left" else "right"
        return self._flash(firmware_dir, port, env_name, f"Controller ({side})")

    def flash_receiver(self, port: str, environment: str = "esp32s3-devkitc-1") -> bool:
        """Flash receiver dongle firmware"""
        firmware_dir = os.path.join(self.project_root, "firmware", "receiver")
        return self._flash(firmware_dir, port, environment, "Receiver")

    def _flash(self, firmware_dir: str, port: str, environment: str, name: str) -> bool:
        """Run platformio flash command"""
        print(f"\n{'='*50}")
        print(f"Flashing {name} on {port} (env: {environment})")
        print(f"{'='*50}")

        # Check if firmware directory exists
        if not os.path.exists(firmware_dir):
            print(f"ERROR: Firmware directory not found: {firmware_dir}")
            return False

        # Check platformio.ini exists
        pio_ini = os.path.join(firmware_dir, "platformio.ini")
        if not os.path.exists(pio_ini):
            print(f"ERROR: platformio.ini not found in {firmware_dir}")
            return False

        # Build command
        cmd = [
            self.pio_cmd, "run",
            "-d", firmware_dir,
            "-e", environment,
            "-t", "upload",
            "--upload-port", port
        ]

        print(f"Command: {' '.join(cmd)}")
        print(f"Working dir: {firmware_dir}")

        try:
            result = subprocess.run(cmd, cwd=firmware_dir, capture_output=False, text=True)
            if result.returncode == 0:
                print(f"\n✓ {name} flashed successfully!")
                return True
            else:
                print(f"\n✗ {name} flash FAILED (exit code: {result.returncode})")
                return False
        except FileNotFoundError:
            print("ERROR: PlatformIO not found. Install with: pip install platformio")
            return False
        except Exception as e:
            print(f"ERROR: {e}")
            return False

    def flash_all(self, ports: dict) -> dict:
        """Flash multiple devices at once"""
        results = {}

        if "hmd" in ports:
            results["hmd"] = self.flash_hmd(ports["hmd"])

        if "controller_left" in ports:
            results["controller_left"] = self.flash_controller(ports["controller_left"], "left")

        if "controller_right" in ports:
            results["controller_right"] = self.flash_controller(ports["controller_right"], "right")

        if "receiver" in ports:
            results["receiver"] = self.flash_receiver(ports["receiver"])

        return results

    def monitor(self, port: str, baud: int = 115200):
        """Open serial monitor"""
        cmd = [self.pio_cmd, "device", "monitor", "-p", port, "-b", str(baud)]
        subprocess.run(cmd)


def auto_detect_ports() -> dict:
    """Auto-detect ports for each device type"""
    ports = serial.tools.list_ports.comports()
    detected = {}

    for p in ports:
        desc = p.description.upper()
        device = p.device

        # Try to identify device by description
        if 'CP210' in desc or 'CH340' in desc or 'ESP32' in desc or 'SILICON LABS' in desc:
            # Could add more sophisticated detection here
            # For now, just list all found
            print(f"Found: {device} - {p.description}")

    return detected


def main():
    parser = argparse.ArgumentParser(description='DIY PCVR Firmware Flasher')
    parser.add_argument('--project-root', '-r', default='.',
                        help='Project root directory (default: current dir)')
    parser.add_argument('--port', '-p', help='Serial port for single device')
    parser.add_argument('--device', '-d', choices=['hmd', 'controller_left', 'controller_right', 'receiver'],
                        help='Device type to flash')
    parser.add_argument('--environment', '-e', help='PlatformIO environment name')
    parser.add_argument('--all', action='store_true', help='Flash all detected devices')
    parser.add_argument('--list-ports', '-l', action='store_true', help='List available ports')
    parser.add_argument('--monitor', '-m', action='store_true', help='Open serial monitor after flash')

    args = parser.parse_args()

    flasher = FirmwareFlasher(os.path.abspath(args.project_root))

    if args.list_ports:
        ports = flasher.find_ports()
        print("Available ESP32-S3 ports:")
        for p in ports:
            print(f"  {p}")
        return 0

    if args.all:
        print("Auto-detecting ports...")
        # For --all, we'd need a way to identify which port is which
        # This is a simplified version - user should specify ports manually
        print("ERROR: --all requires manual port mapping. Use individual commands.")
        return 1

    if not args.port or not args.device:
        parser.print_help()
        print("\nExamples:")
        print("  Flash HMD:        python firmware_flasher.py -p COM3 -d hmd")
        print("  Flash Left Ctrl:  python firmware_flasher.py -p COM4 -d controller_left")
        print("  Flash Right Ctrl: python firmware_flasher.py -p COM5 -d controller_right")
        print("  Flash Receiver:   python firmware_flasher.py -p COM6 -d receiver")
        return 1

    success = False
    if args.device == "hmd":
        success = flasher.flash_hmd(args.port, args.environment or "esp32s3-devkitc-1")
    elif args.device == "controller_left":
        success = flasher.flash_controller(args.port, "left", args.environment or "left")
    elif args.device == "controller_right":
        success = flasher.flash_controller(args.port, "right", args.environment or "right")
    elif args.device == "receiver":
        success = flasher.flash_receiver(args.port, args.environment or "esp32s3-devkitc-1")

    if success and args.monitor:
        flasher.monitor(args.port)

    return 0 if success else 1


if __name__ == '__main__':
    sys.exit(main())