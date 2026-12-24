#pragma once
#include "config.h"
#include <Adafruit_PWMServoDriver.h>

enum LedEffect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_RAINBOW,        // rainbow sweep (LED test)
    EFFECT_ALT_RED_GREEN,  // alternating red & green around the ring
    EFFECT_RANDOM_FADE,    // each LED slowly cycles random colors
    EFFECT_BREATHE,        // slow breathing in fixed random colors
    EFFECT_ORBIT,          // single random light orbiting with smooth gradient
    EFFECT_CANDLE,         // warm candle / amber glow
    EFFECT_OCEAN,          // flowing ocean blue/cyan wave
    EFFECT_AURORA,         // drifting emerald/teal/violet aurora
    EFFECT_SPARKLE_FLASH,  // quick random flashes on random individual LEDs
    EFFECT_FLASH_ALL,      // quick flash of all LEDs in the same color
    EFFECT_COUNT
};

// Drives LED_COUNT common-anode (or cathode) RGB LEDs through a PCA9685.
class LedStrip {
public:
    void begin();
    void setLed(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
    void setAll(uint8_t r, uint8_t g, uint8_t b);
    void setBrightness(uint8_t level);      // 0..255 global brightness
    void getLed(uint8_t index, uint8_t &r, uint8_t &g, uint8_t &b) const;
    uint8_t brightness() const { return _brightness; }

    void setEffect(LedEffect effect);
    LedEffect effect() const { return _effect; }

    void setSpeed(uint8_t speed1_100);      // 1..100 (50 = normal)
    uint8_t speed() const { return _speed; }

    void setReverse(bool rev) { _reverse = rev; }
    bool reverse() const { return _reverse; }

    void setFlashColor(uint8_t r, uint8_t g, uint8_t b);
    void getFlashColor(uint8_t &r, uint8_t &g, uint8_t &b) const;

    void setTimerMinutes(uint16_t minutes); // 0 = disable sleep timer
    uint32_t timerRemainingSec() const;

    void update();                          // non-blocking frame & timer update
    void testCycle();                       // backward-compatible wrapper -> calls update()

private:
    void writeChannel(uint8_t channel, uint16_t value0_4095);
    uint16_t scale(uint8_t v) const;        // 0..255 -> 0..4095 with global brightness
    float speedScale() const;
    void initEffect(LedEffect effect);

    Adafruit_PWMServoDriver _pwm{PCA9685_ADDR};
    uint8_t _brightness = LED_GLOBAL_BRIGHTNESS;
    uint8_t _state[LED_COUNT][3] = {};

    LedEffect _effect = EFFECT_NONE;
    uint8_t  _speed = 50;
    bool     _reverse = false;
    uint8_t  _flashColor[3] = { 255, 255, 255 };

    bool     _timerActive = false;
    uint32_t _timerEndMs = 0;

    uint32_t _lastFrameMs = 0;
    uint32_t _effectStepMs = 0;

    // Effect state
    float    _rainbowPos = 0.0f;
    bool     _altPhase = false;
    uint16_t _curHue16[LED_COUNT] = {};
    uint16_t _targetHue16[LED_COUNT] = {};
    uint16_t _hueSpeed[LED_COUNT] = {};
    uint8_t  _fixedHue[LED_COUNT] = {};
    float    _breathePhase[LED_COUNT] = {};
    float    _breatheStep[LED_COUNT] = {};
    uint8_t  _orbitHue = 0;
    float    _orbitPos = 0.0f;
    bool     _flashOn = false;
    uint8_t  _lastFlashLed = 255;
};

extern LedStrip Strip;