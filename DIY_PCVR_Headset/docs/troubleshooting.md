# Troubleshooting Guide

Common issues and solutions for the DIY PCVR Headset & Controllers.

---

## 🔴 Hardware Issues

### ESP32-S3 Not Detected / Won't Flash

| Symptom | Cause | Solution |
|---------|-------|----------|
| No COM port appears | Missing USB driver | Install CP210x or CH340 driver |
| "Failed to connect" | Wrong boot mode | Hold BOOT, press EN, release BOOT |
| "Chip is unknown" | Bad USB cable | Use data cable (not charge-only) |
| Flash succeeds but no output | Wrong baud rate | Use 115200, check config.h |

**Boot Mode Procedure:**
```
1. Hold BOOT button (GPIO0 to GND)
2. Press and release EN (Reset)
3. Release BOOT button
4. Flash immediately
```

### BNO085 Communication Failure

| Symptom | Cause | Solution |
|---------|-------|----------|
| "Init failed" / no data | Wrong wiring | Check SPI/I2C pins match config.h |
| I2C: NACK on address | Missing pull-ups | **Add 4.7kΩ pull-ups on SDA/SCL** |
| SPI: Garbage data | Wrong mode | PS0=GND, PS1=GND for SPI mode |
| INT pin never triggers | Wrong interrupt config | Check INT pin wiring, pin mode |
| Works briefly then stops | Power issue | Check 3.3V rail stability |

**I2C Pull-up Test:**
```cpp
// In setup(), before bno085.begin():
pinMode(SDA, INPUT_PULLUP);
pinMode(SCL, INPUT_PULLUP);
delay(100);
// Measure with multimeter: should be ~3.3V on both lines
```

### IR LEDs Not Working

| Symptom | Cause | Solution |
|---------|-------|----------|
| No glow in phone camera | Wrong polarity | Flip LED (long leg = anode = +) |
| Dim / flickering | MOSFET not switching | Check gate resistor (220Ω), gate voltage |
| LEDs hot / burning | No current limit | Add 100Ω (HMD) or 150Ω (controller) per group |
| Only some LEDs work | Series wiring issue | Wire in parallel groups, not all series |

**Test IR LEDs:**
1. Phone camera mode (front or back)
2. Point at LEDs - should see purple glow
3. If not visible: check power, MOSFET, wiring

### Controller Thumbstick Issues

| Symptom | Cause | Solution |
|---------|-------|----------|
| Center not at 0,0 | Mechanical offset | Calibrate center (see calibration.md) |
| Jitter at center | ADC noise | Increase smoothing samples, check wiring |
| Doesn't reach full range | Wrong ADC pin | Use ADC1 pins only (GPIO1-10) |
| X/Y swapped | Pin swap | Swap X/Y in config.h or firmware |
| Click not registering | Wrong pin / no pull-up | Check pin, enable INPUT_PULLUP |

**ADC Pin Reference (ESP32-S3):**
```
ADC1 (usable with WiFi): GPIO1-10 (channels 0-9)
ADC2 (NOT usable with WiFi): GPIO11-20

Controller config uses:
GPIO16 = ADC1_CH5 (Thumbstick X) ✓
GPIO15 = ADC1_CH4 (Thumbstick Y) ✓
GPIO14 = ADC1_CH6 (Trigger) ✓
GPIO4  = ADC1_CH3 (Battery) ✓
```

### Battery / Power Issues

| Symptom | Cause | Solution |
|---------|-------|----------|
| Controller won't turn on | Battery dead / disconnected | Charge via USB, check JST connector |
| Random resets | Brownout | Add 470µF capacitor on 3.3V rail |
| Short battery life | High current draw | Check for shorts, reduce IR LED current |
| Battery % wrong | Divider ratio wrong | Calibrate with multimeter |
| TP4056 gets hot | Wrong battery / short | Use protected LiPo, check wiring |

**Power Budget Check:**
```
HMD (USB powered): ~250mA @ 5V = 1.25W ✓
Controller: ~150mA @ 3.7V = 0.55W
  - ESP32-S3 WiFi: ~80mA
  - BNO085: ~5mA
  - IR LEDs: ~36mA
  - Other: ~30mA
500mAh battery → ~3.3 hours
1000mAh battery → ~6.6 hours
```

---

## 🟡 Firmware Issues

### HMD: Low Update Rate / Packet Loss

| Symptom | Cause | Solution |
|---------|-------|----------|
| < 400Hz | CSV mode enabled | Set `USE_BINARY_PROTOCOL 1` in config.h |
| Packet gaps | Serial buffer overflow | Increase USB CDC buffer, reduce debug prints |
| Quaternion jumps | IMU not ready | Wait for calibration, check accuracy field |
| Timestamp resets | Overflow | Use uint32_t micros(), wraps every 71 min |

**Optimize HMD Rate:**
```cpp
// In config.h
#define USE_BINARY_PROTOCOL 1
#define DEBUG_SERIAL 0
#define DEBUG_PACKETS 0

// In bno085_spi.h
#define BNO085_SPI_FREQUENCY 6000000  // Try 6MHz
```

### Controller: Wireless Issues

| Symptom | Cause | Solution |
|---------|-------|----------|
| Won't pair | Channel mismatch | Both on channel 1 (default) |
| High packet loss | Interference | Change ESPNOW_CHANNEL to 6 or 11 |
| Latency spikes | WiFi coexistence | Disable WiFi on ESP32 if not using |
| Disconnects randomly | Power save | Disable WiFi modem sleep |

**ESP-NOW Optimization:**
```cpp
// In wireless.cpp
esp_wifi_set_ps(WIFI_PS_NONE);  // Disable power save
esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);  // Fixed channel
```

### Serial Protocol Errors

| Symptom | Cause | Solution |
|---------|-------|----------|
| Checksum errors | Buffer corruption | Flush serial after write, check cable quality |
| "Unknown packet type" | Version mismatch | Update firmware + PC driver together |
| Garbage at start | Boot messages | Wait 2s after connect before parsing |

---

## 🔵 PC Driver Issues

### Python Bridge Won't Connect

| Error | Cause | Solution |
|-------|-------|----------|
| "Permission denied" | Port in use / permissions | Close other terminals, Linux: `sudo usermod -a -G dialout $USER` |
| "Port not found" | Wrong port name | Run with `--list-ports` |
| "ImportError: openvr" | Not installed | `pip install openvr` (optional) |
| No data parsed | Wrong baud | Default 115200, check firmware |

### C++ Driver Won't Load in SteamVR

| Error | Cause | Solution |
|-------|-------|----------|
| "Interface not found" | Version mismatch | Rebuild with exact OpenVR SDK version |
| "Driver not loaded" | Wrong folder | Check `drivers/diy_pcv/bin/win64/diy_pcv_driver.dll` |
| "Init failed" | Missing dependency | Install VC++ Redistributable 2019+ |
| No devices appear | Serial not connected | Check COM port in driver config |

**Check SteamVR Log:**
```
C:\Program Files (x86)\Steam\logs\vr_runtime_log.txt
Search for: "diy_pcv", "DIY", "driver", "error"
```

### SteamVR Shows Devices But No Tracking

| Symptom | Cause | Solution |
|---------|-------|----------|
| HMD rotation works, position stuck | No Lighthouse | Position requires base stations |
| Controllers frozen | Not paired to receiver | Pair controllers (hold button 3s) |
| Jittery tracking | IMU uncalibrated | Run calibration procedure |
| One controller works | MAC address conflict | Re-pair both controllers |

---

## 🟣 Optical Tracking Issues (Lighthouse / IR Cameras)

### Lighthouse Base Stations

| Issue | Solution |
|-------|----------|
| "No base stations found" | Power on, check sync cable (1.0) or Bluetooth (2.0) |
| "Poor tracking quality" | Clean lenses, reduce reflective surfaces, check angles |
| Controllers lose tracking | Add more base stations, improve coverage |
| Jitter at distance | Base stations too far (>5m), need closer placement |

### DIY IR Camera Tracking

| Issue | Solution |
|-------|----------|
| Cameras don't detect LEDs | Check IR pass filter, LED wavelength (850nm), camera sensitivity |
| False positives | Reduce exposure, increase threshold, filter by size |
| Low frame rate | Use global shutter cameras (PS3 Eye), reduce resolution |
| Latency too high | Optimize OpenCV pipeline, use multithreading |

---

## 🛠️ Debugging Tools

### Serial Monitor Commands

**Arduino Serial Monitor (115200 baud):**
```
# View raw CSV output (set USE_BINARY_PROTOCOL=0)
# Send commands (binary only):
# Recenter: AA F0 00 00 01 00 00 [chk]
# Get status: AA F0 00 00 03 00 00 [chk]
```

### Logic Analyzer (Saleae / Clone)

**Capture SPI/I2C:**
```
Channels: SCK, MOSI, MISO, CS (SPI) or SDA, SCL (I2C)
Trigger: CS falling edge (SPI) or START condition (I2C)
Decode: SPI / I2C protocol analyzer
```

### Oscilloscope

**Check Signals:**
```
IR LED MOSFET gate: Should be 3.3V PWM at 1kHz
BNO085 INT: Should pulse at report rate (500Hz = 2ms period)
I2C SDA/SCL: Clean square waves, 400kHz = 2.5µs period
Power rails: 3.3V and 5V stable, <50mV ripple
```

### Firmware Debug Output

Enable in `config.h`:
```cpp
#define DEBUG_SERIAL 1
#define DEBUG_PACKETS 1
#define DEBUG_TIMING 1
```

Output example:
```
BNO085: Initializing...
BNO085: Ready - Game Rotation Vector @ 500Hz
HMD: Ready - Streaming quaternion data
Loop: 500Hz, Packet: 500Hz, CPU: 45%
```

---

## 📋 Systematic Debugging Checklist

### New Build - First Power On

1. [ ] **Visual inspection**: No solder bridges, correct component orientation
2. [ ] **Power check**: 3.3V and 5V rails present, no shorts to ground
3. [ ] **ESP32 boots**: Serial output shows boot messages
4. [ ] **BNO085 responds**: "BNO085: Ready" message appears
5. [ ] **IMU data streams**: Quaternion values change with movement
6. [ ] **IR LEDs glow**: Visible in phone camera
7. [ ] **Buttons work**: Press shows in serial output
8. [ ] **Wireless pairs**: Controller + receiver LEDs go solid

### Intermittent Issues

1. [ ] **Check connections**: Reseat all headers, check for cold solder joints
2. [ ] **Power stability**: Measure voltage under load
3. [ ] **Thermal**: Touch components - any unusually hot?
4. [ ] **EMI**: Move away from motors, speakers, WiFi routers
5. [ ] **Cable quality**: Try different USB cable, add ferrite bead

### Performance Issues

1. [ ] **Update rate**: Check actual vs target (serial monitor or logic analyzer)
2. [ ] **Latency**: Measure motion-to-photon (high-speed camera)
3. [ ] **Packet loss**: Sequence number gaps in parser
4. [ ] **CPU usage**: Enable DEBUG_TIMING, check loop time

---

## 🆘 Getting Help

### Before Asking

1. **Check this guide** for your symptom
2. **Run diagnostics**: Enable debug output, capture logs
3. **Isolate**: Test HMD alone, then controllers, then full system
4. **Document**: Hardware versions, firmware version, OS, steps to reproduce

### Information to Provide

- Hardware: ESP32 board model, BNO085 breakout, wiring method
- Firmware: Version, config.h settings, debug output
- Software: Python bridge vs C++ driver, SteamVR version
- Logs: Serial output, SteamVR log, Python bridge output
- Photos: Wiring, soldering, assembly

### Community Resources

- **GitHub Issues**: Bug reports, feature requests
- **Discord**: #diy-pcvr channel for real-time help
- **Wiki**: Extended troubleshooting, FAQ

---

*Most issues are wiring or configuration - double-check the basics first! 🔍*