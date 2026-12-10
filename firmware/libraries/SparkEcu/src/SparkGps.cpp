// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// SparkGps: aciklama ve API SparkGps.h'da.

#include "SparkGps.h"
#include "SparkGpsUbx.h"
#include "SparkEcu.h"

#define GPS_PORT Serial1

static const uint32_t      GPS_BAUD     = 115200;
static const uint16_t      GPS_RATE_MS  = 200;     // 5 Hz (GPS + GLONASS)
static const uint16_t      GPS_HIZLI_MS = 100;     // 10 Hz (yalniz GPS)
static const uint8_t       GPS_DYN_AUTO = 4;       // CFG-NAV5: automotive
static const unsigned long PVT_ALIVE_MS = 3000;
static const unsigned long PVT_FIX_MS   = 1500;    // daha eski cozum = fix yok
static const uint32_t      MAX_SACC_MMS = 1500;    // hiz dogrulugu bundan kotuyse kullanma
static const float         MIN_TRIP_KMH = 2.0f;    // durgunken gurultu km'ye yazilmasin
static const uint8_t       TZ_HOURS     = 3;       // Turkiye, yaz saati yok

// Modul yeniden baslarsa (mars anindaki voltaj dususu, gevsek kablo)
// fabrika ayarina doner: 9600 baud, NMEA, NAV-PVT yok. Bu yuzden
// NAV-PVT kesildikce SINIRSIZ yeniden ayarliyoruz. Deneme basina
// bekleme yok, ~50 ms (cogu 9600'de 28 byte gondermek).
static const unsigned long CONFIG_RETRY_MS = 5000;
static const unsigned long PRT_SETTLE_MS   = 100;  // port ayarindan sonra modulun yeni hiza gecmesi

static UbxParser     parser;
static UbxPvt        pvt;
static unsigned long lastPvtMs    = 0;
static unsigned long lastConfigMs = 0;
static unsigned long cfgPortMs    = 0;
static unsigned long lastLogMs    = 0;
static uint16_t      configCount  = 0;
static bool          cfgPending   = false;         // port ayari gitti, kalan ayarlar bekliyor
static bool          wasAlive     = false;
static bool          everAlive    = false;
static uint32_t      lastItow     = 0;
static bool          haveItow     = false;
static bool          hizliMod     = false;
static float         olcumAraMs   = 0;             // cozumler arasi, yumusatilmis
static GpsOrnekCb    ornekCb      = nullptr;
static GpsOrnek      sonOrnek;
static bool          ornekVar     = false;


// Hiz degistirmeden once gonderim bitmeli
static void sendUbx(const uint8_t *buf, size_t n) {
  GPS_PORT.write(buf, n);
  GPS_PORT.flush();
}


// 1. adim: port ayari, modulun olasi her hizinda. Hangisinde oldugunu
// bilmiyoruz; yanlis hizda gidenler modul icin cop olur.
static void configurePort() {

  uint8_t buf[32];

  static const uint32_t TRY_BAUDS[] = { 9600, 38400, 57600, 115200 };

  for (uint32_t b : TRY_BAUDS) {
    GPS_PORT.updateBaudRate(b);
    sendUbx(buf, ubxCfgPrt(GPS_BAUD, 0x01, buf));
  }

  GPS_PORT.updateBaudRate(GPS_BAUD);

  cfgPending   = true;
  cfgPortMs    = millis();
  lastConfigMs = cfgPortMs;
  configCount++;
}


// 2. adim: modul 115200'e gectikten sonra olcum hizi, model, NAV-PVT
static void configureRest() {

  uint8_t buf[48];

  uint8_t gbuf[72];
  if (hizliMod) sendUbx(gbuf, ubxCfgGnss(false, gbuf));   // fabrika ayari GPS + GLONASS; sadece hizlida gonder
  sendUbx(buf, ubxCfgRate(hizliMod ? GPS_HIZLI_MS : GPS_RATE_MS, buf));
  sendUbx(buf, ubxCfgNav5(GPS_DYN_AUTO, buf));
  sendUbx(buf, ubxCfgMsg(0x01, 0x07, 1, buf));    // NAV-PVT her cozumde

  cfgPending = false;

  Serial.printf("[gps] ayar gonderildi (%u. kez)\n", configCount);
}


static bool fixGood() {
  return pvt.fixOk && pvt.fixType >= 2 && pvt.fixType <= 4 && pvt.sAcc <= MAX_SACC_MMS;
}


static void onPvt() {

  unsigned long now = millis();

  // Yol: ardisik iki cozum arasi GPS zamani x yer hizi. Uzun kesintiden
  // sonra dt buyuk cikar ve atlanir; kopukken gidilen yol sayilmaz.
  if (fixGood() && haveItow) {

    uint32_t dt  = pvt.iTOW - lastItow;     // hafta donusunde cok buyuk -> atlanir
    float    kmh = pvt.gSpeed * 0.0036f;

    if (dt > 0 && dt <= 2000 && kmh >= MIN_TRIP_KMH) {
      fuelAddKm(kmh * dt / 3600000.0f);
    }
  }

  // Gercek olcum hizi (performans sayfasindaki "10 Hz" isareti)
  if (haveItow) {
    uint32_t ara = pvt.iTOW - lastItow;
    if (ara > 0 && ara <= 1000) olcumAraMs = olcumAraMs > 0 ? olcumAraMs * 0.8f + ara * 0.2f : ara;
  }

  lastItow  = pvt.iTOW;
  haveItow  = true;
  lastPvtMs = now;

  GpsOrnek &o = sonOrnek;
  o.iTOW         = pvt.iTOW;
  o.fix          = fixGood();
  o.numSV        = pvt.numSV;
  o.hizMs        = pvt.gSpeed / 1000.0f;
  o.velN         = pvt.velN / 1000.0f;
  o.velE         = pvt.velE / 1000.0f;
  o.sAccMs       = pvt.sAcc / 1000.0f;
  o.enlem        = pvt.lat * 1e-7;
  o.boylam       = pvt.lon * 1e-7;
  o.yonDerece    = pvt.headMot * 1e-5f;
  o.rakimM       = pvt.hMSL / 1000.0f;
  o.hAccM        = pvt.hAcc / 1000.0f;
  o.vAccM        = pvt.vAcc / 1000.0f;
  o.zamanGecerli = pvt.dateValid && pvt.timeValid;
  o.yil          = pvt.year;
  o.ay           = pvt.month;
  o.gun          = pvt.day;
  o.saat         = pvt.hour;
  o.dakika       = pvt.minute;
  o.saniye       = pvt.second;
  ornekVar       = true;
  if (ornekCb) ornekCb(o);

  if (now - lastLogMs >= 2000) {
    lastLogMs = now;
    Serial.printf("[gps] fix=%u ok=%d uydu=%u hiz=%.1f km/s dogruluk=%.1f km/s saat=%02u:%02u:%02u UTC\n",
                  pvt.fixType, pvt.fixOk, pvt.numSV, pvt.gSpeed * 0.0036f, pvt.sAcc * 0.0036f,
                  pvt.hour, pvt.minute, pvt.second);
  }
}


bool gpsBegin(int8_t rxPin, int8_t txPin) {

  GPS_PORT.setRxBufferSize(1024);
  GPS_PORT.begin(9600, SERIAL_8N1, rxPin, txPin);

  // Acilista beklemek sorun degil: ayari burada tamamla
  configurePort();
  delay(PRT_SETTLE_MS);
  configureRest();

  return true;
}


void gpsPoll() {

  while (GPS_PORT.available() > 0) {

    if (parser.feed((uint8_t)GPS_PORT.read()) &&
        parser.cls == 0x01 && parser.id == 0x07 &&
        ubxDecodePvt(parser.payload, parser.len, pvt)) {
      onPvt();
    }
  }

  unsigned long now   = millis();
  bool          alive = gpsAlive();

  if (alive != wasAlive) {

    if (alive) Serial.println(everAlive ? "[gps] tekrar baglandi" : "[gps] modul cevap veriyor (UBX NAV-PVT)");
    else       Serial.println("[gps] sinyal kesildi, yeniden ayarlanacak");

    if (alive) everAlive = true;
    wasAlive = alive;
  }

  if (cfgPending) {
    if (now - cfgPortMs >= PRT_SETTLE_MS) configureRest();
  }
  else if (!alive && now - lastConfigMs >= CONFIG_RETRY_MS) {
    configurePort();
  }
}


bool gpsAlive() {
  return lastPvtMs != 0 && millis() - lastPvtMs < PVT_ALIVE_MS;
}


bool gpsHasFix() {
  return lastPvtMs != 0 && millis() - lastPvtMs < PVT_FIX_MS && fixGood();
}


float gpsSpeedKmh() {
  return gpsHasFix() ? pvt.gSpeed * 0.0036f : NAN;
}


uint8_t gpsSatellites() {
  return gpsAlive() ? pvt.numSV : 0;
}


bool gpsLocalTime(uint8_t &hour, uint8_t &minute) {

  if (!gpsAlive() || !pvt.timeValid) return false;

  hour   = (pvt.hour + TZ_HOURS) % 24;
  minute = pvt.minute;

  return true;
}


void gpsOrnekBagla(GpsOrnekCb cb) { ornekCb = cb; }

bool gpsSonOrnek(GpsOrnek &o) {
  if (!ornekVar) return false;
  o = sonOrnek;
  return true;
}

// Mod degisince modul GNSS'i yeniden baslatir (konum birkac saniye gidebilir)
void gpsHizliMod(bool hizli) {
  if (hizli == hizliMod) return;
  hizliMod = hizli;
  uint8_t gbuf[72], buf[16];
  sendUbx(gbuf, ubxCfgGnss(!hizli, gbuf));
  sendUbx(buf, ubxCfgRate(hizli ? GPS_HIZLI_MS : GPS_RATE_MS, buf));
  olcumAraMs = 0;
  Serial.printf("[gps] %s\n", hizli ? "hizli mod: yalniz GPS, 10 Hz" : "normal mod: GPS + GLONASS, 5 Hz");
}

bool gpsHizliModda() { return hizliMod; }

float gpsOlcumHz() { return (gpsAlive() && olcumAraMs > 0) ? 1000.0f / olcumAraMs : 0; }


void gpsGetInfo(GpsInfo &g) {

  g.alive       = gpsAlive();
  g.fix         = gpsHasFix();
  g.fixType     = g.alive ? pvt.fixType : 0;
  g.numSV       = gpsSatellites();
  g.hAccM       = pvt.hAcc / 1000.0f;
  g.sAccKmh     = pvt.sAcc * 0.0036f;
  g.speedKmh    = gpsSpeedKmh();
  g.lat         = pvt.lat * 1e-7;
  g.lon         = pvt.lon * 1e-7;
  g.timeValid   = g.alive && pvt.timeValid;
  g.hour        = (pvt.hour + TZ_HOURS) % 24;
  g.minute      = pvt.minute;
  g.second      = pvt.second;
  g.ageMs       = lastPvtMs ? millis() - lastPvtMs : UINT32_MAX;
  g.configCount = configCount;
}
