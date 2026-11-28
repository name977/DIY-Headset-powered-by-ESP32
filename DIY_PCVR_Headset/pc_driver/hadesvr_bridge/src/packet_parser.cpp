#include "packet_parser.h"
#include <cstring>
#include <iostream>

PacketParser::PacketParser() {
    _controllers[0].controller_id = 0x02;  // Left
    _controllers[1].controller_id = 0x03;  // Right
}

bool PacketParser::verifyChecksum(const uint8_t* data, size_t len) {
    if (len < 2) return false;
    uint8_t sum = 0;
    for (size_t i = 1; i < len - 1; i++) {  // Skip sync byte
        sum ^= data[i];
    }
    return sum == data[len - 1];
}

int PacketParser::getControllerIndex(uint8_t id) const {
    if (id == 0x02) return 0;
    if (id == 0x03) return 1;
    return -1;
}

bool PacketParser::parse(const uint8_t* data, size_t len) {
    if (!data || len < 2) {
        _parseErrors++;
        return false;
    }

    if (data[0] != 0xAA) {
        _parseErrors++;
        return false;
    }

    if (!verifyChecksum(data, len)) {
        _checksumErrors++;
        return false;
    }

    uint8_t type = data[1];
    bool success = false;

    switch (type) {
        case 0x01: success = parseHMDImu(data); break;
        case 0x02: success = parseHMDButton(data); break;
        case 0x03: success = parseHMDStatus(data); break;
        case 0x10: success = parseFwdControllerImu(data); break;
        case 0x11: success = parseFwdControllerInput(data); break;
        case 0x12: success = parseFwdControllerBattery(data); break;
        case 0x13: success = parseFwdControllerStatus(data); break;
        default:
            if (_statusCallback) {
                _statusCallback("Unknown packet type: 0x" + std::to_string(type));
            }
            _parseErrors++;
            return false;
    }

    if (success) _packetsParsed++;
    else _parseErrors++;

    return success;
}

bool PacketParser::parseHMDImu(const uint8_t* data) {
    if (sizeof(HMDImuPacket) != 26) return false;  // Compile-time check

    const HMDImuPacket* pkt = reinterpret_cast<const HMDImuPacket*>(data);

    _latestHMD.sequence = pkt->sequence;
    _latestHMD.timestamp_us = pkt->timestamp_us;
    _latestHMD.qw = pkt->qw;
    _latestHMD.qx = pkt->qx;
    _latestHMD.qy = pkt->qy;
    _latestHMD.qz = pkt->qz;
    _latestHMD.buttons = pkt->buttons;
    _latestHMD.valid = true;

    if (_hmdCallback) _hmdCallback(_latestHMD);
    return true;
}

bool PacketParser::parseHMDButton(const uint8_t* data) {
    // Button events are handled via callback if needed
    // For now just acknowledge
    return true;
}

bool PacketParser::parseHMDStatus(const uint8_t* data) {
    if (_statusCallback) {
        const HMDStatusPacket* pkt = reinterpret_cast<const HMDStatusPacket*>(data);
        _statusCallback("HMD Status: FW v" + std::to_string(pkt->fw_major) + "." +
                       std::to_string(pkt->fw_minor) + "." + std::to_string(pkt->fw_patch) +
                       ", Rate: " + std::to_string(pkt->packet_rate_hz) + "Hz, IMU: " +
                       (pkt->imu_status == 0 ? "OK" : "ERROR"));
    }
    return true;
}

bool PacketParser::parseFwdControllerImu(const uint8_t* data) {
    const FwdControllerImuPacket* pkt = reinterpret_cast<const FwdControllerImuPacket*>(data);
    int idx = getControllerIndex(pkt->controller_id);
    if (idx < 0) return false;

    ParsedControllerData& ctrl = _controllers[idx];
    ctrl.sequence = pkt->sequence;
    ctrl.timestamp_us = pkt->timestamp_us;
    ctrl.qw = pkt->qw;
    ctrl.qx = pkt->qx;
    ctrl.qy = pkt->qy;
    ctrl.qz = pkt->qz;
    ctrl.imu_accuracy = pkt->accuracy;
    ctrl.rssi = (int8_t)(pkt->rssi - 128);
    ctrl.has_imu = true;
    ctrl.valid = true;

    if (_controllerCallback) _controllerCallback(ctrl);
    return true;
}

bool PacketParser::parseFwdControllerInput(const uint8_t* data) {
    const FwdControllerInputPacket* pkt = reinterpret_cast<const FwdControllerInputPacket*>(data);
    int idx = getControllerIndex(pkt->controller_id);
    if (idx < 0) return false;

    ParsedControllerData& ctrl = _controllers[idx];
    ctrl.sequence = pkt->sequence;
    ctrl.timestamp_us = pkt->timestamp_us;
    ctrl.thumbstick_x = pkt->thumbstick_x;
    ctrl.thumbstick_y = pkt->thumbstick_y;
    ctrl.trigger = pkt->trigger;
    ctrl.buttons = pkt->buttons;
    ctrl.rssi = (int8_t)(pkt->rssi - 128);
    ctrl.has_inputs = true;
    ctrl.valid = true;

    if (_controllerCallback) _controllerCallback(ctrl);
    return true;
}

bool PacketParser::parseFwdControllerBattery(const uint8_t* data) {
    const FwdControllerBatteryPacket* pkt = reinterpret_cast<const FwdControllerBatteryPacket*>(data);
    int idx = getControllerIndex(pkt->controller_id);
    if (idx < 0) return false;

    ParsedControllerData& ctrl = _controllers[idx];
    ctrl.sequence = pkt->sequence;
    ctrl.timestamp_us = pkt->timestamp_us;
    ctrl.battery_mv = pkt->voltage_mv;
    ctrl.battery_percent = pkt->percent;
    ctrl.charging = pkt->charging;
    ctrl.rssi = (int8_t)(pkt->rssi - 128);
    ctrl.has_battery = true;
    ctrl.valid = true;

    return true;
}

bool PacketParser::parseFwdControllerStatus(const uint8_t* data) {
    const FwdControllerStatusPacket* pkt = reinterpret_cast<const FwdControllerStatusPacket*>(data);
    int idx = getControllerIndex(pkt->controller_id);
    if (idx < 0) return false;

    ParsedControllerData& ctrl = _controllers[idx];
    ctrl.sequence = pkt->sequence;
    ctrl.timestamp_us = pkt->timestamp_us;
    ctrl.fw_major = pkt->fw_major;
    ctrl.fw_minor = pkt->fw_minor;
    ctrl.fw_patch = pkt->fw_patch;
    ctrl.uptime_ms = pkt->uptime_ms;
    ctrl.packet_rate_hz = pkt->packet_rate_hz;
    ctrl.imu_status = pkt->imu_status;
    ctrl.rssi = (int8_t)(pkt->rssi - 128);
    ctrl.has_status = true;
    ctrl.valid = true;

    if (_statusCallback) {
        _statusCallback("Controller " + std::string(pkt->controller_id == 0x02 ? "L" : "R") +
                       " Status: FW v" + std::to_string(pkt->fw_major) + "." +
                       std::to_string(pkt->fw_minor) + ", Rate: " +
                       std::to_string(pkt->packet_rate_hz) + "Hz, RSSI: " +
                       std::to_string((int8_t)(pkt->rssi - 128)) + "dBm");
    }
    return true;
}

const ParsedControllerData* PacketParser::getController(uint8_t id) const {
    int idx = getControllerIndex(id);
    if (idx >= 0) return &_controllers[idx];
    return nullptr;
}