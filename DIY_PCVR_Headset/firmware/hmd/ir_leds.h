#ifndef IR_LEDS_H
#define IR_LEDS_H

#include <Arduino.h>
#include "config.h"

// ============================================================================
// IR LED Control for Optical Tracking
// ============================================================================

class IRLEDs {
public:
    IRLEDs(int mosfetGatePin);

    void begin();
    void setBrightness(uint8_t brightness);  // 0-255
    void on();
    void off();
    void toggle();
    bool isOn() const { return _enabled; }
    uint8_t getBrightness() const { return _brightness; }

    // Pattern modes for different tracking scenarios
    enum PatternMode {
        PATTERN_CONSTANT,    // Always on
        PATTERN_PULSE_30HZ,  // 30Hz pulse for camera sync
        PATTERN_PULSE_60HZ,  // 60Hz pulse
        PATTERN_CODED        // Coded pattern for multi-device
    };

    void setPattern(PatternMode mode);
    void update();  // Call in main loop for pulsed patterns

private:
    int _mosfetPin;
    uint8_t _brightness;
    bool _enabled;
    PatternMode _pattern;
    uint32_t _lastToggle;
    bool _pulseState;
};

extern IRLEDs irLEDs;

#endif // IR_LEDS_H