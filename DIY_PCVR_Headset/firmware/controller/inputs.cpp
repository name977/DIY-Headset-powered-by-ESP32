#include "inputs.h"
#include "config.h"
#include <Preferences.h>

#if DEBUG_SERIAL || DEBUG_ANALOG
#define DEBUG_PRINT(...) Serial.printf(__VA_ARGS__)
#else
#define DEBUG_PRINT(...)
#endif

InputManager::InputManager() {}

void InputManager::begin() {
    // Configure ADC pins
    pinMode(_thumbstickXPin, INPUT);
    pinMode(_thumbstickYPin, INPUT);
    pinMode(_triggerPin, INPUT);

    // Configure button pins with internal pull-up
    pinMode(_thumbstickClickPin, INPUT_PULLUP);
    pinMode(_buttonAPin, INPUT_PULLUP);
    pinMode(_buttonBPin, INPUT_PULLUP);
    pinMode(_gripButtonPin, INPUT_PULLUP);
    pinMode(_systemButtonPin, INPUT_PULLUP);

    // Set ADC attenuation for 0-3.3V range
    analogSetAttenuation(ADC_11db);  // 0-3.3V
    analogReadResolution(12);        // 12-bit (0-4095)

    // Load calibration from NVS
    loadCalibration();

    DEBUG_PRINT("Inputs: Initialized\n");
    DEBUG_PRINT("  Thumbstick Center: X=%d, Y=%d\n", _cal.thumbstickCenterX, _cal.thumbstickCenterY);
    DEBUG_PRINT("  Trigger Range: %d - %d\n", _cal.triggerMin, _cal.triggerMax);
}

void InputManager::update() {
    _lastButtons = _buttons;
    updateThumbstick();
    updateTrigger();
    updateButtons();
}

int16_t InputManager::readSmoothedADC(int pin, int* samples) {
    int raw = analogRead(pin);
    samples[_sampleIndex] = raw;

    // Moving average
    long sum = 0;
    for (int i = 0; i < ADC_SAMPLES; i++) {
        sum += samples[i];
    }

    _sampleIndex = (_sampleIndex + 1) % ADC_SAMPLES;
    return sum / ADC_SAMPLES;
}

void InputManager::updateThumbstick() {
    _rawThumbstickX = readSmoothedADC(_thumbstickXPin, _thumbstickXSamples);
    _rawThumbstickY = readSmoothedADC(_thumbstickYPin, _thumbstickYSamples);

    // Center and apply deadzone
    int16_t centeredX = _rawThumbstickX - _cal.thumbstickCenterX;
    int16_t centeredY = _rawThumbstickY - _cal.thumbstickCenterY;

    // Apply deadzone
    if (abs(centeredX) < _cal.thumbstickDeadzone) centeredX = 0;
    if (abs(centeredY) < _cal.thumbstickDeadzone) centeredY = 0;

    // Calculate magnitude and angle
    float mag = sqrt(centeredX * centeredX + centeredY * centeredY);
    float angle = atan2(centeredY, centeredX);

    // Clamp to max radius
    if (mag > _cal.thumbstickMaxRadius) {
        float scale = _cal.thumbstickMaxRadius / mag;
        centeredX = (int16_t)(centeredX * scale);
        centeredY = (int16_t)(centeredY * scale);
        mag = _cal.thumbstickMaxRadius;
    }

    // Map to int16 range (-32768 to 32767)
    _thumbstickX = (int16_t)((centeredX * 32767.0f) / _cal.thumbstickMaxRadius);
    _thumbstickY = (int16_t)((centeredY * 32767.0f) / _cal.thumbstickMaxRadius);
    _thumbstickMag = mag / _cal.thumbstickMaxRadius;  // 0.0 - 1.0
    _thumbstickAngle = angle;  // -PI to PI

#if DEBUG_ANALOG
    static uint32_t lastPrint = 0;
    if (millis() - lastPrint > 100) {
        DEBUG_PRINT("TS: raw=(%d,%d) centered=(%d,%d) out=(%d,%d) mag=%.3f ang=%.3f\n",
                    _rawThumbstickX, _rawThumbstickY,
                    _rawThumbstickX - _cal.thumbstickCenterX, _rawThumbstickY - _cal.thumbstickCenterY,
                    _thumbstickX, _thumbstickY, _thumbstickMag, _thumbstickAngle);
        lastPrint = millis();
    }
#endif
}

void InputManager::updateTrigger() {
    _rawTrigger = readSmoothedADC(_triggerPin, _triggerSamples);

    // Apply calibration
    if (_rawTrigger <= _cal.triggerMin) {
        _trigger = 0;
        _triggerNorm = 0.0f;
    } else if (_rawTrigger >= _cal.triggerMax) {
        _trigger = 65535;
        _triggerNorm = 1.0f;
    } else {
        float range = _cal.triggerMax - _cal.triggerMin;
        _triggerNorm = (_rawTrigger - _cal.triggerMin) / range;
        _trigger = (uint16_t)(_triggerNorm * 65535.0f);
    }

#if DEBUG_ANALOG
    static uint32_t lastPrint = 0;
    if (millis() - lastPrint > 100) {
        DEBUG_PRINT("TRG: raw=%d norm=%.3f out=%d\n", _rawTrigger, _triggerNorm, _trigger);
        lastPrint = millis();
    }
#endif
}

void InputManager::updateButtons() {
    uint8_t newButtons = 0;

    // Read buttons (active LOW with pull-up)
    if (digitalRead(_thumbstickClickPin) == LOW) newButtons |= BTN_THUMBSTICK_CLICK;
    if (digitalRead(_buttonAPin) == LOW) newButtons |= BTN_A;
    if (digitalRead(_buttonBPin) == LOW) newButtons |= BTN_B;
    if (digitalRead(_gripButtonPin) == LOW) newButtons |= BTN_GRIP;
    if (digitalRead(_systemButtonPin) == LOW) newButtons |= BTN_SYSTEM;

    // Simple debounce (5ms)
    uint32_t now = millis();
    for (int i = 0; i < 5; i++) {
        uint8_t mask = 1 << i;
        bool current = newButtons & mask;
        bool last = _buttons & mask;

        if (current != last) {
            if (now - _lastDebounceTime[i] >= 5) {
                _lastDebounceTime[i] = now;
                // Accept the change
            } else {
                // Keep previous state
                if (last) newButtons |= mask;
                else newButtons &= ~mask;
            }
        }
    }

    _buttons = newButtons;
}

void InputManager::applyThumbstickDeadzone() {
    // Already applied in updateThumbstick()
}

void InputManager::applyTriggerCalibration() {
    // Already applied in updateTrigger()
}

void InputManager::calibrateThumbstickCenter() {
    DEBUG_PRINT("Inputs: Calibrating thumbstick center...\n");

    // Take 100 samples
    long sumX = 0, sumY = 0;
    for (int i = 0; i < 100; i++) {
        sumX += analogRead(_thumbstickXPin);
        sumY += analogRead(_thumbstickYPin);
        delay(2);
    }

    _cal.thumbstickCenterX = sumX / 100;
    _cal.thumbstickCenterY = sumY / 100;

    saveCalibration();

    DEBUG_PRINT("Inputs: New center: X=%d, Y=%d\n", _cal.thumbstickCenterX, _cal.thumbstickCenterY);
}

void InputManager::calibrateTriggerRange() {
    DEBUG_PRINT("Inputs: Calibrating trigger range...\n");
    DEBUG_PRINT("  Hold trigger at REST position, press any button to continue...\n");

    // Wait for button press
    while (true) {
        updateButtons();
        if (_buttons != 0) break;
        delay(10);
    }
    delay(500);  // Debounce

    // Sample rest position
    long sumMin = 0;
    for (int i = 0; i < 100; i++) {
        sumMin += analogRead(_triggerPin);
        delay(2);
    }
    _cal.triggerMin = sumMin / 100;

    DEBUG_PRINT("  Rest position: %d\n", _cal.triggerMin);
    DEBUG_PRINT("  Now hold trigger FULLY PRESSED, press any button...\n");

    // Wait for button press
    while (true) {
        updateButtons();
        if (_buttons != 0) break;
        delay(10);
    }
    delay(500);

    // Sample max position
    long sumMax = 0;
    for (int i = 0; i < 100; i++) {
        sumMax += analogRead(_triggerPin);
        delay(2);
    }
    _cal.triggerMax = sumMax / 100;

    DEBUG_PRINT("  Max position: %d\n", _cal.triggerMax);

    saveCalibration();
    DEBUG_PRINT("Inputs: Trigger calibration complete\n");
}

void InputManager::loadCalibration() {
    Preferences prefs;
    prefs.begin("controller", true);  // Read-only

    size_t len = prefs.getBytesLength("cal");
    if (len == sizeof(_cal)) {
        prefs.getBytes("cal", &_cal, len);
        if (_cal.magic != 0x43414C49) {
            // Invalid magic, use defaults
            _cal = CalibrationData();
        }
    } else {
        // No calibration data, use defaults
        _cal = CalibrationData();
    }

    prefs.end();
}

void InputManager::saveCalibration() {
    Preferences prefs;
    prefs.begin("controller", false);  // Read-write
    prefs.putBytes("cal", &_cal, sizeof(_cal));
    prefs.end();

    DEBUG_PRINT("Inputs: Calibration saved to NVS\n");
}