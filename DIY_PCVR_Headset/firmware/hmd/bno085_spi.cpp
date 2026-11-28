#include "bno085_spi.h"
#include "config.h"

#if DEBUG_SERIAL
#define DEBUG_PRINT(...) Serial.printf(__VA_ARGS__)
#else
#define DEBUG_PRINT(...)
#endif

// Global instance
BNO085_SPI bno085(BNO085_SPI_CS, BNO085_INT_PIN, BNO085_RST_PIN);

// ============================================================================
// Constructor
// ============================================================================

BNO085_SPI::BNO085_SPI(int csPin, int intPin, int rstPin, SPIClass* spi)
    : _csPin(csPin), _intPin(intPin), _rstPin(rstPin), _spi(spi) {}

// ============================================================================
// Initialization
// ============================================================================

bool BNO085_SPI::begin() {
    DEBUG_PRINT("BNO085: Initializing...\n");

    // Configure pins
    pinMode(_csPin, OUTPUT);
    digitalWrite(_csPin, HIGH);

    pinMode(_rstPin, OUTPUT);
    digitalWrite(_rstPin, HIGH);

    pinMode(_intPin, INPUT_PULLUP);

    // Attach interrupt
    attachInterruptArg(_intPin, _intHandler, this, FALLING);

    // Initialize SPI
    _spi->begin(BNO085_SPI_SCLK, BNO085_SPI_MISO, BNO085_SPI_MOSI, _csPin);
    _spi->setFrequency(BNO085_SPI_FREQUENCY);
    _spi->setDataMode(BNO085_SPI_MODE);
    _spi->setBitOrder(MSBFIRST);

    // Hardware reset
    reset();

    // Wait for BNO085 to boot (~1.5s)
    if (!waitForReady(5000)) {
        DEBUG_PRINT("BNO085: Timeout waiting for ready\n");
        return false;
    }

    // Initialize SHTP
    DEBUG_PRINT("BNO085: SHTP initialized\n");

    // Enable game rotation vector (primary for VR)
    if (!enableGameRotationVector(BNO085_GAME_ROTATION_VECTOR_RATE)) {
        DEBUG_PRINT("BNO085: Failed to enable game rotation vector\n");
        return false;
    }

    DEBUG_PRINT("BNO085: Initialization complete\n");
    return true;
}

void BNO085_SPI::reset() {
    DEBUG_PRINT("BNO085: Resetting...\n");
    digitalWrite(_rstPin, LOW);
    delay(10);
    digitalWrite(_rstPin, HIGH);
    delay(500);  // Wait for boot
    _dataReady = false;
    _lastReportTime = 0;
}

bool BNO085_SPI::waitForReady(uint32_t timeoutMs) {
    uint32_t start = millis();
    while (millis() - start < timeoutMs) {
        // Check if BNO085 responds to SHTP
        uint8_t payload[16];
        size_t len = sizeof(payload);
        if (_readSHTPResponse(SHTP_REPORT_COMMAND_RESPONSE, payload, &len, 100)) {
            return true;
        }
        delay(10);
    }
    return false;
}

// ============================================================================
// Feature Configuration
// ============================================================================

bool BNO085_SPI::enableGameRotationVector(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_GAME_ROTATION_VECTOR, intervalUs);
}

bool BNO085_SPI::enableRotationVector(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_ROTATION_VECTOR, intervalUs);
}

bool BNO085_SPI::enableRawAccelerometer(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_RAW_ACCELEROMETER, intervalUs);
}

bool BNO085_SPI::enableRawGyroscope(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_RAW_GYROSCOPE, intervalUs);
}

bool BNO085_SPI::enableRawMagnetometer(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_RAW_MAGNETOMETER, intervalUs);
}

// ============================================================================
// Data Reading
// ============================================================================

bool BNO085_SPI::dataAvailable() {
    return _dataReady;
}

bool BNO085_SPI::readQuaternion(BNO085Quaternion* quat) {
    if (!_dataReady) return false;

    uint8_t payload[MAX_PACKET_SIZE];
    size_t len = sizeof(payload);

    if (!_readSHTPResponse(SHTP_REPORT_COMMAND_RESPONSE, payload, &len, 10)) {
        return false;
    }

    _dataReady = false;
    _lastReportTime = micros();

    return _parseQuaternion(payload, len, quat);
}

bool BNO085_SPI::readRawAccelerometer(BNO085RawData* data) {
    uint8_t payload[MAX_PACKET_SIZE];
    size_t len = sizeof(payload);

    if (!_readSHTPResponse(SHTP_REPORT_COMMAND_RESPONSE, payload, &len, 10)) {
        return false;
    }

    return _parseRawVector(payload, len, data);
}

bool BNO085_SPI::readRawGyroscope(BNO085RawData* data) {
    uint8_t payload[MAX_PACKET_SIZE];
    size_t len = sizeof(payload);

    if (!_readSHTPResponse(SHTP_REPORT_COMMAND_RESPONSE, payload, &len, 10)) {
        return false;
    }

    return _parseRawVector(payload, len, data);
}

bool BNO085_SPI::readRawMagnetometer(BNO085RawData* data) {
    uint8_t payload[MAX_PACKET_SIZE];
    size_t len = sizeof(payload);

    if (!_readSHTPResponse(SHTP_REPORT_COMMAND_RESPONSE, payload, &len, 10)) {
        return false;
    }

    return _parseRawVector(payload, len, data);
}

// ============================================================================
// Calibration
// ============================================================================

bool BNO085_SPI::startCalibration(uint8_t sensors) {
    uint8_t params[1] = { sensors };
    return _sendCommand(CMD_CALIBRATE, params, 1);
}

bool BNO085_SPI::getCalibrationStatus(CalibrationStatus* status) {
    // Read FRS record for calibration status
    uint8_t params[4] = {
        (uint8_t)(FRS_RECORDID_CALIBRATION & 0xFF),
        (uint8_t)((FRS_RECORDID_CALIBRATION >> 8) & 0xFF),
        0x00,  // Read offset
        0x00
    };

    if (!_sendCommand(CMD_FRS_READ_REQUEST, params, 4)) {
        return false;
    }

    uint8_t payload[MAX_PACKET_SIZE];
    size_t len = sizeof(payload);
    if (!_readSHTPResponse(SHTP_REPORT_FRS_READ_RESPONSE, payload, &len, 2000)) {
        return false;
    }

    return _parseCalibrationStatus(payload, len, status);
}

bool BNO085_SPI::saveCalibration() {
    return _sendCommand(CMD_SAVE_DCD, nullptr, 0);
}

// ============================================================================
// Utility
// ============================================================================

bool BNO085_SPI::getProductId(uint8_t* buf, size_t len) {
    // Request product ID via command
    uint8_t params[2] = { 0x01, 0x00 };  // Get product ID
    if (!_sendCommand(CMD_GET_FEATURE_REQUEST, params, 2)) {
        return false;
    }

    uint8_t payload[MAX_PACKET_SIZE];
    size_t payloadLen = sizeof(payload);
    if (!_readSHTPResponse(SHTP_REPORT_GET_FEATURE_RESPONSE, payload, &payloadLen, 1000)) {
        return false;
    }

    if (payloadLen > len) payloadLen = len;
    memcpy(buf, payload, payloadLen);
    return true;
}

void BNO085_SPI::printSensorInfo() {
    uint8_t id[16];
    if (getProductId(id, sizeof(id))) {
        DEBUG_PRINT("BNO085 Product ID: ");
        for (int i = 0; i < 16; i++) {
            DEBUG_PRINT("%02X ", id[i]);
        }
        DEBUG_PRINT("\n");
    }
}

uint32_t BNO085_SPI::getTimeSinceLastReport() {
    return micros() - _lastReportTime;
}

// ============================================================================
// Interrupt Handler
// ============================================================================

void IRAM_ATTR BNO085_SPI::_intHandler(void* arg) {
    BNO085_SPI* instance = static_cast<BNO085_SPI*>(arg);
    instance->_dataReady = true;
}

void BNO085_SPI::handleInterrupt() {
    // Called from main loop to process interrupt
    _dataReady = true;
}

// ============================================================================
// SPI Communication
// ============================================================================

bool BNO085_SPI::_spiTransfer(const uint8_t* tx, uint8_t* rx, size_t len) {
    digitalWrite(_csPin, LOW);
    delayMicroseconds(1);

    if (rx) {
        _spi->transferBytes(tx, rx, len);
    } else {
        _spi->transferBytes(tx, nullptr, len);
    }

    delayMicroseconds(1);
    digitalWrite(_csPin, HIGH);
    return true;
}

bool BNO085_SPI::_waitForSHTP(uint8_t reportId, uint32_t timeoutMs) {
    uint32_t start = millis();
    while (millis() - start < timeoutMs) {
        if (_dataReady) {
            uint8_t payload[MAX_PACKET_SIZE];
            size_t len = sizeof(payload);
            if (_readSHTPResponse(reportId, payload, &len, 10)) {
                return true;
            }
        }
        delay(1);
    }
    return false;
}

bool BNO085_SPI::_sendSHTPCommand(uint8_t reportId, const uint8_t* payload, size_t payloadLen) {
    // Build SHTP packet
    // Header: [Report ID][Sequence][Data Length (2 bytes, little endian)][Channel]
    _txBuffer[0] = reportId;
    _txBuffer[1] = _shtpSequence++;
    _txBuffer[2] = payloadLen & 0xFF;
    _txBuffer[3] = (payloadLen >> 8) & 0xFF;
    _txBuffer[4] = 0x00;  // Channel 0

    if (payload && payloadLen > 0) {
        memcpy(_txBuffer + 5, payload, payloadLen);
    }

    size_t totalLen = 5 + payloadLen;

    // Pad to 4-byte boundary
    while (totalLen % 4 != 0) {
        _txBuffer[totalLen++] = 0x00;
    }

    return _spiTransfer(_txBuffer, nullptr, totalLen);
}

bool BNO085_SPI::_readSHTPResponse(uint8_t expectedReportId, uint8_t* payload, size_t* payloadLen, uint32_t timeoutMs) {
    uint32_t start = millis();

    while (millis() - start < timeoutMs) {
        // Read header first (4 bytes)
        uint8_t header[4];
        if (!_spiTransfer(nullptr, header, 4)) {
            delay(1);
            continue;
        }

        uint8_t reportId = header[0];
        uint8_t sequence = header[1];
        uint16_t dataLen = header[2] | (header[3] << 8);
        uint8_t channel = header[4] & 0x0F;

        // Read payload
        if (dataLen > 0 && dataLen < MAX_PACKET_SIZE) {
            if (!_spiTransfer(nullptr, _rxBuffer, dataLen)) {
                continue;
            }
        }

        // Check if this is the expected report
        if (reportId == expectedReportId) {
            *payloadLen = dataLen > 5 ? dataLen - 5 : 0;
            if (*payloadLen > 0) {
                memcpy(payload, _rxBuffer + 5, *payloadLen);
            }
            return true;
        }

        // If not expected, check if it's an interrupt notification
        if (reportId == SHTP_REPORT_BASE_TIMESTAMP) {
            // Timestamp report, ignore
            continue;
        }
    }

    return false;
}

// ============================================================================
// Command Helpers
// ============================================================================

bool BNO085_SPI::_sendCommand(uint8_t command, const uint8_t* params, size_t paramLen) {
    // Build command packet
    _txBuffer[0] = SHTP_REPORT_COMMAND_REQUEST;
    _txBuffer[1] = _shtpSequence++;
    _txBuffer[2] = (2 + paramLen) & 0xFF;
    _txBuffer[3] = ((2 + paramLen) >> 8) & 0xFF;
    _txBuffer[4] = 0x00;

    _txBuffer[5] = command;
    _txBuffer[6] = 0x00;  // Sequence

    if (params && paramLen > 0) {
        memcpy(_txBuffer + 7, params, paramLen);
    }

    size_t totalLen = 7 + paramLen;
    while (totalLen % 4 != 0) {
        _txBuffer[totalLen++] = 0x00;
    }

    return _spiTransfer(_txBuffer, nullptr, totalLen);
}

bool BNO085_SPI::_setFeatureCommand(uint8_t reportId, uint32_t intervalUs, uint32_t specificConfig) {
    // Build set feature command (17 bytes payload)
    uint8_t params[17] = {
        reportId,                    // Feature Report ID
        0x00,                        // Feature flags
        (uint8_t)(intervalUs & 0xFF),
        (uint8_t)((intervalUs >> 8) & 0xFF),
        (uint8_t)((intervalUs >> 16) & 0xFF),
        (uint8_t)((intervalUs >> 24) & 0xFF),  // Report interval (µs)
        0x00, 0x00, 0x00, 0x00,     // Batch interval (not used)
        (uint8_t)(specificConfig & 0xFF),
        (uint8_t)((specificConfig >> 8) & 0xFF),
        (uint8_t)((specificConfig >> 16) & 0xFF),
        (uint8_t)((specificConfig >> 24) & 0xFF),  // Sensor-specific config
        0x00, 0x00, 0x00            // Reserved
    };

    return _sendCommand(CMD_SET_FEATURE_COMMAND, params, 17);
}

bool BNO085_SPI::_getFeatureRequest(uint8_t reportId) {
    uint8_t params[2] = { reportId, 0x00 };
    return _sendCommand(CMD_GET_FEATURE_REQUEST, params, 2);
}

// ============================================================================
// Parsing
// ============================================================================

bool BNO085_SPI::_parseQuaternion(const uint8_t* data, size_t len, BNO085Quaternion* quat) {
    // Game Rotation Vector report format (after SHTP header):
    // [Report ID (1)][Sequence (1)][Status (1)][Delay (2)][Quat I (4)][Quat J (4)][Quat K (4)][Quat Real (4)][Accuracy (1)]
    // Total: 18 bytes minimum

    if (len < 18) {
        DEBUG_PRINT("BNO085: Quaternion packet too short (%d bytes)\n", len);
        return false;
    }

    // Skip report ID and sequence
    const uint8_t* d = data + 2;

    // Parse quaternion (little-endian floats)
    quat->i = *reinterpret_cast<const float*>(d); d += 4;
    quat->j = *reinterpret_cast<const float*>(d); d += 4;
    quat->k = *reinterpret_cast<const float*>(d); d += 4;
    quat->real = *reinterpret_cast<const float*>(d); d += 4;
    quat->accuracy = *d;

    return true;
}

bool BNO085_SPI::_parseRawVector(const uint8_t* data, size_t len, BNO085RawData* vec) {
    // Raw sensor report format:
    // [Report ID (1)][Sequence (1)][Status (1)][Delay (2)][X (4)][Y (4)][Z (4)][Timestamp (4)]
    // Total: 19 bytes minimum

    if (len < 19) {
        return false;
    }

    const uint8_t* d = data + 4;  // Skip report ID, seq, status, delay

    vec->x = *reinterpret_cast<const float*>(d); d += 4;
    vec->y = *reinterpret_cast<const float*>(d); d += 4;
    vec->z = *reinterpret_cast<const float*>(d); d += 4;
    vec->timestamp = *reinterpret_cast<const uint32_t*>(d);

    return true;
}

bool BNO085_SPI::_parseCalibrationStatus(const uint8_t* data, size_t len, CalibrationStatus* status) {
    // FRS calibration record format varies, simplified parsing
    if (len < 16) return false;

    // This is a simplified version - real implementation would parse FRS records
    status->sys = data[0] & 0x03;
    status->gyro = (data[0] >> 2) & 0x03;
    status->accel = (data[0] >> 4) & 0x03;
    status->mag = (data[0] >> 6) & 0x03;

    return true;
}