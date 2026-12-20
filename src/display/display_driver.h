#pragma once

// Bedside TFT screen driver. Only compiled when HAS_SCREEN is defined
// (see [env:upesy_wroom_screen] in platformio.ini) — the default potato
// build never touches this code, by design (screen is optional, never a dependency).
#if HAS_SCREEN

#include <Arduino.h>

namespace Display {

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
  float dayMinC = 0;
  float dayMaxC = 0;
  int dayWeatherCode = -1;
};

// Initializes the panel + backlight. Call once from setup().
void init();

// Redraws the main screen with the latest data. Call whenever weather
// data changes (and periodically, so the clock/offline state stay fresh).
void drawMainScreen(const WeatherData &data);

// 0-255. Will be replaced by the DIM/BRIGHT/OFF state machine later;
// for now this is a direct passthrough used by init()'s default level.
void setBrightness(uint8_t level);

}  // namespace Display

#endif  // HAS_SCREEN
