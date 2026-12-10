// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * ════════════════════════════════════════════════════════════════
 *  SIERRA TRIP COMPUTER  ·  v5.1 "Crystal"
 *  ESP32-WROOM  ·  ILI9341 320×240 (rot=3)  ·  XPT2046
 *
 *  v5.1 değişiklikleri:
 *   · Arc'lar artık SPRITE'a çizilip tek push ile basılıyor.
 *     Önceden track + dolgu doğrudan ekrana gidiyordu; arada
 *     gösterge bir an tamamen gri kalıp pırıltı yapıyordu.
 *   · Sprite yeniden kullanılıyor (boyut değişince yaratılır) —
 *     her frame malloc/free heap'i parçalıyordu.
 *   · Halka içi C_BG şeffaf push → ortadaki değer yazısı ve
 *     "SENSOR YOK" rozeti arc çiziminden etkilenmiyor.
 *   · Sensör durumu değişince sayfa tam yeniden çiziliyor →
 *     rozet kalıntısı ("NSOR YOK") sorunu bitti.
 *   · Arc açı konvansiyonu kaynaktan doğrulandı: 0°=alt, 180°=üst,
 *     artan açı saat yönü → 60°..300° sweep doğru.
 *   · Seri teşhis logu (115200): [boot] reset sebebi, [heap],
 *     [sprite] tahsis, [page], [sensor] durum değişimi + ham ADC.
 *
 *  v5.0 temeli:
 *   · TFT_eSPI + drawSmoothArc (sub-pixel AA) — "kare kare" bitti
 *   · Sprite tabanlı değer yazımı
 *
 *  ÖNEMLİ — TFT_eSPI kurulumu:
 *   Bu sketch'in yanındaki User_Setup.h dosyasını
 *   ~/Documents/Arduino/libraries/TFT_eSPI/ klasörüne kopyala
 *   (mevcut dosyanın üstüne yazarak). Detay: User_Setup.h içinde.
 *
 *  Sensör bağlantıları:
 *   GPIO34 → Su sıcaklığı (NTC 10K + 10K pull-up)
 *   GPIO35 → Yağ sıcaklığı (NTC 10K + 10K pull-up)
 *   GPIO32 → Yağ basıncı  (0–3.3V → 0–6 bar)
 *   GPIO26 → RPM darbesi  (ateşleme bobini)
 *   GPIO36 → Akü voltajı  (R1=100K + R2=10K bölücü)
 *   GPIO16/17 → GPS UART2 (9600 baud NMEA)
 *
 *  Demo modu  : Ekran ortasına 800ms uzun basış
 *  Sayfa geçiş: Sol < 100px ← | > 220px →
 *  Trip reset : YAKIT sayfasında RESET butonu
 * ════════════════════════════════════════════════════════════════
 */

#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <math.h>
#include <esp_system.h>   // esp_reset_reason()

// FreeFont'lar TFT_eSPI tarafından LOAD_GFXFF (User_Setup.h) ile
// otomatik dahil ediliyor — ek include yapmamak gerek (çift tanım hatası).
#define FONT_LBL   (&FreeSans9pt7b)
#define FONT_LBLB  (&FreeSansBold9pt7b)
#define FONT_MED   (&FreeSansBold12pt7b)
#define FONT_BIG   (&FreeSansBold18pt7b)

// ══════════════════════════════════════════════════════════════
//  TFT/Touch pinleri NOT — TFT pinleri User_Setup.h'da tanımlı.
//  Burada sadece dokunmatik CS'i referans amaçlı tutuyoruz.
// ══════════════════════════════════════════════════════════════
#define TOUCH_CS_PIN 21

// ══════════════════════════════════════════════════════════════
//  SENSÖR PİNLERİ
// ══════════════════════════════════════════════════════════════
#define PIN_TEMP1    34
#define PIN_TEMP2    35
#define PIN_PRESS1   32
#define PIN_RPM      26
#define PIN_VBAT     36

// ══════════════════════════════════════════════════════════════
//  GPS (UART2)
// ══════════════════════════════════════════════════════════════
#define GPS_RX    16
#define GPS_TX    17
#define GPS_BAUD  9600

#define RPM_PPR     2.0f
#define NTC_R_PU    10000.0f
#define NTC_R0      10000.0f
#define NTC_T0      25.0f
#define NTC_B       3950.0f
#define VBAT_RATIO  11.0f

#define ADC_MIN       50
#define ADC_MAX     4045
#define GPS_TIMEOUT 5000
#define RPM_TIMEOUT 3000

// ══════════════════════════════════════════════════════════════
//  EKRAN DÜZENİ
// ══════════════════════════════════════════════════════════════
#define SCR_W   320
#define SCR_H   240
#define TB_H     24
#define BB_H     22
#define BB_Y    (SCR_H - BB_H)
#define CY0     TB_H
#define CH      (BB_Y - CY0)

// ══════════════════════════════════════════════════════════════
//  DOKUNMATIK KALİBRASYON
// ══════════════════════════════════════════════════════════════
#define TS_XMIN   200
#define TS_XMAX  3800
#define TS_YMIN   200
#define TS_YMAX  3800
#define TS_ZMIN   400

// ══════════════════════════════════════════════════════════════
//  ZAMANLAMA
// ══════════════════════════════════════════════════════════════
#define DEBOUNCE_MS   200
#define LONGPRESS_MS  800
#define SIM_MS         55
#define REDRAW_MS      60
#define SENSOR_MS     100

// ══════════════════════════════════════════════════════════════
//  TRIP RESET BUTON ALANI
// ══════════════════════════════════════════════════════════════
#define RST_X1   228
#define RST_X2   308
#define RST_Y1   178
#define RST_Y2   212

// ══════════════════════════════════════════════════════════════
//  RENK PALETİ — "Midnight"  (RGB565)
// ══════════════════════════════════════════════════════════════
#define C_BG        0x0000
#define C_SURFACE   0x10A2
#define C_SURFACE2  0x1925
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

// ══════════════════════════════════════════════════════════════
//  ARC AÇI SİSTEMİ — TFT_eSPI konvansiyonu
//  TFT_eSPI: 0° = saat 6 (BOTTOM), derece saat yönüne (CW)
//  Konvansiyon: 0=6, 90=9, 180=12 (top), 270=3, 360=6
//  Göstergemiz: lower-left (60°) → top (180°) → lower-right (300°)
//  → 240° toplam sweep, üstten geçiyor.
// ══════════════════════════════════════════════════════════════
#define ARC_START_DEG  60
#define ARC_SWEEP_DEG  240

// ══════════════════════════════════════════════════════════════
//  GÖSTERGE ID — delta çizim için
// ══════════════════════════════════════════════════════════════
#define GID_RPM    0
#define GID_COOL   1
#define GID_OILTMP 2
#define GID_COOL2  3
#define NUM_GIDS   4

// ══════════════════════════════════════════════════════════════
//  VERİ YAPILARI
// ══════════════════════════════════════════════════════════════
struct Car {
  float rpm;
  float coolant;
  float oilTemp;
  float oilPres;
  float speed;
  float vbat;
  float tripKm;
  float fuelInst;
  float fuelAvg;
};

struct SensorOK {
  bool coolant;
  bool oilTemp;
  bool oilPres;
  bool rpm;
  bool gps;
  bool vbat;
};

struct ArcState { float norm; bool warned; uint16_t col; };
struct BarState { float norm; uint16_t col; };

// ══════════════════════════════════════════════════════════════
//  GLOBAL NESNELER
// ══════════════════════════════════════════════════════════════
TFT_eSPI            tft = TFT_eSPI();
XPT2046_Touchscreen ts(TOUCH_CS_PIN);
HardwareSerial      gpsSerial(2);

Car      car      = {800, 82, 90, 3.0f, 0, 12.6f, 0, 9.0f, 9.2f};
SensorOK sOK      = {false, false, false, false, false, false};

int      pg        = 0;
bool     pgInit    = true;
bool     demoMode  = true;

uint32_t tTouch    = 0;
uint32_t tTouchDn  = 0;
bool     touchHeld = false;
uint32_t tSim      = 0;
uint32_t tDraw     = 0;
uint32_t tSensor   = 0;

ArcState as[NUM_GIDS];
BarState bsOilP = {-1, 0};
BarState bsInst = {-1, 0};
BarState bsCool = {-1, 0};
BarState bsBatt = {-1, 0};

// Son render edilen sensor state'i — değişiminde sayfa tam yeniden çizilir
// (sensorWarn rozet kalıntıları → değer geçişinde temizleniyor)
SensorOK lastRenderSOK = {false, false, false, false, false, false};

volatile uint32_t rpmCount     = 0;
volatile uint32_t rpmLastPulse = 0;
uint32_t          rpmPrevCount = 0;
uint32_t          rpmPrevTime  = 0;

char     gpsBuf[100];
int      gpsBufPos   = 0;
float    gpsSpeedKmh = 0;
uint32_t gpsLastOK   = 0;

float totalSec = 0;
float tgtSpd   = 80;

// ══════════════════════════════════════════════════════════════
//  FORWARD DECLARATIONS
// ══════════════════════════════════════════════════════════════
void splashScreen();
void drawTB(int p);
void drawBB(int p);
void clearContent();
void drawPage();
void motorStatic();    void motorDynamic();
void thermalStatic();  void thermalDynamic();
void fuelStatic();     void fuelDynamic();

void sensorWarn(int16_t cx, int16_t cy, int16_t w);
void card(int16_t x, int16_t y, int16_t w, int16_t h);
void pill(int16_t cx, int16_t cy, const char* txt, uint16_t fg, uint16_t bg);
void statusDot(int16_t x, int16_t y, uint16_t col);
void drawDegUnit(int16_t x, int16_t y, char unit, uint16_t col);

void arcDelta(int id, int16_t cx, int16_t cy,
              int rO, int th, float norm,
              uint16_t cFill, uint16_t cWarn, float warnAt);
void barDelta(BarState& bs, int16_t x, int16_t y, int16_t w, int16_t h,
              float norm, uint16_t cOn, uint16_t cOff);

void ni(int16_t cx, int16_t y, int width, int val, uint8_t sz, uint16_t col, uint16_t bg = C_BG);
void nf(int16_t cx, int16_t y, int width, int dec, float val, uint8_t sz, uint16_t col, uint16_t bg = C_BG);
void lbl(int16_t cx, int16_t y, const char* txt, uint8_t sz, uint16_t col);
void lblL(int16_t x, int16_t y, const char* txt, uint8_t sz, uint16_t col);
void valuePlaceholder(int16_t cx, int16_t y, int width, const char* txt, uint8_t sz, uint16_t col, uint16_t bg);

void changePage(int p);
void handleTouch(int16_t tx, int16_t ty);
void readSensors();
void updateSim();
int16_t screenX(int r);
int16_t screenY(int r);

// ══════════════════════════════════════════════════════════════
//  RPM KESMESİ
// ══════════════════════════════════════════════════════════════
void IRAM_ATTR rpmISR() {
  rpmCount++;
  rpmLastPulse = millis();
}

// ══════════════════════════════════════════════════════════════
//  GPS NMEA PARSER
// ══════════════════════════════════════════════════════════════
bool parseNMEA(const char* line) {
  if (strncmp(line, "$GPRMC", 6) != 0 && strncmp(line, "$GNRMC", 6) != 0) return false;
  const char* p = line;
  for (int f = 0; f < 2; f++) { p = strchr(p, ','); if (!p) return false; p++; }
  if (*p != 'A') return false;
  for (int f = 0; f < 5; f++) { p = strchr(p, ','); if (!p) return false; p++; }
  gpsSpeedKmh = atof(p) * 1.852f;
  gpsLastOK   = millis();
  return true;
}

void processGPS() {
  while (gpsSerial.available()) {
    char c = gpsSerial.read();
    if (c == '\n' || c == '\r') {
      gpsBuf[gpsBufPos] = '\0';
      parseNMEA(gpsBuf);
      gpsBufPos = 0;
    } else if (gpsBufPos < 98) {
      gpsBuf[gpsBufPos++] = c;
    }
  }
}

// ══════════════════════════════════════════════════════════════
//  NTC → SICAKLIK
// ══════════════════════════════════════════════════════════════
float ntcToTemp(int adc) {
  if (adc < ADC_MIN || adc > ADC_MAX) return NAN;
  float rNtc = NTC_R_PU * (float)adc / (4095.0f - (float)adc);
  float inv  = (1.0f / (NTC_T0 + 273.15f)) + logf(rNtc / NTC_R0) / NTC_B;
  return (1.0f / inv) - 273.15f;
}

// ══════════════════════════════════════════════════════════════
//  SENSÖR OKUMA
// ══════════════════════════════════════════════════════════════
void readSensors() {
  uint32_t now = millis();

  int   a1 = analogRead(PIN_TEMP1);
  float t1 = ntcToTemp(a1);
  sOK.coolant = !isnan(t1);
  if (sOK.coolant) car.coolant = t1;

  int   a2 = analogRead(PIN_TEMP2);
  float t2 = ntcToTemp(a2);
  sOK.oilTemp = !isnan(t2);
  if (sOK.oilTemp) car.oilTemp = t2;

  int ap = analogRead(PIN_PRESS1);
  sOK.oilPres = (ap >= ADC_MIN && ap <= ADC_MAX);
  if (sOK.oilPres) car.oilPres = constrain((float)ap / 4095.0f * 6.0f, 0.0f, 6.0f);

  uint32_t elapsed = now - rpmPrevTime;
  if (elapsed >= 200) {
    uint32_t cnt = rpmCount - rpmPrevCount;
    rpmPrevCount = rpmCount;
    rpmPrevTime  = now;
    sOK.rpm = (now - rpmLastPulse < RPM_TIMEOUT);
    if (sOK.rpm && cnt > 0)
      car.rpm = constrain((float)cnt * (60000.0f / elapsed) / RPM_PPR, 0.0f, 8000.0f);
    else if (!sOK.rpm)
      car.rpm = 0;
  }

  sOK.gps = (now - gpsLastOK < GPS_TIMEOUT);
  if (sOK.gps) car.speed = gpsSpeedKmh;

  int av = analogRead(PIN_VBAT);
  sOK.vbat = (av >= ADC_MIN && av <= 3900);
  if (sOK.vbat) car.vbat = ((float)av / 4095.0f) * 3.3f * VBAT_RATIO;

  if (sOK.rpm && sOK.gps && car.speed > 2.0f) {
    car.fuelInst = constrain((car.rpm * 0.0018f) / car.speed * 100.0f, 0.5f, 29.9f);
    car.fuelAvg += (car.fuelInst - car.fuelAvg) * 0.003f;
  }

  if (sOK.gps) car.tripKm += car.speed * (SENSOR_MS / 3600000.0f);

  static uint32_t tRawLog = 0;
  if (now - tRawLog >= 2000) {
    tRawLog = now;
    Serial.printf("[sensor] adc t1=%d t2=%d pres=%d vbat=%d (%lumV) rpm=%.0f gps=%d spd=%.1f\n",
                  a1, a2, ap, av, (unsigned long)analogReadMilliVolts(PIN_VBAT),
                  car.rpm, (int)sOK.gps, car.speed);
  }
}

// ══════════════════════════════════════════════════════════════
//  SİMÜLASYON
// ══════════════════════════════════════════════════════════════
void updateSim() {
  float dt = SIM_MS / 1000.0f;
  totalSec += dt;

  if (random(100) < 3) tgtSpd = random(10, 170);
  car.speed   += (tgtSpd - car.speed) * 0.04f;
  car.speed    = constrain(car.speed, 0, 220);

  float rTgt  = car.speed * 27.0f + 750 + sinf(totalSec * 0.9f) * 160;
  car.rpm    += (rTgt - car.rpm) * 0.07f;
  car.rpm     = constrain(car.rpm, 650, 7800);

  float cTgt  = 88 + sinf(totalSec * 0.11f) * 8;
  car.coolant += (cTgt - car.coolant) * 0.012f;

  float oTgt  = 78 + car.rpm * 0.006f + sinf(totalSec * 0.2f) * 8;
  car.oilTemp += (oTgt - car.oilTemp) * 0.02f;
  car.oilTemp  = constrain(car.oilTemp, 60, 148);

  car.oilPres = 1.3f + (car.rpm / 8000.0f) * 3.8f + sinf(totalSec * 1.2f) * 0.3f;
  car.oilPres = constrain(car.oilPres, 0.3f, 6.0f);

  car.vbat    = 12.6f + sinf(totalSec * 0.07f) * 0.6f;

  float spd   = max(car.speed, 1.0f);
  car.fuelInst = constrain((car.rpm * 0.0018f) / spd * 100.0f, 0.5f, 29.9f);
  car.fuelAvg += (car.fuelInst - car.fuelAvg) * 0.003f;

  car.tripKm  += car.speed * dt / 3600.0f;

  sOK = {true, true, true, true, true, true};
}

// ══════════════════════════════════════════════════════════════
//  SERİ TEŞHİS LOGU (115200) — /yukle skill'i bu satırları özetler
//  [boot] reset sebebi: BROWNOUT = besleme düştü (araçta marş anı)
//  [heap] maxAlloc = tek seferde ayrılabilecek en büyük blok;
//         motor sayfasının arc sprite'ı ~54 KB ister
// ══════════════════════════════════════════════════════════════
static const char* resetReasonStr() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "POWERON";
    case ESP_RST_BROWNOUT:  return "BROWNOUT";
    case ESP_RST_PANIC:     return "PANIC";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:       return "WDT";
    case ESP_RST_SW:        return "SW";
    case ESP_RST_EXT:       return "EXT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    default:                return "DIGER";
  }
}

static void logHeap(const char* where) {
  Serial.printf("[heap] %s free=%lu minFree=%lu maxAlloc=%lu\n", where,
                (unsigned long)ESP.getFreeHeap(),
                (unsigned long)ESP.getMinFreeHeap(),
                (unsigned long)ESP.getMaxAllocHeap());
}

// ══════════════════════════════════════════════════════════════
//  SETUP
// ══════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  Serial.printf("\n[boot] Sierra v5.1 reset=%s\n", resetReasonStr());
  randomSeed(analogRead(0));

  pinMode(PIN_TEMP1,  INPUT);
  pinMode(PIN_TEMP2,  INPUT);
  pinMode(PIN_PRESS1, INPUT);
  pinMode(PIN_VBAT,   INPUT);

  pinMode(PIN_RPM, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_RPM), rpmISR, FALLING);
  rpmPrevTime = millis();

  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX, GPS_TX);

  // TFT_eSPI: pinleri User_Setup.h'dan okuyor; SPI.begin()'i kendi yapıyor.
  tft.init();
  tft.setRotation(3);
  tft.fillScreen(C_BG);

  // XPT2046_Touchscreen global SPI nesnesini kullanıyor —
  // VSPI pinleriyle (TFT ile aynı bus) explicit init.
  SPI.begin(18, 19, 23);
  ts.begin();
  ts.setRotation(3);

  for (int i = 0; i < NUM_GIDS; i++) {
    as[i] = {-1.0f, false, 0};
  }

  logHeap("setup");
  splashScreen();
}

// ══════════════════════════════════════════════════════════════
//  LOOP
// ══════════════════════════════════════════════════════════════
void loop() {
  uint32_t now = millis();

  processGPS();

  if (ts.touched()) {
    TS_Point p = ts.getPoint();
    if (p.z >= TS_ZMIN) {
      int16_t tx = screenX(p.x);
      int16_t ty = screenY(p.y);
      if (!touchHeld) {
        if (now - tTouch >= DEBOUNCE_MS) {
          tTouch    = now;
          tTouchDn  = now;
          touchHeld = true;
        }
      } else {
        if (!pgInit && tx >= 100 && tx <= 220 &&
            !(pg == 2 && ty >= RST_Y1 && ty <= RST_Y2) &&
            (now - tTouchDn >= LONGPRESS_MS)) {
          demoMode = !demoMode;
          if (!demoMode) sOK = {false, false, false, false, false, false};
          touchHeld = false;
          changePage(pg);
        }
      }
    }
  } else {
    if (touchHeld) {
      uint32_t held = millis() - tTouchDn;
      if (held < LONGPRESS_MS) {
        TS_Point p = ts.getPoint();
        handleTouch(screenX(p.x), screenY(p.y));
      }
      touchHeld = false;
    }
  }

  if (pgInit) {
    clearContent();
    drawTB(pg);
    drawBB(pg);
    drawPage();
    pgInit = false;
    tDraw  = now;
    lastRenderSOK = sOK;
    return;
  }

  if (demoMode) {
    if (now - tSim >= SIM_MS) { tSim = now; updateSim(); }
  } else {
    if (now - tSensor >= SENSOR_MS) { tSensor = now; readSensors(); }
  }

  // Sensor durumu değişti mi? Evetse sayfayı tam yeniden çiz
  // (eski sensorWarn rozeti / placeholder kalıntılarını temizler)
  if (memcmp(&lastRenderSOK, &sOK, sizeof(SensorOK)) != 0) {
    Serial.printf("[sensor] durum degisti cool=%d oil=%d pres=%d rpm=%d gps=%d vbat=%d\n",
                  sOK.coolant, sOK.oilTemp, sOK.oilPres, sOK.rpm, sOK.gps, sOK.vbat);
    pgInit = true;
    return;
  }

  if (now - tDraw >= REDRAW_MS) {
    tDraw = now;
    if      (pg == 0) motorDynamic();
    else if (pg == 1) thermalDynamic();
    else              fuelDynamic();
  }
}

// ══════════════════════════════════════════════════════════════
//  AÇILIŞ EKRANI
// ══════════════════════════════════════════════════════════════
void splashScreen() {
  tft.fillScreen(C_BG);

  tft.setFreeFont(FONT_BIG);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(C_TEXT);
  tft.drawString("SIERRA", SCR_W / 2, 80);

  tft.drawFastHLine(120, 110, 80, C_ACCENT);
  tft.drawFastHLine(120, 111, 80, C_ACCENT2);

  tft.setFreeFont(FONT_LBL);
  tft.setTextColor(C_DIM);
  tft.drawString("TRIP COMPUTER  v5.0", SCR_W / 2, 128);

  pill(160, 162, "DEMO MODU", C_ACCENT, C_SURFACE);

  tft.setFreeFont(FONT_LBL);
  tft.setTextColor(C_MUTED);
  tft.drawString("Gercek mod icin ortaya uzun bas", SCR_W / 2, 196);
  tft.drawString("Trip reset: YAKIT sayfasi",      SCR_W / 2, 214);

  delay(2200);
  tft.fillScreen(C_BG);
}

// ══════════════════════════════════════════════════════════════
//  SAYFA YÖNETİMİ
// ══════════════════════════════════════════════════════════════
void changePage(int p) {
  Serial.printf("[page] %d demo=%d\n", p, (int)demoMode);
  pg     = p;
  pgInit = true;
  bsOilP = {-1, 0};
  bsInst = {-1, 0};
  bsCool = {-1, 0};
  bsBatt = {-1, 0};
  for (int i = 0; i < NUM_GIDS; i++) as[i] = {-1.0f, false, 0};
}

void handleTouch(int16_t tx, int16_t ty) {
  if (pg == 2 && tx >= RST_X1 && tx <= RST_X2 &&
                 ty >= RST_Y1 && ty <= RST_Y2) {
    car.tripKm  = 0;
    car.fuelAvg = car.fuelInst;
    tft.fillRoundRect(RST_X1, RST_Y1, RST_X2 - RST_X1, RST_Y2 - RST_Y1, 8, C_ACCENT);
    tft.setFreeFont(FONT_LBLB);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(C_BG);
    tft.drawString("RESET", (RST_X1 + RST_X2) / 2, (RST_Y1 + RST_Y2) / 2);
    delay(180);
    changePage(2);
    return;
  }
  if      (tx < 100)  changePage((pg + 2) % 3);
  else if (tx > 220)  changePage((pg + 1) % 3);
}

// ══════════════════════════════════════════════════════════════
//  ÜST BAR
// ══════════════════════════════════════════════════════════════
void drawTB(int p) {
  const char* titles[] = { "MOTOR", "TERMAL", "YAKIT" };

  tft.fillRect(0, 0, SCR_W, TB_H, C_SURFACE);
  tft.drawFastHLine(0, TB_H - 1, SCR_W, C_ACCENT);

  tft.setFreeFont(FONT_LBLB);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(C_TEXT);
  tft.drawString(titles[p], 10, TB_H / 2);

  if (demoMode) {
    int16_t bx = SCR_W - 56;
    tft.fillRoundRect(bx, 3, 50, 18, 4, C_ACCENT2);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(C_TEXT);
    tft.drawString("DEMO", bx + 25, 12);
  }
}

// ══════════════════════════════════════════════════════════════
//  ALT BAR
// ══════════════════════════════════════════════════════════════
void drawBB(int p) {
  tft.fillRect(0, BB_Y, SCR_W, BB_H, C_BG);
  tft.drawFastHLine(0, BB_Y, SCR_W, C_DIVIDER);

  const char* tabs[] = { "MOTOR", "TERMAL", "YAKIT" };
  int16_t bw = SCR_W / 3;

  tft.setFreeFont(FONT_LBL);
  tft.setTextDatum(MC_DATUM);

  for (int i = 0; i < 3; i++) {
    int16_t bx = i * bw;
    bool active = (i == p);
    tft.setTextColor(active ? C_TEXT : C_MUTED);
    tft.drawString(tabs[i], bx + bw / 2, BB_Y + BB_H / 2 - 1);
    if (active) {
      tft.drawFastHLine(bx + 24, BB_Y + BB_H - 3, bw - 48, C_ACCENT);
      tft.drawFastHLine(bx + 24, BB_Y + BB_H - 2, bw - 48, C_ACCENT);
    }
  }

  tft.setTextColor(C_MUTED);
  tft.drawString("<", 8, BB_Y + BB_H / 2 - 1);
  tft.drawString(">", SCR_W - 8, BB_Y + BB_H / 2 - 1);
}

void clearContent() { tft.fillRect(0, CY0, SCR_W, CH, C_BG); }

void drawPage() {
  if      (pg == 0) { motorStatic();   motorDynamic();   }
  else if (pg == 1) { thermalStatic(); thermalDynamic(); }
  else              { fuelStatic();    fuelDynamic();    }
}

// ══════════════════════════════════════════════════════════════
//  YARDIMCI UI
// ══════════════════════════════════════════════════════════════
void card(int16_t x, int16_t y, int16_t w, int16_t h) {
  tft.fillRoundRect(x, y, w, h, 6, C_SURFACE);
}

void pill(int16_t cx, int16_t cy, const char* txt, uint16_t fg, uint16_t bg) {
  tft.setFreeFont(FONT_LBLB);
  int16_t tw = tft.textWidth(txt);
  int16_t th = tft.fontHeight();
  int16_t pw = tw + 18;
  int16_t ph = th + 8;
  tft.fillRoundRect(cx - pw / 2, cy - ph / 2, pw, ph, ph / 2, bg);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(fg);
  tft.drawString(txt, cx, cy);
}

void statusDot(int16_t x, int16_t y, uint16_t col) {
  tft.fillCircle(x, y, 3, col);
}

void sensorWarn(int16_t cx, int16_t cy, int16_t w) {
  int16_t h = 20;
  tft.fillRoundRect(cx - w / 2, cy - h / 2, w, h, 4, 0x2000);
  tft.setFreeFont(FONT_LBLB);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(C_DANGER);
  tft.drawString("SENSOR YOK", cx, cy);
}

// Custom FreeFont'ta ° glyph yok — dairecik + harf elle çiziyoruz
void drawDegUnit(int16_t x, int16_t y, char unit, uint16_t col) {
  tft.drawCircle(x + 2, y + 3, 2, col);
  tft.setFreeFont(FONT_LBL);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(col);
  char s[2] = { unit, 0 };
  tft.drawString(s, x + 7, y - 2);
}

// ══════════════════════════════════════════════════════════════
//  SAYFA 1 · MOTOR
// ══════════════════════════════════════════════════════════════
#define M_RPM_CX  82
#define M_RPM_CY  115
#define M_RPM_RO  82
#define M_RPM_TH  18

#define M_CARD_X   172
#define M_CARD_W   140
#define M_CARD_H    52
#define M_CARD_Y0   30
#define M_CARD_Y1   90
#define M_CARD_Y2  150

void motorStatic() {
  lbl(M_RPM_CX, M_RPM_CY + M_RPM_RO - 2, "RPM", 1, C_DIM);

  card(M_CARD_X, M_CARD_Y0, M_CARD_W, M_CARD_H);
  card(M_CARD_X, M_CARD_Y1, M_CARD_W, M_CARD_H);
  card(M_CARD_X, M_CARD_Y2, M_CARD_W, M_CARD_H);

  lblL(M_CARD_X + 10, M_CARD_Y0 + 7,  "SU SICAKLIGI", 1, C_DIM);
  lblL(M_CARD_X + 10, M_CARD_Y1 + 7,  "YAG BASINCI",  1, C_DIM);
  lblL(M_CARD_X + 10, M_CARD_Y2 + 7,  "AKU VOLTAJI",  1, C_DIM);

  drawDegUnit(M_CARD_X + M_CARD_W - 18, M_CARD_Y0 + 22, 'C', C_MUTED);
  lblL(M_CARD_X + M_CARD_W - 22, M_CARD_Y1 + 22, "bar", 1, C_MUTED);
  lblL(M_CARD_X + M_CARD_W - 18, M_CARD_Y2 + 22, "V",   1, C_MUTED);
}

void motorDynamic() {
  // RPM arc + büyük değer
  float rNorm = car.rpm / 8000.0f;
  arcDelta(GID_RPM, M_RPM_CX, M_RPM_CY, M_RPM_RO, M_RPM_TH,
           sOK.rpm ? rNorm : 0.0f, C_ACCENT, C_DANGER, 0.75f);

  if (sOK.rpm) {
    ni(M_RPM_CX, M_RPM_CY - 22, 4, (int)car.rpm, 3, C_TEXT, C_BG);
    if (sOK.gps) {
      ni(M_RPM_CX, M_RPM_CY + 12, 3, (int)car.speed, 2, C_ACCENT, C_BG);
      lbl(M_RPM_CX, M_RPM_CY + 36, "km/h", 1, C_MUTED);
    } else {
      valuePlaceholder(M_RPM_CX, M_RPM_CY + 12, 3, "---", 2, C_MUTED, C_BG);
      lbl(M_RPM_CX, M_RPM_CY + 36, "km/h", 1, C_MUTED);
    }
  } else {
    sensorWarn(M_RPM_CX, M_RPM_CY, 86);
  }

  // Su sıcaklığı
  if (sOK.coolant) {
    float cNorm  = constrain((car.coolant - 60.0f) / 60.0f, 0.0f, 1.0f);
    uint16_t cCol = (cNorm > 0.80f) ? C_DANGER :
                    (cNorm > 0.60f) ? C_WARN   : C_ACCENT;
    ni(M_CARD_X + 10, M_CARD_Y0 + 22, 3, (int)car.coolant, 2, cCol, C_SURFACE);
    barDelta(bsCool, M_CARD_X + 10, M_CARD_Y0 + M_CARD_H - 10,
             M_CARD_W - 20, 4, cNorm, cCol, C_TRACK);
    statusDot(M_CARD_X + M_CARD_W - 10, M_CARD_Y0 + 10, cCol);
  } else {
    sensorWarn(M_CARD_X + M_CARD_W / 2, M_CARD_Y0 + M_CARD_H / 2, M_CARD_W - 16);
  }

  // Yağ basıncı
  if (sOK.oilPres) {
    float oNorm = car.oilPres / 6.0f;
    uint16_t oCol = (car.oilPres < 1.5f || car.oilPres > 5.5f) ? C_DANGER :
                    (car.oilPres < 2.0f) ? C_WARN : C_OK;
    nf(M_CARD_X + 10, M_CARD_Y1 + 22, 4, 1, car.oilPres, 2, oCol, C_SURFACE);
    barDelta(bsOilP, M_CARD_X + 10, M_CARD_Y1 + M_CARD_H - 10,
             M_CARD_W - 20, 4, oNorm, oCol, C_TRACK);
    statusDot(M_CARD_X + M_CARD_W - 10, M_CARD_Y1 + 10, oCol);
  } else {
    sensorWarn(M_CARD_X + M_CARD_W / 2, M_CARD_Y1 + M_CARD_H / 2, M_CARD_W - 16);
  }

  // Akü voltajı
  if (sOK.vbat) {
    uint16_t vCol = (car.vbat < 11.5f) ? C_DANGER :
                    (car.vbat < 12.2f) ? C_WARN   : C_OK;
    nf(M_CARD_X + 10, M_CARD_Y2 + 22, 4, 1, car.vbat, 2, vCol, C_SURFACE);
    float vNorm = constrain((car.vbat - 10.0f) / 5.0f, 0.0f, 1.0f);
    barDelta(bsBatt, M_CARD_X + 10, M_CARD_Y2 + M_CARD_H - 10,
             M_CARD_W - 20, 4, vNorm, vCol, C_TRACK);
    statusDot(M_CARD_X + M_CARD_W - 10, M_CARD_Y2 + 10, vCol);
  } else {
    sensorWarn(M_CARD_X + M_CARD_W / 2, M_CARD_Y2 + M_CARD_H / 2, M_CARD_W - 16);
  }
}

// ══════════════════════════════════════════════════════════════
//  SAYFA 2 · TERMAL
// ══════════════════════════════════════════════════════════════
#define T_OT_CX   80
#define T_OT_CY   110
#define T_OT_RO   58
#define T_OT_TH   14

#define T_CL_CX   240
#define T_CL_CY   110
#define T_CL_RO   58
#define T_CL_TH   14

void thermalStatic() {
  lbl(T_OT_CX, CY0 + 6, "YAG SICAKLIGI", 1, C_DIM);
  lbl(T_CL_CX, CY0 + 6, "SU SICAKLIGI",  1, C_DIM);

  card(40, 178, 240, 36);
  lblL(50, 186, "HIZ",  1, C_DIM);
  lblL(260, 199, "km/h", 1, C_MUTED);
}

void thermalDynamic() {
  // Yağ sıcaklığı
  float oNorm = sOK.oilTemp ? constrain((car.oilTemp - 60.0f) / 90.0f, 0.0f, 1.0f) : 0.0f;
  uint16_t otCol = (oNorm > 0.85f) ? C_DANGER :
                   (oNorm > 0.65f) ? C_WARN   : C_ACCENT;
  arcDelta(GID_OILTMP, T_OT_CX, T_OT_CY, T_OT_RO, T_OT_TH,
           oNorm, C_ACCENT, C_DANGER, 0.85f);
  if (sOK.oilTemp) {
    ni(T_OT_CX, T_OT_CY - 10, 3, (int)car.oilTemp, 3, otCol, C_BG);
    drawDegUnit(T_OT_CX - 8, T_OT_CY + 20, 'C', C_MUTED);
  } else {
    sensorWarn(T_OT_CX, T_OT_CY, 86);
  }

  // Su sıcaklığı
  float cNorm = sOK.coolant ? constrain((car.coolant - 60.0f) / 60.0f, 0.0f, 1.0f) : 0.0f;
  uint16_t cCol = (cNorm > 0.80f) ? C_DANGER :
                  (cNorm > 0.60f) ? C_WARN   : C_ACCENT;
  arcDelta(GID_COOL, T_CL_CX, T_CL_CY, T_CL_RO, T_CL_TH,
           cNorm, C_ACCENT, C_DANGER, 0.80f);
  if (sOK.coolant) {
    ni(T_CL_CX, T_CL_CY - 10, 3, (int)car.coolant, 3, cCol, C_BG);
    drawDegUnit(T_CL_CX - 8, T_CL_CY + 20, 'C', C_MUTED);
  } else {
    sensorWarn(T_CL_CX, T_CL_CY, 86);
  }

  // Hız
  if (sOK.gps) {
    ni(160, 190, 3, (int)car.speed, 3, C_TEXT, C_SURFACE);
  } else {
    valuePlaceholder(160, 190, 3, "---", 3, C_MUTED, C_SURFACE);
  }
}

// ══════════════════════════════════════════════════════════════
//  SAYFA 3 · YAKIT
// ══════════════════════════════════════════════════════════════
void fuelStatic() {
  card(8, 30, SCR_W - 16, 60);
  lblL(18, 37, "ANLIK TUKETIM", 1, C_DIM);
  lblL(SCR_W - 70, 37, "L/100 km", 1, C_MUTED);

  card(8,   100, 150, 66);
  card(162, 100, 150, 66);
  lblL(18,  107, "ORTALAMA", 1, C_DIM);
  lblL(18,  153, "L/100 km", 1, C_MUTED);
  lblL(172, 107, "HIZ",      1, C_DIM);
  lblL(172, 153, "km/h",     1, C_MUTED);

  card(8, 176, 214, 36);
  lblL(18, 179, "TRIP", 1, C_DIM);
  lblL(196, 196, "km",  1, C_MUTED);

  // Reset butonu çerçevesi
  tft.drawRoundRect(RST_X1, RST_Y1, RST_X2 - RST_X1, RST_Y2 - RST_Y1, 8, C_ACCENT);
  tft.setFreeFont(FONT_LBLB);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(C_ACCENT);
  tft.drawString("RESET", (RST_X1 + RST_X2) / 2, (RST_Y1 + RST_Y2) / 2);
}

void fuelDynamic() {
  // Anlık tüketim + bar
  float instNorm = car.fuelInst / 30.0f;
  uint16_t instCol = (car.fuelInst > 18) ? C_DANGER :
                     (car.fuelInst > 10) ? C_WARN   : C_OK;
  nf(80, 52, 4, 1, car.fuelInst, 3, instCol, C_SURFACE);
  barDelta(bsInst, 18, 86, SCR_W - 36, 4, instNorm, instCol, C_TRACK);

  // Ortalama
  nf(82, 122, 4, 1, car.fuelAvg, 3, C_TEXT, C_SURFACE);

  // Hız
  if (sOK.gps) {
    ni(237, 122, 3, (int)car.speed, 3, C_ACCENT, C_SURFACE);
  } else {
    valuePlaceholder(237, 122, 3, "---", 3, C_MUTED, C_SURFACE);
  }

  // Trip km
  nf(115, 190, 7, 1, car.tripKm, 2, C_ACCENT, C_SURFACE);
}

// ══════════════════════════════════════════════════════════════
//  ARC — SPRITE tabanlı anti-aliased gösterge
//
//  Açı konvansiyonu (TFT_eSPI.cpp kaynağından doğrulandı):
//    sx = -sin(a), sy = +cos(a)  →  0°=alt(6)  90°=sol(9)
//                                  180°=üst(12) 270°=sağ(3)
//    Artan açı = saat yönü. Gösterge: 60° (sol-alt) → 300° (sağ-alt),
//    üstten geçen 240° sweep = klasik araç göstergesi.
//
//  Neden sprite: track + dolgu doğrudan ekrana çizilirse arada
//  gösterge bir an tamamen gri kalıyor → göz bunu pırıltı olarak
//  görüyor. Off-screen çizip tek push ile basınca ara kare yok.
// ══════════════════════════════════════════════════════════════
static int normToAngle(float n) {
  int a = ARC_START_DEG + (int)(n * (float)ARC_SWEEP_DEG + 0.5f);
  while (a >= 360) a -= 360;
  while (a < 0)    a += 360;
  return a;
}

// Yeniden kullanılan arc sprite'ı. Her frame create/delete yapılsa
// heap parçalanır → araçta saatler sonra tahsis başarısız olur.
// Yalnız boyut değişince (sayfa geçişi) yeniden yaratılır.
TFT_eSprite arcSpr     = TFT_eSprite(&tft);
int         arcSprEdge = 0;   // 0 = henüz yaratılmadı

static bool ensureArcSprite(int edge) {
  if (arcSprEdge == edge) return true;
  if (arcSprEdge != 0) { arcSpr.deleteSprite(); arcSprEdge = 0; }
  arcSpr.setColorDepth(16);
  if (!arcSpr.createSprite(edge, edge)) {             // void*, NULL = başarısız
    static int failEdge = 0;                          // her frame loglamasın
    if (failEdge != edge) {
      failEdge = edge;
      Serial.printf("[sprite] arc %dx%d FAIL (gerekli %d B)\n", edge, edge, edge * edge * 2);
      logHeap("arc-fail");
    }
    return false;
  }
  arcSprEdge = edge;
  Serial.printf("[sprite] arc %dx%d OK (%d B)\n", edge, edge, edge * edge * 2);
  return true;
}

// Track + dolguyu hedefe çizer. TFT_eSprite : public TFT_eSPI olduğu ve
// drawSmoothArc içi drawPixel/setWindow/pushColor (hepsi virtual)
// kullandığı için aynı kod hem ekrana hem sprite'a çalışıyor.
static void arcPaint(TFT_eSPI& g, int16_t cx, int16_t cy, int rO, int rI,
                     float norm, bool warnedNow,
                     uint16_t cFill, uint16_t cWarn, float warnAt) {
  // Boş halka (track) — tam sweep
  g.drawSmoothArc(cx, cy, rO, rI, ARC_START_DEG, normToAngle(1.0f),
                  C_TRACK, C_BG, true);
  if (norm <= 0.005f) return;

  // Dolgu üstüne; AA kenarı C_TRACK'e karşı blend olur
  int aCur = normToAngle(norm);
  if (warnedNow) {
    int aWarn = normToAngle(warnAt);
    g.drawSmoothArc(cx, cy, rO, rI, ARC_START_DEG, aWarn, cFill, C_TRACK, true);
    g.drawSmoothArc(cx, cy, rO, rI, aWarn,         aCur,  cWarn, C_TRACK, true);
  } else {
    g.drawSmoothArc(cx, cy, rO, rI, ARC_START_DEG, aCur,  cFill, C_TRACK, true);
  }
}

void arcDelta(int id, int16_t cx, int16_t cy,
              int rO, int th, float norm,
              uint16_t cFill, uint16_t cWarn, float warnAt) {
  norm = constrain(norm, 0.0f, 1.0f);
  bool warnedNow = (warnAt > 0.0f && norm > warnAt);

  // Anlamlı değişim yoksa atla (CPU/SPI tasarrufu)
  if (as[id].norm >= 0.0f &&
      fabsf(norm - as[id].norm) < 0.005f &&
      warnedNow == as[id].warned) return;

  int rI   = rO - th;
  int edge = 2 * rO + 1;

  if (ensureArcSprite(edge)) {
    arcSpr.fillSprite(C_BG);
    arcPaint(arcSpr, rO, rO, rO, rI, norm, warnedNow, cFill, cWarn, warnAt);
    // C_BG şeffaf → halka içi hiç dokunulmaz, ortadaki değer yazısı korunur
    arcSpr.pushSprite(cx - rO, cy - rO, C_BG);
  } else {
    // RAM yetmedi → doğrudan ekrana (pırıltılı ama çalışır)
    arcPaint(tft, cx, cy, rO, rI, norm, warnedNow, cFill, cWarn, warnAt);
  }

  as[id].norm   = norm;
  as[id].warned = warnedNow;
  as[id].col    = cFill;
}

// ══════════════════════════════════════════════════════════════
//  BAR DELTA
// ══════════════════════════════════════════════════════════════
void barDelta(BarState& bs, int16_t x, int16_t y, int16_t w, int16_t h,
              float norm, uint16_t cOn, uint16_t cOff) {
  norm = constrain(norm, 0.0f, 1.0f);
  int16_t newFw = (int16_t)(norm * w);
  if (newFw > w) newFw = w;
  int16_t oldFw = (int16_t)(bs.norm * w);
  if (oldFw > w) oldFw = w;
  if (oldFw < 0) oldFw = 0;

  if (bs.norm < 0.0f || bs.col != cOn) {
    if (newFw > 0) tft.fillRect(x,         y, newFw,     h, cOn);
    if (newFw < w) tft.fillRect(x + newFw, y, w - newFw, h, cOff);
  } else if (newFw > oldFw) {
    tft.fillRect(x + oldFw, y, newFw - oldFw, h, cOn);
  } else if (newFw < oldFw) {
    tft.fillRect(x + newFw, y, oldFw - newFw, h, cOff);
  }
  bs.norm = norm;
  bs.col  = cOn;
}

// ══════════════════════════════════════════════════════════════
//  YAZI: SPRITE TABANLI DEĞER YAZIMI (pırıltısız)
//  Tüm değer hücresini off-screen sprite'a çiz, ekrana atomik bas.
//  Statik etiketler (lbl/lblL) doğrudan TFT'ye — flicker problemi yok.
// ══════════════════════════════════════════════════════════════
static const GFXfont* fontForSz(uint8_t sz) {
  if (sz >= 3) return FONT_BIG;
  if (sz == 2) return FONT_MED;
  return FONT_LBL;
}

static void drawValueSprite(int16_t cx, int16_t yTop, int maxChars,
                            const char* txt, uint8_t sz,
                            uint16_t col, uint16_t bg) {
  const GFXfont* f = fontForSz(sz);

  // '8' placeholder ile en geniş ölçüyü al
  tft.setFreeFont(f);
  char ph[20];
  int pl = (maxChars > 19) ? 19 : maxChars;
  for (int i = 0; i < pl; i++) ph[i] = '8';
  ph[pl] = 0;
  int16_t sw = tft.textWidth(ph) + 6;
  int16_t sh = tft.fontHeight() + 2;

  TFT_eSprite spr = TFT_eSprite(&tft);
  spr.setColorDepth(16);
  if (!spr.createSprite(sw, sh)) {
    // RAM yetersizse direkt çiz (geri dönüş — flicker'lı)
    static uint32_t tFailLog = 0;                    // her frame loglamasın
    if (millis() - tFailLog > 5000) {
      tFailLog = millis();
      Serial.printf("[sprite] deger %dx%d FAIL\n", sw, sh);
      logHeap("deger-fail");
    }
    tft.fillRect(cx - sw / 2, yTop, sw, sh, bg);
    tft.setFreeFont(f);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(col);
    tft.drawString(txt, cx, yTop + sh / 2);
    return;
  }
  spr.fillSprite(bg);
  spr.setFreeFont(f);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(col, bg);
  spr.drawString(txt, sw / 2, sh / 2);
  spr.pushSprite(cx - sw / 2, yTop);
  spr.deleteSprite();
}

void ni(int16_t cx, int16_t y, int width, int val, uint8_t sz, uint16_t col, uint16_t bg) {
  char buf[12];
  sprintf(buf, "%d", val);
  drawValueSprite(cx, y, width, buf, sz, col, bg);
}

void nf(int16_t cx, int16_t y, int width, int dec, float val, uint8_t sz, uint16_t col, uint16_t bg) {
  char buf[16], fmt[8];
  sprintf(fmt, "%%.%df", dec);
  sprintf(buf, fmt, val);
  drawValueSprite(cx, y, width, buf, sz, col, bg);
}

void valuePlaceholder(int16_t cx, int16_t y, int width, const char* txt,
                      uint8_t sz, uint16_t col, uint16_t bg) {
  drawValueSprite(cx, y, width, txt, sz, col, bg);
}

void lbl(int16_t cx, int16_t y, const char* txt, uint8_t sz, uint16_t col) {
  tft.setFreeFont(fontForSz(sz));
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(col);
  tft.drawString(txt, cx, y);
}

void lblL(int16_t x, int16_t y, const char* txt, uint8_t sz, uint16_t col) {
  tft.setFreeFont(fontForSz(sz));
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(col);
  tft.drawString(txt, x, y);
}

// ══════════════════════════════════════════════════════════════
//  KOORDİNAT DÖNÜŞÜMÜ
// ══════════════════════════════════════════════════════════════
int16_t screenX(int raw) {
  int x = map(raw, TS_XMIN, TS_XMAX, 0, SCR_W);
  return (int16_t)constrain(SCR_W - x, 0, SCR_W - 1);
}
int16_t screenY(int raw) {
  int y = map(raw, TS_YMIN, TS_YMAX, 0, SCR_H);
  return (int16_t)constrain(SCR_H - y, 0, SCR_H - 1);
}

/*
 * ════════════════════════════════════════════════════════════════
 *  KONFIGÜRASYON
 * ════════════════════════════════════════════════════════════════
 *  RPM_PPR     : krank devri başına darbe  (4sil.4zam bobin = 2.0)
 *  NTC_B       : sensör β katsayısı (yaygın: 3380–3977)
 *  VBAT_RATIO  : (R1+R2)/R2 — 100K+10K → 11
 *  GPS_BAUD    : NMEA modülü hızı (9600)
 *  Demo toggle : Sayfa ortasına 800ms basış
 *  Trip reset  : YAKIT sayfası → RESET butonu
 * ════════════════════════════════════════════════════════════════
 */
