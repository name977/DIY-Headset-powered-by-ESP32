# VR Motion Controller Hardware Schematic & Wiring Guide

## Pinout Diagram - ESP32-S3 (MINI-1 or DevKitC-1)

```
                    ESP32-S3 (Controller)
                   ┌─────────────────────┐
         3V3 ─────│●                   ●│───── GND
           EN ────│                     │───── GND
        GPIO0 ────│                     │───── TX0 (USB CDC - for debugging)
        GPIO1 ────│                     │───── RX0 (USB CDC)
        GPIO2 ────│                     │───── GPIO20 (I2C SDA - BNO085)
        GPIO3 ────│                     │───── GPIO19 (I2C SCL - BNO085)
        GPIO4 ────│                     │───── GPIO18 (BNO085 INT)
        GPIO5 ────│                     │───── GPIO17 (BNO085 RST)
        GPIO6 ────│                     │───── GPIO16 (Thumbstick X - ADC1_CH5)
        GPIO7 ────│                     │───── GPIO15 (Thumbstick Y - ADC1_CH4)
        GPIO8 ────│                     │───── GPIO14 (Trigger - ADC1_CH6)
        GPIO9 ────│                     │───── GPIO13 (Thumbstick Click - BTN)
        GPIO10 ───│                     │───── GPIO12 (Button A - BTN)
       GPIO11 ───│                     │───── GPIO11 (Button B - BTN)
       GPIO12 ───│                     │───── GPIO10 (Grip Button - BTN)
       GPIO13 ───│                     │───── GPIO9  (System/Menu - BTN)
                   └─────────────────────┘

Note: ADC1 pins (GPIO1-GPIO10) preferred for analog inputs.
ADC2 cannot be used when WiFi is active.
```

## BNO085 IMU - I2C Connection (400kHz Fast Mode)

| BNO085 Pin | ESP32-S3 Pin | Function |
|------------|--------------|----------|
| VCC | 3V3 | Power (3.3V) |
| GND | GND | Ground |
| SCL | GPIO19 | I2C Clock (4.7kΩ pull-up to 3V3) |
| SDA | GPIO20 | I2C Data (4.7kΩ pull-up to 3V3) |
| INT | GPIO18 | Data Ready Interrupt (Active High) |
| RST | GPIO17 | Hardware Reset (Active Low) |
| PS0 | 3V3 | Protocol Select 0 (I2C) |
| PS1 | GND | Protocol Select 1 (I2C) |

### I2C Pull-up Resistors (Required!)
```
3V3 ──────┬────── 4.7kΩ ──────┬────── SDA (GPIO20)
          │                   │
          └────── 4.7kΩ ──────┴────── SCL (GPIO19)
```
**Critical**: Without pull-ups, I2C will not work reliably at 400kHz.

## Analog Thumbstick (2-Axis + Click)

Typical PS4/Xbox-style thumbstick pinout:
```
         ┌─────────────────┐
         │   Thumbstick    │
         │                 │
    VCC ─│1  VCC        6│─ GND
         │2  X-out       5│─ Y-out
         │3  Click (SW)  4│─ NC
         └─────────────────┘
```

| Thumbstick Pin | ESP32-S3 Pin | Function |
|----------------|--------------|----------|
| VCC | 3V3 | Power |
| GND | GND | Ground |
| X-out | GPIO16 | ADC1_CH5 - Horizontal axis |
| Y-out | GPIO15 | ADC1_CH4 - Vertical axis |
| Click (SW) | GPIO13 | Digital input with pull-up |

### Thumbstick Wiring
```
3V3 ──────────────────────────────────────┐
                                          │
                    ┌─────────────────────┼─────────────────────┐
                    ▼                     ▼                     ▼
               ┌─────────┐           ┌─────────┐           ┌─────────┐
               │  X-out  │           │  Y-out  │           │  Click  │
               │ (GPIO16)│           │ (GPIO15)│           │ (GPIO13)│
               └────┬────┘           └────┬────┘           └────┬────┘
                    │                     │                     │
               ADC1_CH5              ADC1_CH4            INPUT_PULLUP
                    │                     │                     │
                   GND                   GND                  GND
```

**Calibration Notes**:
- Center position: ~2048 (12-bit ADC, 0-4095)
- Deadzone: ±200 counts recommended
- Invert Y axis in firmware if needed (depends on mounting orientation)

## Analog Trigger

### Option A: Potentiometer-based Trigger
```
3V3 ────────────────────┐
                        │
                  ┌─────┴─────┐
                  │  10kΩ     │
                  │  Pot      │
                  └─────┬─────┘
                        │ Wiper
                        ▼
                   GPIO14 (ADC1_CH6)
                        │
                       GND
```

### Option B: Hall Effect Sensor (Recommended - No Wear)
```
3V3 ────────────────────┐
                        │
                  ┌─────┴─────┐
                  │  Hall     │
                  │  Sensor   │
                  │  (SS49E)  │
                  └─────┬─────┘
                        │ Output
                        ▼
                   GPIO14 (ADC1_CH6)
                        │
                       GND
```

| Trigger Pin | ESP32-S3 Pin | Function |
|-------------|--------------|----------|
| VCC | 3V3 | Power |
| GND | GND | Ground |
| Signal | GPIO14 | ADC1_CH6 - Trigger position |

**Calibration**:
- Rest position: ~100-300 (depends on sensor)
- Fully pressed: ~3500-4000
- Map to 0.0-1.0 float in firmware

## Digital Buttons (4x)

| Button | ESP32-S3 Pin | Function |
|--------|--------------|----------|
| A (Face) | GPIO12 | INPUT_PULLUP, Active LOW |
| B (Face) | GPIO11 | INPUT_PULLUP, Active LOW |
| Grip (Side) | GPIO10 | INPUT_PULLUP, Active LOW |
| System/Menu | GPIO9 | INPUT_PULLUP, Active LOW |

### Button Wiring (All Identical)
```
GPIOx ──────────────┬────────────── 10kΩ Pull-up (internal) ── 3V3
                    │
             ┌──────┴──────┐
             │  Tactile    │
             │  Switch     │
             └──────┬──────┘
                    │
                   GND
```

**Debouncing**: 5ms software debounce in firmware. Consider hardware RC (10kΩ + 100nF) for noisy environments.

## IR LEDs - 3x 850nm for Positional Tracking

```
3V3 ──────────────────────────────────────┐
                                          │
                    ┌─────────────────────┼─────────────────────┐
                    ▼                     ▼                     ▼
               ┌─────────┐           ┌─────────┐           ┌─────────┐
               │  LED 1  │           │  LED 2  │           │  LED 3  │
               │ (Front) │           │ (Side)  │           │ (Back)  │
               └────┬────┘           └────┬────┘           └────┬────┘
                    │                     │                     │
               ┌─────────┐           ┌─────────┐           ┌─────────┐
               │  150Ω   │           │  150Ω   │           │  150Ω   │
               └────┬────┘           └────┬────┘           └────┬────┘
                    │                     │                     │
                   GND                   GND                   GND
```

**Placement on Controller**:
- LED 1: Front face (facing forward when held)
- LED 2: Side (facing outward, away from other controller)
- LED 3: Back/top (facing upward/backward)

**Current Calculation**:
- 850nm LED Vf: ~1.5V
- 3.3V - 1.5V = 1.8V across resistor
- 150Ω → 12mA per LED (36mA total)
- Safe for 3.3V rail (ESP32-S3 3.3V regulator ~600mA)

## Battery & Power Management

### TP4056 Charging Module Wiring
```
              ┌─────────────────────┐
    USB 5V ───│ USB IN              │
              │  TP4056 Module      │
    GND ──────│ GND              B+ │───┬─── Battery + (3.7V LiPo)
              │                 B- │───┼─── Battery - (GND)
              │              OUT+ │───┘
              │              OUT- │─── GND (System Ground)
              └─────────────────────┘
```

### Battery Monitor (Voltage Divider)
```
Battery + (3.7-4.2V) ───┬────── 100kΩ ──────┬────── GPIO4 (ADC1_CH3)
                        │                   │
                        └────── 100kΩ ──────┘
                                    │
                                   GND
```
- Divider ratio: 2:1 → ADC reads 1.85V-2.1V (safe for 3.3V ADC)
- Formula: `Vbat = ADC_Reading * (3.3/4095) * 2`
- 100kΩ resistors minimize drain (~20µA)

### Power Switch
```
Battery + ──────────────────┬────────────── TP4056 B+
                            │
                     ┌──────┴──────┐
                     │  Slide      │
                     │  Switch     │
                     └──────┬──────┘
                            │
                         3V3 Rail ──────── ESP32-S3 3V3 Pin
                            │
                    ┌───────┼───────┐
                    ▼       ▼       ▼
               BNO085   Buttons  IR LEDs
```

### Power Budget (Per Controller)
| Component | Current (Avg) | Current (Peak) |
|-----------|---------------|----------------|
| ESP32-S3 (WiFi/ESP-NOW) | 80mA | 250mA |
| BNO085 | 5mA | 5mA |
| IR LEDs (3x) | 36mA | 36mA |
| Thumbstick/Trigger | <1mA | <1mA |
| **Total** | **~121mA** | **~291mA** |

**Battery Life Estimate**:
- 500mAh LiPo: ~4 hours continuous
- 1000mAh LiPo: ~8 hours continuous
- Deep sleep between sessions extends significantly

## PCB Design Recommendations - Controller

### Form Factor Constraints
- Fit in hand comfortably (~150mm x 40mm x 30mm handle)
- Battery in handle, PCB in upper section
- Buttons accessible by thumb/index finger
- IR LEDs visible from front/side/back

### Layer Stack (4-layer)
1. Top: Components + Signals
2. Inner 1: Ground Plane
3. Inner 2: Power (3V3, Battery)
4. Bottom: Signals + Antenna Keepout

### Antenna Placement
- ESP32-S3 MINI-1: PCB antenna at corner
- Keep battery/metal away from antenna region
- If using DevKitC-1: Keep USB connector area clear

### Critical Routes
- I2C (SDA/SCL): Keep parallel, 4.7k pull-ups near BNO085
- ADC traces: Keep away from switching signals
- Battery traces: Wide (1mm+) for current

## Bill of Materials - Controller (×2)

| Qty | Part | Designator | Notes |
|-----|------|------------|-------|
| 1 | ESP32-S3-MINI-1-N8 or DevKitC-1 | U1 | MINI-1 preferred for size |
| 1 | BNO085 Breakout | U2 | I2C mode |
| 1 | Analog Thumbstick (PS4 style) | JS1 | 2-axis + click |
| 1 | Hall Effect Trigger (SS49E) or 10k Pot | TR1 | Hall effect preferred |
| 4 | Tactile Switch 6x6mm | SW1-SW4 | A, B, Grip, System |
| 3 | 850nm IR LED 5mm (TSAL6400) | D1-D3 | Wide angle |
| 3 | 150Ω 1/4W Resistor | R1-R3 | LED current limit |
| 2 | 4.7kΩ 1/4W Resistor | R4-R5 | I2C pull-ups |
| 2 | 100kΩ 1/4W Resistor | R6-R7 | Battery divider |
| 1 | TP4056 Module (with protection) | U3 | Micro USB or USB-C |
| 1 | 3.7V LiPo Battery (500-1000mAh) | BAT1 | Fit in handle |
| 1 | Slide Switch (SPDT) | SW5 | Power on/off |
| 1 | Custom PCB / Perfboard | - | See design files |
| 1 | 3D Printed Enclosure (L+R) | - | PETG, 2 parts each |

## Assembly Checklist - Controller

- [ ] Verify ESP32-S3 boot mode (GPIO0 high)
- [ ] Check BNO085 PS0=3V3, PS1=GND for I2C
- [ ] Install I2C pull-up resistors (4.7kΩ) - CRITICAL
- [ ] Verify ADC pins for thumbstick/trigger are ADC1 (not ADC2)
- [ ] Test Hall effect trigger output range before assembly
- [ ] Confirm battery polarity to TP4056
- [ ] Verify voltage divider on battery monitor (2:1 ratio)
- [ ] Check IR LED polarity (anode = longer leg)
- [ ] Test all buttons read LOW when pressed
- [ ] Verify slide switch cuts power completely
- [ ] Test ESP-NOW communication before final assembly
- [ ] Calibrate thumbstick center and trigger range in firmware

## Next Steps

1. See `receiver_schematic.md` for PC dongle wiring
2. Flash firmware from `firmware/controller/`
3. Follow `docs/build_tutorial.md` for complete assembly
4. Calibrate using `tools/calibration_tool.py`