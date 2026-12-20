#pragma once

// Logical canvas size used by drawMainScreen() — both screen variants are
// rotated to this landscape orientation at runtime, regardless of how each
// panel is wired/native-oriented below.
#define TFT_WIDTH   480
#define TFT_HEIGHT  320

#if SCREEN_DRIVER_AXS15231B
// diymore ESP32-S3 all-in-one board (silkscreen "SC3248W535"), QSPI
// AXS15231B driver. Native panel is 320x480 portrait; display_driver.cpp
// rotates it to the same 480x320 landscape canvas as the ILI9488 variant.
// Pins from the board's own datasheet pinout table — not guessed.
#define TFT_PANEL_NATIVE_WIDTH  320
#define TFT_PANEL_NATIVE_HEIGHT 480
#define TFT_PIN_QSPI_CS    45
#define TFT_PIN_QSPI_SCK   47
#define TFT_PIN_QSPI_D0    21
#define TFT_PIN_QSPI_D1    48
#define TFT_PIN_QSPI_D2    40
#define TFT_PIN_QSPI_D3    39
#define TFT_PIN_BL          1
#define TFT_SPI_FREQ_WRITE 40000000
#define TFT_SPI_FREQ_READ  16000000

#else
// Breadboard build: 3.5" ILI9488 (480x320 SPI), classic ESP32-WROOM.
// Pins chosen to avoid strapping pins (0, 2, 5, 12, 15) and existing
// peripherals (LED=12, touch=15, buzzer=21, boot btn=0). Hardware VSPI
// used for speed.
#define TFT_PANEL_NATIVE_WIDTH  480
#define TFT_PANEL_NATIVE_HEIGHT 320
#define TFT_PIN_SCK   18
#define TFT_PIN_MOSI  23
#define TFT_PIN_MISO  19
#define TFT_PIN_CS    17
#define TFT_PIN_DC    16
#define TFT_PIN_RST    4
#define TFT_PIN_BL    25
#define TFT_SPI_FREQ_WRITE 40000000
#define TFT_SPI_FREQ_READ  16000000
#endif
