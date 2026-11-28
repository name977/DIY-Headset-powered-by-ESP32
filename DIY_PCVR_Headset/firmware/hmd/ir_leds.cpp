#include "ir_leds.h"
#include "config.h"

IRLEDs::IRLEDs(int mosfetGatePin)
    : _mosfetPin(mosfetGatePin), _brightness(IR_LED_DEFAULT_BRIGHTNESS),
      _enabled(false), _pattern(PATTERN_CONSTANT), _lastToggle(0), _pulseState(false) {}

void IRLEDs::begin() {
    pinMode(_mosfetPin, OUTPUT);
    digitalWrite(_mosfetPin, LOW);

    // Setup PWM for brightness control
    ledcSetup(IR_LED_PWM_CHANNEL, IR_LED_PWM_FREQUENCY, IR_LED_PWM_RESOLUTION);
    ledcAttachPin(_mosfetPin, IR_LED_PWM_CHANNEL);

    off();
}

void IRLEDs::setBrightness(uint8_t brightness) {
    _brightness = brightness;
    if (_enabled) {
        ledcWrite(IR_LED_PWM_CHANNEL, _brightness);
    }
}

void IRLEDs::on() {
    _enabled = true;
    if (_pattern == PATTERN_CONSTANT) {
        ledcWrite(IR_LED_PWM_CHANNEL, _brightness);
    }
}

void IRLEDs::off() {
    _enabled = false;
    ledcWrite(IR_LED_PWM_CHANNEL, 0);
}

void IRLEDs::toggle() {
    if (_enabled) off(); else on();
}

void IRLEDs::setPattern(PatternMode mode) {
    _pattern = mode;
    _lastToggle = millis();
    _pulseState = false;

    if (mode == PATTERN_CONSTANT) {
        if (_enabled) ledcWrite(IR_LED_PWM_CHANNEL, _brightness);
    } else {
        // For pulsed patterns, we'll handle in update()
    }
}

void IRLEDs::update() {
    if (!_enabled || _pattern == PATTERN_CONSTANT) return;

    uint32_t now = millis();
    uint32_t interval = 0;

    switch (_pattern) {
        case PATTERN_PULSE_30HZ: interval = 33; break;   // ~30Hz
        case PATTERN_PULSE_60HZ: interval = 16; break;   // ~60Hz
        case PATTERN_CODED: interval = 10; break;        // Custom coded
        default: return;
    }

    if (now - _lastToggle >= interval) {
        _lastToggle = now;
        _pulseState = !_pulseState;
        ledcWrite(IR_LED_PWM_CHANNEL, _pulseState ? _brightness : 0);
    }
}