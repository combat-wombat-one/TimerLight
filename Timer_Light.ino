// ============================================================
//  Timer Light - main sketch
//  Wemos D1 mini (ESP8266) + PCA9685 + 5x RGB LED + ST7789 TFT
//
//  Modules (see folder):
//    config.h    - pins & settings
//    Leds        - PCA9685 driven RGB LEDs
//    DisplayUI   - ST7789 status page + test patterns
//    Inputs      - buzzer, push button, A0 buttons / LDR
//    WebApp      - local web server + JSON API
//
//  Libraries required (Library Manager):
//    - Adafruit PWM Servo Driver Library
//    - Adafruit ST7735 and ST7789 Library  (pulls in Adafruit GFX)
//    - Adafruit GFX Library                (dependency of the above)
//    ESP8266WiFi / ESP8266WebServer / EEPROM ship with the
//    ESP8266 Arduino core - nothing to install for those.
// ============================================================

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <EEPROM.h>
#include "config.h"
#include "Leds.h"
#include "DisplayUI.h"
#include "Inputs.h"
#include "WebApp.h"

ESP8266WebServer server(WEB_PORT);

// Wi-Fi credentials actually in use (EEPROM or config.h)
static char wifiSsid[33];
static char wifiPass[64];
static bool apMode = false;

// Timing bookkeeping
static uint32_t lastStatusMs = 0;
static uint32_t lastWipeMs   = 0;
static uint32_t lastTestMs   = 0;
static uint32_t lastAutoMs   = 0;

// Switch handling
static bool longPressFired = false;
static TestPattern lastNonStatus = PATTERN_COLOR_BARS;

// ---------------- Wi-Fi ----------------

static void startApMode() {
    apMode = true;
    WiFi.persistent(false);
    WiFi.disconnect(false);
    WiFi.mode(WIFI_AP);
    WiFi.setSleepMode(WIFI_NONE_SLEEP);
    delay(100);

    const char *pass = (AP_PASSWORD[0] != '\0') ? AP_PASSWORD : nullptr;
    bool ok = WiFi.softAP(AP_SSID, pass, 1, false, 8); // ch 1, up to 8 clients
    delay(100);

    Serial.printf("AP %s  SSID=%s  IP=%s\n",
                  ok ? "started" : "FAILED",
                  AP_SSID,
                  WiFi.softAPIP().toString().c_str());
}

static void connectWiFi() {
    WebApp::loadWifi(wifiSsid, sizeof(wifiSsid), wifiPass, sizeof(wifiPass));

    // Fall back to credentials compiled into config.h
    if (wifiSsid[0] == '\0') {
        strlcpy(wifiSsid, WIFI_SSID, sizeof(wifiSsid));
        strlcpy(wifiPass, WIFI_PASSWORD, sizeof(wifiPass));
    }

    // Nothing usable configured (or still the placeholders) -> straight to AP
    if (wifiSsid[0] == '\0' || strcmp(wifiSsid, "YOUR_WIFI_SSID") == 0) {
        startApMode();
        return;
    }

    WiFi.mode(WIFI_STA);
    WiFi.hostname(WIFI_HOSTNAME);
    Display.showMessage("Connecting...", wifiSsid);
    Serial.printf("Connecting to '%s'...\n", wifiSsid);
    WiFi.begin(wifiSsid, wifiPass);

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED &&
           (millis() - start) < STA_CONNECT_TIMEOUT_MS) {
        delay(250);
        Inputs::update();          // keep inputs alive during the wait
        WebApp::handleClient();
    }

    if (WiFi.status() == WL_CONNECTED) {
        apMode = false;
        Serial.printf("Connected. IP=%s RSSI=%d\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
    } else {
        Serial.println("STA connect failed - starting AP fallback");
        WiFi.disconnect();
        startApMode();
    }
}

// ---------------- setup / loop ----------------

void setup() {
    Serial.begin(115200);
    delay(50);
    Serial.println("\n--- Timer Light boot ---");

    Display.begin();
    Display.setPattern(PATTERN_STATUS);
    Display.showMessage("Timer Light", "starting...");

    Strip.begin();
    Inputs::begin();
    EEPROM.begin(128);

    connectWiFi();

    WebApp::begin(server);
    server.begin();
    Serial.printf("Web server on port %d\n", WEB_PORT);

    Inputs::beep(1800, 80);
}

void loop() {
    uint32_t now = millis();

    Inputs::update();
    WebApp::handleClient();

    // Wi-Fi credential change requested from the web UI -> reboot
    if (WebApp::wifiChanged) {
        Display.showMessage("New settings", "rebooting...");
        delay(500);
        ESP.restart();
        return;
    }

    // --- display ---
    if (Display.pattern() == PATTERN_STATUS) {
        if (now - lastStatusMs >= STATUS_REFRESH_MS) {
            lastStatusMs = now;
            String ipStr = apMode ? WiFi.softAPIP().toString()
                                  : WiFi.localIP().toString();
            uint8_t ledColors[LED_COUNT][3];
            for (uint8_t i = 0; i < LED_COUNT; i++)
                Strip.getLed(i, ledColors[i][0], ledColors[i][1], ledColors[i][2]);
            Display.drawStatus(ipStr.c_str(), (int8_t)WiFi.RSSI(),
                               ledColors, Strip.brightness());
        }
    } else if (now - lastWipeMs >= 80) {
        // animated pattern (RGB wipe): throttle to ~12 fps
        lastWipeMs = now;
        Display.runPattern();
    }

    // --- LED test / effects ---
    if (WebApp::testLedActive && now - lastTestMs >= 40) {
        lastTestMs = now;
        Strip.testCycle();
    }

    // --- LDR auto brightness ---
    if (WebApp::autoBright && now - lastAutoMs >= 500) {
        lastAutoMs = now;
        // Map LDR 0..100% to brightness 20..255, apply with a deadband
        uint8_t target = (uint8_t)map(Inputs::ldrPercent(), 0, 100, 20, 255);
        int diff = (int)target - (int)Strip.brightness();
        if (diff > 2 || diff < -2) Strip.setBrightness(target);
    }

    // --- D3 push button (optional) ---
    if (Inputs::switchHeld(2000) && !longPressFired) {
        // long press: toggle the LED rainbow test
        longPressFired = true;
        WebApp::testLedActive = !WebApp::testLedActive;
        if (!WebApp::testLedActive) Strip.setAll(0, 0, 0);
        Inputs::beep(WebApp::testLedActive ? 2400 : 1200, 120);
    }
    if (Inputs::switchJustPressed()) {
        if (!longPressFired) {
            // short press: cycle display patterns (Status -> patterns -> Status)
            int p = (int)Display.pattern();
            p = (p >= PATTERN_RGB_WIPE) ? PATTERN_STATUS : p + 1;
            if (Display.pattern() != PATTERN_STATUS) lastNonStatus = Display.pattern();
            Display.setPattern((TestPattern)p);
            Inputs::beep(1600, 60);
        }
        longPressFired = false;
    }
    (void)lastNonStatus;   // reserved for future "wake to last pattern" use
}