#include "Inputs.h"
#include <Arduino.h>

namespace {
    // --- D3 switch debounce (30 ms) ---
    const uint32_t DEBOUNCE_MS = 30;
    uint32_t lastChangeMs = 0;
    bool rawState = false;
    bool stableState = false;
    bool justPressedFlag = false;
    uint32_t pressStartMs = 0;
    bool pressing = false;

    // --- A0 2-button debounce + hysteresis (50 ms for non-tactile BTN 2 stability) ---
    const uint32_t A0_DEBOUNCE_MS = 50;
    uint16_t a0LastRaw = 0;
    uint8_t  a0RawBtn = 0;
    uint8_t  a0StableBtn = 0;
    uint32_t a0LastChangeMs = 0;
    bool     btn1Event = false;
    bool     btn2Event = false;

    // --- LDR moving average (when A0_IS_BUTTONS is false) ---
    const uint8_t LDR_SAMPLES = 16;
    uint16_t ldrBuf[LDR_SAMPLES];
    uint8_t  ldrIdx = 0;
    uint32_t ldrSum = 0;
    uint32_t ldrAvg = 1023;
    uint32_t lastLdrMs = 0;

    uint8_t classifyA0(uint16_t raw, uint8_t prev) {
        // Hysteresis prevents flicker on non-tactile/soft buttons
        if (prev == 2) {
            if (raw >= BTN2_REL_RAW) return 2;
            if (raw >= BTN1_MIN_RAW) return 1;
            return 0;
        }
        if (prev == 1) {
            if (raw >= BTN2_MIN_RAW) return 2;
            if (raw >= BTN1_REL_RAW) return 1;
            return 0;
        }
        if (raw >= BTN2_MIN_RAW) return 2;
        if (raw >= BTN1_MIN_RAW) return 1;
        return 0;
    }
}

void Inputs::begin() {
    pinMode(SWITCH_PIN, INPUT_PULLUP);
    rawState = (digitalRead(SWITCH_PIN) == LOW);
    stableState = rawState;
    pressing = rawState;
    lastChangeMs = millis();

#if A0_IS_BUTTONS
    a0LastRaw = analogRead(BTN_ADC_PIN);
    a0RawBtn = classifyA0(a0LastRaw, 0);
    a0StableBtn = a0RawBtn;
    a0LastChangeMs = millis();
    lastLdrMs = millis();
#else
    for (uint8_t i = 0; i < LDR_SAMPLES; i++) ldrBuf[i] = analogRead(LDR_PIN);
    ldrSum = 0;
    for (uint8_t i = 0; i < LDR_SAMPLES; i++) ldrSum += ldrBuf[i];
    ldrAvg = ldrSum / LDR_SAMPLES;
#endif
}

void Inputs::update() {
    uint32_t now = millis();

    // --- D3 debounced switch ---
    bool r = (digitalRead(SWITCH_PIN) == LOW);
    if (r != rawState) {
        rawState = r;
        lastChangeMs = now;
    }
    if ((now - lastChangeMs) >= DEBOUNCE_MS && r != stableState) {
        stableState = r;
        if (r) {
            pressing = true;
            pressStartMs = now;
        } else {
            justPressedFlag = true;
            pressing = false;
        }
    }

#if A0_IS_BUTTONS
    // Sample A0 every 20 ms so rapid analogRead() calls don't interfere with Wi-Fi
    if (now - lastLdrMs >= 20) {
        lastLdrMs = now;
        a0LastRaw = analogRead(BTN_ADC_PIN);
        uint8_t b = classifyA0(a0LastRaw, a0RawBtn);
        if (b != a0RawBtn) {
            a0RawBtn = b;
            a0LastChangeMs = now;
        }
    }
    if ((now - a0LastChangeMs) >= A0_DEBOUNCE_MS && a0RawBtn != a0StableBtn) {
        uint8_t prevStable = a0StableBtn;
        a0StableBtn = a0RawBtn;
        if (a0RawBtn == 1) btn1Event = true;
        if (a0RawBtn == 2) btn2Event = true;
    #if BTN2_BOTH_EDGES
        if (prevStable == 2 && a0RawBtn == 0) btn2Event = true;
    #else
        (void)prevStable;
    #endif
    }
#else
    // --- LDR filter: one new sample every ~20 ms ---
    if (now - lastLdrMs >= 20) {
        lastLdrMs = now;
        ldrSum -= ldrBuf[ldrIdx];
        ldrBuf[ldrIdx] = analogRead(LDR_PIN);
        ldrSum += ldrBuf[ldrIdx];
        ldrIdx = (uint8_t)((ldrIdx + 1) % LDR_SAMPLES);
        ldrAvg = ldrSum / LDR_SAMPLES;
    }
#endif
}

void Inputs::beep(uint16_t freqHz, uint16_t ms) {
    if (freqHz == 0 || ms == 0) { stopBeep(); return; }
    tone(BUZZER_PIN, (unsigned int)freqHz, (unsigned long)ms);
}

void Inputs::stopBeep() {
    noTone(BUZZER_PIN);
}

uint8_t Inputs::activeButton() { return a0StableBtn; }
uint16_t Inputs::buttonRaw()   { return a0LastRaw; }
bool Inputs::btn1Pressed()     { return a0StableBtn == 1; }
bool Inputs::btn2Pressed()     { return a0StableBtn == 2; }

bool Inputs::btn1JustPressed() {
    bool v = btn1Event;
    btn1Event = false;
    return v;
}

bool Inputs::btn2JustPressed() {
    bool v = btn2Event;
    btn2Event = false;
    return v;
}

bool Inputs::switchPressed() { return pressing; }

bool Inputs::switchJustPressed() {
    bool v = justPressedFlag;
    justPressedFlag = false;
    return v;
}

bool Inputs::switchHeld(uint32_t ms) {
    if (!pressing) return false;
    return (millis() - pressStartMs) >= ms;
}

uint16_t Inputs::ldrRaw() {
#if A0_IS_BUTTONS
    return 1023;
#else
    return (uint16_t)ldrAvg;
#endif
}

uint8_t Inputs::ldrPercent() {
#if A0_IS_BUTTONS
    return 100;
#else
    uint32_t p = (ldrAvg * 100UL) / 1023UL;
    return (uint8_t)constrain(p, 0UL, 100UL);
#endif
}