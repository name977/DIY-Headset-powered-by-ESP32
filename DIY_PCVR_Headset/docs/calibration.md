# IMU Calibration Guide

Proper calibration is essential for low-drift, accurate tracking. The BNO085 has internal calibration algorithms but requires user-assisted calibration for best results.

## 🎯 Calibration Overview

| Sensor | Calibration Type | Frequency | Method |
|--------|-----------------|-----------|--------|
| Accelerometer | Factory + User | Once + periodic | 6-position static |
| Gyroscope | Factory + User | Once + periodic | Static, then slow rotation |
| Magnetometer | User | Each session | Figure-8 pattern |
| Game Rotation Vector | Auto | Continuous | No mag - no user cal needed |

## 📋 Pre-Calibration Checklist

- [ ] Device assembled and firmware flashed
- [ ] Device at room temperature (20-25°C) for 10+ minutes
- [ ] Away from magnetic sources (speakers, motors, power supplies)
- [ ] On non-magnetic surface (wood, plastic - not metal)
- [ ] Battery > 50% (controllers)

## 🔧 HMD Calibration (BNO085 SPI - Game Rotation Vector)

The HMD uses **Game Rotation Vector** (no magnetometer), which doesn't require magnetic calibration. However, accelerometer and gyro calibration improve accuracy.

### Automatic Calibration (Recommended)

The firmware enables auto-calibration by default. Just use the device normally:
1. Power on HMD
2. Wait 10 seconds for gyro bias stabilization
3. Move naturally - calibration improves over first 2-3 minutes

### Manual Accelerometer Calibration (6-Position)

For best static accuracy:

```bash
# Using calibration tool
python calibration_tool.py --port COM3 --device hmd --calibrate-accel
```

**Procedure:**
1. Place HMD on flat surface, **face up** - wait for "capture"
2. Place **face down** - wait
3. Place **on left side** - wait
4. Place **on right side** - wait
5. Place **on top** (strap down) - wait
6. Place **on bottom** (strap up) - wait

Each position: hold perfectly still for 3 seconds. Tool captures 100 samples per position.

### Manual Gyroscope Calibration

```bash
python calibration_tool.py --port COM3 --device hmd --calibrate-gyro
```

**Procedure:**
1. Place HMD perfectly still on table
2. Press button to start - captures bias for 10 seconds
3. Do NOT move during capture
4. Rotate slowly in figure-8 for 30 seconds to verify

### Save Calibration

```bash
python calibration_tool.py --port COM3 --device hmd --save-calibration
```

Saves to BNO085 FRS (Flash Record System) - persists across power cycles.

---

## 🎮 Controller Calibration (BNO085 I2C)

Controllers use Game Rotation Vector + analog inputs requiring separate calibration.

### IMU Calibration (Same as HMD)

```bash
# Left controller
python calibration_tool.py --port COM4 --device controller --calibrate-all

# Right controller
python calibration_tool.py --port COM5 --device controller --calibrate-all
```

### Thumbstick Calibration (Critical!)

**Center Calibration:**
```bash
python calibration_tool.py --port COM4 --device controller --calibrate-thumbstick-center
```
1. Don't touch thumbstick
2. Press any button to capture center (averages 100 samples)
3. Repeat 3 times for consistency

**Range Calibration:**
```bash
python calibration_tool.py --port COM4 --device controller --calibrate-thumbstick-range
```
1. Move thumbstick in full circles, hitting extremes
2. Press button when done
3. Tool calculates max radius and deadzone

### Trigger Calibration

```bash
python calibration_tool.py --port COM4 --device controller --calibrate-trigger
```
1. **Rest position**: Don't touch trigger, press button
2. **Full press**: Squeeze trigger fully, press button
3. Tool maps ADC range to 0.0-1.0

### Battery Calibration

```bash
python calibration_tool.py --port COM4 --device controller --calibrate-battery --actual-voltage 4.15
```
1. Measure battery voltage with multimeter at TP4056 BAT+ pin
2. Enter actual voltage in volts
3. Tool adjusts voltage divider ratio

---

## 🛠️ Calibration Tool Usage

### Installation
```bash
cd tools
pip install -r requirements.txt
# pyserial, numpy
```

### Commands

```bash
# List all calibration options
python calibration_tool.py --help

# Full IMU calibration (interactive)
python calibration_tool.py --port COM3 --device hmd --calibrate-all

# Just accelerometer
python calibration_tool.py --port COM3 --device hmd --calibrate-accel

# Just gyroscope
python calibration_tool.py --port COM3 --device hmd --calibrate-gyro

# Controller thumbstick
python calibration_tool.py --port COM4 --device controller --calibrate-thumbstick

# Controller trigger
python calibration_tool.py --port COM4 --device controller --calibrate-trigger

# Save to device NVS
python calibration_tool.py --port COM3 --device hmd --save

# Load from device
python calibration_tool.py --port COM3 --device hmd --load

# Export to file
python calibration_tool.py --port COM3 --device hmd --export hmd_cal.json

# Import from file
python calibration_tool.py --port COM3 --device hmd --import hmd_cal.json
```

### Calibration Data Format (JSON)

```json
{
  "device": "hmd",
  "firmware_version": "1.0.0",
  "calibration_date": "2024-01-15T10:30:00Z",
  "temperature_c": 22.5,
  "accelerometer": {
    "offset_x": 0.012,
    "offset_y": -0.008,
    "offset_z": 0.985,
    "scale_x": 1.001,
    "scale_y": 0.999,
    "scale_z": 1.002
  },
  "gyroscope": {
    "bias_x": 0.0003,
    "bias_y": -0.0001,
    "bias_z": 0.0002
  },
  "magnetometer": {
    "offset_x": 12.5,
    "offset_y": -8.3,
    "offset_z": 45.2,
    "soft_iron": [[1.02, 0.01, -0.02], [0.01, 0.98, 0.03], [-0.02, 0.03, 1.01]]
  },
  "thumbstick": {
    "center_x": 2048,
    "center_y": 2048,
    "deadzone": 150,
    "max_radius": 1800
  },
  "trigger": {
    "min": 300,
    "max": 3800
  },
  "battery": {
    "divider_ratio": 2.01,
    "min_mv": 3300,
    "max_mv": 4200
  }
}
```

---

## 🌡️ Temperature Calibration (Advanced)

IMU sensors drift with temperature. For production use:

1. **Characterize drift**: Log quaternion at known orientations across 10-40°C
2. **Build lookup table**: Temperature → bias correction
3. **Apply in firmware**: Read internal temp sensor, apply correction

The BNO085 has internal temperature compensation but it's imperfect. For sub-degree accuracy, external calibration is needed.

---

## ✅ Verification Tests

### Static Drift Test
1. Place device on table
2. Record quaternion for 60 seconds
3. Calculate standard deviation of Euler angles
4. Target: < 0.1° drift over 60s (Game Rotation Vector)

### Dynamic Accuracy Test
1. Mount device on rotary stage (or rotate by hand at known angles)
2. Compare reported angle to ground truth
3. Target: < 0.5° RMS error

### Latency Test
1. Flash LED on device synchronized with IMU sample
2. Record with high-speed camera (240fps+)
3. Measure time from motion to USB packet
4. Target: < 5ms (HMD), < 10ms (controllers wireless)

---

## 🔄 Recalibration Schedule

| Situation | Action |
|-----------|--------|
| First use | Full calibration (all sensors) |
| After transport | Quick accel/gyro (5 min) |
| Monthly | Full calibration |
| After drop/impact | Full calibration + mechanical check |
| Temperature change >10°C | Gyro bias recapture |
| Magnetic environment change | Mag recalibration (if using Rotation Vector) |

---

## ⚠️ Common Calibration Issues

| Issue | Symptom | Fix |
|-------|---------|-----|
| Mag calibration fails | "Mag cal failed" | Move away from metal, do figure-8 |
| Accel offsets large | HMD tilts at rest | Re-do 6-position on level surface |
| Gyro bias high | Drift > 1°/sec | Re-capture static bias, check temperature |
| Thumbstick center shifts | Non-zero at rest | Recalibrate center, check mechanical wear |
| Trigger doesn't reach 1.0 | Max < 1.0 | Recalibrate trigger range, check Hall sensor |
| Battery % wrong | Jumps at 50% | Recalibrate battery divider ratio |

---

## 📊 Calibration Quality Metrics

After calibration, verify these metrics:

```bash
python calibration_tool.py --port COM3 --device hmd --verify
```

Expected results:
- **Accel RMS error**: < 0.02g
- **Gyro bias stability**: < 0.001°/s over 10s
- **Quaternion norm**: 1.000 ± 0.001
- **Thumbstick center**: ±5 ADC counts
- **Trigger linearity**: R² > 0.99
- **Battery accuracy**: ±50mV

---

*Proper calibration transforms a "toy" into a usable VR tracker. Take the time! 🎯*