#pragma once

#include <cstdint>
#include <functional>
#include <vector>
#include <string>

// ============================================================================
// Packet Parser - Parses binary packets from HMD/Controller/Receiver
// ============================================================================

#pragma pack(push, 1)

// HMD IMU Packet (from HMD directly via USB)
struct HMDImuPacket {
    uint8_t sync;           // 0xAA
    uint8_t type;           // 0x01
    uint16_t sequence;
    uint32_t timestamp_us;
    float qw, qx, qy, qz;
    uint8_t buttons;
    uint8_t checksum;
};

// HMD Button Packet
struct HMDButtonPacket {
    uint8_t sync;
    uint8_t type;           // 0x02
    uint16_t sequence;
    uint32_t timestamp_us;
    uint8_t button_id;
    uint8_t state;
    uint8_t checksum;
};

// HMD Status Packet
struct HMDStatusPacket {
    uint8_t sync;
    uint8_t type;           // 0x03
    uint16_t sequence;
    uint32_t timestamp_us;
    uint8_t device_id;
    uint8_t fw_major, fw_minor, fw_patch;
    uint32_t uptime_ms;
    uint16_t packet_rate_hz;
    uint8_t imu_status;
    uint8_t checksum;
};

// Forwarded Controller IMU Packet (from Receiver)
struct FwdControllerImuPacket {
    uint8_t sync;           // 0xAA
    uint8_t type;           // 0x10
    uint8_t controller_id;  // 0x02=L, 0x03=R
    uint8_t sequence;
    uint32_t timestamp_us;
    float qw, qx, qy, qz;
    uint8_t accuracy;
    uint8_t rssi;
    uint8_t checksum;
};

// Forwarded Controller Input Packet
struct FwdControllerInputPacket {
    uint8_t sync;
    uint8_t type;           // 0x11
    uint8_t controller_id;
    uint8_t sequence;
    uint32_t timestamp_us;
    int16_t thumbstick_x, thumbstick_y;
    uint16_t trigger;
    uint8_t buttons;
    uint8_t rssi;
    uint8_t checksum;
};

// Forwarded Controller Battery Packet
struct FwdControllerBatteryPacket {
    uint8_t sync;
    uint8_t type;           // 0x12
    uint8_t controller_id;
    uint8_t sequence;
    uint32_t timestamp_us;
    uint16_t voltage_mv;
    uint8_t percent;
    uint8_t charging;
    uint8_t rssi;
    uint8_t checksum;
};

// Forwarded Controller Status Packet
struct FwdControllerStatusPacket {
    uint8_t sync;
    uint8_t type;           // 0x13
    uint8_t controller_id;
    uint8_t sequence;
    uint32_t timestamp_us;
    uint8_t fw_major, fw_minor, fw_patch;
    uint32_t uptime_ms;
    uint16_t packet_rate_hz;
    uint8_t imu_status;
    uint8_t rssi;
    uint8_t checksum;
};

#pragma pack(pop)

// Parsed data structures (host-endian, validated)
struct ParsedHMDData {
    uint16_t sequence = 0;
    uint32_t timestamp_us = 0;
    float qw = 1.0f, qx = 0.0f, qy = 0.0f, qz = 0.0f;
    uint8_t buttons = 0;
    bool valid = false;
};

struct ParsedControllerData {
    uint8_t controller_id = 0;  // 0x02=L, 0x03=R
    uint8_t sequence = 0;
    uint32_t timestamp_us = 0;

    // IMU
    float qw = 1.0f, qx = 0.0f, qy = 0.0f, qz = 0.0f;
    uint8_t imu_accuracy = 0;

    // Inputs
    int16_t thumbstick_x = 0, thumbstick_y = 0;
    uint16_t trigger = 0;
    uint8_t buttons = 0;

    // Battery
    uint16_t battery_mv = 0;
    uint8_t battery_percent = 0;
    bool charging = false;

    // Signal
    int8_t rssi = 0;

    // Status
    uint8_t fw_major = 0, fw_minor = 0, fw_patch = 0;
    uint32_t uptime_ms = 0;
    uint16_t packet_rate_hz = 0;
    uint8_t imu_status = 0;

    bool has_imu = false;
    bool has_inputs = false;
    bool has_battery = false;
    bool has_status = false;
    bool valid = false;
};

class PacketParser {
public:
    using HMDCallback = std::function<void(const ParsedHMDData&)>;
    using ControllerCallback = std::function<void(const ParsedControllerData&)>;
    using StatusCallback = std::function<void(const std::string&)>;

    PacketParser();

    void setHMDCallback(HMDCallback cb) { _hmdCallback = cb; }
    void setControllerCallback(ControllerCallback cb) { _controllerCallback = cb; }
    void setStatusCallback(StatusCallback cb) { _statusCallback = cb; }

    // Parse raw packet data
    bool parse(const uint8_t* data, size_t len);

    // Get latest parsed data
    const ParsedHMDData& getLatestHMD() const { return _latestHMD; }
    const ParsedControllerData* getController(uint8_t id) const;

    // Statistics
    uint32_t getPacketsParsed() const { return _packetsParsed; }
    uint32_t getChecksumErrors() const { return _checksumErrors; }
    uint32_t getParseErrors() const { return _parseErrors; }

private:
    HMDCallback _hmdCallback;
    ControllerCallback _controllerCallback;
    StatusCallback _statusCallback;

    ParsedHMDData _latestHMD;
    ParsedControllerData _controllers[2];  // Index 0=Left(0x02), 1=Right(0x03)

    uint32_t _packetsParsed = 0;
    uint32_t _checksumErrors = 0;
    uint32_t _parseErrors = 0;

    bool verifyChecksum(const uint8_t* data, size_t len);
    int getControllerIndex(uint8_t id) const;

    bool parseHMDImu(const uint8_t* data);
    bool parseHMDButton(const uint8_t* data);
    bool parseHMDStatus(const uint8_t* data);
    bool parseFwdControllerImu(const uint8_t* data);
    bool parseFwdControllerInput(const uint8_t* data);
    bool parseFwdControllerBattery(const uint8_t* data);
    bool parseFwdControllerStatus(const uint8_t* data);
};