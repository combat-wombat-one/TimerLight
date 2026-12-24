#pragma once
#include <ESP8266WebServer.h>

// Web UI + JSON API. Registered against a server owned by the sketch.
namespace WebApp {
    void begin(ESP8266WebServer &server);
    void handleClient();               // call from loop()

    // Settings changed via web (read by sketch)
    extern bool wifiChanged;           // set true after new credentials saved (sketch reboots)
    extern bool testLedActive;         // LED rainbow test running
    extern bool autoBright;            // auto-adjust LED brightness from LDR

    // Wi-Fi credentials stored in EEPROM
    void loadWifi(char *ssid, size_t maxSsid, char *pass, size_t maxPass);
    void saveWifi();                   // stores credentials entered via /api/wifi
    void clearWifi();                 // wipes stored credentials
};