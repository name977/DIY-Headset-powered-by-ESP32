# SteamVR Setup Guide

Complete guide to integrating your DIY PCVR system with SteamVR.

## 🎯 Overview

This project implements a **HadesVR-compatible** SteamVR driver. The driver presents:
- **1 HMD** (Rotation-only, 3-DoF) - Position from optical tracking
- **2 Controllers** (6-DoF capable) - Rotation from IMU, position from optical tracking

## 📋 Prerequisites

- Windows 10/11 (64-bit) or Linux (Ubuntu 20.04+, Arch, etc.)
- SteamVR installed and working
- OpenVR SDK (for C++ driver compilation)
- Python 3.8+ (for Python bridge)
- Hardware assembled and firmware flashed

---

## 🪟 Windows Setup

### Option 1: Python Bridge (Recommended for Testing)

**No compilation required!**

```bash
# 1. Install Python dependencies
cd pc_driver/python_bridge
pip install -r requirements.txt

# 2. Run bridge (auto-detects serial port)
python bridge.py

# 3. Start SteamVR
# Devices should appear in SteamVR status window
```

**requirements.txt:**
```
pyserial>=3.5
openvr>=1.0.0
```

### Option 2: C++ Native Driver (Production)

**Requires compilation but runs as true SteamVR driver.**

#### 1. Install Build Tools
- **Visual Studio 2019/2022 Community** (select "Desktop development with C++")
- **CMake 3.16+** (from cmake.org or `winget install cmake`)
- **Git** (for OpenVR SDK)

#### 2. Get OpenVR SDK
```bash
# Clone Valve's OpenVR repository
git clone https://github.com/ValveSoftware/openvr.git
# Note the path, e.g., C:\openvr
```

#### 3. Build Driver
```bash
cd pc_driver/hadesvr_bridge
mkdir build && cd build

# Configure (adjust OPENVR_ROOT path)
cmake .. -G "Visual Studio 17 2022" -A x64 -DOPENVR_ROOT="C:/openvr"

# Build
cmake --build . --config Release

# Install to SteamVR drivers folder (Run as Administrator!)
cmake --install . --prefix "C:/Program Files (x86)/Steam/steamapps/common/SteamVR/drivers"
```

#### 4. Verify Installation
After install, you should have:
```
C:/Program Files (x86)/Steam/steamapps/common/SteamVR/drivers/diy_pcv/
├── driver.json
├── bin/win64/
│   └── diy_pcv_driver.dll
└── resources/settings/
    └── default.vrsettings
```

---

## 🐧 Linux Setup

### Python Bridge
```bash
cd pc_driver/python_bridge
pip3 install -r requirements.txt
python3 bridge.py
```

### C++ Driver
```bash
# Install dependencies
# Ubuntu/Debian:
sudo apt install build-essential cmake libudev-dev

# Arch:
sudo pacman -S base-devel cmake

# Get OpenVR SDK
git clone https://github.com/ValveSoftware/openvr.git

# Build
cd pc_driver/hadesvr_bridge
mkdir build && cd build
cmake .. -DOPENVR_ROOT=/path/to/openvr
make -j$(nproc)

# Install
mkdir -p ~/.steam/steam/steamapps/common/SteamVR/drivers/diy_pcv/bin/linux64
cp diy_pcv_driver.so ~/.steam/steam/steamapps/common/SteamVR/drivers/diy_pcv/bin/linux64/
cp ../driver.json ~/.steam/steam/steamapps/common/SteamVR/drivers/diy_pcv/
cp -r ../resources ~/.steam/steam/steamapps/common/SteamVR/drivers/diy_pcv/
```

---

## 🔧 SteamVR Configuration

### 1. Enable Developer Mode
1. Open SteamVR
2. Settings → Developer
3. Check "Enable Developer Mode"

### 2. Verify Driver Loading
1. Settings → Developer → **Driver Manager**
2. Should see "DIY PCVR Driver" in the list
3. Status should be "Running"

If not visible:
- Check SteamVR log: `C:\Program Files (x86)\Steam\logs\vr_runtime_log.txt`
- Search for "diy_pcv" or "DIY PCVR"
- Common error: "Wrong driver interface version" - rebuild with matching OpenVR SDK

### 3. Room Setup (Optical Tracking Required)

**This system provides rotation only. Position requires external tracking.**

#### Option A: SteamVR Lighthouse (Recommended)
- 1.0 or 2.0 base stations
- Run SteamVR Room Setup → "Room Scale"
- Place base stations at opposite corners, 2m+ high, angled down 30-45°

#### Option B: DIY IR Camera Tracking
- 2+ PS3 Eye cameras (or similar 60fps+ global shutter)
- IR pass filters (expose film or buy IR pass acrylic)
- OpenCV-based tracker (not included in this repo)
- Configure as "Generic Optical Tracker" in SteamVR

### 4. Controller Binding

1. SteamVR → Settings → Controller → **Manage Controller Bindings**
2. Current Controller: "DIY PCVR Controller (Left/Right)"
3. Click "Edit Binding" or "Create New Binding"
4. Recommended mapping:

| Physical Control | SteamVR Action |
|------------------|----------------|
| Trigger | Trigger |
| Grip Button | Grip |
| Thumbstick Click | Touchpad Click / Joystick Click |
| Thumbstick X/Y | Touchpad / Joystick |
| Button A | A Button |
| Button B | B Button |
| System Button | System |

5. Save as "DIY_PCVR_Default" and apply to both controllers

### 5. HMD Settings

In SteamVR Settings → Video:
- **IPD**: Measure your IPD (typically 60-68mm) and enter manually
- **Render Resolution**: Start at 100% (adjust for performance)
- **Refresh Rate**: 90Hz (if display supports)

---

## 🔌 Device Pairing Procedure

### 1. Hardware Setup
1. Plug **Receiver dongle** into PC USB
2. Turn on **Left Controller** (slide switch)
3. Turn on **Right Controller** (slide switch)
4. Power on **HMD** (USB connected)

### 2. Pair Controllers to Receiver
1. Hold **Receiver pairing button** (GPIO3) for 3 seconds
   - LED: Slow blink → Fast blink (pairing mode)
2. Hold **Left Controller pairing button** for 3 seconds
   - LED: Fast blink → Solid (paired)
3. Hold **Right Controller pairing button** for 3 seconds
   - LED: Fast blink → Solid (paired)
4. Receiver LED → Solid (all paired)

### 3. Verify in Python Bridge
```bash
python bridge.py --standalone
# Should show both controllers streaming data
```

### 4. Verify in SteamVR
- SteamVR status window should show:
  - HMD: "DIY HMD" (gray icon - no position)
  - Left Controller: "DIY Controller" (tracked)
  - Right Controller: "DIY Controller" (tracked)

---

## 🎮 First Run Checklist

- [ ] Receiver dongle plugged in, LED solid
- [ ] Both controllers on, LEDs solid
- [ ] HMD connected via USB, streaming data
- [ ] Python bridge running OR C++ driver installed
- [ ] SteamVR running, driver loaded
- [ ] Room setup complete (Lighthouse)
- [ ] Controllers bound correctly
- [ ] IPD set in SteamVR

---

## 🐛 Common SteamVR Issues

### "Driver not found" / "Failed to load driver"
- Rebuild with exact OpenVR SDK version matching SteamVR
- Check `vr_runtime_log.txt` for specific error
- Ensure DLL/SO is in correct `bin/win64` or `bin/linux64` folder

### HMD shows but controllers don't
- Check receiver dongle is paired (solid LED)
- Verify controllers paired to receiver
- Check Python bridge shows controller data
- Verify controller binding in SteamVR

### Controllers show but HMD doesn't
- HMD must be connected via USB (not wireless)
- Check serial port permissions (Linux: `sudo usermod -a -G dialout $USER`)
- Verify HMD firmware outputs data (`HMD,seq,...`)

### Tracking jitter / drift
- Run IMU calibration (see `docs/calibration.md`)
- Ensure GAME_ROTATION_VECTOR (no magnetometer)
- Check for magnetic interference near play area
- Verify base stations not vibrating

### High latency
- Use binary protocol (not CSV)
- HMD: USB CDC direct (not wireless)
- Controllers: ESP-NOW (not WiFi UDP)
- Close other USB devices sharing bandwidth

### "HMD not tracked" / Gray HMD icon
- **Normal!** This system provides rotation only
- Position comes from Lighthouse/optical tracking
- Add Lighthouse base stations for 6-DoF HMD tracking

---

## 📊 Performance Tuning

### Reduce Latency
1. **HMD**: Keep USB cable short, use USB 3.0 port
2. **Controllers**: ESP-NOW channel 1 (less WiFi interference)
3. **PC**: Disable USB power management for receiver port
4. **SteamVR**: Set "Display Frequency" to 90Hz, disable supersampling

### Increase Update Rate
- HMD: Already 500Hz (SPI)
- Controllers: 200Hz (I2C + ESP-NOW)
- Receiver: Forwards immediately on receipt

---

## 🔄 Switching Between Python Bridge and C++ Driver

**Only run ONE at a time!**

```bash
# Stop Python bridge (Ctrl+C)
# Then start SteamVR - C++ driver loads automatically

# Or stop SteamVR, run Python bridge for testing
```

---

## 📝 Advanced Configuration

### driver.json Settings
```json
{
  "settings": {
    "hmd_serial": "DIY_HMD_001",
    "left_controller_serial": "DIY_CTRL_L_001",
    "right_controller_serial": "DIY_CTRL_R_001",
    "auto_recenter": true,
    "position_tracking": "optical",
    "update_rate_hz": 500
  }
}
```

### SteamVR Settings (per-user)
`config/steamvr.vrsettings`:
```json
{
  "driver_diy_pcv": {
    "hmd_recenter_key": "key_f12",
    "controller_deadzone": 0.15,
    "trigger_threshold": 0.1
  }
}
```

---

## ✅ Verification Tests

### Test 1: Basic Rotation
1. Put on HMD (or hold it)
2. Rotate head - view should rotate in SteamVR mirror
3. No position change (expected without Lighthouse)

### Test 2: Controller Tracking
1. Hold controllers in view of base stations
2. Move around - controllers should track in 3D space
3. Press buttons - should register in SteamVR dashboard

### Test 3: VRChat / Game Test
1. Launch VRChat (free, good test)
2. Enter world - check avatar follows head/controllers
3. Test locomotion (thumbstick), interactions (trigger/grip)

---

## 🆘 Still Having Issues?

1. **Check logs**: `vr_runtime_log.txt` (Windows) or `~/.steam/steam/logs/` (Linux)
2. **Enable debug**: Set `DEBUG_SERIAL=1` in firmware, recompile
3. **Test standalone**: `python bridge.py --standalone` to isolate hardware
4. **GitHub Issues**: Post logs and hardware details

---

*Happy VR developing! 🎮✨*