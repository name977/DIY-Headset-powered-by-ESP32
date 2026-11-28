#ifndef USB_PROTOCOL_H
#define USB_PROTOCOL_H

#include <Arduino.h>
#include "config.h"

// ============================================================================
// USB Serial Protocol Definitions
// Compatible with HadesVR / OpenVR serial drivers
// ============================================================================

// Packet synchronization
#define PKT_SYNC_BYTE         0xAA
#define PKT_SYNC_BYTE2        0x55  // Secondary sync for robustness

// Packet Types
#define PKT_TYPE_IMU_DATA     0x01  // Quaternion + timestamp
#define PKT_TYPE_BUTTON       0x02  // Button state change
#define PKT_TYPE_STATUS       0x03  // Device status/info
#define PKT_TYPE_CALIBRATION  0x04  // Calibration data
#define PKT_TYPE_ACK          0x05  // Command acknowledgment
#define PKT_TYPE_COMMAND      0xF0  // Host-to-device commands

// Command Codes (Host -> Device)
#define CMD_RECENTER          0x01  // Recenter orientation
#define CMD_SET_IR_BRIGHTNESS 0x02  // Set IR LED brightness
#define CMD_GET_STATUS        0x03  // Request status packet
#define CMD_CALIBRATE_START   0x04  // Start calibration
#define CMD_CALIBRATE_STOP    0x05  // Stop calibration
#define CMD_FACTORY_RESET     0x06  // Factory reset
#define CMD_GET_VERSION       0x07  // Get firmware version

// Device IDs (for multi-device support)
#define DEV_ID_HMD            0x01
#define DEV_ID_CONTROLLER_L   0x02
#define DEV_ID_CONTROLLER_R   0x03
#define DEV_ID_RECEIVER       0x04

// ============================================================================
// Binary Packet Structures (Packed)
// ============================================================================

#pragma pack(push, 1)

// IMU Data Packet (26 bytes)
struct ImuPacket {
    uint8_t sync;           // 0xAA
    uint8_t type;           // PKT_TYPE_IMU_DATA
    uint16_t sequence;      // Incrementing sequence number
    uint32_t timestamp_us;  // Microseconds since boot
    float qw;               // Quaternion W (real)
    float qx;               // Quaternion X
    float qy;               // Quaternion Y
    float qz;               // Quaternion Z
    uint8_t buttons;        // Button bitmask (bit 0 = recenter)
    uint8_t checksum;       // XOR of all bytes except sync
};

// Button Event Packet (8 bytes)
struct ButtonPacket {
    uint8_t sync;           // 0xAA
    uint8_t type;           // PKT_TYPE_BUTTON
    uint16_t sequence;      // Sequence number
    uint32_t timestamp_us;  // Timestamp
    uint8_t button_id;      // Button identifier
    uint8_t state;          // 0=released, 1=pressed
    uint8_t checksum;
};

// Status Packet (16 bytes)
struct StatusPacket {
    uint8_t sync;           // 0xAA
    uint8_t type;           // PKT_TYPE_STATUS
    uint16_t sequence;
    uint32_t timestamp_us;
    uint8_t device_id;      // DEV_ID_HMD
    uint8_t fw_version_major;
    uint8_t fw_version_minor;
    uint8_t fw_version_patch;
    uint32_t uptime_ms;
    uint16_t packet_rate_hz;
    uint8_t imu_status;     // 0=ok, 1=error, 2=calibrating
    uint8_t checksum;
};

// Calibration Packet (variable)
struct CalibrationPacket {
    uint8_t sync;
    uint8_t type;           // PKT_TYPE_CALIBRATION
    uint16_t sequence;
    uint32_t timestamp_us;
    uint8_t cal_type;       // 0=accel, 1=gyro, 2=mag
    uint8_t cal_status;     // 0=incomplete, 1=complete, 2=failed
    float offset_x;
    float offset_y;
    float offset_z;
    uint8_t checksum;
};

// Command Packet (Host -> Device, 8 bytes)
struct CommandPacket {
    uint8_t sync;
    uint8_t type;           // PKT_TYPE_COMMAND
    uint16_t sequence;
    uint8_t command;        // CMD_*
    uint8_t param1;
    uint8_t param2;
    uint8_t checksum;
};

// Acknowledgment Packet (8 bytes)
struct AckPacket {
    uint8_t sync;
    uint8_t type;           // PKT_TYPE_ACK
    uint16_t sequence;
    uint8_t command;        // Command being acknowledged
    uint8_t status;         // 0=success, 1=error, 2=invalid cmd
    uint8_t reserved;
    uint8_t checksum;
};

#pragma pack(pop)

// ============================================================================
// CSV Protocol (Human-readable, for debugging)
// ============================================================================

// CSV Format:
// HMD,<seq>,<timestamp_us>,<qw>,<qx>,<qy>,<qz>,<buttons>\n
// BTN,<seq>,<timestamp_us>,<button_id>,<state>\n
// STS,<seq>,<timestamp_us>,<dev_id>,<fw_major>,<fw_minor>,<fw_patch>,<uptime_ms>,<rate_hz>,<imu_status>\n

// ============================================================================
// Utility Functions
// ============================================================================

// Calculate XOR checksum
static inline uint8_t calculateChecksum(const uint8_t* data, size_t len) {
    uint8_t checksum = 0;
    for (size_t i = 0; i < len; i++) {
        checksum ^= data[i];
    }
    return checksum;
}

// Verify packet checksum
static inline bool verifyChecksum(const uint8_t* data, size_t len) {
    if (len < 2) return false;
    uint8_t calc = calculateChecksum(data, len - 1);
    return calc == data[len - 1];
}

// Build IMU packet
static inline void buildImuPacket(ImuPacket* pkt, uint16_t seq, uint32_t timestamp,
                                   float qw, float qx, float qy, float qz, uint8_t buttons) {
    pkt->sync = PKT_SYNC_BYTE;
    pkt->type = PKT_TYPE_IMU_DATA;
    pkt->sequence = seq;
    pkt->timestamp_us = timestamp;
    pkt->qw = qw;
    pkt->qx = qx;
    pkt->qy = qy;
    pkt->qz = qz;
    pkt->buttons = buttons;
    pkt->checksum = calculateChecksum((uint8_t*)pkt + 1, sizeof(ImuPacket) - 2); // Skip sync
}

// Build button packet
static inline void buildButtonPacket(ButtonPacket* pkt, uint16_t seq, uint32_t timestamp,
                                      uint8_t button_id, uint8_t state) {
    pkt->sync = PKT_SYNC_BYTE;
    pkt->type = PKT_TYPE_BUTTON;
    pkt->sequence = seq;
    pkt->timestamp_us = timestamp;
    pkt->button_id = button_id;
    pkt->state = state;
    pkt->checksum = calculateChecksum((uint8_t*)pkt + 1, sizeof(ButtonPacket) - 2);
}

// Build status packet
static inline void buildStatusPacket(StatusPacket* pkt, uint16_t seq, uint32_t timestamp,
                                      uint8_t dev_id, uint8_t major, uint8_t minor, uint8_t patch,
                                      uint32_t uptime, uint16_t rate, uint8_t imu_status) {
    pkt->sync = PKT_SYNC_BYTE;
    pkt->type = PKT_TYPE_STATUS;
    pkt->sequence = seq;
    pkt->timestamp_us = timestamp;
    pkt->device_id = dev_id;
    pkt->fw_version_major = major;
    pkt->fw_version_minor = minor;
    pkt->fw_version_patch = patch;
    pkt->uptime_ms = uptime;
    pkt->packet_rate_hz = rate;
    pkt->imu_status = imu_status;
    pkt->checksum = calculateChecksum((uint8_t*)pkt + 1, sizeof(StatusPacket) - 2);
}

// Build ACK packet
static inline void buildAckPacket(AckPacket* pkt, uint16_t seq, uint8_t command, uint8_t status) {
    pkt->sync = PKT_SYNC_BYTE;
    pkt->type = PKT_TYPE_ACK;
    pkt->sequence = seq;
    pkt->command = command;
    pkt->status = status;
    pkt->reserved = 0;
    pkt->checksum = calculateChecksum((uint8_t*)pkt + 1, sizeof(AckPacket) - 2);
}

// Parse command packet
static inline bool parseCommandPacket(const uint8_t* data, size_t len, CommandPacket* cmd) {
    if (len != sizeof(CommandPacket)) return false;
    if (data[0] != PKT_SYNC_BYTE) return false;
    if (data[1] != PKT_TYPE_COMMAND) return false;
    if (!verifyChecksum(data, len)) return false;

    memcpy(cmd, data, sizeof(CommandPacket));
    return true;
}

// ============================================================================
// CSV Output Functions
// ============================================================================

// Output IMU data as CSV line
static inline void sendImuCSV(uint16_t seq, uint32_t timestamp,
                               float qw, float qx, float qy, float qz, uint8_t buttons) {
    Serial.printf("HMD,%u,%lu,%.6f,%.6f,%.6f,%.6f,%u\n",
                  seq, timestamp, qw, qx, qy, qz, buttons);
}

// Output button event as CSV line
static inline void sendButtonCSV(uint16_t seq, uint32_t timestamp,
                                  uint8_t button_id, uint8_t state) {
    Serial.printf("BTN,%u,%lu,%u,%u\n", seq, timestamp, button_id, state);
}

// Output status as CSV line
static inline void sendStatusCSV(uint16_t seq, uint32_t timestamp,
                                  uint8_t dev_id, uint8_t major, uint8_t minor, uint8_t patch,
                                  uint32_t uptime, uint16_t rate, uint8_t imu_status) {
    Serial.printf("STS,%u,%lu,%u,%u,%u,%u,%lu,%u,%u\n",
                  seq, timestamp, dev_id, major, minor, patch, uptime, rate, imu_status);
}

#endif // USB_PROTOCOL_H