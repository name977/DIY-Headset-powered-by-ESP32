#include "display.h"
#include "config.h"

DisplayDriver::DisplayDriver()
    : _tft(nullptr), _brightness(200), _lastUpdate(0), _fps(0), _frameCount(0), _lastFPSUpdate(0) {}

bool DisplayDriver::begin() {
    _tft = new Adafruit_ST7789(DISPLAY_CS, DISPLAY_DC, DISPLAY_RST);

    if (!_tft) return false;

    _tft->init(DISPLAY_WIDTH, DISPLAY_HEIGHT, SPI_MODE0);
    _tft->setRotation(DISPLAY_ROTATION);
    _tft->fillScreen(ST77XX_BLACK);

    // Setup backlight PWM
    ledcSetup(1, 5000, 8);
    ledcAttachPin(DISPLAY_BL, 1);
    setBrightness(_brightness);

    showBootScreen();
    return true;
}

void DisplayDriver::setBrightness(uint8_t brightness) {
    _brightness = brightness;
    ledcWrite(1, _brightness);
}

void DisplayDriver::clear(uint16_t color) {
    if (_tft) _tft->fillScreen(color);
}

void DisplayDriver::showStatus(const char* line1, const char* line2, const char* line3) {
    if (!_tft) return;

    _tft->fillScreen(ST77XX_BLACK);
    _tft->setTextColor(ST77XX_WHITE);
    _tft->setTextSize(2);
    _tft->setCursor(10, 30);
    _tft->print(line1);

    if (line2 && strlen(line2) > 0) {
        _tft->setCursor(10, 60);
        _tft->print(line2);
    }

    if (line3 && strlen(line3) > 0) {
        _tft->setCursor(10, 90);
        _tft->print(line3);
    }
}

void DisplayDriver::showIMU(float qw, float qx, float qy, float qz, uint8_t accuracy) {
    if (!_tft) return;

    char buf[64];
    _tft->fillScreen(ST77XX_BLACK);
    _tft->setTextColor(ST77XX_CYAN);
    _tft->setTextSize(1);
    _tft->setCursor(10, 10);
    _tft->print("IMU DATA (Game Rot Vec)");

    _tft->setTextColor(ST77XX_WHITE);
    _tft->setTextSize(2);
    _tft->setCursor(10, 40);

    sprintf(buf, "W: %+.3f", qw);
    _tft->print(buf);
    _tft->setCursor(10, 70);

    sprintf(buf, "X: %+.3f", qx);
    _tft->print(buf);
    _tft->setCursor(10, 100);

    sprintf(buf, "Y: %+.3f", qy);
    _tft->print(buf);
    _tft->setCursor(10, 130);

    sprintf(buf, "Z: %+.3f", qz);
    _tft->print(buf);

    _tft->setTextSize(1);
    _tft->setCursor(10, 180);
    _tft->setTextColor(accuracy >= 3 ? ST77XX_GREEN : (accuracy >= 2 ? ST77XX_YELLOW : ST77XX_RED));
    _tft->printf("Accuracy: %d/3", accuracy);

    _tft->setCursor(10, 200);
    _tft->setTextColor(ST77XX_WHITE);
    _tft->printf("FPS: %d", _fps);
}

void DisplayDriver::showFPS(uint16_t fps) {
    _fps = fps;
}

void DisplayDriver::showBattery(uint8_t percent) {
    if (!_tft) return;

    _tft->fillRect(10, 210, 220, 20, ST77XX_BLACK);

    uint16_t color = percent > 50 ? ST77XX_GREEN : (percent > 20 ? ST77XX_YELLOW : ST77XX_RED);
    _tft->fillRect(10, 210, (220 * percent) / 100, 20, color);
    _tft->drawRect(10, 210, 220, 20, ST77XX_WHITE);

    _tft->setTextSize(1);
    _tft->setTextColor(ST77XX_WHITE);
    _tft->setCursor(100, 212);
    _tft->printf("%d%%", percent);
}

void DisplayDriver::showMessage(const char* msg, uint16_t color, uint16_t bg) {
    if (!_tft) return;

    _tft->fillScreen(bg);
    _tft->setTextColor(color);
    _tft->setTextSize(2);
    drawCenteredText(msg, 100, color, 2);
}

void DisplayDriver::drawCenteredText(const char* text, int16_t y, uint16_t color, uint8_t textSize) {
    if (!_tft) return;

    int16_t x1, y1;
    uint16_t w, h;
    _tft->setTextSize(textSize);
    _tft->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
    _tft->setCursor((DISPLAY_WIDTH - w) / 2, y);
    _tft->print(text);
}

void DisplayDriver::showBootScreen() {
    if (!_tft) return;

    _tft->fillScreen(ST77XX_BLACK);
    _tft->setTextColor(ST77XX_CYAN);
    drawCenteredText("DIY PCVR HMD", 60, ST77XX_CYAN, 3);
    _tft->setTextColor(ST77XX_WHITE);
    drawCenteredText("Firmware v" FIRMWARE_VERSION, 100, ST77XX_WHITE, 1);
    drawCenteredText("Initializing...", 140, ST77XX_YELLOW, 2);
    drawCenteredText("BNO085 + ESP32-S3", 180, ST77XX_WHITE, 1);
}

void DisplayDriver::showPairingScreen() {
    showMessage("Pairing Mode", ST77XX_BLUE, ST77XX_BLACK);
    drawCenteredText("Waiting for PC...", 140, ST77XX_WHITE, 1);
}

void DisplayDriver::showErrorScreen(const char* error) {
    if (!_tft) return;

    _tft->fillScreen(ST77XX_RED);
    _tft->setTextColor(ST77XX_WHITE);
    drawCenteredText("ERROR", 60, ST77XX_WHITE, 3);
    drawCenteredText(error, 120, ST77XX_WHITE, 1);
    drawCenteredText("Check Serial Log", 180, ST77XX_YELLOW, 1);
}