// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <SparkEcu.h>

// ============================================================
// FORD SIERRA / SPARK CORE-8 R2
// ESP32-S3 N16R8 + SH1106 128x64
// USB HOST -> FT232R -> 19200 -> 'A' -> 56 BYTE
//
// ECU tarafi (USB, paket, byte tablosu, LED, seri teshis) SparkEcu
// kutuphanesinde; bu sketch sadece OLED'i ciziyor.
// ============================================================


// ---------------- OLED ----------------

#define OLED_SDA 8
#define OLED_SCL 9

U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(
  U8G2_R0,
  U8X8_PIN_NONE
);


// ---------------- EKRAN ZAMANLAMASI ----------------

unsigned long lastDisplayMs = 0;
unsigned long lastPageMs    = 0;

const unsigned long DISPLAY_INTERVAL_MS = 150;
const unsigned long PAGE_INTERVAL_MS    = 3500;

uint8_t page = 0;


// ============================================================
// ACILIS ANIMASYONU
//
// Sierra Sapphire RS Cosworth (4 kapi sedan) soldan gelip
// yavaslayarak durur, farlarini iki kez yakar, ustte FORD SIERRA
// yazilir, altta yukleme cubugu dolar. Toplam ~3.3 sn.
//
// Silüet 104x32 XBM, Sapphire Cosworth blueprint'inin yan
// gorunumunden cikarildi (kanat, arka cam, kapi cizgileri dahil).
// Tekerlekler (RPF1 benzeri jant) donsun diye ayrica ciziliyor.
// ============================================================

static const int SIERRA_W = 104;
static const int SIERRA_H = 32;

static const unsigned char SIERRA_BITMAP[] PROGMEM = {
  0x00, 0x00, 0x00, 0x80, 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0xF8, 0xFF, 0xFF, 0xFF, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0xE4, 0x07, 0xC0, 0x00, 0x3E, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0xE2, 0x01, 0xC0, 0x00, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x80, 0xF9, 0x00, 0xC0, 0x00, 0xE0, 0x01, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x40, 0x7C, 0x00, 0xC0, 0x00, 0x80, 0x03, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x20, 0x7E, 0x00, 0xC0, 0x01, 0x00, 0x0E, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x18, 0x7F, 0x00, 0xC0, 0x01, 0x00, 0x1C, 0x01, 0x00, 0x00, 0x00,
  0x1C, 0x00, 0x86, 0x7F, 0x00, 0xC0, 0x01, 0x00, 0x7E, 0x07, 0x00, 0x00, 0x00,
  0x38, 0x80, 0xC1, 0x7F, 0x00, 0xC0, 0x00, 0x00, 0xFE, 0x0F, 0x00, 0x00, 0x00,
  0xF8, 0x7F, 0x00, 0x30, 0x00, 0xC0, 0x00, 0x00, 0xFE, 0xFF, 0x03, 0x00, 0x00,
  0xFC, 0xFF, 0xFF, 0x3F, 0x00, 0x00, 0x00, 0x00, 0xEE, 0xFF, 0x7F, 0x00, 0x00,
  0xFE, 0xFF, 0xFF, 0xFD, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0x0F, 0x00,
  0xFE, 0xFF, 0xFF, 0xFD, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0x00,
  0xFE, 0xFF, 0xFF, 0xFD, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0x03,
  0xFE, 0xFF, 0xFF, 0xFD, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0x0F,
  0xFE, 0xFF, 0x1F, 0xFC, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0xFF, 0x83, 0xFF, 0x1F,
  0xFE, 0xFF, 0x07, 0xF0, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0xFF, 0x00, 0xFE, 0x3F,
  0xFC, 0xFF, 0x01, 0xC0, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0x3F, 0x00, 0xF8, 0x3F,
  0xFC, 0xFF, 0x01, 0xC0, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0x3F, 0x00, 0xF8, 0x3F,
  0xFE, 0xFF, 0x00, 0x80, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0x1F, 0x00, 0xF0, 0xFF,
  0xFF, 0xFF, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0xF0, 0xFF,
  0xFF, 0x7F, 0x00, 0x00, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0x0F, 0x00, 0xE0, 0xFF,
  0xFF, 0x7F, 0x00, 0x00, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0x0F, 0x00, 0xE0, 0xFF,
  0xFF, 0x7F, 0x00, 0x00, 0xFF, 0x7F, 0xFF, 0xFF, 0x7F, 0x0F, 0x00, 0xE0, 0x7F,
  0xFC, 0x7F, 0x00, 0x00, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0x0F, 0x00, 0xE0, 0x3F,
  0xFF, 0x7F, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x0F, 0x00, 0xE0, 0x1F,
  0xFE, 0xFF, 0x00, 0x00, 0x07, 0x0F, 0x00, 0x00, 0xFE, 0x0F, 0x00, 0xE0, 0x1F,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

// Bitmap icindeki konumlar
static const int WHEEL_FRONT_X = 84;
static const int WHEEL_REAR_X  = 23;
static const int WHEEL_Y       = 24;
static const int WHEEL_R       = 7;
static const int HEADLIGHT_X   = 101;
static const int HEADLIGHT_Y   = 17;

// Ekran yerlesimi: baslik, araba ve cubuk x 13..113 arasinda
static const int TITLE_Y     = 12;
static const int CAR_Y       = 17;
static const int CAR_START_X = -SIERRA_W;
static const int CAR_END_X   = 12;
static const int ROAD_Y      = CAR_Y + SIERRA_H;
static const int BAR_X       = 13;
static const int BAR_Y       = 55;
static const int BAR_W       = 78;
static const int BAR_H       = 8;
static const int PERCENT_R   = 114;   // yuzde yazisinin sag kenari

static const char BOOT_TITLE[] = "FORD SIERRA";

static const unsigned long ANIM_DRIVE_MS = 1400;
static const unsigned long ANIM_TITLE_MS = 1500;   // yazinin basladigi an
static const unsigned long ANIM_LOAD_MS  = 3000;   // cubugun dolma suresi
static const unsigned long ANIM_TOTAL_MS = 3300;

// Jant: Enkei RPF1 gibi 6 cift kol. Her cift gobekte birlesip
// janta dogru acilan ince bir V; SPOKE_SPREAD V'nin yari acisi.
static const float SPOKE_SPREAD = 0.1745f;   // 10 derece
static const float HUB_R        = 2.0f;
static const float RIM_R        = WHEEL_R - 1.5f;   // lastik halkasinin ic kenari


void drawSpoke(int cx, int cy, float a) {

  float c = cosf(a);
  float s = sinf(a);

  oled.drawLine(
    cx + (int)roundf(HUB_R * c),
    cy + (int)roundf(HUB_R * s),
    cx + (int)roundf(RIM_R * c),
    cy + (int)roundf(RIM_R * s)
  );
}


void drawWheel(int cx, int cy, float angle) {

  // lastik: 2 piksel halka
  oled.drawDisc(cx, cy, WHEEL_R);
  oled.setDrawColor(0);
  oled.drawDisc(cx, cy, WHEEL_R - 2);
  oled.setDrawColor(1);

  // Jant kollari. U8g2 koordinatlari isaretsiz: ekranin solundan
  // tasan cizgi ters yone cizilir, o yuzden o sirada kol cizilmez.
  if (cx - WHEEL_R < 0) {
    return;
  }

  for (int i = 0; i < 6; i++) {

    float a = angle + i * 1.0472f;   // 60 derece arayla

    drawSpoke(cx, cy, a - SPOKE_SPREAD);
    drawSpoke(cx, cy, a + SPOKE_SPREAD);
  }

  // gobek, ortasinda delik
  oled.drawDisc(cx, cy, (int)HUB_R);
  oled.setDrawColor(0);
  oled.drawPixel(cx, cy);
  oled.setDrawColor(1);
}


// t: animasyon basindan beri gecen ms. sendBuffer cagirmaz.
void drawBootFrame(unsigned long t) {

  char buf[12];

  oled.clearBuffer();


  // ARABA: soldan gelir, sonda yavaslar
  float u = t < ANIM_DRIVE_MS ? t / (float)ANIM_DRIVE_MS : 1.0f;
  float eased = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);

  int carX = CAR_START_X + (int)roundf((CAR_END_X - CAR_START_X) * eased);

  oled.setBitmapMode(1);
  oled.drawXBMP(carX, CAR_Y, SIERRA_W, SIERRA_H, SIERRA_BITMAP);
  oled.setBitmapMode(0);

  // Yuvarlanan tekerlek: aci = yol / yaricap. Durdugunda
  // (carX = CAR_END_X) bir cift kol tam asagi bakar.
  float wheelAngle = 1.5708f + (carX - CAR_END_X) / (float)WHEEL_R;

  drawWheel(carX + WHEEL_FRONT_X, CAR_Y + WHEEL_Y, wheelAngle);
  drawWheel(carX + WHEEL_REAR_X,  CAR_Y + WHEEL_Y, wheelAngle);

  oled.drawHLine(0, ROAD_Y, 128);


  // FARLAR: durduktan sonra iki kez selektor
  bool lightsOn =
    (t >= 1450 && t < 1600) ||
    (t >= 1700 && t < 1850);

  if (lightsOn) {

    int hx = carX + HEADLIGHT_X;
    int hy = CAR_Y + HEADLIGHT_Y;

    oled.drawLine(hx + 2, hy - 1, 127, hy - 6);
    oled.drawLine(hx + 2, hy,     127, hy);
    oled.drawLine(hx + 2, hy + 1, 127, hy + 6);
  }


  // BASLIK: harf harf yazilir
  if (t >= ANIM_TITLE_MS) {

    oled.setFont(u8g2_font_helvB10_tf);

    int titleX = (128 - oled.getStrWidth(BOOT_TITLE)) / 2;
    int length = strlen(BOOT_TITLE);
    int shown  = (t - ANIM_TITLE_MS) / 70 + 1;

    if (shown > length) shown = length;

    memcpy(buf, BOOT_TITLE, shown);
    buf[shown] = '\0';

    oled.drawStr(titleX, TITLE_Y, buf);

    // yazarken imlec
    if (shown < length) {
      oled.drawBox(titleX + oled.getStrWidth(buf) + 1, TITLE_Y - 1, 5, 2);
    }
  }


  // YUKLEME CUBUGU: yavas baslar, hizlanir, yavas biter
  float p = t < ANIM_LOAD_MS ? t / (float)ANIM_LOAD_MS : 1.0f;
  p = p * p * (3.0f - 2.0f * p);

  oled.drawFrame(BAR_X, BAR_Y, BAR_W, BAR_H);
  oled.drawBox(BAR_X + 2, BAR_Y + 2, (int)((BAR_W - 4) * p), BAR_H - 4);

  snprintf(buf, sizeof(buf), "%d%%", (int)roundf(p * 100.0f));

  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(PERCENT_R - oled.getStrWidth(buf), BAR_Y + BAR_H - 1, buf);
}


// ============================================================
// OLED SCREENS
// ============================================================

void showBootScreen() {

  setStatusLed(LED_BOOT);

  unsigned long startMs = millis();
  unsigned long t;

  // Son kare her zaman %100 ile cizilir
  do {
    t = millis() - startMs;

    drawBootFrame(t);
    oled.sendBuffer();

  } while (t < ANIM_TOTAL_MS);
}


void showWaitingScreen() {

  setStatusLed(LED_OFFLINE);

  oled.clearBuffer();

  oled.setFont(u8g2_font_helvB10_tf);
  oled.drawStr(20, 16, "FORD SIERRA");

  oled.drawHLine(0, 22, 128);

  oled.setFont(u8g2_font_6x12_tf);
  oled.drawStr(13, 39, "CORE-8 BEKLENIYOR");

  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(32, 55, "USB OFFLINE");

  oled.sendBuffer();
}


void showUsbConnectedScreen() {

  setStatusLed(LED_WAITING);

  oled.clearBuffer();

  oled.setFont(u8g2_font_helvB10_tf);
  oled.drawStr(12, 17, "CORE-8 FOUND");

  oled.drawHLine(0, 23, 128);

  oled.setFont(u8g2_font_6x12_tf);
  oled.drawStr(22, 41, "FT232R 19200");
  oled.drawStr(24, 57, "VERI BEKLENIYOR");

  oled.sendBuffer();
}


void showNoDataScreen() {

  setStatusLed(LED_NODATA);

  oled.clearBuffer();

  oled.setFont(u8g2_font_helvB10_tf);
  oled.drawStr(25, 17, "CORE-8");

  oled.drawHLine(0, 23, 128);

  oled.setFont(u8g2_font_6x12_tf);
  oled.drawStr(22, 42, "USB BAGLI");
  oled.drawStr(24, 57, "ECU NO DATA");

  oled.sendBuffer();
}


// ============================================================
// PAGE 1
// ============================================================

void drawPage1() {

  int rpm      = getRPM();
  float mapKpa = getMAP();
  int tps      = getTPS();
  float batt   = getBattery();

  char buf[32];

  oled.clearBuffer();


  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(0, 7, "RPM");


  snprintf(buf, sizeof(buf), "%d", rpm);

  oled.setFont(u8g2_font_logisoso20_tn);

  int rpmWidth = oled.getStrWidth(buf);

  oled.drawStr(
    128 - rpmWidth,
    23,
    buf
  );


  oled.drawHLine(0, 27, 128);


  // MAP
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(0, 37, "MAP");

  snprintf(
    buf,
    sizeof(buf),
    "%.0f kPa",
    mapKpa
  );

  oled.setFont(u8g2_font_6x12_tf);
  oled.drawStr(0, 49, buf);


  // TPS
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(76, 37, "TPS");

  snprintf(
    buf,
    sizeof(buf),
    "%d%%",
    tps
  );

  oled.setFont(u8g2_font_6x12_tf);

  int tpsWidth = oled.getStrWidth(buf);

  oled.drawStr(
    128 - tpsWidth,
    49,
    buf
  );


  // BAT
  oled.setFont(u8g2_font_5x8_tf);

  snprintf(
    buf,
    sizeof(buf),
    "BAT %.1fV",
    batt
  );

  oled.drawStr(0, 62, buf);

  oled.drawStr(114, 62, "1/2");


  oled.sendBuffer();
}


// ============================================================
// PAGE 2
// ============================================================

void drawPage2() {

  int clt   = getCLT();
  int iat   = getIAT();
  int ve    = getVE();
  float adv = getAdvance();

  char buf[24];

  oled.clearBuffer();


  oled.setFont(u8g2_font_6x12_tf);
  oled.drawStr(0, 10, "ENGINE");

  oled.drawHLine(0, 14, 128);


  // CLT
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(0, 25, "CLT");

  snprintf(
    buf,
    sizeof(buf),
    "%d C",
    clt
  );

  oled.setFont(u8g2_font_helvB10_tf);
  oled.drawStr(0, 39, buf);


  // IAT
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(72, 25, "IAT");

  snprintf(
    buf,
    sizeof(buf),
    "%d C",
    iat
  );

  oled.setFont(u8g2_font_helvB10_tf);

  int iatWidth = oled.getStrWidth(buf);

  oled.drawStr(
    128 - iatWidth,
    39,
    buf
  );


  oled.drawHLine(0, 43, 128);


  // VE
  oled.setFont(u8g2_font_5x8_tf);

  snprintf(
    buf,
    sizeof(buf),
    "VE %d%%",
    ve
  );

  oled.drawStr(0, 56, buf);


  // ADV
  snprintf(
    buf,
    sizeof(buf),
    "ADV %.1f",
    adv
  );

  int advWidth = oled.getStrWidth(buf);

  oled.drawStr(
    128 - advWidth,
    56,
    buf
  );

  oled.drawStr(114, 64, "2/2");


  oled.sendBuffer();
}


// ============================================================
// USB EVENTS (SparkEcu, EspUsbHost gorevinden cagirir)
// ============================================================

void onEcuConnected() {
  showUsbConnectedScreen();
}


void onEcuDisconnected() {
  showWaitingScreen();
}


// ============================================================
// SETUP
// ============================================================

void setup() {

  Serial.begin(115200);
  delay(600);


  // OLED
  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);

  oled.setI2CAddress(0x3C * 2);
  oled.begin();


  // RGB
  setStatusLed(LED_BOOT);


  showBootScreen();


  // USB FTDI
  if (!ecuBegin(onEcuConnected, onEcuDisconnected)) {

    showNoDataScreen();

    return;
  }


  showWaitingScreen();
}


// ============================================================
// LOOP
// ============================================================

void loop() {

  if (!core8Found || !serialReady) {
    delay(10);
    return;
  }


  // ECU REQUEST (seri teshis de burada)
  ecuPoll();


  // PAGE CHANGE
  if (
    millis() - lastPageMs >=
    PAGE_INTERVAL_MS
  ) {

    lastPageMs = millis();

    page = (page + 1) % 2;
  }


  // DISPLAY
  if (
    lastGoodFrameMs != 0 &&
    millis() - lastDisplayMs >=
    DISPLAY_INTERVAL_MS
  ) {

    lastDisplayMs = millis();

    if (page == 0) {
      drawPage1();
    }
    else {
      drawPage2();
    }
  }


  // DATA TIMEOUT
  if (ecuDataLost()) {
    showNoDataScreen();
  }


  delay(1);
}