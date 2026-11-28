/*
 * DIY PCVR HMD Firmware
 * ESP32-S3 + BNO085 9-DoF IMU + 6x IR LEDs
 * Compatible with SteamVR via HadesVR driver
 *
 * Hardware: ESP32-S3-DevKitC-1, BNO085 (SPI), 6x 850nm IR LEDs
 * Output: USB CDC Serial (binary or CSV packets)
 */

#include <Arduino.h>
#include "config.h"
#include "usb_protocol.h"
#include "bno085_spi.h"
#include "ir_leds.h"
#include "display.h"

// ============================================================================
// Global Objects
// ============================================================================

// Hardware instances
IRLEDs irLEDs(IR_LED_MOSFET_GATE);
DisplayDriver display;

// ============================================================================
// State Variables
// ============================================================================

// Packet sequencing
volatile uint16_t _packetSequence = 0;
uint32_t _lastPacketTime = 0;
uint32_t _lastStatusTime = 0;
uint32_t _lastDisplayUpdate = 0;

// Button state
bool _recenterButtonState = false;
bool _recenterButtonLast = false;
uint32_t _buttonPressTime = 0;

// IMU data
BNO085Quaternion _currentQuat;
bool _imuInitialized = false;
uint8_t _imuAccuracy = 0;

// Performance tracking
uint32_t _loopCount = 0;
uint32_t _lastFPSUpdate = 0;
uint16_t _currentFPS = 0;

// USB protocol mode
bool _useBinaryProtocol = USE_BINARY_PROTOCOL;

// ============================================================================
// Setup
// ============================================================================

void setup() {
    // Initialize serial (native USB CDC)
    Serial.begin(USB_BAUD_RATE);

    // Wait for USB enumeration (max 3 seconds)
    uint32_t usbStart = millis();
    while (!Serial && millis() - usbStart < 3000) {
        delay(10);
    }

    DEBUG_PRINT("\n\n=== DIY PCVR HMD Firmware v%s ===\n", FIRMWARE_VERSION);
    DEBUG_PRINT("Device: %s\n", DEVICE_NAME);
    DEBUG_PRINT("USB CDC: %s\n", Serial ? "Connected" : "Not Connected");

    // Initialize display (optional)
    #ifdef DISPLAY_CS
    if (display.begin()) {
        DEBUG_PRINT("Display: Initialized\n");
        display.showStatus("DIY PCVR HMD", "Initializing IMU...", "");
    } else {
        DEBUG_PRINT("Display: Not found or failed\n");
    }
    #endif

    // Initialize IR LEDs
    irLEDs.begin();
    irLEDs.on();  // Default on for tracking
    DEBUG_PRINT("IR LEDs: Initialized (GPIO%d)\n", IR_LED_MOSFET_GATE);

    // Initialize recenter button
    pinMode(RECENTER_BUTTON_PIN, INPUT_PULLUP);
    DEBUG_PRINT("Recenter Button: GPIO%d (INPUT_PULLUP)\n", RECENTER_BUTTON_PIN);

    // Initialize BNO085 IMU
    DEBUG_PRINT("BNO085: Starting SPI initialization...\n");
    _imuInitialized = bno085.begin();

    if (_imuInitialized) {
        DEBUG_PRINT("BNO085: Ready - Game Rotation Vector @ %dHz\n", BNO085_GAME_ROTATION_VECTOR_RATE);
        bno085.printSensorInfo();

        #ifdef DISPLAY_CS
        display.showStatus("DIY PCVR HMD", "IMU Ready", "Streaming @ 500Hz");
        #endif
    } else {
        DEBUG_PRINT("BNO085: INITIALIZATION FAILED!\n");

        #ifdef DISPLAY_CS
        display.showErrorScreen("BNO085 Init Failed");
        #endif

        // Blink IR LEDs as error indicator
        while (true) {
            irLEDs.toggle();
            delay(200);
        }
    }

    // Send initial status packet
    sendStatusPacket();

    DEBUG_PRINT("HMD: Ready - Streaming quaternion data\n");
    DEBUG_PRINT("Protocol: %s\n", _useBinaryProtocol ? "Binary" : "CSV");
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    uint32_t now = micros();
    uint32_t loopStart = now;

    // ========================================================================
    // 1. Read IMU Data (Highest Priority - 500Hz target)
    // ========================================================================
    if (bno085.dataAvailable()) {
        BNO085Quaternion quat;
        if (bno085.readQuaternion(&quat)) {
            _currentQuat = quat;
            _imuAccuracy = quat.accuracy;

            // Send IMU packet immediately for minimum latency
            sendImuPacket(_currentQuat.real, _currentQuat.i, _currentQuat.j, _currentQuat.k,
                          _recenterButtonState ? 0x01 : 0x00);
        }
    }

    // ========================================================================
    // 2. Check Recenter Button
    // ========================================================================
    checkRecenterButton();

    // ========================================================================
    // 3. Update IR LED Patterns
    // ========================================================================
    irLEDs.update();

    // ========================================================================
    // 4. Process Host Commands (from PC)
    // ========================================================================
    processSerialCommands();

    // ========================================================================
    // 5. Periodic Status Packet (1Hz)
    // ========================================================================
    if (now - _lastStatusTime >= 1000000) {
        sendStatusPacket();
        _lastStatusTime = now;
    }

    // ========================================================================
    // 6. Update Display (30Hz max)
    // ========================================================================
    #ifdef DISPLAY_CS
    if (now - _lastDisplayUpdate >= 33333) {  // ~30Hz
        updateDisplay();
        _lastDisplayUpdate = now;
    }
    #endif

    // ========================================================================
    // 7. Performance Tracking
    // ========================================================================
    _loopCount++;
    if (now - _lastFPSUpdate >= 1000000) {
        _currentFPS = _loopCount;
        _loopCount = 0;
        _lastFPSUpdate = now;

        #ifdef DISPLAY_CS
        display.showFPS(_currentFPS);
        #endif
    }

    // ========================================================================
    // 8. Loop Timing Control (target 1000Hz / 1ms)
    // ========================================================================
    uint32_t loopTime = micros() - loopStart;
    if (loopTime < 1000) {  // 1ms = 1000Hz max loop rate
        delayMicroseconds(1000 - loopTime);
    }
}

// ============================================================================
// IMU Packet Transmission
// ============================================================================

void sendImuPacket(float qw, float qx, float qy, float qz, uint8_t buttons) {
    uint32_t timestamp = micros();
    uint16_t seq = _packetSequence++;

    if (_useBinaryProtocol) {
        ImuPacket pkt;
        buildImuPacket(&pkt, seq, timestamp, qw, qx, qy, qz, buttons);
        Serial.write((uint8_t*)&pkt, sizeof(ImuPacket));
        Serial.flush();  // Ensure low latency
    } else {
        sendImuCSV(seq, timestamp, qw, qx, qy, qz, buttons);
    }

    _lastPacketTime = timestamp;
}

// ============================================================================
// Status Packet Transmission
// ============================================================================

void sendStatusPacket() {
    uint16_t seq = _packetSequence++;
    uint32_t timestamp = micros();
    uint32_t uptime = millis();

    // Parse firmware version
    uint8_t major = 1, minor = 0, patch = 0;
    sscanf(FIRMWARE_VERSION, "%hhu.%hhu.%hhu", &major, &minor, &patch);

    if (_useBinaryProtocol) {
        StatusPacket pkt;
        buildStatusPacket(&pkt, seq, timestamp, DEV_ID_HMD, major, minor, patch,
                          uptime, _currentFPS, _imuInitialized ? 0 : 1);
        Serial.write((uint8_t*)&pkt, sizeof(StatusPacket));
        Serial.flush();
    } else {
        sendStatusCSV(seq, timestamp, DEV_ID_HMD, major, minor, patch,
                      uptime, _currentFPS, _imuInitialized ? 0 : 1);
    }
}

// ============================================================================
// Button Handling
// ============================================================================

void checkRecenterButton() {
    bool currentState = (digitalRead(RECENTER_BUTTON_PIN) == LOW);  // Active LOW

    // Debounce
    if (currentState != _recenterButtonLast) {
        _buttonPressTime = millis();
        _recenterButtonLast = currentState;
        return;
    }

    // Stable state
    if (currentState != _recenterButtonState) {
        if (millis() - _buttonPressTime >= RECENTER_DEBOUNCE_MS) {
            _recenterButtonState = currentState;

            // Send button event
            uint16_t seq = _packetSequence++;
            uint32_t timestamp = micros();

            if (_useBinaryProtocol) {
                ButtonPacket pkt;
                buildButtonPacket(&pkt, seq, timestamp, 0x01, _recenterButtonState ? 1 : 0);
                Serial.write((uint8_t*)&pkt, sizeof(ButtonPacket));
                Serial.flush();
            } else {
                sendButtonCSV(seq, timestamp, 0x01, _recenterButtonState ? 1 : 0);
            }

            // Handle long press for factory reset
            if (_recenterButtonState && (millis() - _buttonPressTime >= RECENTER_HOLD_MS)) {
                handleFactoryReset();
            }

            DEBUG_PRINT("Recenter Button: %s\n", _recenterButtonState ? "PRESSED" : "RELEASED");
        }
    }
}

void handleFactoryReset() {
    DEBUG_PRINT("Factory Reset Triggered!\n");

    #ifdef DISPLAY_CS
    display.showMessage("Factory Reset", ST77XX_RED, ST77XX_BLACK);
    #endif

    // Blink IR LEDs rapidly
    for (int i = 0; i < 10; i++) {
        irLEDs.toggle();
        delay(100);
    }

    // Reset BNO085 calibration
    bno085.startCalibration(0x07);  // All sensors

    // Send acknowledgment
    uint16_t seq = _packetSequence++;
    if (_useBinaryProtocol) {
        AckPacket pkt;
        buildAckPacket(&pkt, seq, CMD_FACTORY_RESET, 0);
        Serial.write((uint8_t*)&pkt, sizeof(AckPacket));
        Serial.flush();
    }

    delay(1000);
    ESP.restart();
}

// ============================================================================
// Serial Command Processing
// ============================================================================

void processSerialCommands() {
    if (Serial.available() < sizeof(CommandPacket)) return;

    // Peek for sync byte
    if (Serial.peek() != PKT_SYNC_BYTE) {
        Serial.read();  // Discard garbage byte
        return;
    }

    // Read full packet
    uint8_t buffer[sizeof(CommandPacket)];
    size_t len = Serial.readBytes(buffer, sizeof(CommandPacket));

    CommandPacket cmd;
    if (parseCommandPacket(buffer, len, &cmd)) {
        handleCommand(cmd);
    }
}

void handleCommand(const CommandPacket& cmd) {
    uint8_t status = 0;  // 0 = success

    DEBUG_PRINT("Command: 0x%02X, Param1: 0x%02X, Param2: 0x%02X\n",
                cmd.command, cmd.param1, cmd.param2);

    switch (cmd.command) {
        case CMD_RECENTER:
            // Trigger recenter in PC driver (just acknowledge)
            DEBUG_PRINT("CMD: Recenter\n");
            break;

        case CMD_SET_IR_BRIGHTNESS:
            irLEDs.setBrightness(cmd.param1);
            DEBUG_PRINT("CMD: IR Brightness = %d\n", cmd.param1);
            break;

        case CMD_GET_STATUS:
            sendStatusPacket();
            DEBUG_PRINT("CMD: Get Status\n");
            break;

        case CMD_CALIBRATE_START:
            bno085.startCalibration(cmd.param1);  // Bitmask of sensors
            DEBUG_PRINT("CMD: Calibrate Start (sensors=0x%02X)\n", cmd.param1);
            break;

        case CMD_CALIBRATE_STOP:
            bno085.saveCalibration();
            DEBUG_PRINT("CMD: Calibrate Stop & Save\n");
            break;

        case CMD_FACTORY_RESET:
            handleFactoryReset();
            break;

        case CMD_GET_VERSION:
            // Send status packet with version
            sendStatusPacket();
            break;

        default:
            status = 2;  // Invalid command
            DEBUG_PRINT("CMD: Unknown command 0x%02X\n", cmd.command);
            break;
    }

    // Send acknowledgment
    uint16_t seq = _packetSequence++;
    if (_useBinaryProtocol) {
        AckPacket pkt;
        buildAckPacket(&pkt, seq, cmd.command, status);
        Serial.write((uint8_t*)&pkt, sizeof(AckPacket));
        Serial.flush();
    }
}

// ============================================================================
// Display Update
// ============================================================================

#ifdef DISPLAY_CS
void updateDisplay() {
    if (!_imuInitialized) return;

    display.showIMU(_currentQuat.real, _currentQuat.i, _currentQuat.j, _currentQuat.k,
                    _imuAccuracy);
}
#endif