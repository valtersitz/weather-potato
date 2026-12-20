#include "display_driver.h"

#if HAS_SCREEN

#include <LovyanGFX.hpp>
#include "display_config.h"

namespace {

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
      cfg.panel_width = TFT_WIDTH;
      cfg.panel_height = TFT_HEIGHT;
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
  lcd.init();
  lcd.setRotation(1);  // landscape
  lcd.setColorDepth(16);
  lcd.fillScreen(TFT_BLACK);
  setBrightness(80);  // placeholder DIM level until the brightness state machine lands
}

void setBrightness(uint8_t level) {
  lcd.setBrightness(level);
}

void drawMainScreen(const WeatherData &data) {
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
}

}  // namespace Display

#endif  // HAS_SCREEN
