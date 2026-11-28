#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <Arduino.h>
#include "config.h"

// ============================================================================
// Controller Packet Protocol (ESP-NOW / WiFi UDP)
// Compatible with HadesVR controller specification
// ============================================================================

#pragma pack(push, 1)

// IMU Data Packet (28 bytes)
struct ControllerImuPacket {
    uint8_t sync;           // 0xAA
    uint8_t type;           // PKT_TYPE_IMU
    uint8_t device_id;      // DEVICE_ID (0x02=L, 0x03=R)
    uint8_t sequence;       // Incrementing sequence
    uint32_t timestamp_us;  // Microseconds since boot
    float qw;               // Quaternion W
    float qx;               // Quaternion X
    float qy;               // Quaternion Y
    float qz;               // Quaternion Z
    uint8_t accuracy;       // 0-3
    uint8_t checksum;       // XOR checksum
};

// Inputs Packet (16 bytes)
struct ControllerInputPacket {
    uint8_t sync;           // 0xAA
    uint8_t type;           // PKT_TYPE_INPUTS
    uint8_t device_id;
    uint8_t sequence;
    uint32_t timestamp_us;
    int16_t thumbstick_x;   // -32768 to 32767 (centered at 0)
    int16_t thumbstick_y;   // -32768 to 32767
    uint16_t trigger;       // 0-65535
    uint8_t buttons;        // Bitmask
    uint8_t checksum;
};

// Battery Packet (12 bytes)
struct ControllerBatteryPacket {
    uint8_t sync;
    uint8_t type;           // PKT_TYPE_BATTERY
    uint8_t device_id;
    uint8_t sequence;
    uint32_t timestamp_us;
    uint16_t voltage_mv;    // Battery voltage in mV
    uint8_t percent;        // 0-100
    uint8_t charging;       // 0/1
    uint8_t checksum;
};

// Status Packet (16 bytes)
struct ControllerStatusPacket {
    uint8_t sync;
    uint8_t type;           // PKT_TYPE_STATUS
    uint8_t device_id;
    uint8_t sequence;
    uint32_t timestamp_us;
    uint8_t fw_major;
    uint8_t fw_minor;
    uint8_t fw_patch;
    uint32_t uptime_ms;
    uint16_t packet_rate_hz;
    uint8_t imu_status;
    uint8_t wireless_mode;
    uint8_t rssi;           // Signal strength
    uint8_t checksum;
};

// Pairing Packet (12 bytes)
struct ControllerPairingPacket {
    uint8_t sync;
    uint8_t type;           // PKT_TYPE_PAIRING
    uint8_t device_id;
    uint8_t sequence;
    uint32_t timestamp_us;
    uint8_t action;         // 0=request, 1=accept, 2=reject
    uint8_t controller_type; // 0=left, 1=right
    uint8_t reserved[2];
    uint8_t checksum;
};

#pragma pack(pop)

// ============================================================================
// Utility Functions
// ============================================================================

static inline uint8_t calculateChecksum(const uint8_t* data, size_t len) {
    uint8_t checksum = 0;
    for (size_t i = 0; i < len; i++) {
        checksum ^= data[i];
    }
    return checksum;
}

static inline bool verifyChecksum(const uint8_t* data, size_t len) {
    if (len < 2) return false;
    return calculateChecksum(data, len - 1) == data[len - 1];
}

// Build IMU packet
static inline void buildImuPacket(ControllerImuPacket* pkt, uint8_t dev_id, uint8_t seq,
                                   uint32_t timestamp, float qw, float qx, float qy, float qz,
                                   uint8_t accuracy) {
    pkt->sync = PACKET_SYNC_BYTE;
    pkt->type = PKT_TYPE_IMU;
    pkt->device_id = dev_id;
    pkt->sequence = seq;
    pkt->timestamp_us = timestamp;
    pkt->qw = qw;
    pkt->qx = qx;
    pkt->qy = qy;
    pkt->qz = qz;
    pkt->accuracy = accuracy;
    pkt->checksum = calculateChecksum((uint8_t*)pkt + 1, sizeof(ControllerImuPacket) - 2);
}

// Build Input packet
static inline void buildInputPacket(ControllerInputPacket* pkt, uint8_t dev_id, uint8_t seq,
                                     uint32_t timestamp, int16_t tx, int16_t ty,
                                     uint16_t trigger, uint8_t buttons) {
    pkt->sync = PACKET_SYNC_BYTE;
    pkt->type = PKT_TYPE_INPUTS;
    pkt->device_id = dev_id;
    pkt->sequence = seq;
    pkt->timestamp_us = timestamp;
    pkt->thumbstick_x = tx;
    pkt->thumbstick_y = ty;
    pkt->trigger = trigger;
    pkt->buttons = buttons;
    pkt->checksum = calculateChecksum((uint8_t*)pkt + 1, sizeof(ControllerInputPacket) - 2);
}

// Build Battery packet
static inline void buildBatteryPacket(ControllerBatteryPacket* pkt, uint8_t dev_id, uint8_t seq,
                                       uint32_t timestamp, uint16_t voltage_mv,
                                       uint8_t percent, uint8_t charging) {
    pkt->sync = PACKET_SYNC_BYTE;
    pkt->type = PKT_TYPE_BATTERY;
    pkt->device_id = dev_id;
    pkt->sequence = seq;
    pkt->timestamp_us = timestamp;
    pkt->voltage_mv = voltage_mv;
    pkt->percent = percent;
    pkt->charging = charging;
    pkt->checksum = calculateChecksum((uint8_t*)pkt + 1, sizeof(ControllerBatteryPacket) - 2);
}

// Build Status packet
static inline void buildStatusPacket(ControllerStatusPacket* pkt, uint8_t dev_id, uint8_t seq,
                                      uint32_t timestamp, uint8_t major, uint8_t minor, uint8_t patch,
                                      uint32_t uptime, uint16_t rate, uint8_t imu_status,
                                      uint8_t wireless_mode, int8_t rssi) {
    pkt->sync = PACKET_SYNC_BYTE;
    pkt->type = PKT_TYPE_STATUS;
    pkt->device_id = dev_id;
    pkt->sequence = seq;
    pkt->timestamp_us = timestamp;
    pkt->fw_major = major;
    pkt->fw_minor = minor;
    pkt->fw_patch = patch;
    pkt->uptime_ms = uptime;
    pkt->packet_rate_hz = rate;
    pkt->imu_status = imu_status;
    pkt->wireless_mode = wireless_mode;
    pkt->rssi = rssi + 128;  // Offset for unsigned
    pkt->checksum = calculateChecksum((uint8_t*)pkt + 1, sizeof(ControllerStatusPacket) - 2);
}

// Build Pairing packet
static inline void buildPairingPacket(ControllerPairingPacket* pkt, uint8_t dev_id, uint8_t seq,
                                       uint32_t timestamp, uint8_t action, uint8_t ctrl_type) {
    pkt->sync = PACKET_SYNC_BYTE;
    pkt->type = PKT_TYPE_PAIRING;
    pkt->device_id = dev_id;
    pkt->sequence = seq;
    pkt->timestamp_us = timestamp;
    pkt->action = action;
    pkt->controller_type = ctrl_type;
    pkt->reserved[0] = 0;
    pkt->reserved[1] = 0;
    pkt->checksum = calculateChecksum((uint8_t*)pkt + 1, sizeof(ControllerPairingPacket) - 2);
}

// ============================================================================
// Receiver-side structures (for PC dongle)
// ============================================================================

// Aggregated packet received by dongle
struct ReceivedControllerData {
    uint8_t device_id;
    uint32_t last_imu_time;
    uint32_t last_input_time;
    uint32_t last_battery_time;
    float qw, qx, qy, qz;
    uint8_t imu_accuracy;
    int16_t thumbstick_x, thumbstick_y;
    uint16_t trigger;
    uint8_t buttons;
    uint16_t battery_mv;
    uint8_t battery_percent;
    uint8_t charging;
    int8_t rssi;
    bool paired;
};

#endif // PROTOCOL_H