#pragma once
#include <Adafruit_ST7789.h>
#include <Adafruit_GFX.h>
#include "config.h"

// Display test patterns
enum TestPattern : uint8_t {
    PATTERN_STATUS = 0,   // normal status page (IP, LED states)
    PATTERN_COLOR_BARS,   // vertical color bars
    PATTERN_GRAY_RAMP,    // grayscale steps
    PATTERN_SOLID_RED,
    PATTERN_SOLID_GREEN,
    PATTERN_SOLID_BLUE,
    PATTERN_SOLID_WHITE,
    PATTERN_CHECKER,      // black/white checkerboard
    PATTERN_RGB_WIPE      // animated full-screen color wipe
};

class DisplayUI {
public:
    void begin();
    void setPattern(TestPattern p);
    TestPattern pattern() const { return _pattern; }

    // Draw the status page (call periodically from loop)
    void drawStatus(const char *ip, int8_t rssi,
                    const uint8_t leds[LED_COUNT][3], uint8_t ledBright);
    void showMessage(const char *line1, const char *line2 = nullptr);

    // Run current pattern; animates RGB_WIPE. Returns true if it drew something.
    bool runPattern();

    // Screen power control (BTN 1 / Web UI)
    void setScreenOn(bool on);
    bool isScreenOn() const { return _screenOn; }
    void toggleScreen() { setScreenOn(!_screenOn); }

    // Backlight control (no-op if TFT_BL < 0)
    void setBacklight(uint8_t level); // 0..255

private:
    void fillScreen16(uint16_t color);
    void drawColorBars();
    void drawGrayRamp();
    void drawChecker();
    void drawSolid(uint16_t color);
    bool advanceWipe();

    Adafruit_ST7789 _tft{TFT_CS, TFT_DC, TFT_RST};
    TestPattern _pattern = PATTERN_STATUS;
    uint8_t _wipeStep = 0;
    bool _screenOn = true;

    // Cached status for instant redraw on screen wake
    bool _hasStatus = false;
    char _lastIp[20] = {};
    int8_t _lastRssi = 0;
    uint8_t _lastLeds[LED_COUNT][3] = {};
    uint8_t _lastBright = 255;
};

extern DisplayUI Display;