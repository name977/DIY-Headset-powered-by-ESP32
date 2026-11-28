# HMD (Headset) Hardware Schematic & Wiring Guide

## Pinout Diagram - ESP32-S3-DevKitC-1

```
                    ESP32-S3-DevKitC-1
                   ┌─────────────────────┐
         3V3 ─────│●                   ●│───── GND
           EN ────│                     │───── GND
        GPIO0 ────│                     │───── TX0 (USB CDC)
        GPIO1 ────│                     │───── RX0 (USB CDC)
        GPIO2 ────│                     │───── GPIO20 (SPI MOSI)
        GPIO3 ────│                     │───── GPIO19 (SPI MISO)
        GPIO4 ────│                     │───── GPIO18 (SPI CLK)
        GPIO5 ────│                     │───── GPIO17 (SPI CS - BNO085)
        GPIO6 ────│                     │───── GPIO16 (BNO085 INT)
        GPIO7 ────│                     │───── GPIO15 (BNO085 RST)
        GPIO8 ────│                     │───── GPIO14 (IR LED MOSFET Gate)
        GPIO9 ────│                     │───── GPIO13 (Recenter Button)
       GPIO10 ────│                     │───── GPIO12 (Display DC)
       GPIO11 ────│                     │───── GPIO11 (Display CS)
       GPIO12 ────│                     │───── GPIO10 (Display RST)
       GPIO13 ────│                     │───── GPIO9  (Display BL)
                   └─────────────────────┘
```

## BNO085 IMU - SPI Connection (Recommended for 500Hz)

| BNO085 Pin | ESP32-S3 Pin | Function |
|------------|--------------|----------|
| VCC | 3V3 | Power (3.3V) |
| GND | GND | Ground |
| SCL/SCK | GPIO18 | SPI Clock |
| SDA/MOSI | GPIO20 | SPI MOSI |
| SDO/MISO | GPIO19 | SPI MISO |
| CS | GPIO17 | Chip Select (Active Low) |
| INT | GPIO16 | Data Ready Interrupt |
| RST | GPIO15 | Hardware Reset |
| PS0 | GND | Protocol Select 0 (SPI) |
| PS1 | GND | Protocol Select 1 (SPI) |

**Important**: Tie PS0 and PS1 to GND for SPI mode. Leave floating or tie to 3V3 for I2C.

## BNO085 IMU - I2C Connection (Alternative, 400kHz max)

| BNO085 Pin | ESP32-S3 Pin | Function |
|------------|--------------|----------|
| VCC | 3V3 | Power |
| GND | GND | Ground |
| SCL | GPIO8 | I2C Clock (with 4.7k pull-up) |
| SDA | GPIO9 | I2C Data (with 4.7k pull-up) |
| INT | GPIO16 | Data Ready Interrupt |
| RST | GPIO15 | Hardware Reset |
| PS0 | 3V3 | Protocol Select 0 (I2C) |
| PS1 | GND | Protocol Select 1 (I2C) |

**Note**: I2C limited to ~400kHz. SPI strongly recommended for 500Hz operation.

## IR LED Array - 6x 850nm LEDs

```
                     5V (VBUS or external 5V)
                        │
                        ▼
                   ┌─────────┐
                   │ IRLZ44N │  N-Channel MOSFET (Logic Level)
                   │   MOSFET│
                   └────┬────┘
                        │ Drain
                        ▼
              ┌─────────────────────┐
              │  6x 850nm IR LEDs   │
              │   (Parallel Groups) │
              │   3 groups of 2     │
              └──────────┬──────────┘
                         │
                    100Ω × 3 (per group)
                         │
                        GND
```

### IR LED Wiring Detail

**Group 1 (Front-Left)**: 2 LEDs in series + 100Ω resistor
**Group 2 (Front-Right)**: 2 LEDs in series + 100Ω resistor  
**Group 3 (Top/Back)**: 2 LEDs in series + 100Ω resistor

```
5V ──────────────────────────────────────┐
                                         │
                    ┌────────────────────┼────────────────────┐
                    ▼                    ▼                    ▼
               ┌─────────┐          ┌─────────┐          ┌─────────┐
               │  LED 1  │          │  LED 3  │          │  LED 5  │
               │  (F-L)  │          │  (F-R)  │          │  (Top)  │
               └────┬────┘          └────┬────┘          └────┬────┘
                    │                    │                    │
               ┌─────────┐          ┌─────────┐          ┌─────────┐
               │  LED 2  │          │  LED 4  │          │  LED 6  │
               │  (F-L)  │          │  (F-R)  │          │  (Top)  │
               └────┬────┘          └────┬────┘          └────┬────┘
                    │                    │                    │
               ┌─────────┐          ┌─────────┐          ┌─────────┐
               │  100Ω   │          │  100Ω   │          │  100Ω   │
               └────┬────┘          └────┬────┘          └────┬────┘
                    │                    │                    │
                   GND                  GND                  GND
```

**MOSFET Gate Control**: GPIO14 → 220Ω resistor → MOSFET Gate
**MOSFET Source**: GND
**MOSFET Drain**: LED cathode common connection

### Current Calculation
- 850nm LED forward voltage: ~1.5V
- 2 LEDs in series: ~3V drop
- 5V - 3V = 2V across resistor
- 100Ω → 20mA per group (60mA total)
- Safe for continuous operation

## Recenter Button

```
GPIO13 ──────────────┬────────────── 10kΩ Pull-up (internal) ── 3V3
                     │
              ┌──────┴──────┐
              │  Tactile    │
              │  Button     │
              └──────┬──────┘
                     │
                    GND
```

- Use `INPUT_PULLUP` in code
- Active LOW when pressed
- Debounce: 50ms software or hardware RC filter

## Optional Display (SPI LCD - ST7789 240x240)

| Display Pin | ESP32-S3 Pin | Notes |
|-------------|--------------|-------|
| VCC | 3V3 | 3.3V logic |
| GND | GND | |
| SCL/SCK | GPIO18 | Shared with BNO085 SPI CLK |
| SDA/MOSI | GPIO20 | Shared with BNO085 SPI MOSI |
| CS | GPIO11 | Display Chip Select |
| DC | GPIO12 | Data/Command |
| RST | GPIO10 | Reset |
| BL | GPIO9 | Backlight (PWM) |

**Note**: Share SPI bus with BNO085. Use different CS pins. Configure SPI transaction for each device.

## Power Supply Considerations

```
USB-C (5V, 500mA+) ──────┬────── 5V Pin (VBUS) ───── IR LED MOSFET Drain
                         │
                         ▼
                  ┌─────────────┐
                  │ ESP32-S3    │
                  │ Onboard     │
                  │ 3.3V LDO    │
                  └──────┬──────┘
                         │ 3.3V Out
                         ▼
              ┌──────────┼──────────┐
              ▼          ▼          ▼
         BNO085      Button      Display (if used)
         VCC         Pull-up     VCC
```

- **ESP32-S3 DevKitC-1** has onboard 3.3V regulator (max ~600mA)
- **IR LEDs draw from 5V (VBUS) directly** - not from 3.3V rail
- Total 3.3V current: BNO085 (~5mA) + Display (~80mA) + ESP32 (~150mA) = ~235mA ✓
- Use powered USB hub or dedicated 5V supply for best stability

## PCB Design Recommendations

### Layer Stack (4-layer recommended)
1. Top: Signals + Components
2. Inner 1: Ground Plane
3. Inner 2: Power Plane (3.3V, 5V)
4. Bottom: Signals

### Critical Traces
- **SPI lines (CLK, MOSI, MISO, CS)**: Keep short, matched length, avoid crossing
- **IR LED current path**: Wide traces (2mm+) for 60mA
- **Antenna area**: Keep clear (bottom edge of ESP32-S3 module)

### Component Placement
- BNO085: Center of PCB, flat, away from magnets/motors
- ESP32-S3: Edge for USB access
- IR LEDs: Distributed around perimeter (front, sides, top)
- Button: Accessible on exterior

## Bill of Materials - HMD

| Qty | Part | Designator | Notes |
|-----|------|------------|-------|
| 1 | ESP32-S3-DevKitC-1 (N16R8) | U1 | Main MCU |
| 1 | BNO085 Breakout | U2 | SPI mode |
| 6 | 850nm IR LED 5mm (Vishay TSAL6400) | D1-D6 | Wide angle 50° |
| 1 | IRLZ44N MOSFET (TO-220) | Q1 | Logic level gate |
| 3 | 100Ω 1/4W Resistor | R1-R3 | LED current limit |
| 1 | 220Ω 1/4W Resistor | R4 | MOSFET gate |
| 1 | 10kΩ 1/4W Resistor | R5 | Button pull-up (optional, internal used) |
| 1 | Tactile Switch 6x6mm | SW1 | Recenter button |
| 1 | ST7789 240x240 SPI LCD | DISP1 | Optional preview display |
| 1 | Custom PCB / Perfboard | - | See design files |
| 1 | 3D Printed Enclosure | - | PETG recommended |

## Assembly Checklist

- [ ] Verify ESP32-S3 boot mode (GPIO0 high for normal boot)
- [ ] Check BNO085 PS0/PS1 strapping for SPI mode
- [ ] Confirm IR LED polarity (anode = longer leg)
- [ ] Test MOSFET switching before soldering LEDs
- [ ] Verify 5V supply can handle 60mA + ESP32
- [ ] Check SPI signal integrity with oscilloscope if available
- [ ] Test BNO085 communication before final assembly
- [ ] Verify button reads LOW when pressed

## Next Steps

1. See `controller_schematic.md` for controller wiring
2. See `receiver_schematic.md` for PC dongle wiring
3. Flash firmware from `firmware/hmd/`
4. Follow `docs/build_tutorial.md` for complete assembly