#include "Leds.h"
#include "config.h"
#include <math.h>

namespace {
    const uint8_t RING_ORDER[5] = LED_RING_ORDER;
    const uint16_t FRAME_INTERVAL_MS = 20; // ~50 FPS

    uint8_t ringToLed(uint8_t pos) {
        if (LED_COUNT == 5) return RING_ORDER[pos % 5];
        return (uint8_t)(pos % LED_COUNT);
    }

    // Full 6-sector HSV -> RGB (0..255)
    void hsvToRgb(uint8_t h, uint8_t s, uint8_t v, uint8_t &r, uint8_t &g, uint8_t &b) {
        if (s == 0) { r = g = b = v; return; }
        uint8_t region = h / 43;                 // 0..5
        uint8_t rem = (h - (region * 43)) * 6;   // 0..252
        uint8_t p = (uint8_t)(((uint32_t)v * (255 - s)) / 255);
        uint8_t q = (uint8_t)(((uint32_t)v * (255 - ((uint32_t)s * rem) / 255)) / 255);
        uint8_t t = (uint8_t)(((uint32_t)v * (255 - ((uint32_t)s * (255 - rem)) / 255)) / 255);
        switch (region) {
            case 0:  r = v; g = t; b = p; break;
            case 1:  r = q; g = v; b = p; break;
            case 2:  r = p; g = v; b = t; break;
            case 3:  r = p; g = q; b = v; break;
            case 4:  r = t; g = p; b = v; break;
            default: r = v; g = p; b = q; break;
        }
    }
}

void LedStrip::begin() {
    _pwm.begin();
    _pwm.setOscillatorFrequency(PCA9685_OSC_KHZ * 1000);
    _pwm.setPWMFreq(PCA9685_PWM_HZ);
    for (uint8_t ch = 0; ch < 16; ch++) writeChannel(ch, 0);
    setAll(0, 0, 0);
}

// scale 0..255 -> 0..4095 with global brightness applied
uint16_t LedStrip::scale(uint8_t v) const {
    uint32_t scaled = (uint32_t)v * _brightness / 255;
    return (uint16_t)(scaled * 4095UL / 255UL);
}

void LedStrip::writeChannel(uint8_t channel, uint16_t value0_4095) {
    if (channel > 15) return;
    _pwm.setPin(channel, value0_4095, LED_COMMON_ANODE);
}

void LedStrip::setLed(uint8_t index, uint8_t r, uint8_t g, uint8_t b) {
    if (index >= LED_COUNT) return;
    _state[index][0] = r;
    _state[index][1] = g;
    _state[index][2] = b;
    uint8_t base = LED_CHANNEL_START + index * 3;

    writeChannel(base + 0, scale(r));

    if (base + 1 <= 15) {
        writeChannel(base + 1, scale(g));
    } else if (LED6_GREEN_CHANNEL >= 0) {
        writeChannel(LED6_GREEN_CHANNEL, scale(g));
    }

    if (base + 2 <= 15) {
        writeChannel(base + 2, scale(b));
    } else if (LED6_BLUE_CHANNEL >= 0) {
        writeChannel(LED6_BLUE_CHANNEL, scale(b));
    }
}

void LedStrip::setAll(uint8_t r, uint8_t g, uint8_t b) {
    for (uint8_t i = 0; i < LED_COUNT; i++) setLed(i, r, g, b);
}

void LedStrip::setBrightness(uint8_t level) {
    _brightness = level;
    for (uint8_t i = 0; i < LED_COUNT; i++)
        setLed(i, _state[i][0], _state[i][1], _state[i][2]);
}

void LedStrip::getLed(uint8_t index, uint8_t &r, uint8_t &g, uint8_t &b) const {
    if (index >= LED_COUNT) { r = g = b = 0; return; }
    r = _state[index][0]; g = _state[index][1]; b = _state[index][2];
}

void LedStrip::setSpeed(uint8_t speed1_100) {
    _speed = (uint8_t)constrain(speed1_100, 1, 100);
}

float LedStrip::speedScale() const {
    if (_speed <= 50) return 0.25f + (_speed / 50.0f) * 0.75f; // 0.265x .. 1.0x
    return 1.0f + ((_speed - 50) / 50.0f) * 2.0f;             // 1.0x .. 3.0x
}

void LedStrip::setFlashColor(uint8_t r, uint8_t g, uint8_t b) {
    _flashColor[0] = r;
    _flashColor[1] = g;
    _flashColor[2] = b;
}

void LedStrip::getFlashColor(uint8_t &r, uint8_t &g, uint8_t &b) const {
    r = _flashColor[0];
    g = _flashColor[1];
    b = _flashColor[2];
}

void LedStrip::setTimerMinutes(uint16_t minutes) {
    if (minutes == 0) {
        _timerActive = false;
        _timerEndMs = 0;
    } else {
        _timerActive = true;
        _timerEndMs = millis() + (uint32_t)minutes * 60000UL;
    }
}

uint32_t LedStrip::timerRemainingSec() const {
    if (!_timerActive) return 0;
    int32_t rem = (int32_t)(_timerEndMs - millis());
    if (rem <= 0) return 0;
    return (uint32_t)((rem + 999) / 1000);
}

void LedStrip::setEffect(LedEffect effect) {
    if (effect >= EFFECT_COUNT) effect = EFFECT_NONE;
    _effect = effect;
    if (effect == EFFECT_NONE) return;
    initEffect(effect);
}

void LedStrip::initEffect(LedEffect effect) {
    randomSeed((uint32_t)micros() ^ ESP.getCycleCount());
    _lastFrameMs = 0; // draw immediately on next update()
    _effectStepMs = millis();

    switch (effect) {
        case EFFECT_RAINBOW:
            _rainbowPos = 0.0f;
            break;

        case EFFECT_ALT_RED_GREEN:
            _altPhase = false;
            for (uint8_t k = 0; k < LED_COUNT; k++) {
                bool red = (k & 1) == 0;
                setLed(ringToLed(k), red ? 255 : 0, red ? 0 : 255, 0);
            }
            break;

        case EFFECT_RANDOM_FADE:
            for (uint8_t i = 0; i < LED_COUNT; i++) {
                _curHue16[i] = (uint16_t)random(0, 65536);
                _targetHue16[i] = (uint16_t)random(0, 65536);
                _hueSpeed[i] = (uint16_t)random(55, 130);
            }
            break;

        case EFFECT_BREATHE: {
            uint8_t base = (uint8_t)random(0, 256);
            uint8_t step = 256 / LED_COUNT;
            for (uint8_t i = 0; i < LED_COUNT; i++) {
                int16_t h = base + i * step + random(-12, 13);
                _fixedHue[i] = (uint8_t)(h & 0xFF);
            }
            for (uint8_t i = LED_COUNT - 1; i > 0; i--) {
                uint8_t j = (uint8_t)random(0, i + 1);
                uint8_t tmp = _fixedHue[i];
                _fixedHue[i] = _fixedHue[j];
                _fixedHue[j] = tmp;
            }
            for (uint8_t i = 0; i < LED_COUNT; i++) {
                _breathePhase[i] = (float)random(0, 628) / 100.0f;
                _breatheStep[i] = 6.2831853f / (float)random(190, 260);
            }
            break;
        }

        case EFFECT_ORBIT:
            _orbitHue = (uint8_t)random(0, 256);
            _orbitPos = 0.0f;
            break;

        case EFFECT_CANDLE:
            for (uint8_t i = 0; i < LED_COUNT; i++) {
                _breathePhase[i] = (float)random(0, 628) / 100.0f;
                _breatheStep[i] = 6.2831853f / (float)random(75, 140);
            }
            break;

        case EFFECT_OCEAN:
        case EFFECT_AURORA:
            _orbitPos = 0.0f;
            break;

        case EFFECT_SPARKLE_FLASH:
            _flashOn = false;
            _lastFlashLed = 255;
            _effectStepMs = 0; // trigger first flash immediately
            setAll(0, 0, 0);
            break;

        case EFFECT_FLASH_ALL:
            _flashOn = false;
            _effectStepMs = 0; // trigger first flash immediately
            setAll(0, 0, 0);
            break;

        default:
            break;
    }
}

void LedStrip::update() {
    uint32_t now = millis();

    // Check sleep timer even if no animated effect is running
    if (_timerActive && (int32_t)(now - _timerEndMs) >= 0) {
        _timerActive = false;
        _timerEndMs = 0;
        _effect = EFFECT_NONE;
        setAll(0, 0, 0);
        return;
    }

    if (_effect == EFFECT_NONE) return;
    if (_lastFrameMs != 0 && (now - _lastFrameMs) < FRAME_INTERVAL_MS) return;
    _lastFrameMs = now;

    float spd = speedScale();

    switch (_effect) {
        case EFFECT_RAINBOW: {
            uint8_t r, g, b;
            hsvToRgb((uint8_t)_rainbowPos, 255, 255, r, g, b);
            setAll(r, g, b);
            _rainbowPos += 0.9f * spd;
            if (_rainbowPos >= 256.0f) _rainbowPos -= 256.0f;
            break;
        }

        case EFFECT_ALT_RED_GREEN: {
            uint32_t interval = (uint32_t)(800.0f / spd);
            if (now - _effectStepMs >= interval) {
                _effectStepMs = now;
                _altPhase = !_altPhase;
                for (uint8_t k = 0; k < LED_COUNT; k++) {
                    bool red = ((k & 1) == 0) ^ _altPhase;
                    setLed(ringToLed(k), red ? 255 : 0, red ? 0 : 255, 0);
                }
            }
            break;
        }

        case EFFECT_RANDOM_FADE: {
            for (uint8_t i = 0; i < LED_COUNT; i++) {
                uint16_t step = (uint16_t)fmaxf(10.0f, _hueSpeed[i] * spd);
                int16_t diff = (int16_t)(_targetHue16[i] - _curHue16[i]);
                if (diff > (int16_t)step) {
                    _curHue16[i] += step;
                } else if (diff < -(int16_t)step) {
                    _curHue16[i] -= step;
                } else {
                    _curHue16[i] = _targetHue16[i];
                    _targetHue16[i] = (uint16_t)random(0, 65536);
                    _hueSpeed[i] = (uint16_t)random(55, 130);
                }
                uint8_t r, g, b;
                hsvToRgb((uint8_t)(_curHue16[i] >> 8), 255, 255, r, g, b);
                setLed(i, r, g, b);
            }
            break;
        }

        case EFFECT_BREATHE: {
            for (uint8_t i = 0; i < LED_COUNT; i++) {
                _breathePhase[i] += _breatheStep[i] * spd;
                if (_breathePhase[i] >= 6.2831853f) _breathePhase[i] -= 6.2831853f;
                float s = 0.5f * (1.0f - cosf(_breathePhase[i]));
                uint8_t val = (uint8_t)(s * s * 255.0f + 0.5f);
                uint8_t r, g, b;
                hsvToRgb(_fixedHue[i], 255, val, r, g, b);
                setLed(i, r, g, b);
            }
            break;
        }

        case EFFECT_ORBIT: {
            const float radius = 1.65f;
            for (uint8_t k = 0; k < LED_COUNT; k++) {
                float d = fabsf(_orbitPos - (float)k);
                if (d > (float)LED_COUNT * 0.5f) d = (float)LED_COUNT - d;
                uint8_t val = 0;
                if (d < radius) {
                    float w = 0.5f * (1.0f + cosf((d / radius) * 3.14159265f));
                    val = (uint8_t)(w * w * 255.0f + 0.5f);
                }
                uint8_t r, g, b;
                hsvToRgb(_orbitHue, 255, val, r, g, b);
                setLed(ringToLed(k), r, g, b);
            }
            float step = 0.035f * spd;
            _orbitPos += _reverse ? -step : step;
            if (_orbitPos >= (float)LED_COUNT) _orbitPos -= (float)LED_COUNT;
            if (_orbitPos < 0.0f)              _orbitPos += (float)LED_COUNT;
            break;
        }

        case EFFECT_CANDLE: {
            for (uint8_t i = 0; i < LED_COUNT; i++) {
                _breathePhase[i] += _breatheStep[i] * spd;
                if (_breathePhase[i] >= 6.2831853f) _breathePhase[i] -= 6.2831853f;
                float w = 0.5f * (1.0f + cosf(_breathePhase[i]));
                uint8_t r = (uint8_t)(210 + w * 45);
                uint8_t g = (uint8_t)(65 + w * 70);
                uint8_t b = (uint8_t)(2 + w * 14);
                setLed(i, r, g, b);
            }
            break;
        }

        case EFFECT_OCEAN: {
            for (uint8_t k = 0; k < LED_COUNT; k++) {
                float angle = k * (6.2831853f / (float)LED_COUNT) - _orbitPos;
                float w = 0.5f * (1.0f + sinf(angle));
                uint8_t hue = (uint8_t)(120 + w * 42);
                uint8_t val = (uint8_t)(110 + w * 145);
                uint8_t r, g, b;
                hsvToRgb(hue, 255, val, r, g, b);
                setLed(ringToLed(k), r, g, b);
            }
            float step = 0.03f * spd;
            _orbitPos += _reverse ? -step : step;
            if (_orbitPos >= 6.2831853f) _orbitPos -= 6.2831853f;
            if (_orbitPos < 0.0f)        _orbitPos += 6.2831853f;
            break;
        }

        case EFFECT_AURORA: {
            for (uint8_t k = 0; k < LED_COUNT; k++) {
                float angle = k * (6.2831853f / (float)LED_COUNT) - _orbitPos;
                float w = 0.5f * (1.0f + sinf(angle));
                uint8_t hue = (uint8_t)(95 + w * 103);
                uint8_t val = (uint8_t)(135 + 120 * (0.5f + 0.5f * cosf(angle * 2.0f)));
                uint8_t r, g, b;
                hsvToRgb(hue, 240, val, r, g, b);
                setLed(ringToLed(k), r, g, b);
            }
            float step = 0.02f * spd;
            _orbitPos += _reverse ? -step : step;
            if (_orbitPos >= 6.2831853f) _orbitPos -= 6.2831853f;
            if (_orbitPos < 0.0f)        _orbitPos += 6.2831853f;
            break;
        }

        case EFFECT_SPARKLE_FLASH: {
            uint32_t interval = _flashOn ? (uint32_t)(75.0f / spd) : (uint32_t)(45.0f / spd);
            if (_effectStepMs == 0 || (now - _effectStepMs) >= interval) {
                _effectStepMs = now;
                _flashOn = !_flashOn;
                setAll(0, 0, 0);
                if (_flashOn) {
                    uint8_t idx = (uint8_t)random(0, LED_COUNT);
                    if (LED_COUNT > 1 && idx == _lastFlashLed) {
                        idx = (uint8_t)((idx + 1 + random(0, LED_COUNT - 1)) % LED_COUNT);
                    }
                    _lastFlashLed = idx;
                    uint8_t r, g, b;
                    hsvToRgb((uint8_t)random(0, 256), 255, 255, r, g, b);
                    setLed(idx, r, g, b);
                }
            }
            break;
        }

        case EFFECT_FLASH_ALL: {
            uint32_t interval = (uint32_t)(80.0f / spd);
            if (_effectStepMs == 0 || (now - _effectStepMs) >= interval) {
                _effectStepMs = now;
                _flashOn = !_flashOn;
                if (_flashOn) setAll(_flashColor[0], _flashColor[1], _flashColor[2]);
                else          setAll(0, 0, 0);
            }
            break;
        }

        default:
            break;
    }
}

void LedStrip::testCycle() {
    if (_effect == EFFECT_NONE) setEffect(EFFECT_RAINBOW);
    update();
}

LedStrip Strip;