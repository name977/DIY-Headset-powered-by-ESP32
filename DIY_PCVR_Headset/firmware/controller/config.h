#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// Controller Firmware Configuration
// ============================================================================

// Firmware Version
#define FIRMWARE_VERSION "1.0.0"

// Device ID (0x02 = Left, 0x03 = Right - set via define or EEPROM)
// #define CONTROLLER_SIDE_LEFT   // Uncomment for left controller
// #define CONTROLLER_SIDE_RIGHT  // Uncomment for right controller

#ifdef CONTROLLER_SIDE_LEFT
#define DEVICE_ID 0x02
#define DEVICE_NAME "DIY_Controller_L"
#else
#define DEVICE_ID 0x03
#define DEVICE_NAME "DIY_Controller_R"
#endif

// ============================================================================
// Pin Definitions (ESP32-S3)
// ============================================================================

// BNO085 I2C Pins
#define BNO085_I2C_SDA      20
#define BNO085_I2C_SCL      19
#define BNO085_INT_PIN      18
#define BNO085_RST_PIN      17

// I2C Settings
#define BNO085_I2C_FREQ     400000  // 400kHz Fast Mode
#define BNO085_I2C_ADDR     0x4A    // Default address (ADR=0)

// Analog Inputs (ADC1 pins only - ADC2 not usable with WiFi)
#define THUMBSTICK_X_PIN    16  // ADC1_CH5
#define THUMBSTICK_Y_PIN    15  // ADC1_CH4
#define TRIGGER_PIN         14  // ADC1_CH6
#define BATTERY_PIN         4   // ADC1_CH3 (via voltage divider)

// Digital Buttons (with internal pull-up)
#define THUMBSTICK_CLICK_PIN 13
#define BUTTON_A_PIN        12
#define BUTTON_B_PIN        11
#define GRIP_BUTTON_PIN     10
#define SYSTEM_BUTTON_PIN   9

// IR LEDs
#define IR_LED_1_PIN        8   // Front
#define IR_LED_2_PIN        7   // Side
#define IR_LED_3_PIN        6   // Back/Top

// Status LED
#define STATUS_LED_PIN      2

// Pairing Button
#define PAIRING_BUTTON_PIN  3

// Power
#define POWER_SWITCH_PIN    1   // Not used - hardware switch

// ============================================================================
// BNO085 Configuration
// ============================================================================

#define BNO085_GAME_ROTATION_VECTOR_RATE  200  // 200Hz for controllers
#define BNO085_ROTATION_VECTOR_RATE       100
#define BNO085_ACCELEROMETER_RATE         200
#define BNO085_GYROSCOPE_RATE             200
#define BNO085_MAGNETOMETER_RATE          50

#define BNO085_PRIMARY_REPORT  GAME_ROTATION_VECTOR

// ============================================================================
// Wireless Configuration
// ============================================================================

// Wireless Mode: 0 = ESP-NOW, 1 = WiFi UDP
#define WIRELESS_MODE_ESPNOW  0
#define WIRELESS_MODE_WIFI    1
#define WIRELESS_MODE         WIRELESS_MODE_ESPNOW

// ESP-NOW Settings
#define ESPNOW_CHANNEL        1
#define ESPNOW_SEND_RATE_HZ   200
#define ESPNOW_MAX_RETRIES    3

// WiFi UDP Settings (if used)
#define WIFI_SSID             "VR_Controller_AP"
#define WIFI_PASSWORD         "vrcontroller123"
#define WIFI_UDP_PORT         8888
#define WIFI_UDP_SEND_RATE_HZ 200

// Receiver MAC Address (set after pairing)
// uint8_t RECEIVER_MAC[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};

// ============================================================================
// Analog Input Calibration
// ============================================================================

// Thumbstick Center (12-bit ADC: 0-4095)
#define THUMBSTICK_CENTER_X   2048
#define THUMBSTICK_CENTER_Y   2048
#define THUMBSTICK_DEADZONE   150
#define THUMBSTICK_MAX_RADIUS 1800

// Trigger Range
#define TRIGGER_MIN           300   // Rest position
#define TRIGGER_MAX           3800  // Fully pressed

// Battery Voltage Divider (100k/100k = 2:1 ratio)
// ADC reads half of battery voltage
#define BATTERY_DIVIDER_RATIO 2.0
#define BATTERY_MIN_VOLTAGE   3.3   // 0%
#define BATTERY_MAX_VOLTAGE   4.2   // 100%

// ============================================================================
// Packet Protocol
// ============================================================================

#define PACKET_SYNC_BYTE      0xAA
#define MAX_PACKET_RATE_HZ    200
#define MIN_PACKET_INTERVAL_US (1000000 / MAX_PACKET_RATE_HZ)

// Packet Types
#define PKT_TYPE_IMU          0x01
#define PKT_TYPE_INPUTS       0x02
#define PKT_TYPE_BATTERY      0x03
#define PKT_TYPE_STATUS       0x04
#define PKT_TYPE_PAIRING      0x05

// Button Bitmasks (for input packet)
#define BTN_THUMBSTICK_CLICK  (1 << 0)
#define BTN_A                 (1 << 1)
#define BTN_B                 (1 << 2)
#define BTN_GRIP              (1 << 3)
#define BTN_SYSTEM            (1 << 4)

// ============================================================================
// Power Management
// ============================================================================

#define DEEP_SLEEP_TIMEOUT_MS  300000  // 5 minutes no activity -> sleep
#define BATTERY_CHECK_INTERVAL 5000    // Check battery every 5s
#define LOW_BATTERY_THRESHOLD  15      // Percent

// ============================================================================
// Debug
// ============================================================================

#define DEBUG_SERIAL        0
#define DEBUG_PACKETS       0
#define DEBUG_TIMING        0
#define DEBUG_ANALOG        0

#endif // CONFIG_H