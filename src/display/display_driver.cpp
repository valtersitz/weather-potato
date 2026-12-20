#include "display_driver.h"

#if HAS_SCREEN

#if SCREEN_DRIVER_AXS15231B
#include <Arduino_GFX_Library.h>
#else
#include <LovyanGFX.hpp>
#endif
#include "display_config.h"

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

// Weather code -> short label. Mirrors interpretWeatherSymbol()'s condition
// strings in main.cpp (WMO codes via Open-Meteo) — kept as a separate table
// so the screen can swap to i18n strings later without touching the
// LED/buzzer logic.
const char *conditionLabel(const String &condition) {
  if (condition == "clear_sky") return "Clear sky";
  if (condition == "light_clouds") return "Mainly clear";
  if (condition == "partly_cloudy") return "Partly cloudy";
  if (condition == "cloudy") return "Overcast";
  if (condition == "light_fog") return "Fog";
  if (condition == "dense_fog") return "Dense fog";
  if (condition == "drizzle") return "Drizzle";
  if (condition == "freezing_rain") return "Freezing rain";
  if (condition == "rain_light") return "Light rain";
  if (condition == "heavy_rain") return "Heavy rain";
  if (condition == "snow") return "Snow";
  if (condition == "rain_shower") return "Rain shower";
  if (condition == "snow_shower") return "Snow shower";
  if (condition == "thunderstorm") return "Thunderstorm";
  return "--";
}

}  // namespace

namespace Display {

void init() {
#if SCREEN_DRIVER_AXS15231B
  lcd->begin();
  // Backlight: plain digital on for now (always full brightness). The
  // DIM/BRIGHT/OFF state machine is deferred work for both drivers — see
  // setBrightness() below — so there's no PWM dimming to wire up yet here.
  pinMode(TFT_PIN_BL, OUTPUT);
  digitalWrite(TFT_PIN_BL, HIGH);
#else
  lcd.init();
  lcd.setColorDepth(16);
  setBrightness(80);  // placeholder DIM level until the brightness state machine lands
#endif
  // UNVERIFIED: rotation value is chosen so each panel's native W/H swaps to
  // the 480x320 landscape canvas drawMainScreen() draws into, but neither
  // driver has been visually confirmed yet (only compiled). If the image is
  // upside-down, mirrored, or cropped once the panel is actually powered,
  // try 0/2/3 here before suspecting anything else.
#if SCREEN_DRIVER_AXS15231B
  lcd->setRotation(1);
  lcd->fillScreen(RGB565_BLACK);
  lcd->flush();
#else
  lcd.setRotation(1);
  lcd.fillScreen(TFT_BLACK);
#endif
}

void setBrightness(uint8_t level) {
#if SCREEN_DRIVER_AXS15231B
  // TODO: no PWM dimming wired up yet for this driver (see init() above) —
  // backlight is always full brightness regardless of `level`.
  (void)level;
#else
  lcd.setBrightness(level);
#endif
}

void drawMainScreen(const WeatherData &data) {
#if SCREEN_DRIVER_AXS15231B
  lcd->fillScreen(RGB565_BLACK);

  lcd->setTextColor(RGB565_WHITE);
  lcd->setTextSize(6);
  lcd->setCursor(20, 20);
  lcd->printf("%.0fC", data.temperatureC);

  lcd->setTextSize(2);
  lcd->setCursor(20, 110);
  lcd->print(conditionLabel(data.condition));

  lcd->setTextSize(1);
  lcd->setCursor(20, 140);
  lcd->printf("Feels like %.0fC", data.feelsLikeC);

  lcd->setCursor(20, 170);
  lcd->printf("Rain (1h): %d%%  Humidity: %d%%", data.rainChance1hPct, data.humidityPct);

  lcd->setCursor(20, 200);
  lcd->printf("Today: %.0fC / %.0fC, %s",
               data.dayMinC, data.dayMaxC, conditionLabel(data.condition));

  lcd->setCursor(20, TFT_HEIGHT - 30);
  if (data.wifiConnected) {
    lcd->setTextColor(RGB565_WHITE);
    lcd->printf("Updated %s", data.lastUpdateTime.c_str());
  } else {
    lcd->setTextColor(RGB565_ORANGE);
    lcd->print("Offline - showing last known data");
  }

  lcd->flush();  // canvas is just a RAM buffer until this pushes it over QSPI

#else
  lcd.startWrite();
  lcd.fillScreen(TFT_BLACK);

  // Big temperature, top-left
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.setFont(&fonts::Font7);  // 7-segment style, digits only
  lcd.setTextSize(1);
  lcd.setCursor(20, 20);
  lcd.printf("%.0f", data.temperatureC);
  lcd.setFont(&fonts::Font4);
  lcd.print("C");

  // Condition label + feels-like
  lcd.setFont(&fonts::Font4);
  lcd.setCursor(20, 110);
  lcd.print(conditionLabel(data.condition));

  lcd.setFont(&fonts::Font2);
  lcd.setCursor(20, 140);
  lcd.printf("Feels like %.0fC", data.feelsLikeC);

  // Rain chance next hour + humidity
  lcd.setCursor(20, 170);
  lcd.printf("Rain (1h): %d%%  Humidity: %d%%", data.rainChance1hPct, data.humidityPct);

  // Today's forecast
  lcd.setCursor(20, 200);
  lcd.printf("Today: %.0fC / %.0fC, %s",
              data.dayMinC, data.dayMaxC, conditionLabel(data.condition));

  // Last update / offline footer
  lcd.setCursor(20, TFT_HEIGHT - 30);
  if (data.wifiConnected) {
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.printf("Updated %s", data.lastUpdateTime.c_str());
  } else {
    lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
    lcd.print("Offline - showing last known data");
  }

  lcd.endWrite();
#endif
}

}  // namespace Display

#endif  // HAS_SCREEN
