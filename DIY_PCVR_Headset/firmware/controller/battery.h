#ifndef BATTERY_H
#define BATTERY_H

#include <Arduino.h>
#include "config.h"

// ============================================================================
// Battery Management (LiPo + TP4056)
// ============================================================================

class BatteryManager {
public:
    BatteryManager(int adcPin);

    void begin();
    void update();

    uint16_t getVoltageMV() const { return _voltageMV; }
    uint8_t getPercent() const { return _percent; }
    bool isCharging() const { return _charging; }
    bool isLow() const { return _percent <= LOW_BATTERY_THRESHOLD; }
    bool isCritical() const { return _percent <= 5; }

    // Call when entering deep sleep
    void prepareForSleep();

private:
    int _adcPin;

    uint16_t _voltageMV = 0;
    uint8_t _percent = 0;
    bool _charging = false;

    // Smoothing
    static const int SAMPLES = 16;
    int _samples[SAMPLES] = {0};
    int _sampleIndex = 0;

    // Charging detection (via ADC on TP4056 CHG pin if available)
    // For now, estimate from voltage trend
    uint16_t _lastVoltage = 0;
    uint32_t _lastCheckTime = 0;

    uint16_t readSmoothedADC();
    uint8_t voltageToPercent(uint16_t mv);
};

extern BatteryManager battery;

#endif // BATTERY_H