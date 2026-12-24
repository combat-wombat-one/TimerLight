#pragma once
// ============================================================
//  Timer Light - configuration
//  Wemos D1 mini (ESP8266) + PCA9685 + ST7789
// ============================================================

// ---------- Wi-Fi ----------
// Credentials used on first boot (or after "clear WiFi" is triggered).
// Once connected they can be changed from the web UI and are stored in EEPROM.
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"
#define WIFI_HOSTNAME   "timerlight"     // reach at http://timerlight.local


// Fallback access point if STA connect fails (open network on purpose)
#define AP_SSID         "TimerLight-SETUP"
#define AP_PASSWORD     ""               // empty = open AP; or set >= 8 chars
#define STA_CONNECT_TIMEOUT_MS 15000UL

// ---------- PCA9685 ----------
#define PCA9685_ADDR        0x40         // default address (0x40..0x5F for solder jumpers)
#define PCA9685_OSC_KHZ     25000        // 25000 for most modules, 27000 for Adafruit versions
#define PCA9685_PWM_HZ      200          // PWM refresh for LEDs (higher = smoother, no flicker)
#define LED_COUNT           5            // number of RGB LEDs (6 x 3 = 18 channels; PCA9685 has only 16,
                                         //  so ch 0-13 drive LEDs 1-5 and ch 14-15 + one shared channel drive LED6)
#define LED_CHANNEL_START   0            // first PCA9685 channel used (LED0 -> ch 0,1,2 ...; LED5 -> ch 14,15,2)
#define LED_COMMON_ANODE    false         // true = invert PWM (0 = full on), false = common cathode
// 6 LEDs x 3 = 18 channels needed, but the PCA9685 has only 16.
// Mapping: LEDs 1-5 use ch 0-14; LED6 red uses ch 15.
// LED6 green & blue SHARE ch 1 (LED1 green) and ch 2 (LED1 blue) - cross-talk:
// setting LED1's green/blue also changes LED6's green/blue. Set to -1 to disable.
#define LED6_GREEN_CHANNEL  -1       // shared with LED1 green
#define LED6_BLUE_CHANNEL   -1            // shared with LED1 blue
#define LED_GLOBAL_BRIGHTNESS 255        // 0..255 master brightness for all LEDs

#define LED_RING_ORDER      { 0, 3, 1, 4, 2 } // clockwise physical order: LED 1, 4, 2, 5, 3

// ---------- ST7789 display (hardware SPI on ESP8266) ----------
// ESP8266 fixed SPI pins: SCK = D5 (GPIO14), MOSI = D7 (GPIO13)
#define TFT_CS    -1                     // GPIO15 (add 10k pulldown if board enters flash mode at boot)
#define TFT_DC    D8                     // GPIO12
#define TFT_RST   D4                     // RST pin tied to ESP RST (frees D3 for the button)
#define TFT_BL    -1                     // backlight GPIO, -1 = always on / not wired
#define TFT_BL_ACTIVE_LOW false

// Panel geometry - pick ONE and adapt offsets:
//   1.14" 135x240 : WIDTH 135, HEIGHT 240, ROT 1, X_OFFSET 52,  Y_OFFSET 40
//   1.3"  240x240 : WIDTH 240, HEIGHT 240, ROT 1, X_OFFSET  0,  Y_OFFSET  0
//   1.69"/2.0" 240x320 : WIDTH 240, HEIGHT 320, ROT 1, X_OFFSET 0, Y_OFFSET 0
#define TFT_WIDTH   240
#define TFT_HEIGHT  240
#define TFT_ROTATION 3                   // 0..3 (1 or 3 = landscape)
#define TFT_X_OFFSET 0
#define TFT_Y_OFFSET 0
#define TFT_SPI_SPEED 27000000UL        // Hz; lower to 8-16 MHz if display glitches

// ---------- Web server ----------
#define WEB_PORT          80
#define STATUS_REFRESH_MS 500           // how often the display status page refreshes

// ---------- Peripherals ----------
#define BUZZER_PIN      D0               // GPIO16, passive buzzer (+ leg), other leg to GND
#define SWITCH_PIN      D3               // GPIO0, optional button to GND (INPUT_PULLUP)
#define LDR_PIN         A0               // legacy define if A0_IS_BUTTONS is false

// Two-button analog ladder on A0 (disables LDR auto-brightness when true)
#define A0_IS_BUTTONS   true
#define BTN_ADC_PIN     A0
#define BTN1_MIN_RAW    250              // press threshold for BTN 1
#define BTN1_REL_RAW    180              // release threshold (hysteresis)
#define BTN2_MIN_RAW    780              // press threshold for BTN 2
#define BTN2_REL_RAW    700              // release threshold (hysteresis)
#define BTN2_BOTH_EDGES false            // set true if BTN 2 is a latching toggle switch

// ---------- EEPROM (WiFi credentials) ----------
#define EEPROM_MAGIC     0x54
#define EEPROM_OFF_MAGIC 0               // 1 byte
#define EEPROM_OFF_SSID  1               // 33 bytes
#define EEPROM_OFF_PASS  34              // 64 bytes