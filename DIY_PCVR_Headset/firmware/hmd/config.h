#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// HMD Firmware Configuration
// ============================================================================

// Firmware Version
#define FIRMWARE_VERSION "1.0.0"
#define DEVICE_NAME "DIY_HMD"

// ============================================================================
// Pin Definitions (ESP32-S3-DevKitC-1)
// ============================================================================

// BNO085 SPI Pins
#define BNO085_SPI_MOSI     20
#define BNO085_SPI_MISO     19
#define BNO085_SPI_SCLK     18
#define BNO085_SPI_CS       17
#define BNO085_INT_PIN      16
#define BNO085_RST_PIN      15

// IR LED Control
#define IR_LED_MOSFET_GATE  14

// Recenter Button
#define RECENTER_BUTTON_PIN 13

// Optional Display (ST7789 SPI)
#define DISPLAY_SPI_MOSI    20  // Shared with BNO085 MOSI
#define DISPLAY_SPI_SCLK    18  // Shared with BNO085 SCLK
#define DISPLAY_CS          11
#define DISPLAY_DC          12
#define DISPLAY_RST         10
#define DISPLAY_BL          9

// ============================================================================
// BNO085 Configuration
// ============================================================================

// SPI Settings
#define BNO085_SPI_FREQUENCY  3000000  // 3 MHz SPI clock
#define BNO085_SPI_MODE       SPI_MODE0

// Report Rates (Hz) - BNO085 maximums
#define BNO085_GAME_ROTATION_VECTOR_RATE  500  // 500Hz - fused quaternion (no mag)
#define BNO085_ROTATION_VECTOR_RATE       400  // 400Hz - fused quaternion (with mag)
#define BNO085_ACCELEROMETER_RATE         500
#define BNO085_GYROSCOPE_RATE             500
#define BNO085_MAGNETOMETER_RATE          100

// Use GAME_ROTATION_VECTOR for VR (no magnetic distortion)
// Use ROTATION_VECTOR if you need absolute heading
#define BNO085_PRIMARY_REPORT  GAME_ROTATION_VECTOR

// Calibration
#define BNO085_CALIBRATION_SAMPLES  1000
#define BNO085_AUTO_CALIBRATE       true

// ============================================================================
// USB Serial Protocol
// ============================================================================

// Baud rate (ignored for native USB CDC, but kept for compatibility)
#define USB_BAUD_RATE       115200

// Packet format: Binary (lowest latency) or CSV (debugging)
#define USE_BINARY_PROTOCOL 1

// Binary Packet Structure:
// [SYNC: 0xAA][TYPE: 0x01][SEQ: uint16][TIMESTAMP: uint32][QUAT: 4x float32][BUTTON: uint8][CHECKSUM: uint8]
// Total: 1 + 1 + 2 + 4 + 16 + 1 + 1 = 26 bytes

// CSV Packet Format:
// "HMD,seq,timestamp,qw,qx,qy,qz,button\n"

// Packet Types
#define PKT_TYPE_HMD_IMU    0x01
#define PKT_TYPE_HMD_BUTTON 0x02
#define PKT_TYPE_HMD_STATUS 0x03

// Maximum packet rate
#define MAX_PACKET_RATE_HZ  500
#define MIN_PACKET_INTERVAL_US (1000000 / MAX_PACKET_RATE_HZ)

// ============================================================================
// IR LED Configuration
// ============================================================================

#define IR_LED_PWM_FREQUENCY   1000  // 1kHz PWM for brightness control
#define IR_LED_PWM_RESOLUTION  8     // 8-bit (0-255)
#define IR_LED_PWM_CHANNEL     0
#define IR_LED_DEFAULT_BRIGHTNESS 200  // 0-255

// ============================================================================
// Recenter Button
// ============================================================================

#define RECENTER_DEBOUNCE_MS    50
#define RECENTER_HOLD_MS        1000  // Hold for 1s to trigger factory reset

// ============================================================================
// Display Configuration (Optional)
// ============================================================================

#define DISPLAY_WIDTH       240
#define DISPLAY_HEIGHT      240
#define DISPLAY_ROTATION    2  // 0-3
#define DISPLAY_SPI_FREQ    40000000  // 40 MHz

// ============================================================================
// Timing & Performance
// ============================================================================

// Main loop target frequency
#define MAIN_LOOP_HZ        1000

// Watchdog timeout
#define WDT_TIMEOUT_MS      5000

// ============================================================================
// Debug & Logging
// ============================================================================

#define DEBUG_SERIAL        0  // Set to 1 for verbose debug output
#define DEBUG_PACKETS       0  // Log every packet
#define DEBUG_TIMING        0  // Log loop timing

// ============================================================================
// Derived Constants (Do Not Modify)
// ============================================================================

#define PACKET_SIZE_BINARY  26
#define PACKET_SYNC_BYTE    0xAA

#endif // CONFIG_H