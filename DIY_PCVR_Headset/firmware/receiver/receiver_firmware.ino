/*
 * DIY PCVR Receiver Dongle Firmware
 * ESP32-S3 - Receives ESP-NOW from controllers, forwards to PC via USB CDC
 * Compatible with HadesVR / OpenVR serial driver
 */

#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include "protocol.h"

// ============================================================================
// Configuration
// ============================================================================

#define FIRMWARE_VERSION "1.0.0"
#define DEVICE_NAME "DIY_Receiver"

#define ESPNOW_CHANNEL        1
#define STATUS_LED_PIN        2
#define PAIRING_BUTTON_PIN    3

#define SERIAL_BAUD           115200
#define MAX_CONTROLLERS       2

// Packet types from controllers
#define PKT_TYPE_IMU          0x01
#define PKT_TYPE_INPUTS       0x02
#define PKT_TYPE_BATTERY      0x03
#define PKT_TYPE_STATUS       0x04
#define PKT_TYPE_PAIRING      0x05
#define PKT_TYPE_COMMAND      0xF0

// Forwarded packet types to PC
#define FWD_PKT_IMU           0x10
#define FWD_PKT_INPUTS        0x11
#define FWD_PKT_BATTERY       0x12
#define FWD_PKT_STATUS        0x13
#define FWD_PKT_PAIRING       0x14

// ============================================================================
// Data Structures
// ============================================================================

#pragma pack(push, 1)

struct ForwardedImuPacket {
    uint8_t sync;           // 0xAA
    uint8_t type;           // FWD_PKT_IMU
    uint8_t controller_id;  // 0x02=L, 0x03=R
    uint8_t sequence;
    uint32_t timestamp_us;
    float qw, qx, qy, qz;
    uint8_t accuracy;
    uint8_t rssi;
    uint8_t checksum;
};

struct ForwardedInputPacket {
    uint8_t sync;
    uint8_t type;           // FWD_PKT_INPUTS
    uint8_t controller_id;
    uint8_t sequence;
    uint32_t timestamp_us;
    int16_t thumbstick_x, thumbstick_y;
    uint16_t trigger;
    uint8_t buttons;
    uint8_t rssi;
    uint8_t checksum;
};

struct ForwardedBatteryPacket {
    uint8_t sync;
    uint8_t type;           // FWD_PKT_BATTERY
    uint8_t controller_id;
    uint8_t sequence;
    uint32_t timestamp_us;
    uint16_t voltage_mv;
    uint8_t percent;
    uint8_t charging;
    uint8_t rssi;
    uint8_t checksum;
};

struct ForwardedStatusPacket {
    uint8_t sync;
    uint8_t type;           // FWD_PKT_STATUS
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

// ============================================================================
// Controller State Tracking
// ============================================================================

struct ControllerState {
    uint8_t device_id;
    uint8_t mac[6];
    bool paired;
    uint32_t last_seen;
    int8_t rssi;

    // Latest data
    float qw, qx, qy, qz;
    uint8_t imu_accuracy;
    int16_t thumbstick_x, thumbstick_y;
    uint16_t trigger;
    uint8_t buttons;
    uint16_t battery_mv;
    uint8_t battery_percent;
    uint8_t charging;
    uint8_t fw_major, fw_minor, fw_patch;
    uint32_t uptime_ms;
    uint16_t packet_rate_hz;
    uint8_t imu_status;

    // Sequence tracking
    uint8_t last_imu_seq;
    uint8_t last_input_seq;
    uint8_t last_battery_seq;
    uint8_t last_status_seq;
};

ControllerState _controllers[MAX_CONTROLLERS];
int _numControllers = 0;

// ============================================================================
// State Variables
// ============================================================================

bool _pairingMode = false;
uint32_t _pairingStartTime = 0;
uint8_t _ledPattern = 0;  // 0=off, 1=slow blink, 2=fast blink, 3=solid
bool _ledState = false;
uint32_t _lastLedToggle = 0;

uint32_t _lastStatusForward = 0;
uint32_t _packetCount = 0;
uint32_t _lastRateCalc = 0;
uint16_t _forwardRateHz = 0;

// ============================================================================
// Setup
// ============================================================================

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(100);

    Serial.printf("\n\n=== DIY PCVR Receiver Dongle v%s ===\n", FIRMWARE_VERSION);

    // Pins
    pinMode(STATUS_LED_PIN, OUTPUT);
    pinMode(PAIRING_BUTTON_PIN, INPUT_PULLUP);

    // Initialize WiFi for ESP-NOW
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);
    esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);

    Serial.printf("Receiver MAC: %s\n", WiFi.macAddress().c_str());

    // Initialize ESP-NOW
    if (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW init failed!");
        setLEDPattern(2);
        while (true) delay(1000);
    }

    esp_now_register_recv_cb(onRecv);
    esp_now_register_send_cb(onSent);

    Serial.println("Receiver: Ready - Waiting for controllers...");
    setLEDPattern(1);  // Slow blink = waiting
}

void setLEDPattern(uint8_t pattern) {
    _ledPattern = pattern;
    _lastLedToggle = millis();
    _ledState = false;
}

void updateLED() {
    uint32_t now = millis();
    uint32_t interval = 0;

    switch (_ledPattern) {
        case 0: digitalWrite(STATUS_LED_PIN, LOW); return;
        case 1: interval = 500; break;   // Slow blink - no controllers
        case 2: interval = 100; break;   // Fast blink - pairing mode
        case 3: digitalWrite(STATUS_LED_PIN, HIGH); return;  // Solid - connected
    }

    if (now - _lastLedToggle >= interval) {
        _ledState = !_ledState;
        digitalWrite(STATUS_LED_PIN, _ledState ? HIGH : LOW);
        _lastLedToggle = now;
    }
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    uint32_t now = millis();

    // Handle pairing button
    handlePairingButton();

    // Update LED
    updateLED();

    // Check for controller timeout
    checkControllerTimeout();

    // Forward status packets periodically
    if (now - _lastStatusForward >= 1000) {
        forwardAllStatus();
        _lastStatusForward = now;
    }

    // Calculate forward rate
    if (now - _lastRateCalc >= 1000) {
        _forwardRateHz = _packetCount;
        _packetCount = 0;
        _lastRateCalc = now;
    }

    // Process serial commands from PC
    processSerialCommands();

    delay(1);
}

// ============================================================================
// ESP-NOW Receive Callback
// ============================================================================

void onRecv(const uint8_t* mac, const uint8_t* data, int len) {
    if (len < 2 || data[0] != 0xAA) return;

    uint8_t type = data[1];

    // Handle pairing request
    if (type == PKT_TYPE_PAIRING) {
        handlePairingRequest(mac, data, len);
        return;
    }

    // Find or create controller
    ControllerState* ctrl = findController(mac);
    if (!ctrl) {
        // Unknown controller, ignore unless pairing
        return;
    }

    // Update RSSI (approximate from receive)
    ctrl->rssi = WiFi.RSSI();
    ctrl->last_seen = millis();

    // Verify checksum
    if (!verifyChecksum(data, len)) return;

    // Process packet based on type
    switch (type) {
        case PKT_TYPE_IMU:
            processImuPacket(ctrl, data, len);
            break;
        case PKT_TYPE_INPUTS:
            processInputPacket(ctrl, data, len);
            break;
        case PKT_TYPE_BATTERY:
            processBatteryPacket(ctrl, data, len);
            break;
        case PKT_TYPE_STATUS:
            processStatusPacket(ctrl, data, len);
            break;
    }

    _packetCount++;
}

void onSent(const uint8_t* mac, esp_now_send_status_t status) {
    // Could track send failures here
}

// ============================================================================
// Controller Management
// ============================================================================

ControllerState* findController(const uint8_t* mac) {
    for (int i = 0; i < _numControllers; i++) {
        if (memcmp(_controllers[i].mac, mac, 6) == 0) {
            return &_controllers[i];
        }
    }

    // Check if we have a paired slot for this MAC
    for (int i = 0; i < _numControllers; i++) {
        if (!_controllers[i].paired && memcmp(_controllers[i].mac, mac, 6) == 0) {
            return &_controllers[i];
        }
    }

    return nullptr;
}

ControllerState* addController(const uint8_t* mac, uint8_t device_id) {
    if (_numControllers >= MAX_CONTROLLERS) return nullptr;

    ControllerState* ctrl = &_controllers[_numControllers++];
    memset(ctrl, 0, sizeof(ControllerState));
    ctrl->device_id = device_id;
    memcpy(ctrl->mac, mac, 6);
    ctrl->paired = false;
    ctrl->last_seen = millis();
    return ctrl;
}

void checkControllerTimeout() {
    uint32_t now = millis();
    bool anyConnected = false;

    for (int i = 0; i < _numControllers; i++) {
        if (_controllers[i].paired && (now - _controllers[i].last_seen < 2000)) {
            anyConnected = true;
        } else if (_controllers[i].paired && (now - _controllers[i].last_seen >= 2000)) {
            // Controller disconnected
            Serial.printf("Controller %02X disconnected\n", _controllers[i].device_id);
            _controllers[i].paired = false;
        }
    }

    if (anyConnected) {
        setLEDPattern(3);  // Solid
    } else if (_pairingMode) {
        setLEDPattern(2);  // Fast blink
    } else {
        setLEDPattern(1);  // Slow blink
    }
}

// ============================================================================
// Pairing Handling
// ============================================================================

void handlePairingButton() {
    bool currentState = (digitalRead(PAIRING_BUTTON_PIN) == LOW);

    static bool lastState = false;
    static uint32_t pressTime = 0;

    if (currentState && !lastState) {
        pressTime = millis();
        lastState = true;
    } else if (!currentState && lastState) {
        lastState = false;
        uint32_t holdTime = millis() - pressTime;

        if (holdTime >= 3000) {
            // Long press - toggle pairing mode
            if (_pairingMode) {
                stopPairing();
            } else {
                startPairing();
            }
        }
    }
}

void startPairing() {
    _pairingMode = true;
    _pairingStartTime = millis();
    Serial.println("Receiver: Pairing mode STARTED (30s timeout)");
    setLEDPattern(2);
}

void stopPairing() {
    _pairingMode = false;
    Serial.println("Receiver: Pairing mode STOPPED");
    checkControllerTimeout();  // Update LED
}

void handlePairingRequest(const uint8_t* mac, const uint8_t* data, int len) {
    if (!_pairingMode) return;

    ControllerPairingPacket* pkt = (ControllerPairingPacket*)data;

    // Check if we already have this controller
    ControllerState* ctrl = findController(mac);
    if (!ctrl) {
        ctrl = addController(mac, pkt->device_id);
        if (!ctrl) {
            Serial.println("Receiver: Max controllers reached");
            return;
        }
    }

    // Accept pairing
    ctrl->paired = true;
    ctrl->last_seen = millis();

    // Send acceptance response
    ControllerPairingPacket response;
    buildPairingPacket(&response, DEVICE_ID_RECEIVER, 0, micros(), 1, pkt->controller_type);

    // Add as peer for response
    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, mac, 6);
    peerInfo.channel = ESPNOW_CHANNEL;
    peerInfo.encrypt = false;
    esp_now_add_peer(&peerInfo);

    esp_now_send(mac, (uint8_t*)&response, sizeof(response));
    esp_now_del_peer(mac);

    Serial.printf("Receiver: Controller paired - ID: 0x%02X (%s)\n",
                  pkt->device_id, pkt->controller_type == 0 ? "LEFT" : "RIGHT");

    // Update LED
    checkControllerTimeout();
}

// ============================================================================
// Packet Processing
// ============================================================================

void processImuPacket(ControllerState* ctrl, const uint8_t* data, int len) {
    ControllerImuPacket* pkt = (ControllerImuPacket*)data;

    ctrl->qw = pkt->qw;
    ctrl->qx = pkt->qx;
    ctrl->qy = pkt->qy;
    ctrl->qz = pkt->qz;
    ctrl->imu_accuracy = pkt->accuracy;

    // Forward to PC immediately
    forwardImuPacket(ctrl, pkt);
}

void processInputPacket(ControllerState* ctrl, const uint8_t* data, int len) {
    ControllerInputPacket* pkt = (ControllerInputPacket*)data;

    ctrl->thumbstick_x = pkt->thumbstick_x;
    ctrl->thumbstick_y = pkt->thumbstick_y;
    ctrl->trigger = pkt->trigger;
    ctrl->buttons = pkt->buttons;

    // Forward to PC
    forwardInputPacket(ctrl, pkt);
}

void processBatteryPacket(ControllerState* ctrl, const uint8_t* data, int len) {
    ControllerBatteryPacket* pkt = (ControllerBatteryPacket*)data;

    ctrl->battery_mv = pkt->voltage_mv;
    ctrl->battery_percent = pkt->percent;
    ctrl->charging = pkt->charging;

    // Forward to PC
    forwardBatteryPacket(ctrl, pkt);
}

void processStatusPacket(ControllerState* ctrl, const uint8_t* data, int len) {
    ControllerStatusPacket* pkt = (ControllerStatusPacket*)data;

    ctrl->fw_major = pkt->fw_major;
    ctrl->fw_minor = pkt->fw_minor;
    ctrl->fw_patch = pkt->fw_patch;
    ctrl->uptime_ms = pkt->uptime_ms;
    ctrl->packet_rate_hz = pkt->packet_rate_hz;
    ctrl->imu_status = pkt->imu_status;

    // Forward to PC
    forwardStatusPacket(ctrl, pkt);
}

// ============================================================================
// Forward to PC (USB CDC)
// ============================================================================

static inline uint8_t calcChecksum(const uint8_t* data, size_t len) {
    uint8_t sum = 0;
    for (size_t i = 0; i < len; i++) sum ^= data[i];
    return sum;
}

void forwardImuPacket(ControllerState* ctrl, ControllerImuPacket* pkt) {
    ForwardedImuPacket fwd;
    fwd.sync = 0xAA;
    fwd.type = FWD_PKT_IMU;
    fwd.controller_id = ctrl->device_id;
    fwd.sequence = pkt->sequence;
    fwd.timestamp_us = pkt->timestamp_us;
    fwd.qw = ctrl->qw;
    fwd.qx = ctrl->qx;
    fwd.qy = ctrl->qy;
    fwd.qz = ctrl->qz;
    fwd.accuracy = ctrl->imu_accuracy;
    fwd.rssi = ctrl->rssi + 128;
    fwd.checksum = calcChecksum((uint8_t*)&fwd + 1, sizeof(fwd) - 2);

    Serial.write((uint8_t*)&fwd, sizeof(fwd));
    Serial.flush();
}

void forwardInputPacket(ControllerState* ctrl, ControllerInputPacket* pkt) {
    ForwardedInputPacket fwd;
    fwd.sync = 0xAA;
    fwd.type = FWD_PKT_INPUTS;
    fwd.controller_id = ctrl->device_id;
    fwd.sequence = pkt->sequence;
    fwd.timestamp_us = pkt->timestamp_us;
    fwd.thumbstick_x = ctrl->thumbstick_x;
    fwd.thumbstick_y = ctrl->thumbstick_y;
    fwd.trigger = ctrl->trigger;
    fwd.buttons = ctrl->buttons;
    fwd.rssi = ctrl->rssi + 128;
    fwd.checksum = calcChecksum((uint8_t*)&fwd + 1, sizeof(fwd) - 2);

    Serial.write((uint8_t*)&fwd, sizeof(fwd));
    Serial.flush();
}

void forwardBatteryPacket(ControllerState* ctrl, ControllerBatteryPacket* pkt) {
    ForwardedBatteryPacket fwd;
    fwd.sync = 0xAA;
    fwd.type = FWD_PKT_BATTERY;
    fwd.controller_id = ctrl->device_id;
    fwd.sequence = pkt->sequence;
    fwd.timestamp_us = pkt->timestamp_us;
    fwd.voltage_mv = ctrl->battery_mv;
    fwd.percent = ctrl->battery_percent;
    fwd.charging = ctrl->charging;
    fwd.rssi = ctrl->rssi + 128;
    fwd.checksum = calcChecksum((uint8_t*)&fwd + 1, sizeof(fwd) - 2);

    Serial.write((uint8_t*)&fwd, sizeof(fwd));
    Serial.flush();
}

void forwardStatusPacket(ControllerState* ctrl, ControllerStatusPacket* pkt) {
    ForwardedStatusPacket fwd;
    fwd.sync = 0xAA;
    fwd.type = FWD_PKT_STATUS;
    fwd.controller_id = ctrl->device_id;
    fwd.sequence = pkt->sequence;
    fwd.timestamp_us = pkt->timestamp_us;
    fwd.fw_major = ctrl->fw_major;
    fwd.fw_minor = ctrl->fw_minor;
    fwd.fw_patch = ctrl->fw_patch;
    fwd.uptime_ms = ctrl->uptime_ms;
    fwd.packet_rate_hz = ctrl->packet_rate_hz;
    fwd.imu_status = ctrl->imu_status;
    fwd.rssi = ctrl->rssi + 128;
    fwd.checksum = calcChecksum((uint8_t*)&fwd + 1, sizeof(fwd) - 2);

    Serial.write((uint8_t*)&fwd, sizeof(fwd));
    Serial.flush();
}

void forwardAllStatus() {
    for (int i = 0; i < _numControllers; i++) {
        if (_controllers[i].paired) {
            ControllerStatusPacket pkt;
            buildStatusPacket(&pkt, _controllers[i].device_id, 0, micros(),
                              _controllers[i].fw_major, _controllers[i].fw_minor,
                              _controllers[i].fw_patch, _controllers[i].uptime_ms,
                              _controllers[i].packet_rate_hz, _controllers[i].imu_status,
                              0, _controllers[i].rssi);
            forwardStatusPacket(&_controllers[i], &pkt);
        }
    }
}

// ============================================================================
// Serial Commands from PC
// ============================================================================

void processSerialCommands() {
    if (Serial.available() < 8) return;

    // Simple command format: [SYNC][TYPE][CMD][PARAM1][PARAM2][CHECKSUM]
    if (Serial.peek() != 0xAA) {
        Serial.read();
        return;
    }

    uint8_t buffer[16];
    size_t len = Serial.readBytes(buffer, 8);

    if (len < 6 || buffer[0] != 0xAA) return;
    if (buffer[1] != PKT_TYPE_COMMAND) return;
    if (!verifyChecksum(buffer, len)) return;

    uint8_t cmd = buffer[2];
    uint8_t param1 = buffer[3];
    uint8_t param2 = buffer[4];

    handleSerialCommand(cmd, param1, param2);
}

void handleSerialCommand(uint8_t cmd, uint8_t param1, uint8_t param2) {
    switch (cmd) {
        case 0x01:  // Start pairing
            startPairing();
            break;
        case 0x02:  // Stop pairing
            stopPairing();
            break;
        case 0x03:  // Recenter specific controller
            // Send recenter command to controller via ESP-NOW
            break;
        case 0x04:  // Get status
            forwardAllStatus();
            break;
    }
}

// ============================================================================
// Utility
// ============================================================================

static inline bool verifyChecksum(const uint8_t* data, size_t len) {
    if (len < 2) return false;
    uint8_t sum = 0;
    for (size_t i = 0; i < len - 1; i++) sum ^= data[i];
    return sum == data[len - 1];
}