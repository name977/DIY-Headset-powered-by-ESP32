#include "bno085_i2c.h"
#include "config.h"

#if DEBUG_SERIAL
#define DEBUG_PRINT(...) Serial.printf(__VA_ARGS__)
#else
#define DEBUG_PRINT(...)
#endif

// Global instance
BNO085_I2C bno085(BNO085_I2C_SDA, BNO085_I2C_SCL, BNO085_INT_PIN, BNO085_RST_PIN);

// ============================================================================
// Constructor
// ============================================================================

BNO085_I2C::BNO085_I2C(int sdaPin, int sclPin, int intPin, int rstPin,
                       TwoWire* wire, uint8_t addr)
    : _sdaPin(sdaPin), _sclPin(sclPin), _intPin(intPin), _rstPin(rstPin),
      _wire(wire), _addr(addr) {}

// ============================================================================
// Initialization
// ============================================================================

bool BNO085_I2C::begin() {
    DEBUG_PRINT("BNO085 I2C: Initializing...\n");

    // Configure pins
    pinMode(_rstPin, OUTPUT);
    digitalWrite(_rstPin, HIGH);

    pinMode(_intPin, INPUT_PULLUP);
    attachInterruptArg(_intPin, _intHandler, this, FALLING);

    // Initialize I2C
    _wire->begin(_sdaPin, _sclPin, BNO085_I2C_FREQ);
    _wire->setClock(BNO085_I2C_FREQ);

    // Hardware reset
    reset();

    // Wait for BNO085 to boot
    if (!waitForReady(5000)) {
        DEBUG_PRINT("BNO085 I2C: Timeout waiting for ready\n");
        return false;
    }

    // Enable game rotation vector (primary for VR)
    if (!enableGameRotationVector(BNO085_GAME_ROTATION_VECTOR_RATE)) {
        DEBUG_PRINT("BNO085 I2C: Failed to enable game rotation vector\n");
        return false;
    }

    DEBUG_PRINT("BNO085 I2C: Initialization complete\n");
    return true;
}

void BNO085_I2C::reset() {
    DEBUG_PRINT("BNO085 I2C: Resetting...\n");
    digitalWrite(_rstPin, LOW);
    delay(10);
    digitalWrite(_rstPin, HIGH);
    delay(500);
    _dataReady = false;
    _lastReportTime = 0;
}

bool BNO085_I2C::waitForReady(uint32_t timeoutMs) {
    uint32_t start = millis();
    while (millis() - start < timeoutMs) {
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

bool BNO085_I2C::enableGameRotationVector(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_GAME_ROTATION_VECTOR, intervalUs);
}

bool BNO085_I2C::enableRotationVector(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_ROTATION_VECTOR, intervalUs);
}

bool BNO085_I2C::enableRawAccelerometer(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_RAW_ACCELEROMETER, intervalUs);
}

bool BNO085_I2C::enableRawGyroscope(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_RAW_GYROSCOPE, intervalUs);
}

bool BNO085_I2C::enableRawMagnetometer(uint16_t rateHz) {
    uint32_t intervalUs = 1000000 / rateHz;
    return _setFeatureCommand(SENSOR_RAW_MAGNETOMETER, intervalUs);
}

// ============================================================================
// Data Reading
// ============================================================================

bool BNO085_I2C::dataAvailable() {
    return _dataReady;
}

bool BNO085_I2C::readQuaternion(BNO085Quaternion* quat) {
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

bool BNO085_I2C::readRawAccelerometer(BNO085RawData* data) {
    uint8_t payload[MAX_PACKET_SIZE];
    size_t len = sizeof(payload);

    if (!_readSHTPResponse(SHTP_REPORT_COMMAND_RESPONSE, payload, &len, 10)) {
        return false;
    }

    return _parseRawVector(payload, len, data);
}

bool BNO085_I2C::readRawGyroscope(BNO085RawData* data) {
    uint8_t payload[MAX_PACKET_SIZE];
    size_t len = sizeof(payload);

    if (!_readSHTPResponse(SHTP_REPORT_COMMAND_RESPONSE, payload, &len, 10)) {
        return false;
    }

    return _parseRawVector(payload, len, data);
}

bool BNO085_I2C::readRawMagnetometer(BNO085RawData* data) {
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

bool BNO085_I2C::startCalibration(uint8_t sensors) {
    uint8_t params[1] = { sensors };
    return _sendCommand(CMD_CALIBRATE, params, 1);
}

bool BNO085_I2C::getCalibrationStatus(CalibrationStatus* status) {
    uint8_t params[4] = {
        (uint8_t)(FRS_RECORDID_CALIBRATION & 0xFF),
        (uint8_t)((FRS_RECORDID_CALIBRATION >> 8) & 0xFF),
        0x00, 0x00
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

bool BNO085_I2C::saveCalibration() {
    return _sendCommand(CMD_SAVE_DCD, nullptr, 0);
}

// ============================================================================
// Utility
// ============================================================================

bool BNO085_I2C::getProductId(uint8_t* buf, size_t len) {
    uint8_t params[2] = { 0x01, 0x00 };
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

void BNO085_I2C::printSensorInfo() {
    uint8_t id[16];
    if (getProductId(id, sizeof(id))) {
        DEBUG_PRINT("BNO085 Product ID: ");
        for (int i = 0; i < 16; i++) {
            DEBUG_PRINT("%02X ", id[i]);
        }
        DEBUG_PRINT("\n");
    }
}

uint32_t BNO085_I2C::getTimeSinceLastReport() {
    return micros() - _lastReportTime;
}

// ============================================================================
// Interrupt Handler
// ============================================================================

void IRAM_ATTR BNO085_I2C::_intHandler(void* arg) {
    BNO085_I2C* instance = static_cast<BNO085_I2C*>(arg);
    instance->_dataReady = true;
}

void BNO085_I2C::handleInterrupt() {
    _dataReady = true;
}

// ============================================================================
// I2C Communication
// ============================================================================

bool BNO085_I2C::_i2cWrite(const uint8_t* data, size_t len) {
    _wire->beginTransmission(_addr);
    _wire->write(data, len);
    return _wire->endTransmission() == 0;
}

bool BNO085_I2C::_i2cRead(uint8_t* data, size_t len) {
    return _wire->requestFrom(_addr, len, true) == len && _wire->readBytes(data, len) == len;
}

bool BNO085_I2C::_waitForSHTP(uint8_t reportId, uint32_t timeoutMs) {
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

bool BNO085_I2C::_sendSHTPCommand(uint8_t reportId, const uint8_t* payload, size_t payloadLen) {
    // Build SHTP packet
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

    return _i2cWrite(_txBuffer, totalLen);
}

bool BNO085_I2C::_readSHTPResponse(uint8_t expectedReportId, uint8_t* payload, size_t* payloadLen, uint32_t timeoutMs) {
    uint32_t start = millis();

    while (millis() - start < timeoutMs) {
        // Read header first (4 bytes for length)
        uint8_t header[4];
        if (!_i2cRead(header, 4)) {
            delay(1);
            continue;
        }

        uint8_t reportId = header[0];
        uint8_t sequence = header[1];
        uint16_t dataLen = header[2] | (header[3] << 8);
        uint8_t channel = header[4] & 0x0F;

        // Read payload
        if (dataLen > 0 && dataLen < MAX_PACKET_SIZE) {
            if (!_i2cRead(_rxBuffer, dataLen)) {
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
            continue;
        }
    }

    return false;
}

// ============================================================================
// Command Helpers
// ============================================================================

bool BNO085_I2C::_sendCommand(uint8_t command, const uint8_t* params, size_t paramLen) {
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

    return _i2cWrite(_txBuffer, totalLen);
}

bool BNO085_I2C::_setFeatureCommand(uint8_t reportId, uint32_t intervalUs, uint32_t specificConfig) {
    uint8_t params[17] = {
        reportId,
        0x00,
        (uint8_t)(intervalUs & 0xFF),
        (uint8_t)((intervalUs >> 8) & 0xFF),
        (uint8_t)((intervalUs >> 16) & 0xFF),
        (uint8_t)((intervalUs >> 24) & 0xFF),
        0x00, 0x00, 0x00, 0x00,
        (uint8_t)(specificConfig & 0xFF),
        (uint8_t)((specificConfig >> 8) & 0xFF),
        (uint8_t)((specificConfig >> 16) & 0xFF),
        (uint8_t)((specificConfig >> 24) & 0xFF),
        0x00, 0x00, 0x00
    };

    return _sendCommand(CMD_SET_FEATURE_COMMAND, params, 17);
}

bool BNO085_I2C::_getFeatureRequest(uint8_t reportId) {
    uint8_t params[2] = { reportId, 0x00 };
    return _sendCommand(CMD_GET_FEATURE_REQUEST, params, 2);
}

// ============================================================================
// Parsing
// ============================================================================

bool BNO085_I2C::_parseQuaternion(const uint8_t* data, size_t len, BNO085Quaternion* quat) {
    if (len < 18) {
        DEBUG_PRINT("BNO085 I2C: Quaternion packet too short (%d bytes)\n", len);
        return false;
    }

    const uint8_t* d = data + 2;

    quat->i = *reinterpret_cast<const float*>(d); d += 4;
    quat->j = *reinterpret_cast<const float*>(d); d += 4;
    quat->k = *reinterpret_cast<const float*>(d); d += 4;
    quat->real = *reinterpret_cast<const float*>(d); d += 4;
    quat->accuracy = *d;

    return true;
}

bool BNO085_I2C::_parseRawVector(const uint8_t* data, size_t len, BNO085RawData* vec) {
    if (len < 19) return false;

    const uint8_t* d = data + 4;

    vec->x = *reinterpret_cast<const float*>(d); d += 4;
    vec->y = *reinterpret_cast<const float*>(d); d += 4;
    vec->z = *reinterpret_cast<const float*>(d); d += 4;
    vec->timestamp = *reinterpret_cast<const uint32_t*>(d);

    return true;
}

bool BNO085_I2C::_parseCalibrationStatus(const uint8_t* data, size_t len, CalibrationStatus* status) {
    if (len < 16) return false;

    status->sys = data[0] & 0x03;
    status->gyro = (data[0] >> 2) & 0x03;
    status->accel = (data[0] >> 4) & 0x03;
    status->mag = (data[0] >> 6) & 0x03;

    return true;
}