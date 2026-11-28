# 3D Printed Enclosures

This directory contains STL files for 3D printing the enclosures for the HMD, Controllers, and Receiver.

## Files Needed

### HMD
- `hmd_main.stl` - Main housing (PETG, 0.2mm, 3 perimeters, 20% infill)
- `hmd_faceplate.stl` - Front cover with lens cutouts
- `hmd_led_windows.stl` - IR LED diffusers (clear PETG or resin)

### Left Controller
- `controller_main_left.stl` - Main shell
- `controller_cover_left.stl` - Top cover
- `controller_button_caps.stl` - 4x button caps (A, B, Grip, System)
- `controller_battery_door_left.stl` - Battery compartment door
- `controller_trigger_left.stl` - Trigger lever

### Right Controller
- `controller_main_right.stl` - Main shell (mirrored)
- `controller_cover_right.stl` - Top cover (mirrored)
- `controller_button_caps.stl` - Same as left
- `controller_battery_door_right.stl` - Battery compartment door (mirrored)
- `controller_trigger_right.stl` - Trigger lever (mirrored)

### Receiver Dongle
- `receiver_case.stl` - Sliding case for USB dongle PCB
- `receiver_cap.stl` - End cap

## Printing Recommendations

| Part | Material | Layer Height | Perimeters | Infill | Supports |
|------|----------|--------------|------------|--------|----------|
| HMD Main | PETG | 0.2mm | 3 | 20% | Yes (overhangs) |
| HMD Faceplate | PETG | 0.15mm | 3 | 100% | No |
| Controller Main | PETG | 0.2mm | 3 | 25% | Yes |
| Controller Cover | PETG | 0.2mm | 3 | 20% | No |
| Button Caps | PETG/TPU | 0.15mm | 3 | 100% | No |
| Battery Door | PETG | 0.2mm | 3 | 20% | No |
| Receiver Case | PETG | 0.2mm | 3 | 30% | No |

**PETG recommended** for heat resistance (ESP32 gets warm) and durability.
**TPU** for button caps gives better tactile feel.

## Design Files

Source CAD files (FreeCAD .FCStd or Fusion 360 .f3d) available in the repository root:
- `cad/hmd.fcstd`
- `cad/controller_left.fcstd`
- `cad/controller_right.fcstd`
- `cad/receiver.fcstd`

## Printing Service

If you don't have a 3D printer:
- **Local makerspaces/libraries** often have printers
- **Online services**: PCBWay 3D printing, JLC3D, Craftcloud, Treatstock
- **Community**: r/PrintMyThing, Discord 3D printing servers

Estimated print time: ~15-20 hours total
Estimated filament: ~250g PETG + ~20g TPU

## Assembly Hardware

- M3×8mm screws (×20) - enclosure assembly
- M3 heat-set inserts (×10) - for repeated disassembly
- M2.5×6mm screws (×8) - PCB mounting
- Small magnets (3×1mm, ×4) - battery door latch (optional)