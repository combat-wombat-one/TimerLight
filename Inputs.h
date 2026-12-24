#pragma once
#include "config.h"
#include <stdint.h>

// Buzzer (D0/GPIO16 via tone()), A0 analog buttons (BTN 1 & BTN 2), and optional D3/LDR.
namespace Inputs {
    void begin();
    void update();                          // debounce + filter; call every loop()

    void beep(uint16_t freqHz = 2000, uint16_t ms = 100);
    void stopBeep();

    // A0 2-button ladder
    uint8_t activeButton();                 // 0 = none, 1 = BTN 1, 2 = BTN 2
    uint16_t buttonRaw();                   // latest A0 reading (0..1023)
    bool btn1Pressed();
    bool btn1JustPressed();                 // true once per press
    bool btn2Pressed();
    bool btn2JustPressed();                 // true once per press (or toggle if BTN2_BOTH_EDGES)

    // D3 switch (kept for compatibility)
    bool switchPressed();
    bool switchJustPressed();
    bool switchHeld(uint32_t ms);

    // LDR (returns 1023 / 100% when A0_IS_BUTTONS is true)
    uint16_t ldrRaw();
    uint8_t ldrPercent();
}