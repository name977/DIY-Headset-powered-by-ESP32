# PC Receiver Dongle Hardware Schematic & Wiring Guide

## Overview
The receiver dongle connects to the PC via USB and communicates with the controllers via ESP-NOW protocol. It bridges wireless controller packets to the PC driver over USB CDC (Serial).

## Pinout Diagram - ESP32-S3-DevKitC-1 (Receiver)

```
                    ESP32-S3-DevKitC-1 (Receiver)
                   ┌─────────────────────┐
         3V3 ─────│●                   ●│───── GND
           EN ────│                     │───── GND
        GPIO0 ────│                     │───── TX0 (USB CDC - to PC)
        GPIO1 ────│                     │───── RX0 (USB CDC - from PC)
        GPIO2 ────│                     │───── GPIO20 (Status LED)
        GPIO3 ────│                     │───── GPIO19 (Pairing Button)
        GPIO4 ────│                     │───── GPIO18 (Optional: Ext Antenna Ctrl)
        GPIO5 ────│                     │───── GPIO17 (NC)
        GPIO6 ────│                     │───── GPIO16 (NC)
        GPIO7 ────│                     │───── GPIO15 (NC)
        GPIO8 ────│                     │───── GPIO14 (NC)
        GPIO9 ────│                     │───── GPIO13 (NC)
       GPIO10 ───│                     │───── GPIO12 (NC)
       GPIO11 ───│                     │───── GPIO11 (NC)
       GPIO12 ───│                     │───── GPIO10 (NC)
       GPIO13 ───│                     │───── GPIO9  (NC)
                   └─────────────────────┘
```

## Minimal Connections Required

| Function | ESP32-S3 Pin | Notes |
|----------|--------------|-------|
| USB Data+ | GPIO20 (D+) | Native USB PHY |
| USB Data- | GPIO19 (D-) | Native USB PHY |
| Status LED | GPIO2 | Onboard LED or external |
| Pairing Button | GPIO3 | Boot button or external |
| External Antenna (Opt) | GPIO4 | Antenna diversity control |

## Status LED

```
GPIO2 ──────────────┬────────────── 220Ω ────────┬────── LED Anode
                    │                             │
                    │                        ┌────┴────┐
                    │                        │  LED    │
                    │                        │ (Green) │
                    │                        └────┬────┘
                    │                             │
                   GND                          GND
```

**LED Patterns**:
- **Solid Green**: Connected to PC, no controllers paired
- **Blinking Green (1Hz)**: Waiting for controller pairing
- **Solid Blue**: Controllers connected, streaming data
- **Blinking Red**: Error / No PC connection
- **Fast Blink Blue**: Firmware update mode

## Pairing Button

```
GPIO3 ──────────────┬────────────── 10kΩ Pull-up (internal) ── 3V3
                    │
             ┌──────┴──────┐
             │  Tactile    │
             │  Switch     │
             └──────┬──────┘
                    │
                   GND
```

- Hold 3 seconds to enter pairing mode
- Short press: Toggle LED brightness
- Used during initial controller binding

## Optional: External Antenna Control

For improved range with external antenna:
```
GPIO4 ──────────────┬────────────── 10kΩ ────────┬────── RF Switch Control
                    │                             │
                    │                        ┌────┴────┐
                    │                        │  RF     │
                    │                        │ Switch  │
                    │                        │(SKY13373)│
                    │                        └────┬────┘
                   GND                          GND
```

## Power Supply

- Powered entirely from PC USB port (5V, 500mA)
- ESP32-S3 onboard LDO regulates to 3.3V
- Current draw: ~80mA (ESP-NOW active)
- No external power components needed

## PCB Design - Receiver Dongle

### Form Factor
- USB-A or USB-C plug form factor
- PCB size: ~60mm x 20mm x 8mm (including USB connector)
- Fits in standard USB port without blocking adjacent ports

### Layer Stack (2-layer sufficient)
1. Top: Components + Signals + Antenna
2. Bottom: Ground Plane

### Antenna Considerations
- Use ESP32-S3 module with PCB antenna at edge
- Keep USB connector metal shell away from antenna
- No ground pour under antenna region
- If using external antenna: U.FL connector at PCB edge

### Component Placement
```
┌─────────────────────────────────────┐
│  USB Connector (PC edge)            │
├─────────────────────────────────────┤
│  ESP32-S3 Module                    │
│  ┌─────────────────────────────┐    │
│  │  ██████████████████████████  │    │
│  │  █  PCB Antenna Region    █  │    │  ← Keep clear!
│  │  ██████████████████████████  │    │
│  └─────────────────────────────┘    │
├─────────────────────────────────────┤
│  Status LED (visible through case)  │
│  Pairing Button (accessible)        │
└─────────────────────────────────────┘
```

## Bill of Materials - Receiver Dongle

| Qty | Part | Designator | Notes |
|-----|------|------------|-------|
| 1 | ESP32-S3-DevKitC-1 (N16R8) | U1 | Or bare ESP32-S3-MINI-1 + USB-C |
| 1 | USB-C Connector (SMT) | J1 | If using bare module |
| 1 | Green/Blue Dual LED 0603 | D1 | Status indicator |
| 1 | 220Ω 0603 Resistor | R1 | LED current limit |
| 1 | Tactile Switch 3x3mm | SW1 | Pairing button |
| 1 | 10kΩ 0603 Resistor | R2 | Button pull-up (optional) |
| 1 | Custom PCB | - | USB dongle form factor |
| 1 | 3D Printed Case | - | Optional, protects PCB |

## Assembly Instructions

### Using DevKitC-1 (Easiest - No PCB)
1. Plug DevKitC-1 into PC USB port
2. Connect external LED to GPIO2 + GND (optional)
3. Connect external button to GPIO3 + GND (optional)
4. Flash receiver firmware
5. Done!

### Custom PCB (Production)
1. Order PCB from gerber files
2. Solder ESP32-S3-MINI-1 module (reflow recommended)
3. Solder USB-C connector
4. Solder 0603 passives (LED resistor, button pull-up)
4. Solder LED and button
5. Flash firmware via UART (GPIO0=LOW, EN=LOW, release EN, release GPIO0)
6. Test USB enumeration
7. Install in 3D printed case

## Firmware Flashing (Custom PCB)

### Enter Bootloader Mode
```
1. Hold BOOT button (GPIO0 to GND)
2. Press and release EN (Reset)
3. Release BOOT button
4. Flash via esptool.py or PlatformIO
```

### PlatformIO Command
```bash
cd firmware/receiver
pio run -t upload
```

## Testing Checklist

- [ ] Device enumerates as USB CDC (COM port on Windows, /dev/ttyUSBx on Linux)
- [ ] Status LED shows "Solid Green" on PC connection
- [ ] Pairing button enters pairing mode (blinking green)
- [ ] Controllers pair successfully (LED turns solid blue)
- [ ] Data packets received at 200Hz+ per controller
- [ ] No packet loss during movement
- [ ] Range test: >5m line of sight
- [ ] Latency test: <10ms controller-to-PC

## Next Steps

1. Flash firmware from `firmware/receiver/`
2. Pair controllers (see `docs/build_tutorial.md`)
3. Install PC driver from `pc_driver/`
4. Configure SteamVR (see `docs/steamvr_setup.md`)