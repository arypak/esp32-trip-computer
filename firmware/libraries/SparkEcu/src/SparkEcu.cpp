// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// SparkEcu: aciklama ve API SparkEcu.h'da.

#include "SparkEcu.h"
#include "SparkHesap.h"      // yakit kalibrasyonu (yakitDolum, yakitMenzilKm)
#include <EspUsbHost.h>
#include <Preferences.h>


// ---------------- DURUM LED'I ----------------

#ifndef RGB_BUILTIN
#define RGB_BUILTIN 48
#endif

static LedState lastLedState = (LedState)255;

void setStatusLed(LedState state) {

  if (state == lastLedState) return;
  lastLedState = state;

  // Bilerek dusuk parlaklik
  switch (state) {

    case LED_BOOT:
      rgbLedWrite(RGB_BUILTIN, 8, 0, 8);    // mor
      break;

    case LED_OFFLINE:
      rgbLedWrite(RGB_BUILTIN, 12, 0, 0);   // kirmizi
      break;

    case LED_WAITING:
      rgbLedWrite(RGB_BUILTIN, 0, 0, 12);   // mavi
      break;

    case LED_ONLINE:
      rgbLedWrite(RGB_BUILTIN, 0, 12, 0);   // yesil
      break;

    case LED_NODATA:
      rgbLedWrite(RGB_BUILTIN, 12, 4, 0);   // turuncu
      break;
  }
}


// ---------------- USB / FTDI ----------------

static EspUsbHost usb;
static EspUsbHostCdcSerial ecu(usb);

static const uint16_t FTDI_VID = 0x0403;
static const uint16_t FTDI_PID = 0x6001;

volatile bool core8Found  = false;
volatile bool serialReady = false;

static uint8_t core8Address = 0;

static void (*connectHook)()    = nullptr;
static void (*disconnectHook)() = nullptr;


// ---------------- REALTIME FRAME ----------------

uint8_t frame[FRAME_SIZE];

unsigned long lastGoodFrameMs = 0;

static unsigned long lastRequestMs = 0;
static unsigned long lastDebugMs   = 0;

static const unsigned long OFFLINE_TIMEOUT_MS = 1200;
static const unsigned long FRAME_TIMEOUT_MS   = 250;
static const unsigned long LINE_QUIET_MS      = 20;

unsigned long frameOkCount      = 0;
unsigned long frameTimeoutCount = 0;
unsigned long strayByteCount    = 0;


// ============================================================
// HELPERS
// ============================================================

static uint16_t be16(uint8_t highByte, uint8_t lowByte) {
  return ((uint16_t)highByte << 8) | lowByte;
}


// ============================================================
// 'A' PAKETI -> GERCEK DEGERLER
//
// Spark, VEMS firmware'i calistiriyor (bizimki 1.2.11 bildiriyor).
// Byte duzeni ve olcekler VEMS'in kendi VemsTune tanimindan:
//   vemsTune-v3-1.2.11.ini -> [OutputChannels]
// 'A', 71 byte'lik 'D' paketinin ilk 56 byte'i.
// 2 byte'lik degerler big-endian: yuksek byte once.
//
// Python ECU monitorundeki (spark_monitor.py) FRAME_FIELDS ile ayni
// tablo. Tek fark TPS: SparkEcu.h'daki canli kalibrasyon.
// ============================================================

enum FieldKind : uint8_t {
  FK_LINEAR,         // (ham + add) * scale, VemsTune scalar gibi
  FK_LAMBDA,         // Spark'in dahili LSU wideband egrisi
  FK_LAMBDA_TARGET,  // 256 / (ham + 200)
  FK_BITS            // durum bitleri
};

struct FrameField {
  uint8_t     offset;
  uint8_t     size;       // 1 veya 2 byte
  const char *label;
  const char *unit;
  FieldKind   kind;
  float       add;
  float       scale;
  uint8_t     decimals;
};

static const FrameField FRAME_FIELDS[] = {

  // ofs sz  alan                        birim  tur               add    scale           ondalik
  {  0, 1, "Seconds",                   "s",   FK_LINEAR,          0,    1,              0 },
  {  1, 1, "Boost ALT duty",            "%",   FK_LINEAR,          0,    100.0f / 255,   1 },
  {  2, 1, "Engine status",             "",    FK_BITS,            0,    1,              0 },
  {  3, 1, "Load (kPa/TPS blend)",      "",    FK_LINEAR,          0,    1,              0 },
  {  4, 2, "MAP",                       "kPa", FK_LINEAR,          0,    0.25f,          2 },
  {  6, 1, "MAT (intake air)",          "C",   FK_LINEAR,       -100,    1,              0 },
  {  7, 1, "CLT (coolant)",             "C",   FK_LINEAR,       -100,    1,              0 },
  {  8, 1, "TPS (canli kalibrasyon)",   "%",   FK_LINEAR, -TPS_CLOSED,   100.0f / (TPS_OPEN - TPS_CLOSED), 1 },
  {  9, 1, "Battery",                   "V",   FK_LINEAR,          0,    30.0f / 255,    2 },
  { 10, 1, "Lambda (WBO2)",             "",    FK_LAMBDA,          0,    1,              3 },
  { 11, 1, "EGO correction",            "%",   FK_LINEAR,          0,    1,              0 },
  // Ancak 2. WBO2 tanimliysa lambda (config11 bit2)
  { 12, 1, "EGO 2 raw (2nd WBO2)",      "",    FK_LINEAR,          0,    1,              0 },
  { 13, 1, "Warmup enrichment",         "%",   FK_LINEAR,         45,    2,              0 },
  { 14, 2, "RPM",                       "rpm", FK_LINEAR,          0,    1,              0 },
  { 16, 2, "Injector PW",               "ms",  FK_LINEAR,          0,    0.004f,         3 },
  { 18, 1, "Baro correction",           "%",   FK_LINEAR,        272,    0.25f,          1 },
  { 19, 1, "Gamma (total corr.)",       "%",   FK_LINEAR,          0,    0.99f,          1 },
  { 20, 1, "VE",                        "%",   FK_LINEAR,          0,    1,              0 },
  { 21, 1, "Dwell",                     "ms",  FK_LINEAR,          0,    0.064f,         2 },
  { 22, 1, "Ignition advance",          "deg", FK_LINEAR,       -128,    0.5f,           1 },
  { 23, 1, "Idle valve (IAC)",          "%",   FK_LINEAR,          0,    100.0f / 255,   1 },
  // Ek analog girisler: 12 bit MCP3208, 0..4095 = 0..5 V
  { 24, 2, "EGT1 input (ch4)",          "V",   FK_LINEAR,          0,    5.0f / 4096,    3 },
  { 26, 2, "EGT2 input (ch3)",          "V",   FK_LINEAR,          0,    5.0f / 4096,    3 },
  { 28, 2, "EBP input (ch6)",           "V",   FK_LINEAR,          0,    5.0f / 4096,    3 },
  { 30, 2, "Fuel pressure input (ch7)", "V",   FK_LINEAR,          0,    5.0f / 4096,    3 },
  { 32, 2, "Misc1 input (ch5)",         "V",   FK_LINEAR,          0,    5.0f / 4096,    3 },
  { 34, 2, "Misc2 input (ch0)",         "V",   FK_LINEAR,          0,    5.0f / 4096,    3 },
  { 36, 2, "Misc3 input (ch1)",         "V",   FK_LINEAR,          0,    5.0f / 4096,    3 },
  { 38, 2, "Misc4 input (ch2)",         "V",   FK_LINEAR,          0,    5.0f / 4096,    3 },
  { 40, 1, "Lambda target",             "",    FK_LAMBDA_TARGET,   0,    1,              3 },
  { 41, 1, "Knock value",               "",    FK_LINEAR,          0,    1,              0 },
  { 42, 1, "Speed 2",                   "",    FK_LINEAR,          0,    1,              0 },
  { 43, 2, "Knock noise",               "",    FK_LINEAR,          0,    1,              0 },
  { 45, 1, "Knock retard",              "deg", FK_LINEAR,          0,    0.25f,          2 },
  { 46, 1, "Knock state",               "",    FK_LINEAR,          0,    1,              0 },
  { 47, 1, "Status1",                   "",    FK_BITS,            0,    1,              0 },
  { 48, 1, "Boost target",              "kPa", FK_LINEAR,          0,    4,              0 },
  { 49, 1, "Boost duty",                "%",   FK_LINEAR,          0,    100.0f / 255,   1 },
  { 50, 1, "Boost integral",            "",    FK_LINEAR,       -128,    1,              0 },
  { 51, 1, "IAC integral",              "",    FK_LINEAR,       -128,    2,              0 },
  { 52, 1, "ALS ignition cut",          "%",   FK_LINEAR,          0,    6.25f,          1 },
  { 53, 1, "Knock/rpmdiff cyl 1",       "",    FK_LINEAR,          0,    1,              0 },
  { 54, 1, "Knock/rpmdiff cyl 2",       "",    FK_LINEAR,          0,    1,              0 },
  { 55, 1, "Knock/rpmdiff cyl 3",       "",    FK_LINEAR,          0,    1,              0 },
};

static const uint8_t FIELD_COUNT =
  sizeof(FRAME_FIELDS) / sizeof(FRAME_FIELDS[0]);


// Durum bitleri: frame[2] engine, frame[47] status1.
// Firmware global.h / VemsTune; dizi indeksi = bit numarasi.

static const char *const ENGINE_FLAGS[8] = {
  "Calisiyor", "Mars", "Mars sonrasi", "Uyari",
  "Hizlanma zeng.", "Yavaslama", "WBO2 isitici", "Rolanti"
};

static const char *const STATUS1_FLAGS[8] = {
  "N2O", "EEPROM yaziyor", "Kapali cevrim (EGO)", "Harita B",
  "2. kademe enj.", "Shift-cut", "Launch", "ALS"
};


static uint16_t fieldRaw(uint8_t index) {

  const FrameField &field = FRAME_FIELDS[index];

  if (field.size == 2) {
    return be16(frame[field.offset], frame[field.offset + 1]);
  }

  return frame[field.offset];
}


static float wbo2Lambda(uint16_t raw) {

  if (raw > 211) {
    return (8.0f * raw - 1171.0f) / 32.0f / AFR_STOICH;
  }

  return (raw + 306.0f) / 470.0f;
}


static float fieldValue(uint8_t index) {

  const FrameField &field = FRAME_FIELDS[index];

  uint16_t raw = fieldRaw(index);

  switch (field.kind) {

    case FK_LAMBDA:
      return wbo2Lambda(raw);

    case FK_LAMBDA_TARGET:
      return 256.0f / (raw + 200.0f);

    case FK_BITS:
      return raw;

    default:
      return (raw + field.add) * field.scale;
  }
}


// Paketteki bir offset'in gercek degeri, tablodan
float frameValue(uint8_t offset) {

  for (uint8_t i = 0; i < FIELD_COUNT; i++) {
    if (FRAME_FIELDS[i].offset == offset) {
      return fieldValue(i);
    }
  }

  return NAN;
}


// ============================================================
// SENSOR VALUES
// ============================================================


// ------------------------------------------------------------
// RPM
//
// frame[14], frame[15] = rpmVHR: 16 bit big-endian, dogrudan devir.
// Firmware: "computed very high res RPM (real RPM, like 8000)".
//
// Onceki 100 * (frame[14] + frame[15] / 256) gercek devrin
// 100/256'sini veriyordu (850 -> 332). Byte'lari cevirmek de
// cozum degil (850 -> 8201).
// ------------------------------------------------------------

int getRPM() {
  return (int)frameValue(14);
}


// ---------------- MAP ----------------

float getMAP() {
  return frameValue(4);
}


// ---------------- IAT ----------------

int getIAT() {
  return (int)frameValue(6);
}


// ---------------- CLT ----------------

int getCLT() {
  return (int)frameValue(7);
}


// ---------------- TPS ----------------

int getTPS() {

  float percent = frameValue(8);

  if (percent < 0.0f)   percent = 0.0f;
  if (percent > 100.0f) percent = 100.0f;

  return (int)roundf(percent);
}


// ---------------- BATTERY ----------------
// ham / 255 * 30 V. Onceki 0.125 carpani ham 108'i 13.5 V
// gosteriyordu, dogrusu 12.7 V.

float getBattery() {
  return frameValue(9);
}


// ---------------- VE ----------------

int getVE() {
  return (int)frameValue(20);
}


// ---------------- IGNITION ADVANCE ----------------

float getAdvance() {
  return frameValue(22);
}


// ---------------- LAMBDA / AFR ----------------
// Sadece WBO2 isiticisi acikken anlamli (engine bit 6).

float getLambda() {
  return frameValue(10);
}


float getAFR() {
  return getLambda() * AFR_STOICH;
}


// ---------------- ENJEKTOR ----------------

float getPulseWidth() {
  return frameValue(16);
}


float getInjectorDuty() {

  // 4 zamanli: enjektor basina 720 derecede INJ_PER_CYCLE puskurtme
  // -> PW * rpm * INJ_PER_CYCLE / 1200
  return getPulseWidth() * getRPM() * INJ_PER_CYCLE / 1200.0f;
}


// ---------------- EK DEGERLER ----------------

float getLambdaTarget() {
  return frameValue(40);
}

float getDwell() {
  return frameValue(21);
}

bool wbo2HeaterOn() {
  return frame[2] & (1 << 6);
}


// ============================================================
// YAKIT TUKETIMI (formul ve araca ozel degerler SparkEcu.h'da)
// ============================================================

static YakitKal      fuelKal;              // depo kalibrasyonu (SparkHesap.h)
static float         fuelUsedL  = 0.0f;
static float         runHours   = 0.0f;
static float         tripKm     = 0.0f;
static unsigned long lastFuelMs = 0;

static const unsigned long FUEL_GAP_MS  = 2000;
static const unsigned long FUEL_SAVE_MS = 60000;

// Toplam ve sure NVS'de: depo kalibrasyonu bir depo boyunca surer,
// kontak kapaninca silinmemeli. Kontak haber vermeden kesilir, o
// yuzden motor calisirken dakikada bir yazilir; en fazla son dakika
// kaybolur.
static Preferences   fuelPrefs;
static bool          fuelPrefsOk = false;
static bool          fuelDirty   = false;
static unsigned long lastSaveMs  = 0;


static bool fuelLoaded = false;

static void fuelLoad() {

  if (fuelLoaded) return;
  fuelLoaded = true;
  fuelPrefsOk = fuelPrefs.begin("sparkfuel", false);

  if (!fuelPrefsOk) {
    Serial.println("[yakit] NVS acilamadi, toplam kalici olmayacak");
    return;
  }

  fuelUsedL = fuelPrefs.getFloat("L", 0.0f);
  runHours  = fuelPrefs.getFloat("h", 0.0f);
  tripKm    = fuelPrefs.getFloat("km", 0.0f);

  Serial.printf("[yakit] kayit: %.3f L, %.1f km, %.0f dk\n", fuelUsedL, tripKm, runHours * 60.0f);

  fuelKal.katsayi     = fuelPrefs.getFloat("cal", 1.0f);
  fuelKal.pompaL      = fuelPrefs.getFloat("calP", 0.0f);
  fuelKal.hamL        = fuelPrefs.getFloat("calR", 0.0f);
  fuelKal.dolum       = fuelPrefs.getUChar("calN", 0);
  fuelKal.referans    = fuelPrefs.getUChar("ref", 0) == 1;
  fuelKal.sonDepoL100 = fuelPrefs.getFloat("son100", NAN);
  fuelKal.ekL         = fuelPrefs.getFloat("ek", 0.0f);
  if (!(fuelKal.katsayi > 0.1f && fuelKal.katsayi < 10.0f) || !(fuelKal.ekL >= 0.0f)) fuelKal = YakitKal();   // bozuk kayit
  Serial.printf("[yakit] katsayi %.3f (%u tam dolum), depo olcumu %s\n", fuelKal.katsayi, fuelKal.dolum,
                fuelKal.referans ? "gecerli" : "yok");
}


static void fuelKalSave() {

  if (!fuelPrefsOk) return;

  fuelPrefs.putFloat("cal", fuelKal.katsayi);
  fuelPrefs.putFloat("calP", fuelKal.pompaL);
  fuelPrefs.putFloat("calR", fuelKal.hamL);
  fuelPrefs.putUChar("calN", fuelKal.dolum);
  fuelPrefs.putUChar("ref", fuelKal.referans ? 1 : 0);
  fuelPrefs.putFloat("son100", fuelKal.sonDepoL100);
  fuelPrefs.putFloat("ek", fuelKal.ekL);
}


static void fuelSave() {

  if (!fuelPrefsOk) return;

  fuelPrefs.putFloat("L", fuelUsedL);
  fuelPrefs.putFloat("h", runHours);
  fuelPrefs.putFloat("km", tripKm);

  fuelDirty  = false;
  lastSaveMs = millis();
}


bool fuelConfigured() {
  return INJ_CC_PER_MIN > 0.0f && INJ_COUNT > 0 && INJ_PER_CYCLE > 0;
}


// ECU tablosu 8..16 V, 2 V aralikla; disinda uc degerler
float getInjectorDeadMs() {

  float pos = (getBattery() - 8.0f) / 2.0f;

  if (pos <= 0.0f) return INJ_DEAD_TABLE_MS[0];
  if (pos >= 4.0f) return INJ_DEAD_TABLE_MS[4];

  int   i = (int)pos;
  float f = pos - i;

  return INJ_DEAD_TABLE_MS[i] + (INJ_DEAD_TABLE_MS[i + 1] - INJ_DEAD_TABLE_MS[i]) * f;
}


float getFuelRateLph() {

  if (!fuelConfigured()) return NAN;

  // ECU olu zaman eklemiyor: yakit PW'nin olu zamandan sonraki kisminda akar
  float pw  = getPulseWidth() - getInjectorDeadMs();
  int   rpm = getRPM();

  // Motor duruk ya da yavaslamada yakit kesik
  if (rpm <= 0 || pw <= 0.0f) return 0.0f;

  // adet x cc/dk x ms x (rpm/2 x puskurtme) enjeksiyon/dk / 60000 ms/dk
  // = cc/dk; x 60 / 1000 = L/saat
  return INJ_COUNT * INJ_CC_PER_MIN * pw * rpm * INJ_PER_CYCLE
         / 2000000.0f * fuelKal.katsayi;
}


float getFuelUsedL() {
  return fuelUsedL;
}


float getFuelAvgLph() {

  // Ilk saniyelerde ortalama anlamsiz
  if (runHours < 10.0f / 3600.0f) return NAN;

  return fuelUsedL / runHours;
}


float getEngineRunMin() {
  return runHours * 60.0f;
}


float getTripKm() {
  return tripKm;
}


float getFuelAvgL100() {

  // Ilk kilometrede ortalama anlamsiz
  if (tripKm < 1.0f) return NAN;

  return fuelUsedL / tripKm * 100.0f;
}


static double toplamKm = 0.0;           // acilistan beri GPS yolu (tekduze artar; bakim km sayaci farkini alir)

void fuelAddKm(float km) {

  if (km <= 0.0f) return;

  tripKm   += km;
  toplamKm += km;
  fuelDirty = true;
}


double fuelTotalKm() {
  return toplamKm;
}


void resetFuelTrip() {

  fuelUsedL = 0.0f;
  runHours  = 0.0f;
  tripKm    = 0.0f;

  fuelSave();
  fuelKal.referans = false;           // depo dolmadan sifirlandi: bu depo kalibrasyona sayilmaz
  fuelKal.ekL      = 0.0f;
  fuelKalSave();

  Serial.println("[yakit] sayac sifirlandi (elle)");
}


void    fuelBegin()      { fuelLoad(); }
float   fuelCal()        { return fuelKal.katsayi; }
bool    fuelCalibrated() { return fuelKal.dolum > 0; }
uint8_t fuelCalCount()   { return fuelKal.dolum; }
bool    fuelTankRef()    { return fuelKal.referans; }


uint8_t fuelFillUp(float pumpL) {

  float ek = fuelKal.ekL;              // bu depodaki kismi dolumlar (yakitDolum sifirlar)
  YakitDolumSonuc r = yakitDolum(fuelKal, fuelUsedL, pumpL, tripKm);
  static const char *const AD[] = { "olcum basladi", "katsayi guncellendi", "olcum az, yeniden basladi", "TUTARSIZ, kaydedilmedi" };
  Serial.printf("[yakit] tam dolum: pompa %.2f L + kismi %.2f L, olculen %.2f L, %.1f km -> %s; katsayi %.3f (%u dolum)\n", pumpL,
                ek, fuelUsedL, tripKm, AD[r], fuelKal.katsayi, fuelKal.dolum);
  if (r == DOLUM_TUTARSIZ) return r;

  fuelUsedL = 0.0f;
  runHours  = 0.0f;
  tripKm    = 0.0f;
  fuelSave();
  fuelKalSave();
  return r;
}


bool fuelPartial(float pumpL) {

  bool ok = yakitKismi(fuelKal, pumpL);
  Serial.printf("[yakit] kismi dolum: %.2f L -> %s; bu depoda kismi toplam %.2f L\n", pumpL,
                ok ? "eklendi" : "sayilmadi (depo olcumu yok)", fuelKal.ekL);
  if (ok) fuelKalSave();
  return ok;
}


void fuelCalReset() {

  fuelKal = YakitKal();               // referans da bozulur: bu depo eski katsayiyla olculdu
  fuelKalSave();
  Serial.println("[yakit] kalibrasyon sifirlandi");
}


float fuelRangeKm(float tankL) {
  return yakitMenzilKm(fuelKal, tankL, fuelUsedL, tripKm, getFuelAvgL100());
}


void fuelDebugSet(float usedL, float km) {

  fuelUsedL = usedL;
  tripKm    = km;
  fuelSave();
  Serial.printf("[yakit] deneme: %.2f L, %.1f km\n", fuelUsedL, tripKm);
}


void fuelTick() {

  unsigned long now = millis();

  if (lastFuelMs != 0 && now - lastFuelMs <= FUEL_GAP_MS) {

    float dtH = (now - lastFuelMs) / 3600000.0f;

    // Motor dururken tuketim de 0: ikisi birlikte degisir
    if (getRPM() > 0) {
      runHours += dtH;
      fuelDirty = true;
    }

    if (fuelConfigured()) fuelUsedL += getFuelRateLph() * dtH;
  }

  lastFuelMs = now;

  if (fuelDirty && now - lastSaveMs >= FUEL_SAVE_MS) {
    fuelSave();
  }
}


// ============================================================
// DEBUG
// ============================================================

static void printFlags(uint8_t bits, const char *const names[8]) {

  for (uint8_t bit = 0; bit < 8; bit++) {
    if (bits & (1 << bit)) {
      Serial.printf(" [%s]", names[bit]);
    }
  }
}


static void printDebugValues() {

  Serial.printf(
    "RPM=%d (RAW14=%02X RAW15=%02X) | "
    "MAP=%.1f | TPS=%d%% (RAW %d) | "
    "CLT=%d IAT=%d | BAT=%.2f | "
    "LAMBDA=%.3f AFR=%.1f | "
    "PW=%.3fms DUTY=%.1f%% | ADV=%.1f |",

    getRPM(),
    frame[14],
    frame[15],

    getMAP(),
    getTPS(),
    frame[8],

    getCLT(),
    getIAT(),
    getBattery(),

    getLambda(),
    getAFR(),

    getPulseWidth(),
    getInjectorDuty(),
    getAdvance()
  );

  if (fuelConfigured()) {
    Serial.printf(" YAKIT=%.2fL/sa OLU=%.2fms TOPLAM=%.3fL |",
                  getFuelRateLph(), getInjectorDeadMs(), getFuelUsedL());
  }

  printFlags(frame[2],  ENGINE_FLAGS);
  printFlags(frame[47], STATUS1_FLAGS);

  // TO: zaman asimi, ARTIK: istekten once atilan fazla byte
  Serial.printf(
    " | OK=%lu TO=%lu ARTIK=%lu",
    frameOkCount,
    frameTimeoutCount,
    strayByteCount
  );

  Serial.println();
}


// Seri monitorden herhangi bir sey gonderilince tum paketi
// spark_monitor.py'deki Raw Inspector gibi alan alan yazar.
static void printFrameTable() {

  char byteText[12];
  char hexText[12];
  char valueText[24];

  Serial.println();
  Serial.printf(
    "%-6s %-6s %5s  %-26s %s\n",
    "BYTE", "HEX", "DEC", "FIELD", "VALUE"
  );

  for (uint8_t i = 0; i < FIELD_COUNT; i++) {

    const FrameField &field = FRAME_FIELDS[i];

    uint8_t first = field.offset;

    if (field.size == 2) {
      snprintf(byteText, sizeof(byteText), "%02d-%02d", first, first + 1);
      snprintf(hexText, sizeof(hexText), "%02X %02X", frame[first], frame[first + 1]);
    }
    else {
      snprintf(byteText, sizeof(byteText), "%02d", first);
      snprintf(hexText, sizeof(hexText), "%02X", frame[first]);
    }

    if (field.kind == FK_BITS) {

      for (uint8_t bit = 0; bit < 8; bit++) {
        valueText[bit] = (frame[first] & (0x80 >> bit)) ? '1' : '0';
      }

      valueText[8] = '\0';
    }
    else {

      snprintf(
        valueText,
        sizeof(valueText),
        "%.*f %s",
        (int)field.decimals,
        fieldValue(i),
        field.unit
      );
    }

    Serial.printf(
      "%-6s %-6s %5u  %-26s %s\n",
      byteText,
      hexText,
      (unsigned)fieldRaw(i),
      field.label,
      valueText
    );
  }

  Serial.print("DURUM:");
  printFlags(frame[2],  ENGINE_FLAGS);
  printFlags(frame[47], STATUS1_FLAGS);
  Serial.println();
  Serial.println();
}


// ============================================================
// REQUEST FRAME
//
// ECU gec cevap verirse eski cevabin kalan byte'lari bir sonraki
// paketin basina eklenir ve butun alanlar kayar (byte 8'de TPS
// yerine baska bir sey okunur). O yuzden:
// - istekten once hat LINE_QUIET_MS sessiz kalana kadar bosaltilir
// - paket once gecici tampona okunur; eksik paket frame'e yazilmaz
// ============================================================

static void drainEcu() {

  unsigned long startMs    = millis();
  unsigned long lastByteMs = startMs;

  // surekli gurultu gelirse de en fazla 100 ms bekle
  while (
    millis() - lastByteMs < LINE_QUIET_MS &&
    millis() - startMs < 100
  ) {

    if (ecu.available() > 0) {
      ecu.read();
      strayByteCount++;
      lastByteMs = millis();
    }
    else {
      delay(1);
    }
  }
}


static bool requestRealtimeFrame() {

  if (!core8Found || !serialReady) {
    return false;
  }


  drainEcu();


  uint8_t command = 'A';

  if (ecu.write(&command, 1) != 1) {
    return false;
  }


  uint8_t rx[FRAME_SIZE];
  uint8_t received = 0;
  unsigned long startMs = millis();


  while (
    received < FRAME_SIZE &&
    millis() - startMs < FRAME_TIMEOUT_MS
  ) {

    while (
      ecu.available() > 0 &&
      received < FRAME_SIZE
    ) {

      int value = ecu.read();

      if (value >= 0) {
        rx[received++] = (uint8_t)value;
      }
    }

    delay(1);
  }


  if (received == FRAME_SIZE) {

    memcpy(frame, rx, FRAME_SIZE);

    frameOkCount++;
    lastGoodFrameMs = millis();

    setStatusLed(LED_ONLINE);

    return true;
  }


  frameTimeoutCount++;

  return false;
}

// ============================================================
// USB EVENTS (EspUsbHost gorevinden gelir)
// ============================================================

static void onDeviceConnected(
  const EspUsbHostDeviceInfo &device
) {

  Serial.println();
  Serial.printf(
    "USB VID=0x%04X PID=0x%04X\n",
    device.vid,
    device.pid
  );


  if (
    device.vid == FTDI_VID &&
    device.pid == FTDI_PID
  ) {

    Serial.println(
      "*** SPARK CORE-8 BULUNDU ***"
    );

    core8Address = device.address;

    ecu.setAddress(device.address);
    ecu.setPort(0);

    bool ok = ecu.begin(19200);

    Serial.print("FTDI 19200: ");
    Serial.println(ok ? "OK" : "FAILED");


    if (ok) {

      lastGoodFrameMs = 0;

      // Kanca, bayraklar acilmadan once: ekran eski veriyle
      // "baglandi" durumuna gecmesin
      if (connectHook) connectHook();

      core8Found  = true;
      serialReady = true;
    }
  }
}


static void onDeviceDisconnected(
  const EspUsbHostDeviceInfo &device
) {

  if (device.address == core8Address) {

    core8Found  = false;
    serialReady = false;
    core8Address = 0;

    if (disconnectHook) disconnectHook();
  }
}


// ============================================================
// DISARIYA ACIK FONKSIYONLAR
// ============================================================

bool ecuBegin(void (*onConnect)(), void (*onDisconnect)()) {

  connectHook    = onConnect;
  disconnectHook = onDisconnect;

  fuelLoad();

  ecu.setRxBufferSize(1024);

  usb.onDeviceConnected(onDeviceConnected);
  usb.onDeviceDisconnected(onDeviceDisconnected);


  if (!usb.begin()) {
    Serial.println("USB HOST ERROR");
    return false;
  }


  Serial.println("USB HOST HAZIR.");
  Serial.println("56 byte tablo icin seri monitorden herhangi bir sey gonder.");

  return true;
}


bool ecuPoll() {

  if (millis() - lastRequestMs < REQUEST_INTERVAL_MS) {
    return false;
  }

  lastRequestMs = millis();

  if (!requestRealtimeFrame()) {
    return false;
  }

  fuelTick();


  // Seri monitorden bir sey gelirse tum paketi yaz
  if (Serial.available() > 0) {

    while (Serial.available() > 0) {
      Serial.read();
    }

    printFrameTable();
  }

  if (millis() - lastDebugMs >= 1000) {
    lastDebugMs = millis();
    printDebugValues();
  }

  return true;
}


bool ecuDataLost() {

  if (
    lastGoodFrameMs != 0 &&
    millis() - lastGoodFrameMs > OFFLINE_TIMEOUT_MS
  ) {
    lastGoodFrameMs = 0;
    return true;
  }

  return false;
}
