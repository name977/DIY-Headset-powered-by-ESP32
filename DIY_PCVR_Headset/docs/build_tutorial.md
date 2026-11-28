# DIY PCVR Headset & Controllers - Complete Build Tutorial

A step-by-step guide to building your own 6-DoF PCVR system compatible with SteamVR.

## 📋 Table of Contents

1. [Overview](#overview)
2. [Parts Shopping List](#parts-shopping-list)
3. [Tools Required](#tools-required)
4. [HMD Assembly](#hmd-assembly)
5. [Controller Assembly (×2)](#controller-assembly-×2)
6. [Receiver Dongle Assembly](#receiver-dongle-assembly)
7. [Firmware Flashing](#firmware-flashing)
8. [PC Driver Installation](#pc-driver-installation)
9. [SteamVR Configuration](#steamvr-configuration)
10. [Calibration](#calibration)
11. [Testing & Troubleshooting](#testing--troubleshooting)

---

## 🎯 Overview

This project creates a complete PCVR system:
- **HMD**: ESP32-S3 + BNO085 IMU (SPI, 500Hz) + 6 IR LEDs + Recenter button
- **Controllers (2x)**: ESP32-S3 + BNO085 IMU (I2C, 200Hz) + Thumbstick + Trigger + 4 Buttons + 3 IR LEDs + Battery
- **Receiver**: ESP32-S3 USB dongle for ESP-NOW wireless
- **Software**: SteamVR driver (HadesVR compatible) + Python bridge alternative

**Estimated Cost**: $150-250 (vs $400+ for commercial)
**Build Time**: 8-16 hours
**Difficulty**: Intermediate (soldering, 3D printing, firmware flashing)

---

## 🛒 Parts Shopping List

### HMD Parts
| Qty | Part | Est. Cost | Notes |
|-----|------|-----------|-------|
| 1 | ESP32-S3-DevKitC-1 (N16R8) | $12 | 16MB flash, 8MB PSRAM |
| 1 | BNO085 Breakout (SPI) | $15 | Adafruit/CEOS or generic |
| 6 | 850nm IR LED 5mm (TSAL6400) | $3 | Wide angle 50°, Vishay |
| 1 | IRLZ44N MOSFET (TO-220) | $1 | Logic level gate |
| 3 | 100Ω 1/4W Resistor | $0.10 | LED current limiting |
| 1 | 220Ω 1/4W Resistor | $0.05 | MOSFET gate |
| 1 | Tactile Switch 6x6mm | $0.20 | Recenter button |
| 1 | ST7789 240x240 SPI LCD | $8 | Optional status display |
| 1 | Perfboard / Custom PCB | $5 | 7x9cm or custom |
| 1 | 3D Print Filament (PETG) | $3 | ~50g |

**HMD Subtotal**: ~$47

### Controller Parts (×2)
| Qty | Part | Est. Cost (each) | Notes |
|-----|------|------------------|-------|
| 1 | ESP32-S3-MINI-1-N8 | $7 | Compact, or DevKitC-1 |
| 1 | BNO085 Breakout | $15 | I2C mode |
| 1 | Analog Thumbstick (PS4 style) | $3 | 2-axis + click |
| 1 | Hall Effect Sensor (SS49E) | $2 | Trigger, or 10k pot |
| 4 | Tactile Switch 6x6mm | $0.80 | A, B, Grip, System |
| 3 | 850nm IR LED 5mm | $1.50 | Tracking |
| 3 | 150Ω 1/4W Resistor | $0.10 | LED current limit |
| 2 | 4.7kΩ 1/4W Resistor | $0.05 | I2C pull-ups |
| 2 | 100kΩ 1/4W Resistor | $0.05 | Battery divider |
| 1 | TP4056 Module (w/ protection) | $1 | USB-C preferred |
| 1 | 3.7V LiPo 500-1000mAh | $5 | Fit in handle |
| 1 | Slide Switch SPDT | $0.50 | Power |
| 1 | Perfboard / Custom PCB | $5 | Custom shape |
| 1 | 3D Print Filament (PETG) | $5 | ~80g per controller |

**Controller Subtotal (×2)**: ~$85

### Receiver Dongle
| Qty | Part | Est. Cost | Notes |
|-----|------|-----------|-------|
| 1 | ESP32-S3-DevKitC-1 | $12 | Or bare MINI-1 + USB-C |
| 1 | Dual Color LED 0603 | $0.20 | Status |
| 1 | 220Ω 0603 Resistor | $0.05 | LED |
| 1 | Tactile Switch 3x3mm | $0.10 | Pairing |
| 1 | Custom PCB / Perfboard | $3 | USB dongle size |
| 1 | 3D Print Case | $2 | Optional |

**Receiver Subtotal**: ~$17

### **Total Estimated Cost: ~$150-180**

### Recommended Suppliers
- **US**: DigiKey, Mouser, Adafruit, Amazon
- **EU**: Mouser EU, TME, Reichelt, AZ-Delivery
- **Asia**: LCSC, Seeed Studio, AliExpress (for ESP32 boards)
- **PCBs**: JLCPCB, PCBWay (5-10 boards for $5-10)

---

## 🔧 Tools Required

### Essential
- Soldering iron (temperature controlled, 300-350°C)
- Solder (lead-free 0.6-0.8mm)
- Flux pen (no-clean)
- Wire cutters / strippers
- Tweezers
- Multimeter
- Helping hands / PCB vise

### Recommended
- Hot air station (for SMD components)
- Solder wick / desoldering pump
- Magnifying glass / microscope
- 3D Printer (for enclosures)
- Oscilloscope / Logic analyzer (debugging)
- USB logic analyzer (Saleae clone ~$10)

### Software
- **PlatformIO** (VS Code extension) - Firmware development
- **Python 3.8+** - Bridge script, calibration tool
- **SteamVR** - Target platform
- **OpenVR SDK** - Driver compilation (optional)
- **CMake + Visual Studio / GCC** - C++ driver build

---

## 🏗️ HMD Assembly

### Step 1: Prepare Components

1. **Verify ESP32-S3**: Check it's DevKitC-1 with N16R8 (16MB flash)
2. **Check BNO085**: Confirm PS0=GND, PS1=GND for SPI mode (or solder jumpers)
3. **Test IR LEDs**: Use phone camera to verify 850nm emission (purple glow)

### Step 2: Breadboard Prototype (Recommended First)

Wire on breadboard before soldering:
```
ESP32-S3          BNO085
GPIO18 (SCK)  ─── SCK
GPIO20 (MOSI) ── SDI
GPIO19 (MISO) ── SDO
GPIO17 (CS)   ── CS
GPIO16 (INT)  ── INT
GPIO15 (RST)  ── RST
3V3           ── VCC
GND           ── GND

ESP32-S3          IR LED MOSFET
GPIO14 ────────── Gate (via 220Ω)
5V (VBUS) ──────── Drain (LED anodes)
GND ────────────── Source

5V ───┬─── 100Ω ─── LED1A ── LED1B ── GND
      ├── 100Ω ─── LED2A ── LED2B ── GND
      └── 100Ω ─── LED3A ── LED3B ── GND

GPIO13 ──── Button ──── GND (INPUT_PULLUP)
```

### Step 3: Test Breadboard

1. Connect ESP32-S3 via USB
2. Flash HMD firmware (see [Firmware Flashing](#firmware-flashing))
3. Open serial monitor at 115200 baud
4. Verify output: `HMD,seq,timestamp,qw,qx,qy,qz,buttons`
5. Move headset - quaternions should change smoothly
6. Press button - `BTN` packet should appear

### Step 4: Perfboard/PCB Soldering

**Perfboard Layout Tips:**
- Place BNO085 in center, flat
- ESP32-S3 at edge for USB access
- IR LEDs around perimeter (front-left, front-right, top)
- Keep SPI traces short and matched length
- Wide traces for 5V IR LED current path

**Soldering Order:**
1. Headers/sockets for ESP32-S3 and BNO085 (removable)
2. MOSFET and resistors
3. IR LEDs (check polarity! Long leg = anode)
4. Button
5. Display (if using)
6. Wires for power/ground

### Step 5: 3D Printed Enclosure

Print files in `hardware/enclosure/`:
- `hmd_main.stl` - Main housing (PETG, 0.2mm layer, 3 perimeters, 20% infill)
- `hmd_faceplate.stl` - Front cover with lens cutouts
- `hmd_led_covers.stl` - IR LED diffusers (optional, clear PETG)

**Assembly:**
1. Insert PCB into main housing
2. Route USB cable through strain relief
3. Snap on faceplate
4. Verify button accessible
5. Check IR LEDs visible through windows

---

## 🎮 Controller Assembly (Build 2x)

### Step 1: Left vs Right Differences

| Feature | Left Controller | Right Controller |
|---------|-----------------|------------------|
| Device ID | 0x02 | 0x03 |
| Config Define | `CONTROLLER_SIDE_LEFT` | `CONTROLLER_SIDE_RIGHT` |
| Thumbstick Orientation | Standard | May need X/Y swap |
| Grip Button | Left side | Right side |

### Step 2: Breadboard Prototype (One Controller First)

```
ESP32-S3          BNO085 (I2C)
GPIO20 (SDA) ──── SDA (4.7kΩ pull-up to 3V3)
GPIO19 (SCL) ──── SCL (4.7kΩ pull-up to 3V3)
GPIO18 (INT) ──── INT
GPIO17 (RST) ──── RST
3V3 ──────────── VCC
GND ──────────── GND
PS0=3V3, PS1=GND for I2C mode!

ESP32-S3          Thumbstick
GPIO16 (ADC1_CH5) ── X-out
GPIO15 (ADC1_CH4) ── Y-out
GPIO13 ──────────── Click (SW)
3V3 ────────────── VCC
GND ────────────── GND

ESP32-S3          Trigger (Hall SS49E)
GPIO14 (ADC1_CH6) ── Signal
3V3 ────────────── VCC
GND ────────────── GND

ESP32-S3          Buttons (all INPUT_PULLUP)
GPIO12 ──── Button A
GPIO11 ──── Button B
GPIO10 ──── Grip
GPIO9  ──── System

ESP32-S3          IR LEDs
GPIO8 ──── 150Ω ──── LED1 (Front) ──── GND
GPIO7 ──── 150Ω ──── LED2 (Side) ───── GND
GPIO6 ──── 150Ω ──── LED3 (Back) ───── GND

ESP32-S3          Battery
GPIO4 (ADC1_CH3) ── Voltage Divider (100k/100k) ── Battery+
                                                   │
                                                   100k
                                                   │
                                                  GND

TP4056:
USB 5V ──── IN+
GND ─────── IN-
BAT+ ────── Battery+
BAT- ────── Battery-
OUT+ ────── 3V3 Rail (to ESP32 3V3 pin)
OUT- ────── GND

Slide Switch: Battery+ ─── Switch ─── TP4056 BAT+
```

### Step 3: Test Breadboard

1. Flash controller firmware (left version first)
2. Open serial monitor
3. Verify: IMU data at 200Hz, thumbstick center ~0,0, trigger 0-65535
4. Test buttons - should show in `BTN` packets
5. Check battery voltage reading
6. Test ESP-NOW pairing with receiver

### Step 4: Perfboard/PCB Soldering

**Controller PCB Considerations:**
- Shape: Ergonomic handle + top section
- Battery in handle, PCB in top
- Buttons at thumb/finger positions
- IR LEDs visible from front/side/back
- Antenna area clear (corner of ESP32-S3-MINI)

**Soldering Order:**
1. ESP32-S3 socket/headers
2. BNO085 socket + I2C pull-up resistors (CRITICAL!)
3. Thumbstick (verify pinout!)
4. Hall effect trigger or potentiometer
5. 4x tactile buttons
6. 3x IR LEDs + resistors
7. Battery connector + voltage divider
8. TP4056 module
9. Slide switch
10. Status LED

### Step 5: 3D Printed Enclosure

Print (2 sets - Left and Right):
- `controller_main_left.stl` / `controller_main_right.stl`
- `controller_cover_left.stl` / `controller_cover_right.stl`
- `controller_button_caps.stl` (4x per controller)
- `controller_battery_door.stl`

**Materials**: PETG recommended (heat resistant, durable)
**Settings**: 0.2mm layer, 3 perimeters, 25% infill, supports for overhangs

**Assembly:**
1. Insert PCB into main shell
2. Snap in button caps
3. Connect battery, close battery door
4. Attach cover (screws or snap-fit)
5. Verify all buttons click properly
6. Check IR LEDs visible through windows

---

## 📡 Receiver Dongle Assembly

### Option A: DevKitC-1 (Easiest - No Soldering)

1. Plug ESP32-S3-DevKitC-1 into PC
2. Optional: Wire external LED to GPIO2 + GND
3. Optional: Wire external button to GPIO3 + GND
4. Flash receiver firmware
5. Done!

### Option B: Custom USB Dongle PCB

**PCB Design**: USB-A plug form factor (~60x20mm)
- ESP32-S3-MINI-1 at center
- USB-C connector at PC edge
- PCB antenna at opposite edge (keep clear!)
- Status LED visible through case
- Pairing button accessible

**Soldering (SMD - requires hot air or fine tip):**
1. ESP32-S3-MINI-1 module (reflow recommended)
2. USB-C connector
3. 0603 LED + resistor
4. 0603 button pull-up resistor
5. 3x3mm tactile switch
6. U.FL connector (optional external antenna)

**Case**: 3D print `receiver_case.stl` - slides over PCB

---

## 💾 Firmware Flashing

### Prerequisites

```bash
# Install PlatformIO
pip install platformio

# Or via VS Code: Install "PlatformIO IDE" extension
```

### Flash HMD

```bash
cd firmware/hmd

# Configure platformio.ini for your board
# Default: esp32s3-devkitc-1

# Flash
pio run -t upload

# Monitor serial output
pio device monitor -b 115200
```

### Flash Controllers (Build 2x)

```bash
cd firmware/controller

# Flash LEFT controller
pio run -e left -t upload

# Flash RIGHT controller
pio run -e right -t upload

# Monitor
pio device monitor -b 115200
```

**Note**: If using same board for both, change `CONTROLLER_SIDE_LEFT/RIGHT` in `config.h` and reflash.

### Flash Receiver

```bash
cd firmware/receiver
pio run -t upload
pio device monitor -b 115200
```

### Verify All Devices

1. **HMD**: Should stream `HMD,seq,ts,qw,qx,qy,qz,btn` at ~500Hz
2. **Controllers**: Should show IMU + inputs, LED slow blink (unpaired)
3. **Receiver**: Should show "Waiting for controllers", LED slow blink

---

## 💻 PC Driver Installation

### Option 1: Python Bridge (Easiest, No Compilation)

```bash
cd pc_driver/python_bridge

# Install dependencies
pip install -r requirements.txt

# Run bridge (auto-detects port)
python bridge.py

# Or specify port
python bridge.py --port COM3

# Standalone mode (no SteamVR)
python bridge.py --standalone
```

**Requirements.txt**:
```
pyserial>=3.5
openvr>=1.0.0  # Optional, for SteamVR mode
```

### Option 2: C++ Driver (Native SteamVR Driver)

**Prerequisites:**
- Windows: Visual Studio 2019+ or Build Tools
- Linux: GCC 9+, CMake 3.16+
- OpenVR SDK (download from Valve GitHub)

**Build:**
```bash
cd pc_driver/hadesvr_bridge

# Windows
mkdir build && cd build
cmake .. -G "Visual Studio 16 2019" -A x64 -DOPENVR_ROOT="C:/openvr"
cmake --build . --config Release

# Linux
mkdir build && cd build
cmake .. -DOPENVR_ROOT=/path/to/openvr
make -j4
```

**Install:**
```bash
# Windows (run as Admin)
cmake --install . --prefix "C:/Program Files (x86)/Steam/steamapps/common/SteamVR/drivers"

# Linux
cmake --install . --prefix ~/.steam/steam/steamapps/common/SteamVR/drivers
```

**Driver Structure After Install:**
```
SteamVR/drivers/diy_pcv/
├── driver.json
├── bin/
│   └── win64/
│       └── diy_pcv_driver.dll
└── resources/
    └── settings/
        └── default.vrsettings
```

### Verify Driver Load

1. Start SteamVR
2. Check Settings → Developer → Driver Manager
3. Should see "DIY PCVR Driver" listed
4. Check SteamVR log: `C:\Program Files (x86)\Steam\logs\vr_runtime_log.txt`

---

## 🎮 SteamVR Configuration

### 1. Room Setup

Since this uses optical tracking (IR cameras), you need:
- **SteamVR Lighthouse Base Stations** (1.0 or 2.0) OR
- **DIY IR Camera Rig** (PS3 Eye cameras + IR filters + OpenCV)

For Lighthouse:
1. Run SteamVR Room Setup
2. Choose "Standing Only" or "Room Scale"
3. Place base stations at opposite corners, angled down 30-45°

### 2. Device Pairing

1. Plug in Receiver dongle
2. Turn on both controllers (slide switch)
3. Hold pairing button on receiver (3s) → LED fast blink
4. Hold pairing button on each controller (3s) → LED fast blink
5. Wait for solid LED on all devices

### 3. Controller Binding

In SteamVR:
1. Settings → Controller → Manage Controller Bindings
2. Select "DIY PCVR Controller" profile
3. Or create custom binding:
   - Trigger → Trigger
   - Grip → Grip
   - Thumbstick → Touchpad/Joystick
   - A/B → A/B buttons
   - System → System

### 4. HMD Configuration

The HMD provides **rotation only** (3-DoF). For 6-DoF:
- Position comes from IR camera tracking (Lighthouse or DIY)
- In SteamVR, this appears as "Generic HMD" + "DIY Controllers"
- You may need to set IPD manually in SteamVR settings

---

## 🎯 Calibration

### IMU Calibration (Critical for Low Drift)

Run on each device after assembly:

```bash
# Using calibration tool
cd tools
python calibration_tool.py --port COM3 --device hmd

# Or manually via serial commands
# Send: CMD_CALIBRATE_START with param 0x07 (all sensors)
# Rotate device slowly in all orientations for 30s
# Send: CMD_CALIBRATE_STOP
```

**Calibration Procedure:**
1. Place device on flat surface, don't touch
2. Start calibration
3. Slowly rotate through all orientations (figure-8 pattern)
4. Cover all axes: roll, pitch, yaw
5. Stop calibration, save to NVS

### Thumbstick Calibration (Controllers)

```bash
python calibration_tool.py --port COM4 --device controller --calibrate-thumbstick
```

1. Center thumbstick, don't touch
2. Press any button to capture center
3. Move to extremes (full circles)
4. Press button to capture range

### Trigger Calibration

```bash
python calibration_tool.py --port COM4 --device controller --calibrate-trigger
```

1. Rest trigger, press button
2. Fully press trigger, press button

### Battery Calibration

Measure actual voltage with multimeter, compare to ADC reading:
```bash
python calibration_tool.py --port COM4 --device controller --calibrate-battery --actual-voltage 4.15
```

---

## 🧪 Testing & Troubleshooting

### Quick Tests

**Test 1: HMD Rotation**
```bash
# Python bridge standalone mode
python bridge.py --standalone --port COM3
# Move HMD - should see quaternion changes
```

**Test 2: Controller Inputs**
```bash
python bridge.py --standalone --port COM4
# Move thumbstick, press trigger, buttons
```

**Test 3: Wireless Link**
```bash
# Receiver + 1 controller
# Receiver LED: solid = paired
# Controller LED: solid = paired
# Data rate: 200Hz per controller
```

**Test 4: SteamVR**
1. Start SteamVR
2. Devices should appear in status window
3. Controllers should track in VR view
4. HMD rotation should work (position = 0,0,0 without Lighthouse)

### Common Issues

| Symptom | Cause | Fix |
|---------|-------|-----|
| No serial data | Wrong baud/port | Check 115200, correct COM port |
| IMU all zeros | BNO085 not initialized | Check SPI/I2C wiring, PS0/PS1 strapping |
| Quaternion jumps | IMU not calibrated | Run calibration routine |
| High drift | Magnetometer interference | Use GAME_ROTATION_VECTOR (no mag) |
| Controller won't pair | Wrong ESPNOW channel | Match channel (default 1) |
| Packet loss | Antenna blocked | Reposition receiver, check PCB antenna |
| SteamVR doesn't see driver | Driver not installed | Check driver.json in SteamVR/drivers/diy_pcv/ |
| HMD position stuck at 0 | No Lighthouse | Position requires optical tracking |
| Battery reads wrong | Divider ratio wrong | Check 100k/100k resistors, measure with DMM |

### Debug Commands

**Serial Monitor Commands (send via Arduino Serial Monitor):**
```
# Binary packets - use Python bridge instead

# For CSV debug, set DEBUG_SERIAL=1 in config.h
```

**Enable Debug Output:**
```cpp
// In config.h
#define DEBUG_SERIAL 1
#define DEBUG_PACKETS 1
#define DEBUG_TIMING 1
```

### Performance Tuning

**HMD (500Hz target):**
- SPI at 3MHz (can try 6MHz)
- Disable unused BNO085 reports
- Binary protocol (not CSV)

**Controllers (200Hz target):**
- I2C at 400kHz (pull-ups critical!)
- ESP-NOW send every 5ms
- Reduce serial debug output

**Receiver:**
- Process packets immediately
- Forward to PC without delay
- USB CDC at 115200 (or higher if supported)

---

## 📚 Next Steps & Improvements

### Firmware Enhancements
- [ ] Haptic feedback (PWM to ERM/LRA motor)
- [ ] Battery charging status LED
- [ ] OTA firmware updates
- [ ] Sleep/wake optimization

### Hardware Upgrades
- [ ] Custom PCBs (KiCad files)
- [ ] MIPI DSI display for HMD (real VR view)
- [ ] Lighthouse receiver on HMD (6-DoF without cameras)
- [ ] Capacitive touch on thumbstick
- [ ] Force-sensitive grip

### Software Features
- [ ] OpenVR input profiles (JSON)
- [ ] Chaperone boundary setup
- [ ] Firmware config via SteamVR dashboard
- [ ] Multi-device pairing management

### Documentation
- [ ] Video build guide
- [ ] 3D print files (STL/STEP)
- [ ] KiCad PCB projects
- [ ] Bill of Materials (CSV for distributors)

---

## 🆘 Getting Help

- **GitHub Issues**: Bug reports, feature requests
- **Discord**: Real-time chat with builders
- **Wiki**: Extended documentation
- **Email**: For private questions

---

## 📄 License

MIT License - See LICENSE file.

**Disclaimer**: This is a DIY prototype. Use at your own risk. Ensure proper eye relief, IPD adjustment, and take regular breaks. Not a medical device.

---

*Happy Building! 🛠️🎮*