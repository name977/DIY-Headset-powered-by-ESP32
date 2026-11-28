# DIY PCVR Headset & Controllers - Complete Build Guide

A fully open-source, DIY 6-DoF VR headset and motion controller system compatible with SteamVR/OpenVR via HadesVR driver, built with ESP32-S3 and BNO085 IMU sensors.

## 🎯 Project Overview

This project creates a complete PCVR system including:

### HMD (Head-Mounted Display) - Tracking + Display
- **Tracking**: ESP32-S3 + BNO085 (SPI, 500Hz) + 6× IR LEDs + recenter button
- **Display Options** (choose one):
  - **Ultra**: Single 5.5" 1080p HDMI panel (~$50) - side-by-side rendering
  - **Budget**: Dual 5.5" 1080p HDMI panels (~$100) - native per-eye
  - **Value**: Harvested Quest 1 LCD + RTD2660 driver (~$100) - 1440×1600/eye

### Controllers (×2) - Quest 3-Inspired
- **Core**: ESP32-S3 + BNO085 (I2C, 200Hz) + thumbstick + Hall trigger + 4 buttons
- **Quest 3 Upgrades** (modular, add any):
  - **Haptics**: LRA + DRV2605L (TruTouch-like waveforms)
  - **Capacitive Touch**: MPR121 (thumbstick, trigger, grip, A/B, menu, system)
  - **Force Grip**: FSR402 (analog grip pressure)
  - **Extra Button**: Menu (≡) button
- **Power**: 500-1000mAh LiPo + TP4056 + slide switch
- **Tracking**: 3× IR LEDs for Lighthouse/optical

### PC Receiver Dongle
- ESP32-S3 DevKitC-1 (USB CDC)
- ESP-NOW wireless to controllers + HMD
- Status LED + pairing button

### SteamVR Driver
- C++ native OpenVR driver (HadesVR-compatible)
- Python bridge alternative for testing

---

## 📋 Hardware Requirements & Cost Tiers

### HMD - Display Options (Choose One)

| Tier | Display | Driver | Lenses | Per-Eye Res | Est. Cost |
|------|---------|--------|--------|-------------|-----------|
| **Ultra** | 5.5" 1080p HDMI (single) | None | Fresnel | 960×1080 | **$45-65** |
| **Budget** | 2× 5.5" 1080p HDMI | None | Fresnel | 1080×1080 | **$90-130** |
| **Value** | Quest 1 LCD (harvested) | RTD2660 ($15) | Aspheric | 1440×1600 | **$80-120** |

**Common HMD Parts (all tiers):**
| Component | Qty | Notes |
|-----------|-----|-------|
| ESP32-S3-DevKitC-1 (N16R8) | 1 | Main MCU, native USB CDC |
| BNO085 9-DoF IMU | 1 | SPI mode for 500Hz |
| 850nm IR LEDs (5mm, wide angle) | 6 | For optical tracking |
| MOSFET (IRLZ44N) | 1 | IR LED switching |
| Resistors (100Ω, 220Ω, 10kΩ) | Various | Current limiting, pull-ups |
| Tactile push button | 1 | Recenter button |
| Optional: ST7789 240×240 SPI LCD | 1 | Debug status display |
| Perfboard / Custom PCB | 1 | 7×9cm |
| 3D printed enclosure | 1 | PETG recommended |

### Controllers (Build 2×) - Quest 3 Upgrade Path

| Tier | Components | Est. Cost/Controller |
|------|------------|---------------------|
| **Standard** | ESP32-S3-MINI-1, BNO085, thumbstick, Hall trigger, 4×btn, 3×IR, battery | **~$40** |
| **+ Haptics** | + LRA (LRA0825) + DRV2605L | **+$5** |
| **+ Touch** | + MPR121 + capacitive pads | **+$2** |
| **+ Force Grip** | + FSR402 | **+$3** |
| **+ Menu Btn** | + 1× tactile + capacitive pad | **+$0.50** |
| **Full Quest 3** | All above | **~$52** |

**Standard Controller Parts (per controller):**
| Component | Qty | Notes |
|-----------|-----|-------|
| ESP32-S3-MINI-1-N8 | 1 | Compact form factor |
| BNO085 Breakout | 1 | I2C mode (PS0=3V3, PS1=GND) |
| Analog thumbstick (PS4 style) | 1 | 2-axis + click |
| Hall effect trigger (SS49E) | 1 | Or 10kΩ potentiometer |
| Tactile switches (6×6mm) | 4 | A, B, Grip, System |
| 850nm IR LEDs | 3 | Positional tracking |
| Resistors (150Ω, 4.7kΩ, 100kΩ) | Various | LEDs, I2C pull-ups, battery divider |
| TP4056 module (USB-C, w/ protection) | 1 | LiPo charging |
| 3.7V LiPo (500-1000mAh) | 1 | Fits in handle |
| Slide switch (SPDT) | 1 | Power on/off |
| Perfboard / Custom PCB | 1 | Ergonomic shape |
| 3D printed enclosure | 1 | PETG + TPU grip |

**Quest 3 Upgrade Parts (add to standard):**
| Component | Qty | Notes |
|-----------|-----|-------|
| LRA (LRA0825/C10-100) | 1 | Linear resonant actuator |
| DRV2605L breakout | 1 | I2C haptic driver |
| MPR121 breakout | 1 | 12-ch capacitive touch |
| FSR402 (short) | 1 | Analog grip force |
| Tactile switch (6×6mm) | 1 | Menu button (≡) |
| Capacitive pads | 6 | Copper pour on PCB |

### PC Receiver Dongle
| Component | Qty | Notes |
|-----------|-----|-------|
| ESP32-S3-DevKitC-1 | 1 | USB connected to PC |
| Optional: WS2812 RGB LED | 1 | Status indication |
| Optional: Tactile switch 3×3mm | 1 | Pairing button |
| Custom PCB / Perfboard | 1 | USB dongle form factor |
| 3D printed case | 1 | Optional protection |

---

## 💰 Complete System Cost Estimates

| Configuration | HMD | Controllers (2×) | Receiver | Total |
|---------------|-----|------------------|----------|-------|
| **Ultra + Standard** | $55 | $80 | $12 | **~$147** |
| **Ultra + Full Quest 3** | $55 | $104 | $12 | **~$171** |
| **Budget + Standard** | $110 | $80 | $12 | **~$202** |
| **Value + Full Quest 3** | $100 | $104 | $12 | **~$216** |

*vs Meta Quest 2: $299 | Quest 3: $499 — You get Lighthouse tracking (superior) + modular/upgradable + learning experience*

---

## 🔌 Wiring Diagrams

See `hardware/` directory for detailed schematics:
- `hmd_schematic.md` - HMD wiring (all display tiers)
- `controller_schematic.md` - Standard controller wiring
- `controller_schematic_quest3.md` - Quest 3 upgraded wiring
- `receiver_schematic.md` - PC dongle wiring
- `display_wiring_ultra.md` - Single HDMI panel wiring
- `display_wiring_budget.md` - Dual HDMI panel wiring
- `display_wiring_value.md` - Quest 1 LCD + RTD2660 wiring

---

## 📁 Project Structure

```
DIY_PCVR_Headset/
├── README.md                      # This file
├── hardware/
│   ├── hmd_schematic.md           # HMD wiring guide
│   ├── controller_schematic.md    # Standard controller wiring
│   ├── controller_schematic_quest3.md  # Quest 3 upgrade wiring
│   ├── receiver_schematic.md      # PC dongle wiring
│   ├── display_wiring_ultra.md    # Single HDMI panel
│   ├── display_wiring_budget.md   # Dual HDMI panels
│   ├── display_wiring_value.md    # Quest 1 LCD + RTD2660
│   ├── bom.md                     # Bill of materials (all tiers)
│   └── enclosure/                 # 3D print files (STL)
│       ├── hmd_ultra.stl
│       ├── hmd_budget.stl
│       ├── hmd_value.stl
│       ├── controller_standard/
│       ├── controller_quest3/
│       └── receiver_case.stl
├── firmware/
│   ├── hmd/
│   │   ├── hmd_firmware.ino       # Main HMD firmware (500Hz SPI)
│   │   ├── bno085_spi.cpp/.h      # BNO085 SPI driver
│   │   ├── ir_leds.cpp/.h         # IR LED control
│   │   ├── display.cpp/.h         # Optional ST7789 debug display
│   │   ├── usb_protocol.h         # USB packet definitions
│   │   ├── config.h               # Pin definitions
│   │   └── platformio.ini
│   ├── controller/
│   │   ├── controller_firmware.ino     # Main firmware
│   │   ├── bno085_i2c.cpp/.h      # BNO085 I2C driver
│   │   ├── inputs.cpp/.h          # Thumbstick, trigger, buttons
│   │   ├── battery.cpp/.h         # Battery monitoring
│   │   ├── wireless.cpp/.h        # ESP-NOW
│   │   ├── mpr121_touch.cpp/.h    # Capacitive touch (Quest 3)
│   │   ├── drv2605_haptics.cpp/.h # LRA haptics (Quest 3)
│   │   ├── fsr_grip.cpp/.h        # Force-sensitive grip (Quest 3)
│   │   ├── protocol.h             # Packet definitions (extended)
│   │   ├── config.h               # Pin definitions
│   │   └── platformio.ini         # Environments: standard, quest3
│   └── receiver/
│       ├── receiver_firmware.ino
│       ├── wireless.cpp/.h
│       ├── protocol.h
│       └── platformio.ini
├── pc_driver/
│   ├── hadesvr_bridge/            # C++ SteamVR driver
│   │   ├── CMakeLists.txt
│   │   ├── src/
│   │   │   ├── main.cpp
│   │   │   ├── hmd_device.cpp/.h
│   │   │   ├── controller_device.cpp/.h
│   │   │   ├── serial_transport.cpp/.h
│   │   │   ├── packet_parser.cpp/.h
│   │   │   └── openvr_driver.cpp/.h
│   │   └── driver.json.in         # SteamVR manifest
│   └── python_bridge/             # Python test bridge
│       ├── bridge.py
│       ├── requirements.txt
│       └── config.json
├── docs/
│   ├── build_tutorial.md          # Complete step-by-step assembly
│   ├── calibration.md             # IMU + touch + grip calibration
│   ├── steamvr_setup.md           # Driver install + configuration
│   ├── troubleshooting.md         # Common issues & fixes
│   ├── display_integration.md     # Panel setup per tier
│   └── quest3_controller_guide.md # Upgrade build guide
├── tools/
│   ├── calibration_tool.py        # IMU + touch + grip calibration
│   └── firmware_flasher.py        # Batch flash utility
└── LICENSE
```

---

## ⚡ Quick Start

### 1. Choose Your Display Tier
- **Ultra** ($50): Simplest, single HDMI panel, SBS rendering
- **Budget** ($100): Dual HDMI, native per-eye
- **Value** ($100): Best quality, requires Quest 1 harvest + RTD2660

### 2. Choose Controller Tier
- **Standard** ($40 each): Works great, wireless, Lighthouse tracked
- **Quest 3 Upgrade** (+$12 each): Add haptics, touch, force grip incrementally

### 3. Hardware Assembly
Follow `docs/build_tutorial.md` → `docs/display_integration.md` → `docs/quest3_controller_guide.md`

### 4. Firmware Flashing
```bash
# Install PlatformIO
pip install platformio

# Flash HMD (same for all display tiers)
cd firmware/hmd && pio run -t upload

# Flash Controllers - Standard
cd firmware/controller && pio run -e standard -t upload

# Flash Controllers - Quest 3 Upgrade
cd firmware/controller && pio run -e quest3 -t upload

# Flash Receiver
cd firmware/receiver && pio run -t upload
```

### 5. PC Driver
**Option A: Python Bridge (Testing)**
```bash
cd pc_driver/python_bridge
pip install -r requirements.txt
python bridge.py --standalone
```

**Option B: C++ SteamVR Driver (Production)**
```bash
cd pc_driver/hadesvr_bridge
mkdir build && cd build
cmake .. -DOPENVR_ROOT=/path/to/openvr
cmake --build . --config Release
# Install to SteamVR/drivers/diy_pcv/
```

### 6. SteamVR Setup
Follow `docs/steamvr_setup.md` - Room setup, controller binding, driver registration

---

## 🎮 Features

### Tracking
- **HMD**: 500Hz fused quaternion (BNO085 Game Rotation Vector, SPI)
- **Controllers**: 200Hz fused quaternion (BNO085 Game Rotation Vector, I2C)
- **Positional**: SteamVR Lighthouse 1.0/2.0 or DIY IR camera rig
- **Latency**: <1ms (HMD USB), <5ms (controllers ESP-NOW)

### Standard Controllers
- Analog thumbstick (2-axis + click)
- Hall-effect trigger (high-res analog)
- 4× tactile buttons (A, B, Grip, System)
- 3× IR LEDs (Lighthouse tracking)
- Battery monitoring (%, charging, voltage)
- 4-8 hour battery life

### Quest 3 Controller Upgrades (Modular)
| Feature | Hardware | SteamVR Integration |
|---------|----------|---------------------|
| **TruTouch Haptics** | LRA + DRV2605L | 123 built-in effects + custom waveforms |
| **Capacitive Touch** | MPR121 (12-ch) | Finger presence on stick/trigger/grip/A/B/menu/system |
| **Force Grip** | FSR402 | Analog grip pressure (0-1.0) |
| **Menu Button** | Tactile + touch | ≡ button with touch detection |

### Display Tiers
| Tier | Resolution/Eye | Refresh | FOV | Cost |
|------|----------------|---------|-----|------|
| Ultra | 960×1080 | 60-90Hz | ~90° | $45-65 |
| Budget | 1080×1080 | 60-90Hz | ~90° | $90-130 |
| Value | 1440×1600 | 72-90Hz | ~95° | $80-120 |

---

## 📖 Documentation

| Guide | Description |
|-------|-------------|
| [Build Tutorial](docs/build_tutorial.md) | Complete HMD + controller assembly |
| [Display Integration](docs/display_integration.md) | Panel wiring per tier |
| [Quest 3 Controller Guide](docs/quest3_controller_guide.md) | Upgrade build steps |
| [Calibration](docs/calibration.md) | IMU + touch + grip calibration |
| [SteamVR Setup](docs/steamvr_setup.md) | Driver install + binding |
| [Troubleshooting](docs/troubleshooting.md) | Issues & fixes |

---

## ⚠️ Important Notes

1. **Safety**: DIY prototype. Use at own risk. Ensure eye relief, IPD adjustment, take breaks.
2. **Display**: This repo provides tracking. Display requires separate panel + driver (see tiers above).
3. **Tracking**: Optical tracking needs external IR cameras (Lighthouse base stations or DIY rig).
4. **Latency**: Wireless adds ~5ms. For competitive, use USB tethered controllers.
5. **Quest 3 Features**: Modular — add haptics/touch/force-grip independently.

---

## 🤝 Contributing

PRs welcome! Priority areas:
- Custom PCB designs (KiCad) for all tiers
- 3D enclosure STL files (FreeCAD/Fusion sources)
- Linux/macOS driver support
- Haptic waveform library (Quest 3 presets)
- Display driver integration (RTD2660, LT9611, etc.)
- Quest 1 LCD harvest guide

---

## 📄 License

MIT License - See LICENSE file for details.

---

## 🙏 Credits

- [HadesVR](https://github.com/HadesVR) - OpenVR driver reference
- [BNO085 Arduino Library](https://github.com/ceo1/bno085) - IMU driver base
- [ESP-NOW](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/network/esp_now.html) - Wireless protocol
- [DRV2605L Library](https://github.com/adafruit/Adafruit_DRV2605) - Haptics driver
- [MPR121 Library](https://github.com/adafruit/Adafruit_MPR121) - Capacitive touch
- SteamVR/OpenVR community
- DIY VR community (r/DIYVR, Discord)

---

*Build the headset you want to use. 🛠️🎮*