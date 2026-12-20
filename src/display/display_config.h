#pragma once

// Pin assignment for the 3.5" ILI9488 (480x320 SPI) bedside screen.
// Chosen to avoid strapping pins (0, 2, 5, 12, 15) and existing peripherals
// (LED=12, touch=15, buzzer=21, boot btn=0). Hardware VSPI used for speed.
#define TFT_PIN_SCK   18
#define TFT_PIN_MOSI  23
#define TFT_PIN_MISO  19
#define TFT_PIN_CS    17
#define TFT_PIN_DC    16
#define TFT_PIN_RST    4
#define TFT_PIN_BL    25

#define TFT_WIDTH   480
#define TFT_HEIGHT  320
#define TFT_SPI_FREQ_WRITE 40000000
#define TFT_SPI_FREQ_READ  16000000
