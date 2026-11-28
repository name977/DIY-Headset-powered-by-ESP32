/*
 * DIY PCVR Motion Controller Firmware
 * ESP32-S3 + BNO085 IMU + Thumbstick + Trigger + Buttons + IR LEDs
 * Wireless via ESP-NOW to PC dongle
 *
 * Hardware: ESP32-S3-MINI-1 or DevKitC-1
 * Side: Define CONTROLLER_SIDE_LEFT or CONTROLLER_SIDE_RIGHT in config.h
 */

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include "protocol.h"
#include "bno085_i2c.h"
#include "inputs.h"
#include "battery.h"
#include "wireless.h"

// ============================================================================
// Global Objects
// ============================================================================

InputManager inputs;
BatteryManager battery(BATTERY_PIN);
WirelessManager wireless;

// ============================================================================
// State Variables
// ============================================================================

// Device identification
uint8_t _deviceId = DEVICE_ID;
bool _isLeftController = (DEVICE_ID == 0x02);

// IMU data
BNO085Quaternion _currentQuat;
uint8_t _imuAccuracy = 0;
bool _imuInitialized = false;

// Timing
uint32_t _lastImuSend = 0;
uint32_t _lastInputSend = 0;
uint32_t _lastBatterySend = 0;
uint32_t _lastStatusSend = 0;
uint32_t _lastPairingSend = 0;
uint32_t _lastActivity = 0;

// Button states for pairing
bool _pairingButtonPressed = false;
uint32_t _pairingButtonTime = 0;

// Status LED
bool _ledState = false;
uint32_t _lastLedToggle = 0;
uint8_t _ledPattern = 0;  // 0=off, 1=slow blink, 2=fast blink, 3=solid

// Power management
bool _sleepPending = false;
uint32_t _lastUserActivity = 0;

// ============================================================================
// Setup
// ============================================================================

void setup() {
    Serial.begin(115200);
    delay(100);

    Serial.printf("\n\n=== DIY PCVR Controller Firmware v%s ===\n", FIRMWARE_VERSION);
    Serial.printf("Device: %s (ID: 0x%02X)\n", DEVICE_NAME, DEVICE_ID);
    Serial.printf("Side: %s\n", _isLeftController ? "LEFT" : "RIGHT");

    // Initialize pins
    pinMode(STATUS_LED_PIN, OUTPUT);
    pinMode(IR_LED_1_PIN, OUTPUT);
    pinMode(IR_LED_2_PIN, OUTPUT);
    pinMode(IR_LED_3_PIN, OUTPUT);
    pinMode(PAIRING_BUTTON_PIN, INPUT_PULLUP);

    // Turn on IR LEDs for tracking
    digitalWrite(IR_LED_1_PIN, HIGH);
    digitalWrite(IR_LED_2_PIN, HIGH);
    digitalWrite(IR_LED_3_PIN, HIGH);

    // Initialize subsystems
    inputs.begin();
    battery.begin();

    // Initialize BNO085 IMU
    Serial.println("BNO085: Initializing I2C...");
    _imuInitialized = bno085.begin();

    if (_imuInitialized) {
        Serial.printf("BNO085: Ready - Game Rotation Vector @ %dHz\n", BNO085_GAME_ROTATION_VECTOR_RATE);
        bno05.printSensorInfo();
    } else {
        Serial.println("BNO085: INITIALIZATION FAILED!");
        setLEDPattern(2);  // Fast blink = error
    }

    // Initialize wireless
    if (wireless.begin()) {
        Serial.println("Wireless: ESP-NOW initialized");
        wireless.onPairingComplete(onPairingComplete);
    } else {
        Serial.println("Wireless: INITIALIZATION FAILED!");
        setLEDPattern(2);
    }

    // Check for stored pairing
    loadPairingInfo();

    // Set initial LED pattern
    if (wireless.isPaired()) {
        setLEDPattern(3);  // Solid = paired
    } else {
        setLEDPattern(1);  // Slow blink = waiting for pairing
    }

    _lastUserActivity = millis();
    Serial.println("Controller: Ready");
}

void loadPairingInfo() {
    Preferences prefs;
    prefs.begin("controller", true);

    size_t len = prefs.getBytesLength("pairing");
    if (len == 6) {
        uint8_t mac[6];
        prefs.getBytes("pairing", mac, 6);
        wireless._paired = true;
        memcpy(wireless._receiverMAC, mac, 6);
        memcpy(wireless._peerInfo.peer_addr, mac, 6);
        esp_now_add_peer(&wireless._peerInfo);
        Serial.println("Wireless: Loaded stored pairing");
    }

    prefs.end();
}

void savePairingInfo() {
    Preferences prefs;
    prefs.begin("controller", false);
    prefs.putBytes("pairing", wireless._receiverMAC, 6);
    prefs.end();
    Serial.println("Wireless: Pairing info saved");
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    uint32_t now = micros();
    uint32_t nowMs = millis();

    // ========================================================================
    // 1. Read IMU Data (200Hz target)
    // ========================================================================
    if (bno085.dataAvailable()) {
        BNO085Quaternion quat;
        if (bno085.readQuaternion(&quat)) {
            _currentQuat = quat;
            _imuAccuracy = quat.accuracy;

            // Send IMU packet at 200Hz
            if (now - _lastImuSend >= 5000) {  // 5000µs = 200Hz
                sendImuPacket();
                _lastImuSend = now;
            }
        }
    }

    // ========================================================================
    // 2. Update Inputs (Thumbstick, Trigger, Buttons)
    // ========================================================================
    inputs.update();

    // Send input packet at 200Hz (when changed or periodic)
    bool inputsChanged = (inputs.getButtons() != _lastSentButtons) ||
                         (abs(inputs.getThumbstickX() - _lastSentThumbstickX) > 100) ||
                         (abs(inputs.getThumbstickY() - _lastSentThumbstickY) > 100) ||
                         (abs((int)inputs.getTrigger() - (int)_lastSentTrigger) > 500);

    if (inputsChanged || (now - _lastInputSend >= 5000)) {
        sendInputPacket();
        _lastInputSend = now;
        _lastSentButtons = inputs.getButtons();
        _lastSentThumbstickX = inputs.getThumbstickX();
        _lastSentThumbstickY = inputs.getThumbstickY();
        _lastSentTrigger = inputs.getTrigger();

        // Update activity timer
        _lastUserActivity = nowMs;
    }

    // ========================================================================
    // 3. Update Battery (5s interval)
    // ========================================================================
    battery.update();

    if (nowMs - _lastBatterySend >= 5000) {
        sendBatteryPacket();
        _lastBatterySend = nowMs;
    }

    // ========================================================================
    // 4. Update Wireless
    // ========================================================================
    wireless.update();

    // ========================================================================
    // 5. Send Status Packet (1Hz)
    // ========================================================================
    if (nowMs - _lastStatusSend >= 1000) {
        sendStatusPacket();
        _lastStatusSend = nowMs;
    }

    // ========================================================================
    // 6. Handle Pairing Button
    // ========================================================================
    handlePairingButton();

    // ========================================================================
    // 7. Update Status LED
    // ========================================================================
    updateLED();

    // ========================================================================
    // 8. Power Management - Deep Sleep
    // ========================================================================
    if (!_sleepPending && !wireless.isPaired()) {
        // If not paired, sleep after 60s
        if (nowMs - _lastUserActivity > 60000) {
            enterDeepSleep();
        }
    } else if (!_sleepPending && wireless.isPaired()) {
        // If paired but no activity for 5 minutes
        if (nowMs - _lastUserActivity > DEEP_SLEEP_TIMEOUT_MS) {
            enterDeepSleep();
        }
    }

    // ========================================================================
    // 9. Small delay to prevent watchdog issues
    // ========================================================================
    delay(1);
}

// ============================================================================
// Packet Sending Functions
// ============================================================================

uint8_t _lastSentButtons = 0;
int16_t _lastSentThumbstickX = 0;
int16_t _lastSentThumbstickY = 0;
uint16_t _lastSentTrigger = 0;

void sendImuPacket() {
    ControllerImuPacket pkt;
    buildImuPacket(&pkt, _deviceId, 0, micros(),
                   _currentQuat.real, _currentQuat.i, _currentQuat.j, _currentQuat.k,
                   _imuAccuracy);
    wireless.sendImu(&pkt);
}

void sendInputPacket() {
    ControllerInputPacket pkt;
    buildInputPacket(&pkt, _deviceId, 0, micros(),
                     inputs.getThumbstickX(), inputs.getThumbstickY(),
                     inputs.getTrigger(), inputs.getButtons());
    wireless.sendInputs(&pkt);
}

void sendBatteryPacket() {
    ControllerBatteryPacket pkt;
    buildBatteryPacket(&pkt, _deviceId, 0, micros(),
                       battery.getVoltageMV(), battery.getPercent(), battery.isCharging());
    wireless.sendBattery(&pkt);
}

void sendStatusPacket() {
    // Parse firmware version
    uint8_t major = 1, minor = 0, patch = 0;
    sscanf(FIRMWARE_VERSION, "%hhu.%hhu.%hhu", &major, &minor, &patch);

    ControllerStatusPacket pkt;
    buildStatusPacket(&pkt, _deviceId, 0, micros(),
                      major, minor, patch,
                      millis(), wireless.getSendRateHz(),
                      _imuInitialized ? 0 : 1,
                      WIRELESS_MODE, wireless.getRSSI());
    wireless.sendStatus(&pkt);
}

// ============================================================================
// Pairing Handling
// ============================================================================

void onPairingComplete(bool success) {
    if (success) {
        Serial.println("Wireless: Pairing SUCCESSFUL!");
        savePairingInfo();
        setLEDPattern(3);  // Solid
    } else {
        Serial.println("Wireless: Pairing FAILED!");
        setLEDPattern(1);  // Slow blink
    }
}

void handlePairingButton() {
    bool currentState = (digitalRead(PAIRING_BUTTON_PIN) == LOW);

    if (currentState && !_pairingButtonPressed) {
        _pairingButtonPressed = true;
        _pairingButtonTime = millis();
    } else if (!currentState && _pairingButtonPressed) {
        _pairingButtonPressed = false;
        uint32_t holdTime = millis() - _pairingButtonTime;

        if (holdTime >= 3000) {
            // Long press (3s) - enter pairing mode
            Serial.println("Controller: Entering pairing mode...");
            wireless.startPairing();
            setLEDPattern(2);  // Fast blink = pairing mode
        } else if (holdTime >= 50) {
            // Short press - recenter (handled by PC driver)
            Serial.println("Controller: Recenter requested");
            // Could send a special packet here
        }
    }
}

// ============================================================================
// LED Control
// ============================================================================

void setLEDPattern(uint8_t pattern) {
    _ledPattern = pattern;
    _lastLedToggle = millis();
    _ledState = false;
}

void updateLED() {
    uint32_t now = millis();
    uint32_t interval = 0;

    switch (_ledPattern) {
        case 0:  // Off
            digitalWrite(STATUS_LED_PIN, LOW);
            return;
        case 1:  // Slow blink (1Hz) - waiting for pairing
            interval = 500;
            break;
        case 2:  // Fast blink (5Hz) - pairing mode / error
            interval = 100;
            break;
        case 3:  // Solid - paired and connected
            digitalWrite(STATUS_LED_PIN, HIGH);
            return;
    }

    if (now - _lastLedToggle >= interval) {
        _ledState = !_ledState;
        digitalWrite(STATUS_LED_PIN, _ledState ? HIGH : LOW);
        _lastLedToggle = now;
    }
}

// ============================================================================
// Power Management
// ============================================================================

void enterDeepSleep() {
    Serial.println("Controller: Entering deep sleep...");

    // Turn off IR LEDs
    digitalWrite(IR_LED_1_PIN, LOW);
    digitalWrite(IR_LED_2_PIN, LOW);
    digitalWrite(IR_LED_3_PIN, LOW);

    // Turn off status LED
    digitalWrite(STATUS_LED_PIN, LOW);

    // Prepare battery monitor
    battery.prepareForSleep();

    _sleepPending = true;

    // Configure wakeup on pairing button (GPIO3)
    esp_sleep_enable_ext0_wakeup((gpio_num_t)PAIRING_BUTTON_PIN, 0);  // Active low

    // Enter deep sleep
    esp_deep_sleep_start();
}