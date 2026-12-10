// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  TFT_eSPI ayari · ESP32-S3 N16R8 + 2.8" ILI9341 (+ XPT2046)
//
//  TFT_eSPI 2.5.43 sketch klasorundeki bu dosyayi kutuphanedeki
//  User_Setup.h yerine okur (hem sketch hem kutuphane derlemesinde).
//  Yani car_gauge_demo'nun kullandigi User_Setup.h'a dokunulmaz.
//
//  Pinler, OLED (I2C GPIO8/9) ile ayni anda takilabilecek sekilde
//  secildi. GPIO19/20 USB host, GPIO48 RGB LED, 26-37 flash/PSRAM.
// ════════════════════════════════════════════════════════════════

#define USER_SETUP_INFO "Sierra S3 2.8in"

#define ILI9341_DRIVER

// SPI2'nin IO_MUX pinleri (en hizli yol)
#define TFT_MISO 13
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_CS   10
#define TFT_DC   14
#define TFT_RST  21

// Ekran modulunun LED ucu. Simdilik 3.3V'a bagli, bu pin bos kalir;
// ileride parlaklik icin GPIO47'ye alinacaksa once modulun LED ucunda
// transistor oldugunu kontrol et (bazi kopyalarda akim dogrudan pinden).
#define TFT_BL   47
#define TFT_BACKLIGHT_ON HIGH

// XPT2046 dokunmatik CS; T_CLK/T_DIN/T_DO ekranla ortak SPI hattinda
#define TOUCH_CS 15

// ESP32 core 3.x'te S3 icin FSPI = 0, ama TFT_eSPI register adresini
// REG_SPI_BASE(SPI_PORT) ile buluyor ve 0 icin adres 0 donuyor ->
// ilk cizimde cokme. USE_FSPI_PORT, SPI_PORT'u 2 (SPI2) yapar ve
// TFT_eSPI'ye kendi SPIClass(FSPI) nesnesini acar.
#define USE_FSPI_PORT

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_GFXFF    // FreeSans fontlari; ayrica #include edilmez
#define SMOOTH_FONT

#define SPI_FREQUENCY        40000000
#define SPI_READ_FREQUENCY   20000000
#define SPI_TOUCH_FREQUENCY   2500000
