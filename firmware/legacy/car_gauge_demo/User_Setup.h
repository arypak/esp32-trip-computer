// ════════════════════════════════════════════════════════════════
//  TFT_eSPI · User Setup — Sierra Trip Computer
//  ESP32-WROOM · ILI9341 320×240 · XPT2046 (resistive touch)
//
//  KURULUM:
//   1. Arduino Library Manager'dan "TFT_eSPI" (Bodmer) yükle
//   2. Bu dosyayı şu konuma kopyala (mevcut dosyanın üzerine yaz):
//        ~/Documents/Arduino/libraries/TFT_eSPI/User_Setup.h
//      (macOS standart yolu)
//   3. Aynı klasördeki User_Setup_Select.h'da
//        #include <User_Setup.h>
//      satırının yorum-dışı (aktif) olduğundan emin ol; diğer
//      "Setup*_..." include'ları yorum içinde olmalı.
// ════════════════════════════════════════════════════════════════

#define USER_SETUP_INFO "Sierra Trip Computer"

// ── Sürücü ──
#define ILI9341_DRIVER

// ── ESP32 SPI pinleri (mevcut wiring ile birebir) ──
#define TFT_MISO 19
#define TFT_MOSI 23
#define TFT_SCLK 18
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST   4

// ── Dokunmatik (XPT2046) ──
#define TOUCH_CS 21

// ── Yüklenecek font setleri ──
#define LOAD_GLCD     // built-in 5x7
#define LOAD_FONT2    // küçük 16px
#define LOAD_FONT4    // orta 26px
#define LOAD_FONT6    // sayılar 48px
#define LOAD_FONT7    // 7-segment
#define LOAD_FONT8    // büyük 75px
#define LOAD_GFXFF    // FreeFont (FreeSans...) desteği — ŞART

// ── Anti-aliased VLW font desteği (gelecek için) ──
#define SMOOTH_FONT

// ── SPI hızları ──
#define SPI_FREQUENCY        40000000
#define SPI_READ_FREQUENCY   20000000
#define SPI_TOUCH_FREQUENCY   2500000

// ESP32 VSPI (default) kullanılır — başka tanım gerekmez
