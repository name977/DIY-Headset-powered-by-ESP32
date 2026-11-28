#ifndef INPUTS_H
#define INPUTS_H

#include <Arduino.h>
#include "config.h"

// ============================================================================
// Input Handling: Thumbstick, Trigger, Buttons
// ============================================================================

class InputManager {
public:
    InputManager();

    void begin();
    void update();

    // Thumbstick (centered, deadzone applied)
    int16_t getThumbstickX() const { return _thumbstickX; }
    int16_t getThumbstickY() const { return _thumbstickY; }
    float getThumbstickMagnitude() const { return _thumbstickMag; }
    float getThumbstickAngle() const { return _thumbstickAngle; }

    // Trigger (0-65535)
    uint16_t getTrigger() const { return _trigger; }
    float getTriggerNormalized() const { return _triggerNorm; }

    // Buttons
    uint8_t getButtons() const { return _buttons; }
    bool getButton(uint8_t mask) const { return _buttons & mask; }
    bool getButtonPressed(uint8_t mask) const { return (_buttons & mask) && !(_lastButtons & mask); }
    bool getButtonReleased(uint8_t mask) const { return !(_buttons & mask) && (_lastButtons & mask); }

    // Calibration
    void calibrateThumbstickCenter();
    void calibrateTriggerRange();
    void loadCalibration();
    void saveCalibration();

    // Raw values (for debugging)
    int16_t getRawThumbstickX() const { return _rawThumbstickX; }
    int16_t getRawThumbstickY() const { return _rawThumbstickY; }
    uint16_t getRawTrigger() const { return _rawTrigger; }

private:
    // Pin assignments
    const int _thumbstickXPin = THUMBSTICK_X_PIN;
    const int _thumbstickYPin = THUMBSTICK_Y_PIN;
    const int _triggerPin = TRIGGER_PIN;
    const int _thumbstickClickPin = THUMBSTICK_CLICK_PIN;
    const int _buttonAPin = BUTTON_A_PIN;
    const int _buttonBPin = BUTTON_B_PIN;
    const int _gripButtonPin = GRIP_BUTTON_PIN;
    const int _systemButtonPin = SYSTEM_BUTTON_PIN;

    // Calibration data (stored in EEPROM/Preferences)
    struct CalibrationData {
        int16_t thumbstickCenterX = THUMBSTICK_CENTER_X;
        int16_t thumbstickCenterY = THUMBSTICK_CENTER_Y;
        int16_t thumbstickDeadzone = THUMBSTICK_DEADZONE;
        int16_t thumbstickMaxRadius = THUMBSTICK_MAX_RADIUS;
        uint16_t triggerMin = TRIGGER_MIN;
        uint16_t triggerMax = TRIGGER_MAX;
        uint32_t magic = 0x43414C49;  // "ICAL"
    } _cal;

    // Current readings
    int16_t _rawThumbstickX = 0;
    int16_t _rawThumbstickY = 0;
    uint16_t _rawTrigger = 0;

    // Processed values
    int16_t _thumbstickX = 0;
    int16_t _thumbstickY = 0;
    float _thumbstickMag = 0;
    float _thumbstickAngle = 0;
    uint16_t _trigger = 0;
    float _triggerNorm = 0;

    // Buttons
    uint8_t _buttons = 0;
    uint8_t _lastButtons = 0;
    uint32_t _lastDebounceTime[5] = {0};

    // ADC smoothing
    static const int ADC_SAMPLES = 8;
    int _thumbstickXSamples[ADC_SAMPLES] = {0};
    int _thumbstickYSamples[ADC_SAMPLES] = {0};
    int _triggerSamples[ADC_SAMPLES] = {0};
    int _sampleIndex = 0;

    // Internal functions
    int16_t readSmoothedADC(int pin, int* samples);
    void updateThumbstick();
    void updateTrigger();
    void updateButtons();
    void applyThumbstickDeadzone();
    void applyTriggerCalibration();
};

extern InputManager inputs;

#endif // INPUTS_H