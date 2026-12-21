#pragma once

// Bedside TFT screen driver. Only compiled when HAS_SCREEN is defined
// (see [env:upesy_wroom_screen] in platformio.ini) — the default potato
// build never touches this code, by design (screen is optional, never a dependency).
#if HAS_SCREEN

#include <Arduino.h>

namespace Display {

enum class Lang { EN, FR };

struct WeatherData {
  float temperatureC = 0;
  int weatherCode = -1;
  String condition;       // e.g. "cloudy", matches interpretWeatherSymbol() output
  bool wifiConnected = false;
  String lastUpdateTime;  // HH:MM, already formatted by caller

  // Extended fields (feels-like, humidity, rain chance, day forecast).
  float feelsLikeC = 0;
  int humidityPct = 0;
  int rainChance1hPct = 0;
  float rainNext1hMm = 0;
  float rainNext15mMm = 0;
  bool rainSoon = false;
  float dayMinC = 0;
  float dayMaxC = 0;
  int dayWeatherCode = -1;

  String dateTimeShort;  // e.g. "21/12 14:32", shown on the temperature row
};

// Initializes the panel + backlight. Call once from setup().
void init();

// Redraws the main screen with the latest data. Call whenever weather
// data changes (and periodically, so the clock/offline state stay fresh).
void drawMainScreen(const WeatherData &data);

// Pre-onboarding state: shown instead of drawMainScreen() while the device
// has no WiFi credentials yet and is waiting for BLE pairing. deviceId is
// the same 8-char ID used as the BLE advertised name ("Potato-XXXXXXXX")
// and shown in the PWA; setupUrl is a human-typeable fallback.
void drawSetupScreen(const String &deviceId, const String &setupUrl);

// 0-255 direct passthrough. Prefer updateBrightnessSchedule() for normal
// operation — this is the low-level primitive it's built on.
void setBrightness(uint8_t level);

// Call once a minute (loop() does this from the touch-pin's debounced check,
// see CAP_SENSOR_PIN in main.cpp — on screen builds that pin is the touch
// controller's INT line, not a capacitive pad). Passes the current local
// hour/minute (from main.cpp's NTP-synced timeinfo). Drives DIM (day,
// outside the night window) / OFF (night) unless a touch happened within
// the last ~60s (see notifyTouch()), in which case it stays BRIGHT.
void updateBrightnessSchedule(int hour, int minute);

// Call on every confirmed touch. Immediately brightens, and tells
// updateBrightnessSchedule() to hold that brightness for ~60s even if the
// night-mode window says it should be off — this is how "off at night,
// wakes on touch" works.
void notifyTouch();

#if SCREEN_DRIVER_AXS15231B
// The AXS15231B is an in-cell (TDDI) controller: touch is reported over I2C
// (addr 0x3B, SDA=4/SCL=8 — NOT the board's QSPI pins, and NOT a simple INT
// GPIO like the potato's capacitive pad). Polls at most once per ~25ms
// internally; call this every loop() iteration and it self-rate-limits.
// Returns true exactly once per confirmed press (debounced: 2 consecutive
// valid reads), not on every poll while held down.
bool checkTouchPress();
#endif

// FR strings are unaccented ASCII (no custom font loaded yet — see
// NO_ACCENTED_FONT note in display_driver.cpp). Defaults to EN; main.cpp
// sets this once from NVS at boot and again on each /language request.
void setLanguage(Lang lang);

}  // namespace Display

#endif  // HAS_SCREEN
