// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <SparkEcu.h>
#include <Preferences.h>
#include <SparkGps.h>
#include "sierra_tft.h"

// ============================================================
// FORD SIERRA / SPARK CORE-8 R2  -  2.8" TFT SURUMU
// ESP32-S3 N16R8 + ILI9341 320x240 (rot=3) + XPT2046
// USB HOST -> FT232R -> 19200 -> 'A' -> 56 BYTE
//
// ECU tarafi (USB, paket, byte tablosu, LED, seri teshis) OLED
// surumuyle ortak SparkEcu kutuphanesinde; bu sketch sadece ekrani
// ciziyor. Gorunum car_gauge_demo'nun "Midnight" temasi. TFT
// pinleri bu klasordeki tft_setup.h'da.
//
// Baglanti (ESP32-S3):
//   TFT SCK  -> GPIO12    TFT SDI (MOSI) -> GPIO11
//   TFT SDO (MISO) -> GPIO13
//   TFT CS   -> GPIO10    TFT DC -> GPIO14    TFT RESET -> GPIO21
//   TFT LED  -> GPIO47 (PWM parlaklik: ust bara dokununca degisir)
//   T_CLK / T_DIN / T_DO -> SCK / MOSI / MISO ile ortak
//   T_CS     -> GPIO15
//   GPS (NEO-M8N) TX -> GPIO18, RX -> GPIO17 (UART1), VCC -> 3.3V
//   GPIO8/9 bos: OLED (I2C) istenirse ayni anda takilabilir.
//
// Dokunmatik: sol 1/3 onceki sayfa, sag 1/3 sonraki sayfa.
// ECU bagli degilken ortaya 0.8 sn basili tut: demo modu.
// Arduino IDE: Tools > PSRAM > "OPI PSRAM" (N16R8) secilirse
// sprite'lar PSRAM'e gider; secilmezse dahili RAM de yetiyor.
// ============================================================


// ---------------- TFT / DOKUNMATIK ----------------

TFT_eSPI tft = TFT_eSPI();
XPT2046_Touchscreen ts(TOUCH_CS);

// FreeFont'lar LOAD_GFXFF (tft_setup.h) ile zaten dahil
#define FONT_LBL   (&FreeSans9pt7b)
#define FONT_LBLB  (&FreeSansBold9pt7b)
#define FONT_MED   (&FreeSansBold12pt7b)
#define FONT_BIG   (&FreeSansBold18pt7b)

// Renk paleti: car_gauge_demo "Midnight" (RGB565)
#define C_BG        0x0000
#define C_SURFACE   0x10A2
#define C_TRACK     0x2124
#define C_DIVIDER   0x2124
#define C_TEXT      0xFFFF
#define C_DIM       0x8C71
#define C_MUTED     0x528A
#define C_ACCENT    0x05FF
#define C_ACCENT2   0x03DF
#define C_WARN      0xFCE0
#define C_DANGER    0xFA06
#define C_OK        0x368B

// Acilis sahnesi renkleri
#define C_BODY      0xC0A3   // Radiant Red yaklasigi (#C61419)
#define C_TRIM      0x3186   // siyah plastik; saf siyah zeminde kaybolmasin diye koyu gri (#313031)
#define C_CHROME_HI 0xEF7D   // krom egzoz: ust parlama (#EFEFEF)
#define C_CHROME    0xBDF7   //             orta (#BDBEBD)
#define C_CHROME_LO 0x7BEF   //             alt golge (#7B7D7B)
#define C_TIRE      0x2124
#define C_RIM       0xCE7A
#define C_RIM_DARK  0x10A2
#define C_BEAM      0x4A20   // soluk sari far konisi
#define C_GLOW      0xFFB6

// Ekran duzeni
#define SCR_W   320
#define SCR_H   240
#define TB_H     24
#define BB_H     22
#define BB_Y    (SCR_H - BB_H)

// Dokunmatik kalibrasyonu (car_gauge_demo ile ayni modul)
#define TS_XMIN   200
#define TS_XMAX  3800
#define TS_YMIN   200
#define TS_YMAX  3800
#define TS_ZMIN   400

#define DEBOUNCE_MS    200
#define LONGPRESS_MS   800
#define TOPBAR_TOUCH_H  40     // ust bar (24 px) + dokunmatik payi: ekran isigi

enum ValueAlign : uint8_t {
  VA_LEFT,
  VA_CENTER,
  VA_RIGHT
};

enum CardUnit : uint8_t {
  CU_NONE,
  CU_TEXT,
  CU_DEGREE
};

// Gosterge onbellekleri. Fonksiyon parametresinde kullanilan tipler
// ilk fonksiyondan once tanimli olmali: .ino'nun otomatik prototipleri
// oraya eklenir.
struct ArcState {
  float    norm;
  bool     warned;
  uint16_t col;
};

struct BarState {
  float    norm;
  uint16_t col;
};

// Yumusak gecis: ekrandaki deger her karede ECU'dan gelen degere biraz
// yaklasir. ECU saniyede 10 paket yolluyor, ekran 30 kare ciziyor; araya
// giren karelerde ibre ve sayilar ziplamadan kayar.
struct Smooth {
  float val;
  bool  init;
};

enum UiState : uint8_t {
  UI_BOOT,
  UI_WAITING,     // USB'de FTDI yok
  UI_CONNECTED,   // FTDI var, ilk paket bekleniyor
  UI_NODATA,      // paket akisi kesildi
  UI_DASH,        // gosterge sayfalari
  UI_SETTINGS     // ayarlar (ust bara uzun bas, ayarlar.ino)
};

// Alarm kanallari ve kutu gorunumleri (ayarlar.ino). Ana dosya once
// birlestirildigi icin sabitler burada.
#define AL_RPM      0
#define AL_CLT      1
#define AL_IAT      2
#define AL_MAP      3
#define AL_DUTY     4
#define AL_BAT      5
#define AL_SPEED    6
#define AL_COUNT    7

#define BOX_NORMAL  0
#define BOX_WARN    1     // sari: sinira yaklasti
#define BOX_ALARM   2     // kirmizi: sinir asildi


// ---------------- EKRAN ZAMANLAMASI ----------------

unsigned long lastDisplayMs = 0;
unsigned long lastStatusMs  = 0;
unsigned long lastTopBarMs  = 0;
unsigned long lastDemoMs    = 0;

const unsigned long DISPLAY_INTERVAL_MS = 33;   // ~30 kare/sn; ECU paketi 100 ms'de bir
const unsigned long STATUS_INTERVAL_MS  = 250;
const unsigned long TOPBAR_INTERVAL_MS  = 500;

bool usbHostOk = false;
bool hadData   = false;   // bu baglantida en az bir paket geldi mi
bool demoMode = false;


// ============================================================
// UI YARDIMCILARI (car_gauge_demo'dan)
// ============================================================

void card(int16_t x, int16_t y, int16_t w, int16_t h) {
  tft.fillRoundRect(x, y, w, h, 6, C_SURFACE);
}


void pill(int16_t cx, int16_t cy, const char *txt, uint16_t fg, uint16_t bg) {

  tft.setFreeFont(FONT_LBLB);

  int16_t pw = tft.textWidth(txt) + 18;
  int16_t ph = 24;

  tft.fillRoundRect(cx - pw / 2, cy - ph / 2, pw, ph, ph / 2, bg);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(fg);
  tft.drawString(txt, cx, cy);
}


void lbl(int16_t cx, int16_t y, const char *txt, uint16_t col) {
  tft.setFreeFont(FONT_LBL);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(col);
  tft.drawString(txt, cx, y);
}


void lblL(int16_t x, int16_t y, const char *txt, uint16_t col) {
  tft.setFreeFont(FONT_LBL);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(col);
  tft.drawString(txt, x, y);
}


// FreeFont'ta derece isareti yok: dairecik + harf
void drawDegUnit(int16_t x, int16_t y, const char *unit, uint16_t col) {
  tft.drawCircle(x + 2, y + 3, 2, col);
  lblL(x + 7, y - 2, unit, col);
}



// ------------------------------------------------------------
// Degisen degerler tek, kalici bir sprite'a cizilip kutu olarak
// basilir: once silip sonra yazmanin pirilti yapmamasi icin.
// Sprite'i her seferinde yaratip silmek heap'i parcaliyor.
// ------------------------------------------------------------

static const int VAL_SPR_W = 160;
static const int VAL_SPR_H = 34;

TFT_eSprite valSpr = TFT_eSprite(&tft);
bool valSprReady = false;


void drawValue(
  int16_t x, int16_t y, int16_t w, int16_t h,
  ValueAlign align, const char *txt, const GFXfont *font,
  uint16_t col, uint16_t bg
) {

  uint8_t datum = align == VA_LEFT  ? ML_DATUM :
                  align == VA_RIGHT ? MR_DATUM : MC_DATUM;

  int16_t tx = align == VA_LEFT  ? 0 :
               align == VA_RIGHT ? w - 1 : w / 2;

  if (valSprReady && w <= VAL_SPR_W && h <= VAL_SPR_H) {

    valSpr.fillRect(0, 0, w, h, bg);
    valSpr.setFreeFont(font);
    valSpr.setTextDatum(datum);
    valSpr.setTextColor(col);
    valSpr.drawString(txt, tx, h / 2);
    valSpr.pushSprite(x, y, 0, 0, w, h);
    return;
  }

  // RAM yetmediyse dogrudan ekrana (pirildar ama calisir)
  tft.fillRect(x, y, w, h, bg);
  tft.setFreeFont(font);
  tft.setTextDatum(datum);
  tft.setTextColor(col);
  tft.drawString(txt, x + tx, y + h / 2);
}


// ------------------------------------------------------------
// Ekran 30 kare/sn cizildigi icin her yazi her karede basilmaz: son
// basilan yazi, renk ve alarm gorunumu ayniysa kutu atlanir.
// Sayfa degisince ya da kart cercevesi yeniden cizilince silinir.
// ------------------------------------------------------------

#define SLOT_BIG    0   // halkanin icindeki buyuk sayi
#define SLOT_MID    1   // altindaki kucuk sayi
#define SLOT_SPEED  2   // MOTOR: GPS hizi
#define SLOT_CARD0  3   // sag kolondaki 3 kartin degerleri: 3, 4, 5
#define SLOT_COUNT  6

struct TextSlot {
  char     txt[16];
  uint16_t fg;
  uint16_t bg;
  uint8_t  st;
  bool     valid;
};

TextSlot txtSlot[SLOT_COUNT];


void textSlotsInvalidate() {
  for (int i = 0; i < SLOT_COUNT; i++) txtSlot[i].valid = false;
}


// Yazi degistiyse true doner ve yeni hali saklar
bool textSlotChanged(uint8_t slot, const char *txt, uint16_t fg, uint16_t bg, uint8_t st) {

  TextSlot &s = txtSlot[slot];

  if (s.valid && s.fg == fg && s.bg == bg && s.st == st && strcmp(s.txt, txt) == 0) {
    return false;
  }

  strncpy(s.txt, txt, sizeof(s.txt) - 1);
  s.txt[sizeof(s.txt) - 1] = '\0';
  s.fg    = fg;
  s.bg    = bg;
  s.st    = st;
  s.valid = true;

  return true;
}


// Ekrandaki degeri hedefe yaklastirir; tauMs buyudukce gecis yavaslar.
// Ilk cagrida ya da hedef NAN ise dogrudan hedefe atlar.
float smoothTo(Smooth &s, float target, float dtMs, float tauMs) {

  if (!s.init || isnan(target) || isnan(s.val)) {
    s.val  = target;
    s.init = !isnan(target);
    return target;
  }

  s.val += (target - s.val) * (1.0f - expf(-dtMs / tauMs));

  return s.val;
}


// Alarmli kutu: kirmizi zeminde beyaz, sari zeminde siyah yazi
uint16_t boxBg(uint8_t st, uint16_t normal) {
  return st == BOX_ALARM ? C_DANGER : st == BOX_WARN ? C_WARN : normal;
}


uint16_t boxFg(uint8_t st, uint16_t normal) {
  return st == BOX_ALARM ? C_TEXT : st == BOX_WARN ? C_BG : normal;
}


// Deger kutusu; alarmda yuvarlak koseli renkli zemin, yazi ortada
void drawValueBox(
  int16_t x, int16_t y, int16_t w, int16_t h,
  ValueAlign align, const char *txt, const GFXfont *font,
  uint16_t col, uint16_t bg, uint8_t st
) {

  if (st == BOX_NORMAL || !valSprReady || w > VAL_SPR_W || h > VAL_SPR_H) {
    drawValue(x, y, w, h, align, txt, font, boxFg(st, col), boxBg(st, bg));
    return;
  }

  valSpr.fillRect(0, 0, w, h, bg);
  valSpr.fillSmoothRoundRect(0, 0, w, h, 6, boxBg(st, bg), bg);
  valSpr.setFreeFont(font);
  valSpr.setTextDatum(MC_DATUM);
  valSpr.setTextColor(boxFg(st, col));
  valSpr.drawString(txt, w / 2, h / 2);
  valSpr.pushSprite(x, y, 0, 0, w, h);
}


// ------------------------------------------------------------
// ARC: car_gauge_demo'daki sprite tabanli gosterge.
// Aci konvansiyonu (TFT_eSPI): 0 = alt, 180 = ust, saat yonu.
// Gosterge 60 -> 300 derece, ustten gecen 240 derece.
// ------------------------------------------------------------

#define ARC_START_DEG  60
#define ARC_SWEEP_DEG  240

#define GAUGE_CX   82
#define GAUGE_CY   115
#define GAUGE_RO   82
#define GAUGE_TH   18

// Halka icindeki kutular: kosesi ic yaricapa (GAUGE_RO - GAUGE_TH = 64)
// tasarsa kutu silinirken halkadan parca koparir. 100x32 kutunun kosesi
// merkeze 59 px.

ArcState gaugeArc = { -1.0f, false, 0 };

TFT_eSprite arcSpr = TFT_eSprite(&tft);
int arcSprEdge = 0;


static int normToAngle(float n) {

  int a = ARC_START_DEG + (int)(n * (float)ARC_SWEEP_DEG + 0.5f);

  while (a >= 360) a -= 360;
  while (a < 0)    a += 360;

  return a;
}


static bool ensureArcSprite(int edge) {

  if (arcSprEdge == edge) return true;

  if (arcSprEdge != 0) {
    arcSpr.deleteSprite();
    arcSprEdge = 0;
  }

  arcSpr.setColorDepth(16);

  if (!arcSpr.createSprite(edge, edge)) {
    Serial.printf("[sprite] arc %dx%d FAIL\n", edge, edge);
    return false;
  }

  arcSprEdge = edge;
  return true;
}


static void arcPaint(
  TFT_eSPI &g, int16_t cx, int16_t cy, int rO, int rI,
  float norm, bool warnedNow,
  uint16_t cFill, uint16_t cWarn, float warnAt
) {

  g.drawSmoothArc(cx, cy, rO, rI, ARC_START_DEG, normToAngle(1.0f), C_TRACK, C_BG, true);

  if (norm <= 0.005f) return;

  int aCur = normToAngle(norm);

  if (warnedNow) {
    int aWarn = normToAngle(warnAt);
    g.drawSmoothArc(cx, cy, rO, rI, ARC_START_DEG, aWarn, cFill, C_TRACK, true);
    g.drawSmoothArc(cx, cy, rO, rI, aWarn, aCur, cWarn, C_TRACK, true);
  }
  else {
    g.drawSmoothArc(cx, cy, rO, rI, ARC_START_DEG, aCur, cFill, C_TRACK, true);
  }
}


// warnAt <= 0: uyari bolgesi yok. Renk degisince de yeniden cizer.
void arcUpdate(float norm, uint16_t cFill, uint16_t cWarn, float warnAt) {

  norm = constrain(norm, 0.0f, 1.0f);

  bool warnedNow = (warnAt > 0.0f && norm > warnAt);

  if (gaugeArc.norm >= 0.0f &&
      fabsf(norm - gaugeArc.norm) < 0.005f &&
      warnedNow == gaugeArc.warned &&
      cFill == gaugeArc.col) {
    return;
  }

  int rI   = GAUGE_RO - GAUGE_TH;
  int edge = 2 * GAUGE_RO + 1;

  if (ensureArcSprite(edge)) {
    arcSpr.fillSprite(C_BG);
    arcPaint(arcSpr, GAUGE_RO, GAUGE_RO, GAUGE_RO, rI, norm, warnedNow, cFill, cWarn, warnAt);
    // C_BG seffaf: halka icindeki deger yazilari korunur
    arcSpr.pushSprite(GAUGE_CX - GAUGE_RO, GAUGE_CY - GAUGE_RO, C_BG);
  }
  else {
    arcPaint(tft, GAUGE_CX, GAUGE_CY, GAUGE_RO, rI, norm, warnedNow, cFill, cWarn, warnAt);
  }

  gaugeArc.norm   = norm;
  gaugeArc.warned = warnedNow;
  gaugeArc.col    = cFill;
}


// ------------------------------------------------------------
// BAR: sadece degisen kismi boyar
// ------------------------------------------------------------

BarState cardBar[3];

// Kartin alarm gorunumu; yanip sonerken cerceve bu bilgilerle yeniden cizilir
struct CardMeta {
  const char *label;
  uint8_t     unitKind;
  const char *unit;
};

CardMeta cardMeta[3];
uint8_t  cardStyle[3];


void barUpdate(BarState &bs, int16_t x, int16_t y, int16_t w, int16_t h, float norm, uint16_t cOn) {

  norm = constrain(norm, 0.0f, 1.0f);

  int16_t newFw = (int16_t)(norm * w);
  int16_t oldFw = bs.norm < 0.0f ? 0 : (int16_t)(bs.norm * w);

  if (bs.norm < 0.0f || bs.col != cOn) {
    if (newFw > 0) tft.fillRect(x, y, newFw, h, cOn);
    if (newFw < w) tft.fillRect(x + newFw, y, w - newFw, h, C_TRACK);
  }
  else if (newFw > oldFw) {
    tft.fillRect(x + oldFw, y, newFw - oldFw, h, cOn);
  }
  else if (newFw < oldFw) {
    tft.fillRect(x + newFw, y, oldFw - newFw, h, C_TRACK);
  }

  bs.norm = norm;
  bs.col  = cOn;
}


// ============================================================
// ACILIS SAHNESI: Sapphire Cosworth + RPF1 jantlar
//
// OLED surumuyle ayni akis: soldan gelip durur, iki kez selektor,
// FORD SIERRA harf harf, altta yukleme cubugu. Araba + tekerlek +
// far, sahne sprite'ina cizilip tek seferde basiliyor.
// ============================================================

static const int SCENE_W     = SCR_W;
static const int SCENE_H     = 96;
static const int SCENE_Y     = 58;
static const int SCENE_CAR_Y = 3;
static const int SCENE_ROAD  = SCENE_CAR_Y + SIERRA_TFT_WHEEL_Y + SIERRA_TFT_TIRE_R + 1;

static const int CAR_START_X = -SIERRA_TFT_W;
static const int CAR_END_X   = (SCR_W - SIERRA_TFT_W) / 2;

static const int TITLE_Y   = 12;
static const int BAR_X     = 48;
static const int BAR_Y     = 178;
static const int BAR_W     = 180;
static const int BAR_H     = 12;
static const int PERCENT_R = 282;

static const char BOOT_TITLE[] = "FORD SIERRA";

static const unsigned long ANIM_DRIVE_MS = 1400;
static const unsigned long ANIM_TITLE_MS = 1500;
static const unsigned long ANIM_LOAD_MS  = 3000;
static const unsigned long ANIM_TOTAL_MS = 3300;

// RPF1: 6 cift kol; SPOKE_SPREAD cift kolun yari acisi
static const float SPOKE_SPREAD = 0.157f;   // 9 derece

TFT_eSprite scene = TFT_eSprite(&tft);
bool sceneReady = false;


void drawSceneWheel(int cx, int cy, float angle) {

  const int R = SIERRA_TFT_TIRE_R;

  scene.fillSmoothCircle(cx, cy, R, C_TIRE, C_BG);           // lastik
  scene.fillSmoothCircle(cx, cy, R - 5, C_RIM, C_TIRE);      // jant dudagi
  scene.fillSmoothCircle(cx, cy, R - 7, C_RIM_DARK, C_RIM);  // kollarin arkasi

  for (int i = 0; i < 6; i++) {

    for (int side = -1; side <= 1; side += 2) {

      float a = angle + i * 1.0472f + side * SPOKE_SPREAD;
      float c = cosf(a);
      float s = sinf(a);

      scene.drawWideLine(
        cx + 3.5f * c, cy + 3.5f * s,
        cx + (R - 6.5f) * c, cy + (R - 6.5f) * s,
        2.2f, C_RIM, C_RIM_DARK
      );
    }
  }

  // gobek, 4 bijon (Ford 4x108), orta kapak
  scene.fillSmoothCircle(cx, cy, 5, C_RIM, C_RIM_DARK);

  for (int i = 0; i < 4; i++) {
    float a = angle + 0.7854f + i * 1.5708f;
    scene.drawPixel(cx + (int)roundf(3.0f * cosf(a)), cy + (int)roundf(3.0f * sinf(a)), C_RIM_DARK);
  }

  scene.fillSmoothCircle(cx, cy, 1, C_DIM, C_RIM);
}


// Siluet tek renkli bir maske; parcalari koordinatla ayiriyoruz
// (sierra_tft.h'daki 280x85 koordinatlar, piksel dokumuyle bulundu):
//   spoiler      y <= 27, x <= 47   arka cam cizgisinin ucu (y <= 25, x >= 40) haric
//   arka tampon  y >= 55, x <= 44   arka yuzdeki basamaktan asagisi, kavise kadar
//   on tampon    y >= 54, x >= 250  farin altindaki basamaktan asagisi
//   kapi alti    y >= 57, 84..207   kapidaki y=56 cizgisinin alti, iki kavis arasi
//   egzoz        y >= 68, x <= 13   arka tampondan tasan boru
enum CarPart : uint8_t { CP_BODY, CP_TRIM, CP_CHROME_HI, CP_CHROME, CP_CHROME_LO, CP_COUNT };

static uint8_t carPart(int x, int y) {

  // Krom boru: ustte parlama, altta golge
  if (y >= 68 && x <= 13) {
    return y <= 69 ? CP_CHROME_HI : (y <= 71 ? CP_CHROME : CP_CHROME_LO);
  }

  if (y <= 27 && x <= 47 && !(y <= 25 && x >= 40)) return CP_TRIM;   // spoiler
  if (y >= 55 && x <= 44)                          return CP_TRIM;   // arka tampon
  if (y >= 54 && x >= 250)                         return CP_TRIM;   // on tampon
  if (y >= 57 && x >= 84 && x <= 207)              return CP_TRIM;   // kapi alti

  return CP_BODY;
}


// 2 bit silueti sahneye basar: 1..3 = kenar yumusatma seviyesi
void drawSceneCar(int carX) {

  static const uint16_t PART_COL[CP_COUNT] = {
    C_BODY, C_TRIM, C_CHROME_HI, C_CHROME, C_CHROME_LO
  };

  // Her parca icin kenar yumusatma tonlari, zemine karistirilarak
  uint16_t shade[CP_COUNT][4];

  for (int p = 0; p < CP_COUNT; p++) {
    shade[p][0] = C_BG;
    shade[p][1] = tft.alphaBlend(85,  PART_COL[p], C_BG);
    shade[p][2] = tft.alphaBlend(170, PART_COL[p], C_BG);
    shade[p][3] = PART_COL[p];
  }

  for (int y = 0; y < SIERRA_TFT_H; y++) {

    const uint8_t *row = SIERRA_TFT + y * SIERRA_TFT_BPR;

    for (int x = 0; x < SIERRA_TFT_W; x++) {

      uint8_t level = (row[x >> 2] >> ((x & 3) * 2)) & 3;

      if (level) {
        scene.drawPixel(carX + x, SCENE_CAR_Y + y, shade[carPart(x, y)][level]);
      }
    }
  }
}


// Sahneyi (araba, tekerlekler, yol, far) cizip ekrana basar
void renderScene(int carX, float wheelAngle, bool lightsOn) {

  if (!sceneReady) return;

  scene.fillSprite(C_BG);

  drawSceneCar(carX);

  drawSceneWheel(carX + SIERRA_TFT_WHEEL_REAR_X,  SCENE_CAR_Y + SIERRA_TFT_WHEEL_Y, wheelAngle);
  drawSceneWheel(carX + SIERRA_TFT_WHEEL_FRONT_X, SCENE_CAR_Y + SIERRA_TFT_WHEEL_Y, wheelAngle);

  scene.drawFastHLine(0, SCENE_ROAD, SCENE_W, C_DIVIDER);

  if (lightsOn) {

    int hx = carX + SIERRA_TFT_HEADLIGHT_X - 2;
    int hy = SCENE_CAR_Y + SIERRA_TFT_HEADLIGHT_Y;

    scene.fillTriangle(hx, hy - 2, SCENE_W - 1, hy - 16, SCENE_W - 1, hy + 12, C_BEAM);
    scene.fillSmoothCircle(hx, hy, 5, C_GLOW);
    scene.fillSmoothCircle(hx, hy, 2, TFT_WHITE);
  }

  scene.pushSprite(0, SCENE_Y);
}


// Durdugunda (carX = CAR_END_X) bir cift kol tam asagi bakar
float wheelAngleAt(int carX) {
  return 1.5708f + (carX - CAR_END_X) / (float)SIERRA_TFT_TIRE_R;
}


void drawTitleStatic() {

  tft.setFreeFont(FONT_BIG);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(C_TEXT);
  tft.drawString(BOOT_TITLE, (SCR_W - tft.textWidth(BOOT_TITLE)) / 2, TITLE_Y);

  tft.drawFastHLine(SCR_W / 2 - 60, TITLE_Y + 34, 120, C_ACCENT);
  tft.drawFastHLine(SCR_W / 2 - 60, TITLE_Y + 35, 120, C_ACCENT2);
}


void showBootScreen() {

  setStatusLed(LED_BOOT);

  tft.fillScreen(C_BG);

  tft.drawRoundRect(BAR_X, BAR_Y, BAR_W, BAR_H, 4, C_TRACK);

  tft.setFreeFont(FONT_LBL);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(C_MUTED);
  tft.drawString("SPARK CORE-8 R2", SCR_W / 2, BAR_Y + 24);

  tft.setFreeFont(FONT_BIG);

  int titleX   = (SCR_W - tft.textWidth(BOOT_TITLE)) / 2;
  int length   = strlen(BOOT_TITLE);
  int shownOld = 0;
  int barOld   = 0;
  int pctOld   = -1;

  char buf[12];

  unsigned long startMs = millis();
  unsigned long t;

  // Son kare her zaman %100 ile cizilir
  do {

    t = millis() - startMs;


    // ARABA: soldan gelir, sonda yavaslar
    float u = t < ANIM_DRIVE_MS ? t / (float)ANIM_DRIVE_MS : 1.0f;
    float eased = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);

    int carX = CAR_START_X + (int)roundf((CAR_END_X - CAR_START_X) * eased);

    bool lightsOn =
      (t >= 1450 && t < 1600) ||
      (t >= 1700 && t < 1850);

    renderScene(carX, wheelAngleAt(carX), lightsOn);


    // BASLIK: harf harf, sonunda vurgu cizgisi
    if (t >= ANIM_TITLE_MS) {

      int shown = (t - ANIM_TITLE_MS) / 70 + 1;
      if (shown > length) shown = length;

      if (shown != shownOld) {

        memcpy(buf, BOOT_TITLE, shown);
        buf[shown] = '\0';

        tft.fillRect(0, TITLE_Y, SCR_W, 30, C_BG);
        tft.setFreeFont(FONT_BIG);
        tft.setTextDatum(TL_DATUM);
        tft.setTextColor(C_TEXT);
        tft.drawString(buf, titleX, TITLE_Y);

        if (shown < length) {
          tft.fillRect(titleX + tft.textWidth(buf) + 2, TITLE_Y + 24, 12, 3, C_ACCENT);
        }
        else {
          drawTitleStatic();   // vurgu cizgisi
        }

        shownOld = shown;
      }
    }


    // YUKLEME CUBUGU: yavas baslar, hizlanir, yavas biter
    float p = t < ANIM_LOAD_MS ? t / (float)ANIM_LOAD_MS : 1.0f;
    p = p * p * (3.0f - 2.0f * p);

    int barW = (int)((BAR_W - 4) * p);

    if (barW > barOld) {
      tft.fillRect(BAR_X + 2 + barOld, BAR_Y + 2, barW - barOld, BAR_H - 4, C_ACCENT);
      barOld = barW;
    }

    int pct = (int)roundf(p * 100.0f);

    if (pct != pctOld) {
      snprintf(buf, sizeof(buf), "%d%%", pct);
      drawValue(PERCENT_R - 50, BAR_Y - 3, 50, 18, VA_RIGHT, buf, FONT_LBLB, C_TEXT, C_BG);
      pctOld = pct;
    }

  } while (t < ANIM_TOTAL_MS);
}


// ============================================================
// DURUM EKRANLARI
//
// Baslik ve araba acilistaki yerinde kalir; altta durum yazisi
// ve rozet degisir. Gosterge sayfasindan gelinirse bastan cizilir.
// ============================================================

void drawStatusScreen(bool full, const char *title, const char *pillText, uint16_t pillBg, uint16_t pillFg) {

  if (full) {
    tft.fillScreen(C_BG);
    drawTitleStatic();
    renderScene(CAR_END_X, wheelAngleAt(CAR_END_X), false);
  }

  tft.fillRect(0, SCENE_Y + SCENE_H, SCR_W, SCR_H - SCENE_Y - SCENE_H, C_BG);

  tft.setFreeFont(FONT_MED);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(C_TEXT);
  tft.drawString(title, SCR_W / 2, 164);

  pill(SCR_W / 2, 208, pillText, pillFg, pillBg);

  // Demo ipucu: sadece ECU yokken
  if (!core8Found) {
    tft.setTextFont(1);
    tft.setTextDatum(BR_DATUM);
    tft.setTextColor(C_MUTED);
    tft.drawString("demo: ortaya basili tut", SCR_W - 4, SCR_H - 2);
  }
}


// ============================================================
// GOSTERGE SAYFALARI
// ============================================================

static const int PAGE_COUNT = 4;
static const char *const PAGE_TITLES[PAGE_COUNT] = { "MOTOR", "HARITA", "YAKIT", "DURUM" };

uint8_t page      = 0;
bool    pageDirty = true;

// Sag kolondaki kartlar
#define CARD_X   172
#define CARD_W   140
#define CARD_H    52

static const int CARD_Y[3] = { 30, 90, 150 };

// DURUM sayfasi: engine bitleri + kapali cevrim (Python monitoru gibi)
static const char *const STATUS_NAMES[9] = {
  "Calisiyor", "Mars", "Mars sonrasi", "Uyari", "Hizlanma zeng.",
  "Yavaslama", "WBO2 isitici", "Rolanti", "Kapali cevrim"
};

uint16_t pillBitsShown = 0xFFFF;   // 0xFFFF: hic cizilmedi
int8_t   fuelLabelShown = -1;   // 0 ayar yok, 1 tahmini, 2 kalibre
int8_t   fuelUnitShown  = -1;   // 0 L/saat, 1 L/100 km


// Ust bar yerlesimi (FreeSansBold9pt'tan olculdu): baslik | GPS | DEMO | aku
//   en genis baslik 79 px, en genis GPS yazisi 76 px ("UYDU 12"),
//   en genis aku yazisi 51 px
#define BAT_W      57
#define BAT_X      255
#define DEMO_X     189
#define GPS_BOX_X  97
#define GPS_BOX_W  88

void drawTopBar() {

  tft.fillRect(0, 0, SCR_W, TB_H, C_SURFACE);
  tft.drawFastHLine(0, TB_H - 1, SCR_W, C_ACCENT);

  tft.setFreeFont(FONT_LBLB);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(C_TEXT);
  tft.drawString(PAGE_TITLES[page], 10, TB_H / 2);

  if (demoMode) {
    tft.fillRoundRect(DEMO_X, 3, 62, 18, 4, C_ACCENT2);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("DEMO", DEMO_X + 31, 12);
  }
}


// Turkiye saati; cozum yoksa uydu sayisi; modul sessizse "GPS ?"
// (kablo, besleme ya da ayar sorunu)
void drawGpsStatus() {

  char buf[12];
  uint16_t col;
  uint8_t h, m;

  if (!gpsAlive()) {
    snprintf(buf, sizeof(buf), "GPS ?");
    col = C_MUTED;
  }
  else if (gpsLocalTime(h, m)) {
    snprintf(buf, sizeof(buf), "%02u:%02u", h, m);
    col = gpsHasFix() ? C_TEXT : C_DIM;
  }
  else {
    snprintf(buf, sizeof(buf), "UYDU %u", gpsSatellites());
    col = C_WARN;
  }

  drawValue(GPS_BOX_X, 1, GPS_BOX_W, TB_H - 3, VA_CENTER, buf, FONT_LBLB, col, C_SURFACE);
}


// Aku kutusu. Alarmda renkli kutu biraz genis (yazi ortada sigsin);
// normale donunce kenarda kalan seritler de silinir.
#define BATBOX_X  (BAT_X - 1)
#define BATBOX_W  (BAT_W + 5)

uint8_t batStyleShown = BOX_NORMAL;

void drawBatteryBox(uint8_t st) {

  float v = getBattery();

  uint16_t col = (v < 11.5f || v > 15.2f) ? C_DANGER :
                 (v < 12.2f)               ? C_WARN   : C_OK;

  char buf[12];
  snprintf(buf, sizeof(buf), "%.1f V", v);

  if (st == BOX_NORMAL) {
    if (batStyleShown != BOX_NORMAL) {
      tft.fillRect(BATBOX_X, 1, 1, TB_H - 3, C_SURFACE);
      tft.fillRect(BAT_X + BAT_W, 1, BATBOX_W - BAT_W - 1, TB_H - 3, C_SURFACE);
    }
    drawValue(BAT_X, 1, BAT_W, TB_H - 3, VA_RIGHT, buf, FONT_LBLB, col, C_SURFACE);
  }
  else {
    drawValueBox(BATBOX_X, 1, BATBOX_W, TB_H - 3, VA_CENTER, buf, FONT_LBLB, col, C_SURFACE, st);
  }

  batStyleShown = st;
}


// Aku voltaji ve GPS durumu her sayfada ust barda
void updateTopBar() {

  // Vites isigi seridi ust bari kullaniyorsa dokunma
  if (shiftLightActive()) return;

  drawGpsStatus();
  drawBatteryBox(alarmBoxStyle(AL_BAT));
}


uint8_t tabStyle[PAGE_COUNT];

// Sekme; alarmli kutusu baska sayfadaysa o sayfanin sekmesi sari/kirmizi
// yanip soner (MOTOR/DURUM 67-68 px: hucre dolu boyanir, yuvarlak kutu dar kalir)
void drawBottomTab(int i, uint8_t st) {

  int16_t bw     = SCR_W / PAGE_COUNT;
  int16_t bx     = i * bw;
  bool    active = (i == page);

  tft.fillRect(bx, BB_Y + 1, bw, BB_H - 1, C_BG);

  if (st != BOX_NORMAL) {
    tft.fillRect(bx + 1, BB_Y + 2, bw - 2, BB_H - 2, boxBg(st, C_BG));
  }

  tft.setFreeFont(FONT_LBL);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(boxFg(st, active ? C_TEXT : C_MUTED));
  tft.drawString(PAGE_TITLES[i], bx + bw / 2, BB_Y + BB_H / 2 - 1);

  if (active) {
    tft.drawFastHLine(bx + 24, BB_Y + BB_H - 3, bw - 48, C_ACCENT);
    tft.drawFastHLine(bx + 24, BB_Y + BB_H - 2, bw - 48, C_ACCENT);
  }

  tabStyle[i] = st;
}


void drawBottomBar() {

  tft.fillRect(0, BB_Y, SCR_W, BB_H, C_BG);
  tft.drawFastHLine(0, BB_Y, SCR_W, C_DIVIDER);

  for (int i = 0; i < PAGE_COUNT; i++) {
    drawBottomTab(i, BOX_NORMAL);
  }

  // "<" ">" oklari yok: 4 sekmede (80 px) MOTOR ve DURUM yazilarina
  // 7'ser px biniyordu (FreeSans9pt: MOTOR 67 px). Dokunma alanlari ayni.
}


// Kart: ustte etiket, solda deger, sagda birim, altta cubuk.
// Alarmda kart sari/kirmizi zeminle yanip soner (cardSetStyle).
void drawCardFrame(int i, const char *label, CardUnit unitKind, const char *unit) {

  cardMeta[i] = { label, (uint8_t)unitKind, unit };

  int16_t  y  = CARD_Y[i];
  uint8_t  st = cardStyle[i];
  uint16_t bg = boxBg(st, C_SURFACE);
  uint16_t uc = boxFg(st, C_MUTED);

  tft.fillRoundRect(CARD_X, y, CARD_W, CARD_H, 6, bg);
  lblL(CARD_X + 10, y + 5, label, boxFg(st, C_DIM));

  switch (unitKind) {

    case CU_TEXT:
      tft.setFreeFont(FONT_LBL);
      tft.setTextDatum(MR_DATUM);
      tft.setTextColor(uc);
      tft.drawString(unit, CARD_X + CARD_W - 10, y + 32);
      break;

    case CU_DEGREE:
      drawDegUnit(CARD_X + CARD_W - 22, y + 26, unit, uc);
      break;

    default:
      break;
  }
}


// Kartin alarm gorunumu degistiyse cerceve yeniden cizilir; deger ve
// cubuk ayni turda sayfa fonksiyonundan gelir (once bu cagrilmali)
void cardSetStyle(int i, uint8_t st) {

  if (st == cardStyle[i]) return;

  cardStyle[i] = st;
  drawCardFrame(i, cardMeta[i].label, (CardUnit)cardMeta[i].unitKind, cardMeta[i].unit);
  cardBar[i] = { -1.0f, 0 };
  txtSlot[SLOT_CARD0 + i].valid = false;
}


// Deger kutusu 64 px: birimle cakismasin ("12.34" = 59 px)
void drawCardValue(int i, const char *txt, uint16_t col) {

  uint8_t  st = cardStyle[i];
  uint16_t fg = boxFg(st, col);
  uint16_t bg = boxBg(st, C_SURFACE);

  if (!textSlotChanged(SLOT_CARD0 + i, txt, fg, bg, st)) return;

  drawValue(CARD_X + 10, CARD_Y[i] + 20, 64, 24, VA_LEFT, txt, FONT_MED, fg, bg);
}


// Halka icindeki sayilar: yazi degismediyse kutu yeniden basilmaz
void drawSlotValue(
  uint8_t slot, int16_t x, int16_t y, int16_t w, int16_t h,
  const char *txt, const GFXfont *font, uint16_t col, uint8_t st
) {

  if (!textSlotChanged(slot, txt, col, C_BG, st)) return;

  drawValueBox(x, y, w, h, VA_CENTER, txt, font, col, C_BG, st);
}


void drawCardBar(int i, float norm, uint16_t col) {
  barUpdate(cardBar[i], CARD_X + 10, CARD_Y[i] + CARD_H - 8, CARD_W - 20, 3, norm, boxFg(cardStyle[i], col));
}


// ---------------- YUMUSAK GECIS ----------------
//
// Sadece ekran icin: alarmlar ve vites isigi ham degerle calisir
// (ayarlar.ino). Gecis suresi (tau) buyudukce deger daha yavas kayar;
// ~3 tau sonra hedefe varir.

Smooth smRpm, smTps, smSpd, smMap, smClt, smIat;
Smooth smAdv, smVe, smPw, smDuty, smFuel;

float frameDtMs = 0.0f;   // bir onceki kareden beri gecen sure

static const float TAU_FAST = 80.0f;    // devir, TPS, MAP, avans
static const float TAU_MED  = 150.0f;   // GPS hizi (5 Hz), VE, PW, doluluk
static const float TAU_SLOW = 400.0f;   // sicakliklar, yakit tuketimi


// Sayfa degisince degerler kaymadan dogrudan yerine otursun
void smoothReset() {

  Smooth *all[] = { &smRpm, &smTps, &smSpd, &smMap, &smClt, &smIat,
                    &smAdv, &smVe, &smPw, &smDuty, &smFuel };

  for (Smooth *s : all) s->init = false;
}


// ---------------- SAYFA 1: MOTOR ----------------

void motorStatic() {

  lbl(GAUGE_CX, GAUGE_CY - 58, "RPM", C_DIM);     // halkanin icinde devrin ustu; alt bosluk hiza
  lbl(GAUGE_CX, GAUGE_CY + 30, "TPS %", C_MUTED);

  drawCardFrame(0, "MAP", CU_TEXT, "kPa");
  drawCardFrame(1, "CLT", CU_DEGREE, "C");     // su sicakligi
  drawCardFrame(2, "IAT", CU_DEGREE, "C");     // emme havasi
}


void motorDynamic() {

  char buf[16];

  // Alarmli kutu sari/kirmizi yanip soner (ayarlar.ino)
  cardSetStyle(0, alarmBoxStyle(AL_MAP));
  cardSetStyle(1, alarmBoxStyle(AL_CLT));
  cardSetStyle(2, alarmBoxStyle(AL_IAT));

  float rpmS = smoothTo(smRpm, (float)getRPM(), frameDtMs, TAU_FAST);

  arcUpdate(rpmS / 8000.0f, C_ACCENT, C_DANGER, 0.8f);

  snprintf(buf, sizeof(buf), "%ld", lroundf(rpmS));
  drawSlotValue(SLOT_BIG, GAUGE_CX - 50, GAUGE_CY - 32, 100, 32, buf, FONT_BIG, C_TEXT, alarmBoxStyle(AL_RPM));

  snprintf(buf, sizeof(buf), "%ld", lroundf(smoothTo(smTps, (float)getTPS(), frameDtMs, TAU_FAST)));
  drawSlotValue(SLOT_MID, GAUGE_CX - 40, GAUGE_CY + 4, 80, 24, buf, FONT_MED, C_ACCENT, BOX_NORMAL);


  // GPS hizi, halkanin alt boslugunda: ark orada yok (+-60 derece) ve
  // ark uclari en fazla +46'ya iniyor; kutu +66'dan basliyor
  float spd = smoothTo(smSpd, gpsSpeedKmh(), frameDtMs, TAU_MED);

  if (isnan(spd)) snprintf(buf, sizeof(buf), "-- km/h");
  else            snprintf(buf, sizeof(buf), "%d km/h", spd < 2.0f ? 0 : (int)(spd + 0.5f));
  drawSlotValue(SLOT_SPEED, GAUGE_CX - 60, GAUGE_CY + 66, 120, 26, buf, FONT_MED, isnan(spd) ? C_MUTED : C_TEXT,
                alarmBoxStyle(AL_SPEED));


  // MAP: turbo icin 250 kPa'ya kadar
  float mapKpa = smoothTo(smMap, getMAP(), frameDtMs, TAU_FAST);

  snprintf(buf, sizeof(buf), "%.0f", mapKpa);
  drawCardValue(0, buf, C_TEXT);
  drawCardBar(0, mapKpa / 250.0f, C_ACCENT);


  // Su sicakligi: 60..120
  float cltS  = smoothTo(smClt, (float)getCLT(), frameDtMs, TAU_SLOW);
  float cNorm = (cltS - 60.0f) / 60.0f;

  uint16_t cCol = (cNorm > 0.80f) ? C_DANGER :
                  (cNorm > 0.60f) ? C_WARN   : C_ACCENT;

  snprintf(buf, sizeof(buf), "%ld", lroundf(cltS));
  drawCardValue(1, buf, cCol);
  drawCardBar(1, cNorm, cCol);


  // Emme havasi: 0..80
  float iatS  = smoothTo(smIat, (float)getIAT(), frameDtMs, TAU_SLOW);
  float iNorm = iatS / 80.0f;

  uint16_t iCol = (iatS > 65.0f) ? C_DANGER :
                  (iatS > 50.0f) ? C_WARN   : C_ACCENT;

  snprintf(buf, sizeof(buf), "%ld", lroundf(iatS));
  drawCardValue(2, buf, iCol);
  drawCardBar(2, iNorm, iCol);
}


// ---------------- SAYFA 2: HARITA ----------------
//
// ECU'nun avans ve VE haritalarindan o an okunan degerler ve cikan
// enjektor suresi (eski adi KARISIM; lambda olmadigi icin degisti).
//
// Bu ECU'ya genis bant lambda sondasi baglanamiyor: lambda gostergesi
// yerine canli atesleme avansi. Yokus asagi teklemede avansin gidip
// gelmesi ve gazdan cekmedeki 0 derece burada gorunur.

#define ADV_ARC_MAX  40.0f   // derece; haritanin en yuksegi 35, ALS'de eksiye iner

void mapPageStatic() {

  lbl(GAUGE_CX, GAUGE_CY - 58, "ADV", C_DIM);     // atesleme avansi, MOTOR'daki RPM yeri
  lbl(GAUGE_CX, GAUGE_CY + 30, "RPM", C_MUTED);

  drawValue(GAUGE_CX - 70, GAUGE_CY + GAUGE_RO - 4, 140, 20, VA_CENTER, "BTDC", FONT_LBL, C_DIM, C_BG);

  drawCardFrame(0, "VE",       CU_TEXT, "%");
  drawCardFrame(1, "INJ PW",   CU_TEXT, "ms");    // enjektor acik kalma suresi
  drawCardFrame(2, "INJ DUTY", CU_TEXT, "%");     // enjektor doluluk
}


void mapPageDynamic() {

  char buf[16];

  cardSetStyle(2, alarmBoxStyle(AL_DUTY));

  // Avans: eksi (UON sonrasi, kesicideki ALS) arkta bos, sayida gorunur
  float adv = smoothTo(smAdv, getAdvance(), frameDtMs, TAU_FAST);

  arcUpdate(adv / ADV_ARC_MAX, C_ACCENT, C_ACCENT, 0.0f);

  snprintf(buf, sizeof(buf), "%.1f", adv);
  drawSlotValue(SLOT_BIG, GAUGE_CX - 50, GAUGE_CY - 32, 100, 32, buf, FONT_BIG, C_TEXT, BOX_NORMAL);

  snprintf(buf, sizeof(buf), "%ld", lroundf(smoothTo(smRpm, (float)getRPM(), frameDtMs, TAU_FAST)));
  drawSlotValue(SLOT_MID, GAUGE_CX - 40, GAUGE_CY + 4, 80, 24, buf, FONT_MED, C_ACCENT, BOX_NORMAL);


  snprintf(buf, sizeof(buf), "%ld", lroundf(smoothTo(smVe, (float)getVE(), frameDtMs, TAU_MED)));
  drawCardValue(0, buf, C_TEXT);

  snprintf(buf, sizeof(buf), "%.2f", smoothTo(smPw, getPulseWidth(), frameDtMs, TAU_MED));
  drawCardValue(1, buf, C_TEXT);


  // Enjektor doluluk: turboda sinira dayanirsa once burada gorunur
  float duty = smoothTo(smDuty, getInjectorDuty(), frameDtMs, TAU_MED);

  uint16_t dCol = (duty > 90.0f) ? C_DANGER :
                  (duty > 80.0f) ? C_WARN   : C_ACCENT;

  snprintf(buf, sizeof(buf), "%.0f", duty);
  drawCardValue(2, buf, dCol);
  drawCardBar(2, duty / 100.0f, dCol);
}


// ---------------- SAYFA 3: YAKIT ----------------
//
// Enjektor acik kalma suresinden (PW) hesaplanan tuketim; formul ve
// araca ozel degerler SparkEcu.h'da. GPS hizi FUEL_MIN_KMH ustundeyken
// L/100 km, durunca ya da GPS yokken L/saat. Toplam, ortalama ve yol
// son sifirlamadan beri (depo dolunca ortaya uzun bas).

static const float FUEL_ARC_MAX_LPH  = 20.0f;   // L/saat modunda tam dolu
static const float FUEL_ARC_MAX_L100 = 30.0f;   // L/100 km modunda tam dolu
static const float FUEL_MIN_KMH      = 10.0f;   // bunun altinda L/100 anlamsiz


void fuelStatic() {

  drawCardFrame(0, "FUEL USED", CU_TEXT, "L");       // son sifirlamadan beri
  drawCardFrame(1, "AVG",       CU_TEXT, "L/100");   // ortalama
  drawCardFrame(2, "TRIP",      CU_TEXT, "km");
}


void fuelDynamic() {

  char buf[16];

  bool ok = fuelConfigured();

  // Alt yazi: ayar yoksa ya da kalibrasyona kadar amber uyari
  int8_t label = !ok ? 0 : (FUEL_CALIBRATED ? 2 : 1);

  if (label != fuelLabelShown) {
    static const char *const FUEL_LABELS[3] = { "AYAR GEREKLI", "TAHMINI", "" };
    drawValue(GAUGE_CX - 70, GAUGE_CY + GAUGE_RO - 4, 140, 20, VA_CENTER,
              FUEL_LABELS[label], FONT_LBL, C_WARN, C_BG);
    fuelLabelShown = label;
  }

  float spd    = gpsSpeedKmh();
  bool  moving = !isnan(spd) && spd >= FUEL_MIN_KMH;
  float lph    = ok ? getFuelRateLph() : 0.0f;
  float val    = moving ? lph / spd * 100.0f : lph;

  if (val > 99.9f) val = 99.9f;

  // Birim buyuk degerin altinda; mod degisince yeniden yazilir. L/saat ile
  // L/100 km arasinda kayarak gecmesin: yeni modda deger yerine otursun.
  if (moving != fuelUnitShown) {
    drawValue(GAUGE_CX - 40, GAUGE_CY + 4, 80, 24, VA_CENTER,
              moving ? "L/100 km" : "L/saat", FONT_LBL, C_MUTED, C_BG);
    fuelUnitShown  = moving;
    smFuel.init    = false;
  }

  val = smoothTo(smFuel, val, frameDtMs, TAU_SLOW);

  // L/100: 15 ustu amber, L/saat: 12 ustu amber
  arcUpdate(val / (moving ? FUEL_ARC_MAX_L100 : FUEL_ARC_MAX_LPH), C_ACCENT, C_WARN, moving ? 0.5f : 0.6f);

  if (ok) snprintf(buf, sizeof(buf), "%.1f", val);
  else    snprintf(buf, sizeof(buf), "--");
  drawSlotValue(SLOT_BIG, GAUGE_CX - 50, GAUGE_CY - 32, 100, 32, buf, FONT_BIG, ok ? C_TEXT : C_MUTED, BOX_NORMAL);

  float used = getFuelUsedL();

  if      (!ok)            snprintf(buf, sizeof(buf), "--");
  else if (used < 10.0f)   snprintf(buf, sizeof(buf), "%.2f", used);
  else if (used < 100.0f)  snprintf(buf, sizeof(buf), "%.1f", used);
  else                     snprintf(buf, sizeof(buf), "%.0f", used);
  drawCardValue(0, buf, ok ? C_TEXT : C_MUTED);

  float avg = getFuelAvgL100();

  if (ok && !isnan(avg)) snprintf(buf, sizeof(buf), "%.1f", avg);
  else                   snprintf(buf, sizeof(buf), "--");
  drawCardValue(1, buf, ok ? C_TEXT : C_MUTED);

  float km = getTripKm();

  if (km < 1000.0f) snprintf(buf, sizeof(buf), "%.1f", km);
  else              snprintf(buf, sizeof(buf), "%.0f", km);
  drawCardValue(2, buf, C_TEXT);
}


// ---------------- SAYFA 4: DURUM ----------------

#define ROW_Y0     30
#define LIGHT_ROW  20
#define TABLE_ROW  18
#define TABLE_X    168

void drawStatusLight(int i, bool on) {

  int16_t y = ROW_Y0 + i * LIGHT_ROW;

  uint16_t onCol = (i == 3) ? C_DANGER :   // uyari lambasi
                   (i == 1) ? C_WARN   :   // mars
                              C_OK;

  tft.fillRect(0, y, TABLE_X - 8, LIGHT_ROW, C_BG);
  tft.fillCircle(14, y + LIGHT_ROW / 2, 5, on ? onCol : C_TRACK);

  tft.setFreeFont(FONT_LBL);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(on ? C_TEXT : C_MUTED);
  tft.drawString(STATUS_NAMES[i], 26, y + LIGHT_ROW / 2);
}


// Tablo: etiket solda, deger sagda
static const char *const STATUS_LABELS[10] = {
  "TPS HAM", "VE", "EGO", "ISINMA", "AVANS",
  "BARO", "GAMMA", "PAKET", "KAYIP", "ARTIK"
};

void statusStatic() {

  tft.drawFastVLine(TABLE_X - 8, ROW_Y0, 10 * TABLE_ROW, C_DIVIDER);

  tft.setFreeFont(FONT_LBL);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(C_DIM);

  for (int i = 0; i < 10; i++) {
    tft.drawString(STATUS_LABELS[i], TABLE_X, ROW_Y0 + i * TABLE_ROW + TABLE_ROW / 2);
  }
}


void statusDynamic() {

  // Isiklar: sadece degisen bitler yeniden cizilir
  uint16_t bits = frame[2] | (((frame[47] >> 2) & 1) << 8);

  for (int i = 0; i < 9; i++) {

    bool on = bits & (1 << i);

    if (pillBitsShown == 0xFFFF || ((pillBitsShown >> i) & 1) != on) {
      drawStatusLight(i, on);
    }
  }

  pillBitsShown = bits;


  char buf[16];

  for (int i = 0; i < 10; i++) {

    switch (i) {
      case 0: snprintf(buf, sizeof(buf), "%d", frame[8]); break;
      case 1: snprintf(buf, sizeof(buf), "%d%%", getVE()); break;
      case 2: snprintf(buf, sizeof(buf), "%.0f%%", frameValue(11)); break;
      case 3: snprintf(buf, sizeof(buf), "%.0f%%", frameValue(13)); break;
      case 4: snprintf(buf, sizeof(buf), "%.1f", getAdvance()); break;
      case 5: snprintf(buf, sizeof(buf), "%.1f%%", frameValue(18)); break;
      case 6: snprintf(buf, sizeof(buf), "%.1f%%", frameValue(19)); break;
      case 7: snprintf(buf, sizeof(buf), "%lu", frameOkCount); break;
      case 8: snprintf(buf, sizeof(buf), "%lu", frameTimeoutCount); break;
      case 9: snprintf(buf, sizeof(buf), "%lu", strayByteCount); break;
    }

    drawValue(SCR_W - 72, ROW_Y0 + i * TABLE_ROW, 64, TABLE_ROW, VA_RIGHT, buf, FONT_LBLB, C_TEXT, C_BG);
  }
}


// Alarm: kutusu baska sayfadaysa o sayfanin sekmesi, ust bardaki aku
// kutusu. Sayfadaki kutular sayfa fonksiyonunda yanip soner.
void alarmChromeUpdate() {

  for (int p = 0; p < PAGE_COUNT; p++) {
    uint8_t st = (p == page) ? BOX_NORMAL : alarmPageStyle(p);
    if (st != tabStyle[p]) drawBottomTab(p, st);
  }

  if (!shiftLightActive()) {
    uint8_t st = alarmBoxStyle(AL_BAT);
    if (st != batStyleShown) drawBatteryBox(st);
  }
}


void drawDashboard() {

  tft.fillScreen(C_BG);

  drawTopBar();
  drawBottomBar();

  // Onbellekleri sifirla: yeni sayfada her sey bastan cizilsin
  gaugeArc = { -1.0f, false, 0 };

  for (int i = 0; i < 3; i++) {
    cardBar[i]   = { -1.0f, 0 };
    cardStyle[i] = BOX_NORMAL;
  }

  pillBitsShown = 0xFFFF;
  fuelLabelShown = -1;
  fuelUnitShown  = -1;

  // Yazilar yeniden basilsin, degerler kaymadan yerine otursun
  textSlotsInvalidate();
  smoothReset();

  // Ust bar az once normal cizildi; vites isigi gerekiyorsa serit yeniden cizilsin
  shiftLightInvalidate();

  if      (page == 0) { motorStatic();   motorDynamic();   }
  else if (page == 1) { mapPageStatic(); mapPageDynamic(); }
  else if (page == 2) { fuelStatic();    fuelDynamic();    }
  else                { statusStatic();  statusDynamic();  }

  updateTopBar();

  pageDirty     = false;
  lastDisplayMs = millis();
}


void updateDashboard(unsigned long now) {

  if (pageDirty) {
    drawDashboard();
    return;
  }

  // Vites isigi ust barda; sekme ve aku kutusu alarmda yanip soner
  shiftLightUpdate(now);
  alarmChromeUpdate();

  if (page == 3) {
    if (now - lastStatusMs >= STATUS_INTERVAL_MS) {
      lastStatusMs = now;
      statusDynamic();
    }
  }
  else if (now - lastDisplayMs >= DISPLAY_INTERVAL_MS) {
    // Uzun bir duraklamadan sonra (ayarlar, yavas kare) tek seferde
    // asiri ziplamasin
    frameDtMs     = (float)min(now - lastDisplayMs, 200UL);
    lastDisplayMs = now;

    unsigned long t0 = micros();

    if      (page == 0) motorDynamic();
    else if (page == 1) mapPageDynamic();
    else                fuelDynamic();

    // Seri log: 5 sn'de bir kare sayisi ve ortalama cizim suresi.
    // Cizim 33 ms'yi geciyorsa ekran 30 kareye yetismiyor demektir.
    static unsigned long drawUsSum = 0, drawCount = 0, lastFpsLogMs = 0;

    if (lastFpsLogMs == 0) lastFpsLogMs = now;

    drawUsSum += micros() - t0;
    drawCount++;

    if (now - lastFpsLogMs >= 5000) {
      Serial.printf("[ekran] %.1f kare/sn, ortalama cizim %lu us\n",
                    drawCount * 1000.0f / (now - lastFpsLogMs), drawUsSum / drawCount);
      drawUsSum    = 0;
      drawCount    = 0;
      lastFpsLogMs = now;
    }
  }

  if (now - lastTopBarMs >= TOPBAR_INTERVAL_MS) {
    lastTopBarMs = now;
    updateTopBar();
  }
}


void changePage(uint8_t p) {
  page      = p;
  pageDirty = true;
  Serial.printf("[page] %s\n", PAGE_TITLES[p]);
}


// ============================================================
// DEMO: ECU olmadan masada arayuzu gormek icin sahte paket.
// Gercek paketle ayni yoldan (byte -> tablo -> sayfa) gecer.
// ============================================================

void setBe16(uint8_t offset, uint16_t value) {
  frame[offset]     = value >> 8;
  frame[offset + 1] = value & 0xFF;
}


void updateDemoFrame() {

  float t = millis() / 1000.0f;

  // rolanti -> gaz -> birak, ~7 sn'lik dongu
  float gas = 0.5f - 0.5f * cosf(t * 0.9f);
  gas = gas * gas;

  int   rpm    = 850 + (int)(5600 * gas);
  float lambda = 1.00f - 0.18f * gas + 0.015f * sinf(t * 6.0f);
  float target = 1.00f - 0.16f * gas;
  float pwMs   = 2.2f + 9.0f * gas;

  memset(frame, 0, FRAME_SIZE);

  frame[2]  = (1 << 0) | (1 << 6) | (gas < 0.05f ? (1 << 7) : 0);   // calisiyor, WBO2, rolanti
  setBe16(4, (uint16_t)((32.0f + 180.0f * gas) * 4));                  // MAP kPa * 4
  frame[6]  = 36 + 100;                                                // MAT
  frame[7]  = 89 + 100;                                                // CLT
  frame[8]  = TPS_CLOSED + (uint8_t)((TPS_OPEN - TPS_CLOSED) * gas);
  frame[9]  = (uint8_t)(13.9f * 255 / 30);
  frame[10] = (uint8_t)(lambda * 470 - 306);                           // WBO2 egrisinin <= 211 kismi
  frame[11] = 100;                                                     // EGO duzeltme
  frame[13] = 5;                                                       // isinma %100
  setBe16(14, rpm);
  setBe16(16, (uint16_t)(pwMs / 0.004f));
  frame[18] = 128;                                                     // baro %100
  frame[19] = 101;                                                     // gamma
  frame[20] = 60 + (uint8_t)(35 * gas);                                // VE
  frame[21] = 50;                                                      // dwell 3.2 ms
  frame[22] = (uint8_t)((12.0f + 16.0f * (1.0f - gas)) * 2 + 128);     // avans
  frame[23] = 90;                                                      // rolanti valfi
  frame[40] = (uint8_t)(256.0f / target - 200.0f);                     // lambda hedef
  frame[47] = gas < 0.6f ? (1 << 2) : 0;                               // kapali cevrim

  lastGoodFrameMs = millis();
}


void toggleDemo() {

  // Gercek ECU varken demoya gecilmez
  if (core8Found) return;

  demoMode = !demoMode;

  if (!demoMode) {
    lastGoodFrameMs = 0;
  }

  pageDirty = true;
  Serial.printf("[demo] %s\n", demoMode ? "acik" : "kapali");
}


// ============================================================
// EKRAN ISIGI: TFT LED -> GPIO47 (tft_setup.h'da TFT_BL), PWM
//
// Ust bara her dokunus bir sonraki seviyeye gecer; secim NVS'de
// saklanir, kontak acilinca ayni parlaklikla baslar.
// ============================================================

static const uint8_t  BL_LEVELS[]    = { 255, 140, 60, 20 };   // ~%100, %55, %24, %8
static const uint8_t  BL_LEVEL_COUNT = sizeof(BL_LEVELS);
static const uint32_t BL_PWM_HZ      = 5000;

uint8_t     blLevel = 0;
Preferences uiPrefs;


void backlightApply() {
  ledcWrite(TFT_BL, BL_LEVELS[blLevel]);
}


void backlightBegin() {

  uiPrefs.begin("sierraui", false);

  blLevel = uiPrefs.getUChar("bl", 0);
  if (blLevel >= BL_LEVEL_COUNT) blLevel = 0;

  // tft.init() pini tam acik birakti; buradan sonra PWM
  ledcAttach(TFT_BL, BL_PWM_HZ, 8);
  backlightApply();
}


void backlightNext() {

  blLevel = (blLevel + 1) % BL_LEVEL_COUNT;
  backlightApply();

  uiPrefs.putUChar("bl", blLevel);
  Serial.printf("[isik] seviye %u (%u/255)\n", blLevel, BL_LEVELS[blLevel]);
}


// ============================================================
// DOKUNMATIK
// ============================================================

UiState uiState = UI_BOOT;   // handleTouch da okuyor

bool          touchReady    = false;
bool          touchHeld     = false;
bool          touchLongDone = false;
unsigned long touchDownMs   = 0;
unsigned long lastTouchMs   = 0;
int16_t       touchX        = 0;
int16_t       touchY        = 0;


int16_t screenX(int raw) {
  int x = map(raw, TS_XMIN, TS_XMAX, 0, SCR_W);
  return (int16_t)constrain(SCR_W - x, 0, SCR_W - 1);
}


// car_gauge_demo'daki ayni donusum: rot=3, iki eksen de ters
int16_t screenY(int raw) {
  int y = map(raw, TS_YMIN, TS_YMAX, 0, SCR_H);
  return (int16_t)constrain(SCR_H - y, 0, SCR_H - 1);
}


void handleTouch(unsigned long now) {

  if (!touchReady) return;

  if (ts.touched()) {

    TS_Point p = ts.getPoint();

    if (p.z < TS_ZMIN) return;

    int16_t tx = screenX(p.x);
    int16_t ty = screenY(p.y);

    if (!touchHeld) {

      if (now - lastTouchMs >= DEBOUNCE_MS) {
        touchHeld     = true;
        touchLongDone = false;
        touchDownMs   = now;
        touchX        = tx;
        touchY        = ty;

        // Ayarlarda +/- basilir basilmaz calisir (basili tutunca tekrar)
        if (uiState == UI_SETTINGS) settingsTouchDown(touchX, touchY, now);
      }
    }
    else if (uiState == UI_SETTINGS) {
      settingsTouchHold(touchX, touchY, now - touchDownMs, now);
    }
    else if (!touchLongDone && now - touchDownMs >= LONGPRESS_MS) {

      // Ust bara uzun basis: AYARLAR (her ekranda)
      if (touchY < TOPBAR_TOUCH_H) {
        touchLongDone = true;
        settingsOpen();
      }
      else if (touchX >= 100 && touchX <= 220) {

        touchLongDone = true;

        // YAKIT sayfasinda uzun basis: depo dolunca yakit sayacini sifirlar
        if (uiState == UI_DASH && page == 2) resetFuelTrip();
        else                                 toggleDemo();
      }
    }
  }
  else if (touchHeld) {

    touchHeld   = false;
    lastTouchMs = now;

    // Ayarlari acan uzun basisin birakilmasi ayarlarda bir dugmeye basmasin
    if (uiState == UI_SETTINGS) {
      if (!touchLongDone) settingsTouchUp(touchX, touchY, now);
      return;
    }

    // Kisa dokunus: ust bar -> alarmi sustur ya da ekran isigi, sol/sag -> sayfa
    if (!touchLongDone) {
      if (touchY < TOPBAR_TOUCH_H) {
        if (!(uiState == UI_DASH && alarmAcknowledge())) backlightNext();
      }
      else if (touchX < 100) changePage((page + PAGE_COUNT - 1) % PAGE_COUNT);
      else if (touchX > 220) changePage((page + 1) % PAGE_COUNT);
    }
  }
}


// ============================================================
// EKRAN DURUMU
//
// USB olaylari baska gorevden geldigi icin geri cagirmalar ekrana
// dokunmaz, sadece bayrak degistirir; ekrani yalniz loop() cizer.
// ============================================================

UiState wantedUiState() {

  // Ayarlar acikken baglanti durumu ekrani degistirmez
  if (settingsIsOpen()) return UI_SETTINGS;

  if (demoMode) return UI_DASH;

  if (!core8Found || !serialReady) return UI_WAITING;

  if (lastGoodFrameMs == 0) {
    return hadData ? UI_NODATA : UI_CONNECTED;
  }

  return UI_DASH;
}


void enterUiState(UiState next) {

  // Gosterge ya da ayar ekranindan cikiliyorsa ekran bastan cizilir
  bool full = (uiState == UI_DASH || uiState == UI_SETTINGS);

  uiState = next;

  switch (next) {

    case UI_WAITING:
      setStatusLed(LED_OFFLINE);
      drawStatusScreen(full, "CORE-8 BEKLENIYOR", "USB OFFLINE", C_DANGER, C_TEXT);
      break;

    case UI_CONNECTED:
      setStatusLed(LED_WAITING);
      drawStatusScreen(full, "CORE-8 BULUNDU", "VERI BEKLENIYOR", C_ACCENT2, C_TEXT);
      break;

    case UI_NODATA:
      setStatusLed(LED_NODATA);
      drawStatusScreen(full, "ECU CEVAP VERMIYOR", "USB BAGLI - VERI YOK", C_WARN, C_BG);
      break;

    case UI_DASH:
      pageDirty = true;
      break;

    case UI_SETTINGS:
      settingsEnter();
      break;

    default:
      break;
  }
}


// ============================================================
// USB EVENTS (SparkEcu, EspUsbHost gorevinden cagirir)
//
// Ekrana dokunmaz, sadece bayrak degistirir; ekrani loop() cizer.
// ============================================================

void onEcuConnected() {
  hadData = false;
}


// ============================================================
// SETUP
// ============================================================

void setup() {

  Serial.begin(115200);
  delay(300);


  // TFT: pinler tft_setup.h'dan, SPI'yi kendisi baslatiyor
  tft.init();
  tft.setRotation(3);
  tft.fillScreen(C_BG);

  // Ekran isigi: GPIO47 PWM, son secilen seviye
  backlightBegin();

  // Alarm ayarlari (NVS, ayni 'sierraui' alani)
  alarmsBegin();

  // Dokunmatik ekranla ayni SPI nesnesini kullansin
  touchReady = ts.begin(tft.getSPIinstance());
  ts.setRotation(3);


  // Kalici sprite'lar: acilis sahnesi ve degerler
  scene.setColorDepth(16);
  sceneReady = scene.createSprite(SCENE_W, SCENE_H) != nullptr;

  valSpr.setColorDepth(16);
  valSprReady = valSpr.createSprite(VAL_SPR_W, VAL_SPR_H) != nullptr;

  Serial.printf(
    "[heap] free=%u maxAlloc=%u sahne=%s deger=%s\n",
    ESP.getFreeHeap(),
    ESP.getMaxAllocHeap(),
    sceneReady ? "OK" : "FAIL",
    valSprReady ? "OK" : "FAIL"
  );


  // RGB
  setStatusLed(LED_BOOT);


  // GPS: UART1; NAV-PVT gelmezse gpsPoll ayari tekrarlar
  gpsBegin(18, 17);

  showBootScreen();


  // USB FTDI
  if (!ecuBegin(onEcuConnected, nullptr)) {

    drawStatusScreen(false, "USB HOST HATASI", "YENIDEN BASLAT", C_DANGER, C_TEXT);

    return;
  }


  usbHostOk = true;
}


// ============================================================
// LOOP
// ============================================================

void loop() {

  // USB host acilamadiysa hata ekrani ekranda kalir
  if (!usbHostOk) {
    delay(10);
    return;
  }

  unsigned long now = millis();


  if (core8Found && serialReady) {

    // Gercek ECU gelince demo biter
    if (demoMode) {
      demoMode = false;
      pageDirty = true;
    }


    // ECU REQUEST (seri teshis de burada)
    if (ecuPoll()) {
      hadData = true;
    }

    // DATA TIMEOUT: ekran durumu lastGoodFrameMs'den okunuyor
    ecuDataLost();
  }
  else if (demoMode && now - lastDemoMs >= REQUEST_INTERVAL_MS) {

    lastDemoMs = now;
    updateDemoFrame();
  }


  // GPS: hiz, yol, saat
  gpsPoll();

  // Alarmlar hangi ekran acik olursa olsun degerlendirilir
  alarmsUpdate(now);

  handleTouch(now);


  UiState wanted = wantedUiState();

  if (wanted != uiState) {
    enterUiState(wanted);
  }

  if (uiState == UI_DASH) {
    updateDashboard(millis());
  }
  else if (uiState == UI_SETTINGS) {
    settingsUpdate(millis());
  }


  delay(1);
}
