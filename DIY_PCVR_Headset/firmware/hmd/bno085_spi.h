#ifndef BNO085_SPI_H
#define BNO085_SPI_H

#include <Arduino.h>
#include <SPI.h>
#include "config.h"

// ============================================================================
// BNO085 SPI Driver - High Performance 500Hz Quaternion Output
// ============================================================================

// BNO085 Register Addresses
#define BNO085_REG_COMMAND          0xF6
#define BNO085_REG_DATA             0xF7
#define BNO085_REG_SHTP             0xF9
#define BNO085_REG_EXECUTABLE       0xFA
#define BNO085_REG_CONTROL          0xFD
#define BNO085_REG_STATUS           0xFE
#define BNO085_REG_RESET            0xFF

// SHTP Report IDs (Sensor Hub Transport Protocol)
#define SHTP_REPORT_COMMAND_REQUEST     0xF2
#define SHTP_REPORT_COMMAND_RESPONSE    0xF1
#define SHTP_REPORT_FRS_READ_REQUEST    0xF4
#define SHTP_REPORT_FRS_READ_RESPONSE   0xF3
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

// Feature Report IDs (Sensor IDs)
#define SENSOR_ACCELEROMETER            0x01
#define SENSOR_GYROSCOPE                0x02
#define SENSOR_MAGNETIC_FIELD           0x03
#define SENSOR_LINEAR_ACCELERATION      0x04
#define SENSOR_ROTATION_VECTOR          0x05
#define SENSOR_GRAVITY                  0x06
#define SENSOR_GAME_ROTATION_VECTOR     0x08
#define SENSOR_GEOMAGNETIC_ROTATION_VECTOR 0x09
#define SENSOR_TAP_DETECTOR             0x0A
#define SENSOR_STEP_COUNTER             0x0B
#define SENSOR_STABILITY_CLASSIFIER     0x0C
#define SENSOR_RAW_ACCELEROMETER        0x14
#define SENSOR_RAW_GYROSCOPE            0x15
#define SENSOR_RAW_MAGNETOMETER         0x16

// FRS Record IDs
#define FRS_RECORDID_CALIBRATION        0xB000

// Status Codes
#define BNO085_STATUS_OK                0x00
#define BNO085_STATUS_ERROR             0x01

// ============================================================================
// Data Structures
// ============================================================================

#pragma pack(push, 1)

// Quaternion Data (Game Rotation Vector - Report 0x08)
struct BNO085Quaternion {
    float i;      // X
    float j;      // Y
    float k;      // Z
    float real;   // W
    uint8_t accuracy;  // 0=unreliable, 1=low, 2=medium, 3=high
};

// Raw Sensor Data
struct BNO085RawData {
    float x, y, z;
    uint32_t timestamp;
};

// Calibration Status
struct CalibrationStatus {
    uint8_t sys;      // System calibration (0-3)
    uint8_t gyro;     // Gyro calibration (0-3)
    uint8_t accel;    // Accel calibration (0-3)
    uint8_t mag;      // Mag calibration (0-3)
};

#pragma pack(pop)

// ============================================================================
// BNO085 SPI Class
// ============================================================================

class BNO085_SPI {
public:
    BNO085_SPI(int csPin, int intPin, int rstPin, SPIClass* spi = &SPI);

    // Initialization
    bool begin();
    void reset();
    bool waitForReady(uint32_t timeoutMs = 5000);

    // Configuration
    bool enableGameRotationVector(uint16_t rateHz = BNO085_GAME_ROTATION_VECTOR_RATE);
    bool enableRotationVector(uint16_t rateHz = BNO085_ROTATION_VECTOR_RATE);
    bool enableRawAccelerometer(uint16_t rateHz = BNO085_ACCELEROMETER_RATE);
    bool enableRawGyroscope(uint16_t rateHz = BNO085_GYROSCOPE_RATE);
    bool enableRawMagnetometer(uint16_t rateHz = BNO085_MAGNETOMETER_RATE);

    // Data Reading
    bool dataAvailable();
    bool readQuaternion(BNO085Quaternion* quat);
    bool readRawAccelerometer(BNO085RawData* data);
    bool readRawGyroscope(BNO085RawData* data);
    bool readRawMagnetometer(BNO085RawData* data);

    // Calibration
    bool startCalibration(uint8_t sensors = 0x07);  // Bitmask: 1=accel, 2=gyro, 4=mag
    bool getCalibrationStatus(CalibrationStatus* status);
    bool saveCalibration();

    // Utility
    bool getProductId(uint8_t* buf, size_t len);
    void printSensorInfo();
    uint32_t getTimeSinceLastReport();

    // Interrupt handler
    void handleInterrupt();

private:
    // Hardware
    int _csPin;
    int _intPin;
    int _rstPin;
    SPIClass* _spi;

    // State
    volatile bool _dataReady = false;
    uint32_t _lastReportTime = 0;
    uint8_t _shtpSequence = 0;

    // Buffers
    static const size_t MAX_PACKET_SIZE = 256;
    uint8_t _rxBuffer[MAX_PACKET_SIZE];
    uint8_t _txBuffer[MAX_PACKET_SIZE];

    // SPI Communication
    bool _spiTransfer(const uint8_t* tx, uint8_t* rx, size_t len);
    bool _waitForSHTP(uint8_t reportId, uint32_t timeoutMs = 1000);
    bool _sendSHTPCommand(uint8_t reportId, const uint8_t* payload, size_t payloadLen);
    bool _readSHTPResponse(uint8_t expectedReportId, uint8_t* payload, size_t* payloadLen, uint32_t timeoutMs = 1000);

    // Command Helpers
    bool _sendCommand(uint8_t command, const uint8_t* params, size_t paramLen);
    bool _setFeatureCommand(uint8_t reportId, uint32_t intervalUs, uint32_t specificConfig = 0);
    bool _getFeatureRequest(uint8_t reportId);

    // Parsing
    bool _parseQuaternion(const uint8_t* data, size_t len, BNO085Quaternion* quat);
    bool _parseRawVector(const uint8_t* data, size_t len, BNO085RawData* vec);
    bool _parseCalibrationStatus(const uint8_t* data, size_t len, CalibrationStatus* status);

    // Interrupt
    static void IRAM_ATTR _intHandler(void* arg);
    friend void BNO085_SPI::_intHandler(void* arg);
};

// Global instance
extern BNO085_SPI bno085;

#endif // BNO085_SPI_H