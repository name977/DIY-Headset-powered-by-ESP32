#ifndef BNO085_I2C_H
#define BNO085_I2C_H

#include <Arduino.h>
#include <Wire.h>
#include "config.h"

// ============================================================================
// BNO085 I2C Driver - 400kHz Fast Mode for Controllers
// ============================================================================

// BNO085 Register Addresses (same as SPI)
#define BNO085_REG_COMMAND          0xF6
#define BNO085_REG_DATA             0xF7
#define BNO085_REG_SHTP             0xF9
#define BNO085_REG_EXECUTABLE       0xFA
#define BNO085_REG_CONTROL          0xFD
#define BNO085_REG_STATUS           0xFE
#define BNO085_REG_RESET            0xFF

// SHTP Report IDs
#define SHTP_REPORT_COMMAND_REQUEST     0xF2
#define SHTP_REPORT_COMMAND_RESPONSE    0xF1
#define SHTP_REPORT_GET_FEATURE_REQUEST 0xFE
#define SHTP_REPORT_GET_FEATURE_RESPONSE 0xFC
#define SHTP_REPORT_SET_FEATURE_COMMAND 0xFD
#define SHTP_REPORT_BASE_TIMESTAMP      0xFB

// Command OpCodes
#define CMD_RESET                       0x01
#define CMD_GET_FEATURE_REQUEST         0xFE
#define CMD_SET_FEATURE_COMMAND         0xFD
#define CMD_FRS_READ_REQUEST            0xF4
#define CMD_CALIBRATE                   0x06
#define CMD_SAVE_DCD                    0x08

// Feature Report IDs
#define SENSOR_ACCELEROMETER            0x01
#define SENSOR_GYROSCOPE                0x02
#define SENSOR_MAGNETIC_FIELD           0x03
#define SENSOR_LINEAR_ACCELERATION      0x04
#define SENSOR_ROTATION_VECTOR          0x05
#define SENSOR_GRAVITY                  0x06
#define SENSOR_GAME_ROTATION_VECTOR     0x08
#define SENSOR_GEOMAGNETIC_ROTATION_VECTOR 0x09

// FRS Record IDs
#define FRS_RECORDID_CALIBRATION        0xB000

// ============================================================================
// Data Structures
// ============================================================================

#pragma pack(push, 1)

struct BNO085Quaternion {
    float i;      // X
    float j;      // Y
    float k;      // Z
    float real;   // W
    uint8_t accuracy;
};

struct BNO085RawData {
    float x, y, z;
    uint32_t timestamp;
};

struct CalibrationStatus {
    uint8_t sys;
    uint8_t gyro;
    uint8_t accel;
    uint8_t mag;
};

#pragma pack(pop)

// ============================================================================
// BNO085 I2C Class
// ============================================================================

class BNO085_I2C {
public:
    BNO085_I2C(int sdaPin, int sclPin, int intPin, int rstPin,
               TwoWire* wire = &Wire, uint8_t addr = BNO085_I2C_ADDR);

    bool begin();
    void reset();
    bool waitForReady(uint32_t timeoutMs = 5000);

    bool enableGameRotationVector(uint16_t rateHz = BNO085_GAME_ROTATION_VECTOR_RATE);
    bool enableRotationVector(uint16_t rateHz = BNO085_ROTATION_VECTOR_RATE);
    bool enableRawAccelerometer(uint16_t rateHz = BNO085_ACCELEROMETER_RATE);
    bool enableRawGyroscope(uint16_t rateHz = BNO085_GYROSCOPE_RATE);
    bool enableRawMagnetometer(uint16_t rateHz = BNO085_MAGNETOMETER_RATE);

    bool dataAvailable();
    bool readQuaternion(BNO085Quaternion* quat);
    bool readRawAccelerometer(BNO085RawData* data);
    bool readRawGyroscope(BNO085RawData* data);
    bool readRawMagnetometer(BNO085RawData* data);

    bool startCalibration(uint8_t sensors = 0x07);
    bool getCalibrationStatus(CalibrationStatus* status);
    bool saveCalibration();

    bool getProductId(uint8_t* buf, size_t len);
    void printSensorInfo();
    uint32_t getTimeSinceLastReport();

    void handleInterrupt();

private:
    int _sdaPin, _sclPin, _intPin, _rstPin;
    TwoWire* _wire;
    uint8_t _addr;

    volatile bool _dataReady = false;
    uint32_t _lastReportTime = 0;
    uint8_t _shtpSequence = 0;

    static const size_t MAX_PACKET_SIZE = 256;
    uint8_t _rxBuffer[MAX_PACKET_SIZE];
    uint8_t _txBuffer[MAX_PACKET_SIZE];

    bool _i2cWrite(const uint8_t* data, size_t len);
    bool _i2cRead(uint8_t* data, size_t len);
    bool _waitForSHTP(uint8_t reportId, uint32_t timeoutMs);
    bool _sendSHTPCommand(uint8_t reportId, const uint8_t* payload, size_t payloadLen);
    bool _readSHTPResponse(uint8_t expectedReportId, uint8_t* payload, size_t* payloadLen, uint32_t timeoutMs);

    bool _sendCommand(uint8_t command, const uint8_t* params, size_t paramLen);
    bool _setFeatureCommand(uint8_t reportId, uint32_t intervalUs, uint32_t specificConfig = 0);
    bool _getFeatureRequest(uint8_t reportId);

    bool _parseQuaternion(const uint8_t* data, size_t len, BNO085Quaternion* quat);
    bool _parseRawVector(const uint8_t* data, size_t len, BNO085RawData* vec);
    bool _parseCalibrationStatus(const uint8_t* data, size_t len, CalibrationStatus* status);

    static void IRAM_ATTR _intHandler(void* arg);
    friend void BNO085_I2C::_intHandler(void* arg);
};

extern BNO085_I2C bno085;

#endif // BNO085_I2C_H