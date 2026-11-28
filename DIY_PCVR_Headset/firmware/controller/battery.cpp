#include "battery.h"
#include "config.h"

#if DEBUG_SERIAL
#define DEBUG_PRINT(...) Serial.printf(__VA_ARGS__)
#else
#define DEBUG_PRINT(...)
#endif

BatteryManager::BatteryManager(int adcPin) : _adcPin(adcPin) {}

void BatteryManager::begin() {
    pinMode(_adcPin, INPUT);
    analogSetAttenuation(ADC_11db);  // 0-3.3V
    analogReadResolution(12);

    // Prime the smoothing buffer
    for (int i = 0; i < SAMPLES; i++) {
        _samples[i] = analogRead(_adcPin);
        delay(2);
    }
    _sampleIndex = 0;

    update();  // Initial reading

    DEBUG_PRINT("Battery: Initialized (ADC%d)\n", _adcPin);
    DEBUG_PRINT("  Voltage: %dmV, Percent: %d%%\n", _voltageMV, _percent);
}

void BatteryManager::update() {
    uint32_t now = millis();

    // Check at intervals
    if (now - _lastCheckTime < BATTERY_CHECK_INTERVAL) return;
    _lastCheckTime = now;

    _voltageMV = readSmoothedADC();

    // Convert to battery voltage (accounting for 2:1 divider)
    _voltageMV = (uint16_t)(_voltageMV * BATTERY_DIVIDER_RATIO);

    _percent = voltageToPercent(_voltageMV);

    // Detect charging: voltage rising while not at 100%
    if (_voltageMV > _lastVoltage + 50 && _percent < 100) {
        _charging = true;
    } else if (_voltageMV < _lastVoltage - 50) {
        _charging = false;
    }
    _lastVoltage = _voltageMV;

#if DEBUG_SERIAL
    static uint32_t lastPrint = 0;
    if (now - lastPrint > 5000) {
        DEBUG_PRINT("Battery: %dmV (%d%%) %s\n", _voltageMV, _percent, _charging ? "CHARGING" : "");
        lastPrint = now;
    }
#endif
}

uint16_t BatteryManager::readSmoothedADC() {
    int raw = analogRead(_adcPin);
    _samples[_sampleIndex] = raw;
    _sampleIndex = (_sampleIndex + 1) % SAMPLES;

    long sum = 0;
    for (int i = 0; i < SAMPLES; i++) {
        sum += _samples[i];
    }

    // Convert ADC to mV (12-bit, 3.3V reference)
    // ADC reading * (3300mV / 4095) = mV at ADC pin
    // Then multiply by divider ratio
    return (uint16_t)((sum / (float)SAMPLES) * 3300.0f / 4095.0f);
}

uint8_t BatteryManager::voltageToPercent(uint16_t mv) {
    if (mv >= BATTERY_MAX_VOLTAGE * 1000) return 100;
    if (mv <= BATTERY_MIN_VOLTAGE * 1000) return 0;

    // Non-linear LiPo curve approximation
    // Simplified linear interpolation for now
    float range = (BATTERY_MAX_VOLTAGE - BATTERY_MIN_VOLTAGE) * 1000.0f;
    float percent = ((float)mv - BATTERY_MIN_VOLTAGE * 1000.0f) / range * 100.0f;

    return (uint8_t)constrain(percent, 0, 100);
}

void BatteryManager::prepareForSleep() {
    // Final reading before sleep
    update();

    // Configure ADC for minimal power during sleep
    // (ADC will be powered down in deep sleep anyway)
}