#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "config.h"

// ============================================================================
// Optional Display Driver (ST7789 240x240 SPI)
// For debugging/status display on headset
// ============================================================================

class DisplayDriver {
public:
    DisplayDriver();

    bool begin();
    void clear(uint16_t color = 0x0000);
    void showStatus(const char* line1, const char* line2 = "", const char* line3 = "");
    void showIMU(float qw, float qx, float qy, float qz, uint8_t accuracy);
    void showFPS(uint16_t fps);
    void showBattery(uint8_t percent);
    void showMessage(const char* msg, uint16_t color = 0xFFFF, uint16_t bg = 0x0000);
    void drawCenteredText(const char* text, int16_t y, uint16_t color, uint8_t textSize = 2);
    void setBrightness(uint8_t brightness);  // 0-255

    // Splash screen
    void showBootScreen();
    void showPairingScreen();
    void showErrorScreen(const char* error);

private:
    Adafruit_ST7789* _tft;
    uint8_t _brightness;
    uint32_t _lastUpdate;
    uint16_t _fps;
    uint32_t _frameCount;
    uint32_t _lastFPSUpdate;
};

extern DisplayDriver display;

#endif // DISPLAY_H