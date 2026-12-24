#include "DisplayUI.h"
#include <SPI.h>
#include <string.h>

DisplayUI Display;

// ---------------- init ----------------
void DisplayUI::begin() {
    SPI.begin(); // uses default ESP8266 SPI pins: SCK=D5(GPIO14), MOSI=D7(GPIO13)
#if TFT_BL >= 0
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, TFT_BL_ACTIVE_LOW ? LOW : HIGH);
#endif
#if TFT_RST < 0
    delay(50);
#endif
    _tft.init(TFT_WIDTH, TFT_HEIGHT, SPI_MODE2);
    _tft.setSPISpeed(TFT_SPI_SPEED);
    _tft.setRotation(TFT_ROTATION);
    _screenOn = true;
    fillScreen16(_tft.color565(20, 20, 30));
}

void DisplayUI::fillScreen16(uint16_t color) {
    _tft.fillScreen(color);
}

void DisplayUI::setBacklight(uint8_t level) {
#if TFT_BL >= 0
    uint8_t v = TFT_BL_ACTIVE_LOW ? (uint8_t)(255 - level) : level;
    analogWrite(TFT_BL, v);
#else
    (void)level;
#endif
}

void DisplayUI::setScreenOn(bool on) {
    if (_screenOn == on) return;
    _screenOn = on;
    if (!on) {
        fillScreen16(0x0000);
        _tft.enableDisplay(false);
        _tft.enableSleep(true);
        setBacklight(0);
    } else {
        _tft.enableSleep(false);
        delay(120);
        _tft.enableDisplay(true);
        setBacklight(255);
        setPattern(_pattern);
        if (_pattern == PATTERN_STATUS && _hasStatus) {
            drawStatus(_lastIp, _lastRssi, _lastLeds, _lastBright);
        }
    }
}

// ---------------- patterns ----------------
void DisplayUI::drawColorBars() {
    static const uint16_t bars[] = {
        _tft.color565(255,255,255), _tft.color565(255,255,0),
        _tft.color565(0,255,255),   _tft.color565(0,255,0),
        _tft.color565(255,0,255),   _tft.color565(255,0,0),
        _tft.color565(0,0,255),     _tft.color565(0,0,0)
    };
    int16_t w = _tft.width();
    int16_t bw = w / 8;
    for (int i = 0; i < 8; i++)
        _tft.fillRect(i * bw, 0, (i == 7) ? (w - i * bw) : bw, _tft.height(), bars[i]);
}

void DisplayUI::drawGrayRamp() {
    int16_t steps = 16;
    int16_t sw = _tft.width() / steps;
    for (int i = 0; i < steps; i++) {
        uint8_t g = (uint8_t)(i * 255 / (steps - 1));
        _tft.fillRect(i * sw, 0, (i == steps - 1) ? (_tft.width() - i * sw) : sw,
                      _tft.height(), _tft.color565(g, g, g));
    }
}

void DisplayUI::drawChecker() {
    int16_t cell = 16;
    for (int y = 0; y < _tft.height(); y += cell)
        for (int x = 0; x < _tft.width(); x += cell) {
            bool on = ((x / cell) + (y / cell)) & 1;
            _tft.fillRect(x, y, cell, cell, on ? 0xFFFF : 0x0000);
        }
}

void DisplayUI::drawSolid(uint16_t color) { _tft.fillScreen(color); }

bool DisplayUI::advanceWipe() {
    static const uint16_t seq[] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0xFFE0, 0x07FF, 0xF81F};
    const int steps = 7;
    _wipeStep++;
    int band = (_wipeStep / 8) % steps;
    int16_t w = _tft.width();
    int16_t bandW = w / steps;
    for (int i = 0; i <= band; i++) {
        int16_t x = i * bandW;
        int16_t bw = (i == steps - 1) ? (w - x) : bandW;
        _tft.fillRect(x, 0, bw, _tft.height(), seq[i]);
    }
    return true;
}

void DisplayUI::setPattern(TestPattern p) {
    _pattern = p;
    _wipeStep = 0;
    if (!_screenOn) return;
    switch (p) {
        case PATTERN_COLOR_BARS: drawColorBars(); break;
        case PATTERN_GRAY_RAMP:  drawGrayRamp(); break;
        case PATTERN_SOLID_RED:   drawSolid(0xF800); break;
        case PATTERN_SOLID_GREEN: drawSolid(0x07E0); break;
        case PATTERN_SOLID_BLUE:  drawSolid(0x001F); break;
        case PATTERN_SOLID_WHITE: drawSolid(0xFFFF); break;
        case PATTERN_CHECKER:     drawChecker(); break;
        case PATTERN_RGB_WIPE:    fillScreen16(0x0000); break;
        case PATTERN_STATUS:
        default:
            fillScreen16(_tft.color565(20, 20, 30));
            break;
    }
}

bool DisplayUI::runPattern() {
    if (!_screenOn) return false;
    if (_pattern == PATTERN_RGB_WIPE) { advanceWipe(); return true; }
    return false;
}

// ---------------- status page ----------------
void DisplayUI::drawStatus(const char *ip, int8_t rssi,
                           const uint8_t leds[LED_COUNT][3], uint8_t ledBright) {
    // Cache latest values even while screen is off
    _hasStatus = true;
    strlcpy(_lastIp, ip, sizeof(_lastIp));
    _lastRssi = rssi;
    memcpy(_lastLeds, leds, sizeof(_lastLeds));
    _lastBright = ledBright;

    if (!_screenOn) return;

    _tft.fillRect(0, 0, _tft.width(), 172, _tft.color565(20, 20, 30));

    _tft.setTextSize(3);
    _tft.setCursor(4, 4);
    _tft.setTextColor(ST77XX_CYAN);
    _tft.print("Timer Light");

    _tft.setTextSize(2);
    _tft.setTextColor(ST77XX_WHITE);
    _tft.setCursor(4, 38);
    _tft.print("IP: ");
    _tft.print(ip);

    _tft.setCursor(4, 60);
    _tft.print("RSSI: ");
    _tft.print(rssi);
    _tft.print(" dBm");

    // LED state swatches
    int16_t y0 = 88;
    int16_t boxH = 28;
    int16_t gap = 2;
    int16_t boxW = (_tft.width() - 8 - gap * (LED_COUNT - 1)) / LED_COUNT;
    for (int i = 0; i < LED_COUNT; i++) {
        int16_t x = 4 + i * (boxW + gap);
        uint16_t c = _tft.color565(leds[i][0], leds[i][1], leds[i][2]);
        _tft.fillRect(x, y0, boxW, boxH, c);
        _tft.drawRect(x, y0, boxW, boxH, ST77XX_WHITE);
        _tft.setCursor(x + (boxW - 12) / 2, y0 + boxH + 4);
        _tft.setTextColor(_tft.color565(160, 160, 160));
        _tft.print(i + 1);
    }

    _tft.setCursor(4, y0 + boxH + 32);
    _tft.setTextColor(_tft.color565(160, 160, 160));
    _tft.print("Bright: ");
    _tft.print(ledBright);
    _tft.print("/255");
}

void DisplayUI::showMessage(const char *line1, const char *line2) {
    if (!_screenOn) return;
    int16_t cy = _tft.height() / 2;
    _tft.fillRect(0, cy - 24, _tft.width(), 48, _tft.color565(20, 20, 30));
    _tft.setTextSize(2);
    _tft.setTextColor(ST77XX_YELLOW);
    if (line2) {
        _tft.setCursor(4, cy - 20);
        _tft.print(line1);
        _tft.setCursor(4, cy + 4);
        _tft.print(line2);
    } else {
        _tft.setCursor(4, cy - 8);
        _tft.print(line1);
    }
}