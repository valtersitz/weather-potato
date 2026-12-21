#include "display_driver.h"

#if HAS_SCREEN

#if SCREEN_DRIVER_AXS15231B
#include <Arduino_GFX_Library.h>
#include <Wire.h>  // touch is I2C on this board, not a simple INT pin — see checkTouchPress()
#else
#include <LovyanGFX.hpp>
#endif
#include "display_config.h"
#include "icons.h"

namespace {

#if SCREEN_DRIVER_AXS15231B
// diymore ESP32-S3 board (silkscreen "SC3248W535", a JC3248W535/AXS15231B
// clone). Constructor arguments copied verbatim from f1atb.fr's working
// sketch for this exact board — not reconstructed from memory, since
// LovyanGFX 1.3.1 has no QSPI/AXS15231B support at all (confirmed by
// grepping the installed library: no Bus_QSPI, no Panel_AXS15231B class
// exists in this version). Pinned to GFX Library for Arduino 1.6.0 per that
// same source, which notes 1.6.1 regressed this board.
//
// Draw calls target the Arduino_Canvas (a RAM framebuffer — required by this
// driver; the AXS15231B/QSPI protocol can't be drawn to directly a pixel at
// a time the way the ILI9488/SPI path below can). Nothing appears on the
// panel until flush() copies the canvas out over QSPI.
Arduino_DataBus *gfxBus = new Arduino_ESP32QSPI(
    TFT_PIN_QSPI_CS, TFT_PIN_QSPI_SCK,
    TFT_PIN_QSPI_D0, TFT_PIN_QSPI_D1, TFT_PIN_QSPI_D2, TFT_PIN_QSPI_D3);
Arduino_GFX *gfxPanel = new Arduino_AXS15231B(
    gfxBus, GFX_NOT_DEFINED /* RST: none on this board */, 0 /* rotation applied later */,
    false /* IPS */, TFT_PANEL_NATIVE_WIDTH, TFT_PANEL_NATIVE_HEIGHT);
Arduino_Canvas *lcd = new Arduino_Canvas(
    TFT_PANEL_NATIVE_WIDTH, TFT_PANEL_NATIVE_HEIGHT, gfxPanel, 0, 0, 0);

#else
// Breadboard build: plain SPI bus, ILI9488 panel controller.
// This path already compiled and built successfully before AXS15231B existed.
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9488 _panel_instance;
  lgfx::Bus_SPI _bus_instance;
  lgfx::Light_PWM _light_instance;

public:
  LGFX() {
    {
      auto cfg = _bus_instance.config();
      cfg.spi_host = VSPI_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = TFT_SPI_FREQ_WRITE;
      cfg.freq_read = TFT_SPI_FREQ_READ;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = TFT_PIN_SCK;
      cfg.pin_mosi = TFT_PIN_MOSI;
      cfg.pin_miso = TFT_PIN_MISO;
      cfg.pin_dc = TFT_PIN_DC;
      _bus_instance.config(cfg);
      _panel_instance.setBus(&_bus_instance);
    }
    {
      auto cfg = _panel_instance.config();
      cfg.pin_cs = TFT_PIN_CS;
      cfg.pin_rst = TFT_PIN_RST;
      cfg.pin_busy = -1;
      cfg.panel_width = TFT_PANEL_NATIVE_WIDTH;
      cfg.panel_height = TFT_PANEL_NATIVE_HEIGHT;
      cfg.offset_rotation = 0;
      cfg.readable = false;
      cfg.invert = false;
      cfg.rgb_order = false;
      cfg.bus_shared = false;
      _panel_instance.config(cfg);
    }
    {
      auto cfg = _light_instance.config();
      cfg.pin_bl = TFT_PIN_BL;
      cfg.invert = false;
      cfg.freq = 44100;
      cfg.pwm_channel = 7;
      _light_instance.config(cfg);
      _panel_instance.setLight(&_light_instance);
    }
    setPanel(&_panel_instance);
  }
};

LGFX lcd;
#endif

#if SCREEN_DRIVER_AXS15231B
// ----------------------------------------------------------------------------
// Touch (AXS15231B, in-cell/TDDI — reported over I2C, not a GPIO INT line).
// Command + decode logic from the ESPHome axs15231 driver via community
// research on this exact board; not derived from LovyanGFX/Arduino_GFX,
// which don't expose this chip's touch at all.
// ----------------------------------------------------------------------------

const uint8_t AXS_TOUCH_ADDR = 0x3B;
const uint8_t AXS_READ_TOUCHPAD_CMD[11] = {
    0xB5, 0xAB, 0xA5, 0x5A, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00};

void touchBegin() {
  Wire.begin(4, 8);  // SDA, SCL — NOT this chip's Arduino-default I2C pins
  Wire.setClock(400000);
}

// Raw read in the panel's native portrait coordinates (x 0-319, y 0-479).
// We don't currently need the coordinates (only "was it touched"), but
// decode them anyway since the no-touch/garbage rejection depends on them.
bool touchReadRaw(uint16_t &x, uint16_t &y) {
  uint8_t d[8] = {0};
  Wire.beginTransmission(AXS_TOUCH_ADDR);
  Wire.write(AXS_READ_TOUCHPAD_CMD, sizeof(AXS_READ_TOUCHPAD_CMD));
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)AXS_TOUCH_ADDR, 8) != 8) return false;
  for (int i = 0; i < 8; i++) d[i] = Wire.read();

  if (d[0] != 0 || d[1] == 0) return false;  // no touch
  x = ((d[2] & 0x0F) << 8) | d[3];
  y = ((d[4] & 0x0F) << 8) | d[5];
  if (x >= 320 || y >= 480) return false;  // reject garbage reads
  return true;
}
#endif  // SCREEN_DRIVER_AXS15231B

// ----------------------------------------------------------------------------
// i18n — screen text only. FR strings are unaccented ASCII substitutes
// (e.g. "Ressenti" has no accent and is fine; "Humidité" becomes "Humidite")
// since no UTF-8/Latin-1 font is loaded yet — both libraries' default font
// is the classic 7-bit ASCII GFX font. A real accented font is follow-up
// work, not this pass.
// ----------------------------------------------------------------------------

Display::Lang currentLang = Display::Lang::EN;

struct ScreenStrings {
  const char *feelsLike;
  const char *humidity;
  const char *rain1h;
  const char *today;
  const char *updated;
  const char *offline;
  const char *setupTitle;
  const char *setupBody;
  const char *setupDevice;
  const char *setupUrl;
};

const ScreenStrings STRINGS_EN = {
    "Feels like", "Humidity", "Rain 1h", "Today",
    "Updated", "Offline - last known data",
    "Needs WiFi setup", "Open the Weather Potato app and pair via Bluetooth",
    "Device:", "Or go to:"};

const ScreenStrings STRINGS_FR = {
    "Ressenti", "Humidite", "Pluie 1h", "Aujourd'hui",
    "Mise a jour", "Hors ligne - dernieres donnees",
    "Configuration WiFi requise", "Ouvrez l'appli Weather Potato et jumelez en Bluetooth",
    "Appareil :", "Ou allez sur :"};

const ScreenStrings &S() {
  return currentLang == Display::Lang::FR ? STRINGS_FR : STRINGS_EN;
}

// Weather code -> label + icon. Mirrors interpretWeatherSymbol()'s condition
// strings in main.cpp (WMO codes via Open-Meteo) — kept as a separate table
// so the screen can carry its own i18n/icon mapping without touching the
// LED/buzzer logic.
const char *conditionLabel(const String &condition) {
  bool fr = currentLang == Display::Lang::FR;
  if (condition == "clear_sky") return fr ? "Ciel degage" : "Clear sky";
  if (condition == "light_clouds") return fr ? "Plutot degage" : "Mainly clear";
  if (condition == "partly_cloudy") return fr ? "Eclaircies" : "Partly cloudy";
  if (condition == "cloudy") return fr ? "Couvert" : "Overcast";
  if (condition == "light_fog") return fr ? "Brouillard" : "Fog";
  if (condition == "dense_fog") return fr ? "Brouillard dense" : "Dense fog";
  if (condition == "drizzle") return fr ? "Bruine" : "Drizzle";
  if (condition == "freezing_rain") return fr ? "Pluie verglacante" : "Freezing rain";
  if (condition == "rain_light") return fr ? "Pluie faible" : "Light rain";
  if (condition == "heavy_rain") return fr ? "Pluie forte" : "Heavy rain";
  if (condition == "snow") return fr ? "Neige" : "Snow";
  if (condition == "rain_shower") return fr ? "Averses" : "Rain shower";
  if (condition == "snow_shower") return fr ? "Averses de neige" : "Snow shower";
  if (condition == "thunderstorm") return fr ? "Orage" : "Thunderstorm";
  return "--";
}

const uint8_t *iconFor(const String &condition) {
  if (condition == "clear_sky") return ICON_SUN;
  if (condition == "light_clouds" || condition == "partly_cloudy" || condition == "cloudy") return ICON_CLOUD;
  if (condition == "light_fog" || condition == "dense_fog") return ICON_FOG;
  if (condition == "drizzle" || condition == "rain_light" || condition == "rain_shower" ||
      condition == "heavy_rain" || condition == "freezing_rain") return ICON_RAIN;
  if (condition == "snow" || condition == "snow_shower") return ICON_SNOW;
  if (condition == "thunderstorm") return ICON_THUNDER;
  return ICON_CLOUD;
}

// ----------------------------------------------------------------------------
// Brightness / night-mode state machine
// ----------------------------------------------------------------------------

const uint8_t DIM_LEVEL = 50;     // ~25%
const uint8_t BRIGHT_LEVEL = 255;

#if SCREEN_DRIVER_AXS15231B
// Backlight PWM via Arduino's ledcSetup/ledcAttachPin/ledcWrite — the
// arduino-esp32 2.x API (this project is pinned to espressif32@6.7.0, which
// bundles 2.0.16). Deliberately NOT the ESP-IDF native driver/ledc.h calls
// the buzzer uses elsewhere: a from-scratch IDF-level config didn't
// visibly dim anything on real hardware, so this switches to the
// specifically-validated-for-this-board path instead of re-guessing.
// IMPORTANT: nothing else may call pinMode()/digitalWrite()/analogWrite()
// on GPIO1 after this — any of those detach the PWM and leave it stuck on.
const int BL_CHANNEL = 1;
const int BL_FREQ = 5000;
const int BL_RES_BITS = 8;  // 0-255, matches DIM_LEVEL/BRIGHT_LEVEL
#endif

const int NIGHT_START_MIN = 21 * 60;  // 21:00
const int DAY_START_MIN = 8 * 60;     // 08:00
const unsigned long TOUCH_HOLD_MS = 60000;  // how long a touch keeps it awake/bright

unsigned long lastTouchMillis = 0;

}  // namespace

namespace Display {

void init() {
#if SCREEN_DRIVER_AXS15231B
  lcd->begin();

  ledcSetup(BL_CHANNEL, BL_FREQ, BL_RES_BITS);
  ledcAttachPin(TFT_PIN_BL, BL_CHANNEL);
  ledcWrite(BL_CHANNEL, BRIGHT_LEVEL);  // full brightness until the first schedule check

  touchBegin();
#else
  lcd.init();
  lcd.setColorDepth(16);
  setBrightness(DIM_LEVEL);
#endif
  // UNVERIFIED: rotation value is chosen so each panel's native W/H swaps to
  // the 480x320 landscape canvas drawMainScreen() draws into. Confirmed
  // correct on the diymore/AXS15231B board (photo showed upright, correctly
  // oriented text); the ILI9488 breadboard path hasn't been visually
  // confirmed yet — if upside-down/mirrored there, try 0/2/3.
#if SCREEN_DRIVER_AXS15231B
  lcd->setRotation(1);
  lcd->fillScreen(RGB565_BLACK);
  lcd->flush();
#else
  lcd.setRotation(1);
  lcd.fillScreen(TFT_BLACK);
#endif
}

void setLanguage(Lang lang) {
  currentLang = lang;
}

void setBrightness(uint8_t level) {
#if SCREEN_DRIVER_AXS15231B
  if (level == 0) {
    // Draw black before cutting the backlight so there's no ghost glow
    // during the fade-out (per community notes on this panel).
    lcd->fillScreen(RGB565_BLACK);
    lcd->flush();
  }
  ledcWrite(BL_CHANNEL, level);
#else
  lcd.setBrightness(level);
#endif
}

void notifyTouch() {
  lastTouchMillis = millis();
  setBrightness(BRIGHT_LEVEL);
}

#if SCREEN_DRIVER_AXS15231B
bool checkTouchPress() {
  static unsigned long lastPollMs = 0;
  static int consecutiveHits = 0;
  static bool pressFired = false;  // true while the current press was already reported

  unsigned long now = millis();
  if (now - lastPollMs < 25) return false;  // rate-limit I2C polling to ~40Hz
  lastPollMs = now;

  uint16_t x, y;
  bool touched = touchReadRaw(x, y);

  if (!touched) {
    consecutiveHits = 0;
    pressFired = false;
    return false;
  }

  if (consecutiveHits < 2) consecutiveHits++;
  if (consecutiveHits >= 2 && !pressFired) {
    pressFired = true;
    return true;  // fresh, debounced press — fires once, not per poll while held
  }
  return false;
}
#endif

void updateBrightnessSchedule(int hour, int minute) {
  // Recently touched (within the last minute-ish) — stay awake/bright
  // regardless of day or night, and don't re-evaluate below yet. Since this
  // is only called ~once a minute, skipping here means a touch stays lit
  // for roughly one more check cycle after TOUCH_HOLD_MS technically
  // elapses — close enough for a bedside glance, not worth tightening.
  if (millis() - lastTouchMillis < TOUCH_HOLD_MS) return;

  int nowMin = hour * 60 + minute;
  bool isNight = (nowMin >= NIGHT_START_MIN) || (nowMin < DAY_START_MIN);
  setBrightness(isNight ? 0 : DIM_LEVEL);
}

void drawSetupScreen(const String &deviceId, const String &setupUrl) {
  const ScreenStrings &s = S();

#if SCREEN_DRIVER_AXS15231B
  lcd->fillScreen(RGB565_BLACK);
  lcd->drawBitmap(TFT_WIDTH / 2 - ICON_W / 2, 20, ICON_POTATO, ICON_W, ICON_H, RGB565_WHITE);
  lcd->setTextColor(RGB565_WHITE);
  lcd->setTextSize(3);
  lcd->setCursor(20, 70);
  lcd->print(s.setupTitle);
  lcd->setTextSize(2);
  lcd->setCursor(20, 110);
  lcd->print(s.setupBody);
  lcd->setCursor(20, 150);
  lcd->printf("%s Potato-%s", s.setupDevice, deviceId.c_str());
  lcd->setCursor(20, 180);
  lcd->printf("%s %s", s.setupUrl, setupUrl.c_str());
  lcd->flush();
#else
  lcd.startWrite();
  lcd.fillScreen(TFT_BLACK);
  lcd.drawBitmap(TFT_WIDTH / 2 - ICON_W / 2, 20, ICON_POTATO, ICON_W, ICON_H, TFT_WHITE);
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.setTextSize(3);
  lcd.setCursor(20, 70);
  lcd.print(s.setupTitle);
  lcd.setTextSize(2);
  lcd.setCursor(20, 110);
  lcd.print(s.setupBody);
  lcd.setCursor(20, 150);
  lcd.printf("%s Potato-%s", s.setupDevice, deviceId.c_str());
  lcd.setCursor(20, 180);
  lcd.printf("%s %s", s.setupUrl, setupUrl.c_str());
  lcd.endWrite();
#endif
}

void drawMainScreen(const WeatherData &data) {
  const ScreenStrings &s = S();
  const uint8_t *icon = iconFor(data.condition);

  // One field per line — the combined "X  Y" pairs overflowed the 480px
  // width at textSize(3) and wrapped mid-word. Dropped the 15-min row
  // entirely (amount-only data, not the probability the layout implied).
  const int ROW_CONDITION = 100;
  const int ROW_FEELS     = 135;
  const int ROW_HUMIDITY  = 170;
  const int ROW_RAIN1H    = 205;
  const int ROW_TODAY     = 240;
  const int ROW_FOOTER    = 285;

#if SCREEN_DRIVER_AXS15231B
  lcd->fillScreen(RGB565_BLACK);

  // Big temperature, top-left (left as-is per explicit feedback: "temperature is ok size")
  lcd->setTextColor(RGB565_WHITE);
  lcd->setTextSize(6);
  lcd->setCursor(20, 20);
  lcd->printf("%.0f\xF8" "C", data.temperatureC);

  // Weather icon, top-right
  lcd->drawBitmap(TFT_WIDTH - ICON_W - 15, 15, icon, ICON_W, ICON_H, RGB565_WHITE);

  // Date/time, small, in the gap between the temperature and the icon.
  // Fixed-width "DD/MM HH:MM" (11 chars) at textSize(2) = 132px — checked
  // against the widest realistic temperature ("-15°C") so it can't collide
  // with either neighbor; not a dynamic risk since the format is fixed.
  lcd->setTextSize(2);
  lcd->setCursor(280, 40);
  lcd->print(data.dateTimeShort);

  lcd->setTextSize(3);
  lcd->setCursor(20, ROW_CONDITION);
  lcd->print(conditionLabel(data.condition));

  lcd->setCursor(20, ROW_FEELS);
  lcd->printf("%s %.0f\xF8" "C", s.feelsLike, data.feelsLikeC);

  lcd->setCursor(20, ROW_HUMIDITY);
  lcd->printf("%s %d%%", s.humidity, data.humidityPct);

  lcd->setTextColor(data.rainSoon ? RGB565_ORANGE : RGB565_WHITE);
  lcd->setCursor(20, ROW_RAIN1H);
  lcd->printf("%s %d%%", s.rain1h, data.rainChance1hPct);
  lcd->setTextColor(RGB565_WHITE);

  lcd->setCursor(20, ROW_TODAY);
  lcd->printf("%s %.0f\xF8" "C/%.0f\xF8" "C", s.today, data.dayMinC, data.dayMaxC);

  // Small potato mascot, bottom-right — purely decorative branding
  lcd->drawBitmap(TFT_WIDTH - ICON_W - 15, TFT_HEIGHT - ICON_H - 15, ICON_POTATO, ICON_W, ICON_H, RGB565_WHITE);

  lcd->setTextSize(1);  // footer is secondary info, much smaller than the rest
  lcd->setCursor(20, ROW_FOOTER);
  if (data.wifiConnected) {
    lcd->setTextColor(RGB565_WHITE);
    lcd->printf("%s %s", s.updated, data.lastUpdateTime.c_str());
  } else {
    lcd->setTextColor(RGB565_ORANGE);
    lcd->print(s.offline);
  }

  lcd->flush();  // canvas is just a RAM buffer until this pushes it over QSPI

#else
  lcd.startWrite();
  lcd.fillScreen(TFT_BLACK);

  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.setFont(&fonts::Font7);  // 7-segment style, digits only — unchanged, "ok size"
  lcd.setTextSize(1);
  lcd.setCursor(20, 20);
  lcd.printf("%.0f", data.temperatureC);
  lcd.setFont(&fonts::Font4);
  // Degree symbol via byte 0xF8, same trick as the smaller rows below — but
  // UNVERIFIED here specifically: confirmed present in both libraries'
  // *default* font, not checked in Font4 (a different, non-default LovyanGFX
  // font). If this prints a wrong/missing glyph instead of a degree ring,
  // that's why — first thing to check on this board's next photo.
  lcd.print("\xF8" "C");

  lcd.drawBitmap(TFT_WIDTH - ICON_W - 15, 15, icon, ICON_W, ICON_H, TFT_WHITE);

  lcd.setFont(nullptr);  // back to default GFX font for setTextSize-based scaling below

  // Date/time, small, in the gap between the temperature and the icon —
  // same fixed-width "DD/MM HH:MM" layout as the AXS driver above.
  lcd.setTextSize(2);
  lcd.setCursor(280, 40);
  lcd.print(data.dateTimeShort);

  lcd.setTextSize(3);
  lcd.setCursor(20, ROW_CONDITION);
  lcd.print(conditionLabel(data.condition));

  lcd.setCursor(20, ROW_FEELS);
  lcd.printf("%s %.0f\xF8" "C", s.feelsLike, data.feelsLikeC);

  lcd.setCursor(20, ROW_HUMIDITY);
  lcd.printf("%s %d%%", s.humidity, data.humidityPct);

  lcd.setTextColor(data.rainSoon ? TFT_ORANGE : TFT_WHITE, TFT_BLACK);
  lcd.setCursor(20, ROW_RAIN1H);
  lcd.printf("%s %d%%", s.rain1h, data.rainChance1hPct);
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);

  lcd.setCursor(20, ROW_TODAY);
  lcd.printf("%s %.0f\xF8" "C/%.0f\xF8" "C", s.today, data.dayMinC, data.dayMaxC);

  lcd.drawBitmap(TFT_WIDTH - ICON_W - 15, TFT_HEIGHT - ICON_H - 15, ICON_POTATO, ICON_W, ICON_H, TFT_WHITE);

  lcd.setTextSize(1);  // footer is secondary info, much smaller than the rest
  lcd.setCursor(20, ROW_FOOTER);
  if (data.wifiConnected) {
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.printf("%s %s", s.updated, data.lastUpdateTime.c_str());
  } else {
    lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
    lcd.print(s.offline);
  }

  lcd.endWrite();
#endif
}

}  // namespace Display

#endif  // HAS_SCREEN
