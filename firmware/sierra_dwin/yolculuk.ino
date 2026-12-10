// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  YOLCULUK SAYFASI (ekran resmi 12)
//
//  Solda pusula: halkada hareket yonu isareti (beyaz) ve eve yon isareti
//  (yesil ev). Yon GPS'in hareket yonu; 5 km/h altinda son yon kalir,
//  1 dk yeni yon gelmezse "--".
//  Kartlar:
//    YOLCULUK  mesafe, surus suresi (hareketli), ortalama ve en yuksek hiz.
//              Kalici (NVS "yol"); karta uzun basinca sifirlanir.
//              HAVA kartina uzun basinca hava durumu hemen yenilenir.
//    RAKIM     GPS rakimi (dusey dogruluk 15 m'den iyiyse), MAX yolculukla
//              birlikte. Alt satir eve uzaklik; karta uzun basinca su anki
//              konum ev olarak kaydedilir (NVS "ev").
//    HAVA      sicaklik: once dis sensor (BME280), yoksa internet (Open-Meteo,
//              2 saatten eskiyse kullanilmaz). 3 C ve alti BUZLANMA (sari
//              kapak, bir kez bip). Yagis ihtimali internetten. Basinc deniz
//              seviyesine indirgenmis: BME280 ya da motor dururken MAP
//              (atmKpa) + GPS rakimi; egilim 3 saat oncesine gore (NVS
//              "baro", 30 dk'da bir kayit). Gun dogumu / batimi yerel saat.
//  Son bilinen konum NVS "konum" (10 dk'da bir): gece modu ve hava icin.
// ════════════════════════════════════════════════════════════════

struct YolKayit {
  uint8_t  surum;
  double   mesafeM;
  uint32_t hareketMs, durmaMs;
  float    maksKmh;
  float    maksRakim;      // NAN: yok
};
static const uint8_t YOL_SURUM = 1;
static YolKayit yolK;
static bool          yolKirli   = false;
static unsigned long yolKayitMs = 0;

static bool          konumVar = false, konumKayitli = false;
static double        konumLat = 0, konumLon = 0;
static unsigned long konumMs = 0, konumKayitMs = 0;
static bool          rakimVar = false;
static float         rakimM = 0;
static bool          yonVar = false;
static float         yonDerece = 0;
static unsigned long yonMs = 0;
static bool          evVar = false;
static double        evLat = 0, evLon = 0;

struct BaroGecmis { uint32_t dk[8]; float hpa[8]; uint8_t n, i; };
static BaroGecmis    baro;
static float         baroSonHpa = NAN;
static uint32_t      baroSonDk  = 0;
static unsigned long baroKontrolMs = 0;

static int16_t  dogusDk = -1, batisDk = -1;   // yerel dakika (UTC+3), -1 bilinmiyor
static uint32_t gunesGun = 0;
static bool     buzUyarildi = false;

static void yolSifirlaKayit() {
  memset(&yolK, 0, sizeof yolK);
  yolK.surum = YOL_SURUM;
  yolK.maksRakim = NAN;
}

void yolBaslat() {
  if (uiPrefs.getBytes("yol", &yolK, sizeof yolK) != sizeof yolK || yolK.surum != YOL_SURUM) yolSifirlaKayit();
  double d[2];
  if (uiPrefs.getBytes("ev", d, sizeof d) == sizeof d) { evLat = d[0]; evLon = d[1]; evVar = true; }
  if (uiPrefs.getBytes("konum", d, sizeof d) == sizeof d) { konumLat = d[0]; konumLon = d[1]; konumKayitli = true; }
  if (uiPrefs.getBytes("baro", &baro, sizeof baro) != sizeof baro || baro.n > 8 || baro.i > 7) memset(&baro, 0, sizeof baro);
  Serial.printf("[yol] %.1f km, ev %s\n", yolK.mesafeM / 1000.0, evVar ? "kayitli" : "yok");
}

// Son bilinen konum (canli ya da kayitli)
bool konumBilinen(double &lat, double &lon) {
  if (!konumVar && !konumKayitli) return false;
  lat = konumLat; lon = konumLon;
  return true;
}

// 2000-01-01'den beri dakika (GPS saati, UTC)
static uint32_t gpsDakika(const GpsOrnek &o) {
  int y = o.yil; unsigned m = o.ay, d = o.gun;
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  int32_t gun = era * 146097 + (int32_t)doe - 719468 - 10957;     // 1970 -> 2000
  return (uint32_t)gun * 1440u + o.saat * 60u + o.dakika;
}

static void gunesHesapla(const GpsOrnek &o) {
  uint32_t gun = (uint32_t)o.yil * 400u + o.ay * 32u + o.gun;
  if (gun == gunesGun) return;
  gunesGun = gun;
  float d, b;
  if (gunesSaatleri(konumLat, konumLon, o.yil, o.ay, o.gun, d, b)) {
    dogusDk = ((int)lroundf(d * 60.0f) + 180 + 2880) % 1440;
    batisDk = ((int)lroundf(b * 60.0f) + 180 + 2880) % 1440;
  } else {
    dogusDk = batisDk = -1;
  }
}

// Deniz seviyesi basinci: BME280, yoksa motor dururken olculen MAP. 10 sn'de bir bakilir.
static void baroGuncelle(const GpsOrnek &o) {
  unsigned long now = millis();
  if (now - baroKontrolMs < 10000) return;
  baroKontrolMs = now;
  if (!rakimVar || !o.zamanGecerli) return;
  float istasyon = NAN;
  if (bmeVar && !isnan(disBasincHpa)) istasyon = disBasincHpa;
  else if (atmOlcumMs != 0 && now - atmOlcumMs < 15000) istasyon = atmKpa * 10.0f;
  if (isnan(istasyon)) return;
  baroSonHpa = denizSeviyesiHpa(istasyon, rakimM);
  baroSonDk  = gpsDakika(o);
  uint8_t son = (baro.i + 7) % 8;
  if (baro.n == 0 || baroSonDk - baro.dk[son] >= 30) {
    baro.dk[baro.i] = baroSonDk;
    baro.hpa[baro.i] = baroSonHpa;
    baro.i = (baro.i + 1) % 8;
    if (baro.n < 8) baro.n++;
    uiPrefs.putBytes("baro", &baro, sizeof baro);
  }
}

// 2: bilinmiyor, +1 yukseliyor, 0 sabit, -1 dusuyor (3 saat oncesine en yakin kayit, 1..12 saat)
static int8_t baroEgilim() {
  if (isnan(baroSonHpa)) return 2;
  int sec = -1;
  float secSaat = 0, enIyi = 1e9f;
  for (uint8_t k = 0; k < baro.n; k++) {
    float saat = (float)(int32_t)(baroSonDk - baro.dk[k]) / 60.0f;
    if (saat >= 1.0f && saat <= 12.0f && fabsf(saat - 3.0f) < enIyi) { enIyi = fabsf(saat - 3.0f); sec = k; secSaat = saat; }
  }
  if (sec < 0) return 2;
  return basincEgilim(baroSonHpa, baro.hpa[sec], secSaat);
}

// Her GPS cozumu
void yolOrnek(const GpsOrnek &o) {
  static uint32_t sonT = 0;
  static bool sonVar = false;
  if (!o.fix) { sonVar = false; return; }

  if (sonVar) {
    uint32_t dt = o.iTOW - sonT;              // hafta donusunde cok buyuk -> atlanir
    if (dt > 0 && dt <= 2000) {
      float kmh = o.hizMs * 3.6f;
      if (kmh >= 3.0f) { yolK.mesafeM += o.hizMs * dt / 1000.0; yolK.hareketMs += dt; }
      else             yolK.durmaMs += dt;
      if (o.sAccMs < 1.0f && kmh > yolK.maksKmh) yolK.maksKmh = kmh;
      yolKirli = true;
    }
  }
  sonT = o.iTOW;
  sonVar = true;

  unsigned long now = millis();
  konumLat = o.enlem; konumLon = o.boylam; konumVar = true; konumMs = now;
  if (o.hizMs * 3.6f >= 5.0f) { yonDerece = o.yonDerece; yonVar = true; yonMs = now; }
  if (o.vAccM < 15.0f) {
    rakimM = o.rakimM; rakimVar = true;
    if (isnan(yolK.maksRakim) || rakimM > yolK.maksRakim) { yolK.maksRakim = rakimM; yolKirli = true; }
  }
  if (o.zamanGecerli) { gunesHesapla(o); baroGuncelle(o); }
}

// loop'tan: yolculuk dakikada bir, konum 10 dk'da bir NVS'e
void yolKaydet(unsigned long now) {
  if (yolKirli && now - yolKayitMs >= 60000) {
    yolKayitMs = now;
    yolKirli = false;
    uiPrefs.putBytes("yol", &yolK, sizeof yolK);
  }
  if (konumVar && (konumKayitMs == 0 || now - konumKayitMs >= 600000)) {
    konumKayitMs = now;
    double d[2] = { konumLat, konumLon };
    uiPrefs.putBytes("konum", d, sizeof d);
    konumKayitli = true;
  }
  if (konumVar && (long)(now - konumMs) > 30000) { konumVar = false; rakimVar = false; }   // fix gitti (konumMs now'dan yeni olabilir)

  // Buzlanma: hangi sayfa acik olursa olsun bir kez bip (5 C'ye isinirsa yeniden kurulur)
  static unsigned long buzMs = 0;
  if (now - buzMs >= 2000) {
    buzMs = now;
    uint8_t kaynak;
    float t = havaSicaklik(kaynak);
    if (!isnan(t) && t <= 3.0f && !buzUyarildi) { buzUyarildi = true; bipCal(2, 120, 120); Serial.printf("[hava] buzlanma %.1f C\n", t); }
    if (!isnan(t) && t >= 5.0f) buzUyarildi = false;
  }
}

// Dis sicaklik: once sensor (BME280), yoksa 2 saatten taze internet verisi. kaynak 1 sensor, 2 internet, 0 yok
float havaSicaklik(uint8_t &kaynak) {
  kaynak = 0;
  if (bmeVar && !isnan(disSicaklik)) { kaynak = 1; return disSicaklik; }
  if (havaNet.gecerli && havaNetMs != 0 && millis() - havaNetMs < 2UL * 3600000UL) { kaynak = 2; return havaNet.sicaklikC; }
  return NAN;
}

// Kartlara uzun basis: YOLCULUK sifirla, RAKIM evi kaydet
bool yolUzunBasis(int16_t x, int16_t y) {
  int8_t k = kartAt(x, y);
  if (k == 0) {
    yolSifirlaKayit();
    uiPrefs.putBytes("yol", &yolK, sizeof yolK);
    yolKirli = false;
    bipCal(1, 120, 0);
    Serial.println("[yol] sifirlandi");
    return true;
  }
  if (k == 2) {                       // hava durumunu simdi yenile
    havaYenile();
    bipCal(1, 80, 0);
    return true;
  }
  if (k == 1) {
    if (!konumVar) { bipCal(1, 400, 0); return true; }     // konum yok: uzun bip
    evLat = konumLat; evLon = konumLon; evVar = true;
    double d[2] = { evLat, evLon };
    uiPrefs.putBytes("ev", d, sizeof d);
    bipCal(2, 80, 80);
    Serial.printf("[yol] ev kaydedildi %.5f %.5f\n", evLat, evLon);
    return true;
  }
  return false;
}

// Pusula halkasindaki isaret: SP+1 x, SP+2 y (isaret 32 px, merkezi halkada)
static void halkaKonum(uint16_t sp, float derece) {
  float a = derece * (float)M_PI / 180.0f;
  uint16_t xy[2] = { (uint16_t)lroundf(PUSULA_CX + PUSULA_R * sinf(a) - 16), (uint16_t)lroundf(PUSULA_CY - PUSULA_R * cosf(a) - 16) };
  yazBlokD(sp + 1, xy, 2);
}

void yolculukGuncelle() {
  unsigned long now = millis();

  // YOLCULUK
  float mesafe = (float)(yolK.mesafeM / 1000.0) * (birimUS ? KM_MI : 1.0f);
  yazD(VP_YOL_KART0_BIRIM, birimUS ? 1 : 0);
  if (mesafe < 1000.0f) { haneler(SP_YOL_KART0_DEGER_P12, 3, 1); yazD(VP_YOL_KART0_DEGER, (uint16_t)lroundf(mesafe * 10)); }
  else                  { haneler(SP_YOL_KART0_DEGER_P12, 4, 0); yazD(VP_YOL_KART0_DEGER, (uint16_t)min(9999L, lroundf(mesafe))); }
  uint32_t dk = yolK.hareketMs / 60000;
  yazD(VP_YOL_SURE_SAAT, (uint16_t)min<uint32_t>(dk / 60, 99));
  yazD(VP_YOL_SURE_DK0, (dk % 60) / 10);
  yazD(VP_YOL_SURE_DK1, dk % 10);
  float ort = yolK.hareketMs > 60000 ? (float)(yolK.mesafeM / 1000.0) / (yolK.hareketMs / 3600000.0f) : 0.0f;
  yazD(VP_YOL_ORT, (uint16_t)lroundf(hizGoster(ort)));
  yazD(VP_YOL_MAKS, (uint16_t)lroundf(hizGoster(yolK.maksKmh)));
  yazD(VP_YOL_HIZ_BIRIM, birimUS ? 1 : 0);

  // RAKIM ve eve uzaklik
  float rk = birimUS ? 3.28084f : 1.0f;
  yazD(VP_YOL_KART1_BIRIM, birimUS ? 1 : 0);
  yazD(VP_YOL_KART1_TIRE, rakimVar ? 0 : 1);
  yazD(VP_YOL_KART1_DEGER, rakimVar ? i16(lroundf(rakimM * rk)) : 0);
  yazD(VP_YOL_KART1_PIK, isnan(yolK.maksRakim) ? 0 : i16(lroundf(yolK.maksRakim * rk)));
  double lat, lon;
  bool konum = konumBilinen(lat, lon);
  if (evVar && konum) {
    float km = (float)(mesafeM(lat, lon, evLat, evLon) / 1000.0) * (birimUS ? KM_MI : 1.0f);
    yazD(VP_EV_IPUCU, 0);
    yazD(VP_EV_BIRIM, birimUS ? 1 : 0);
    yazD(VP_EV_MESAFE, (uint16_t)constrain(lroundf(km * 10), 0L, 65535L));
  } else {
    yazD(VP_EV_IPUCU, 1);
  }

  // Pusula
  if (yonVar && now - yonMs < 60000) {
    yazD(VP_YON_HARF, yonSekiz(yonDerece) + 1);
    yazD(VP_YON_DERECE, (uint16_t)(lroundf(yonDerece) % 360));
    yazD(VP_YON_KAPAK, 0);
    halkaKonum(SP_YON_ISARET_P12, yonDerece);
    yazD(VP_YON_ISARET, (uint16_t)(lroundf(yonDerece / 10.0f) % 36));
  } else {
    yazD(VP_YON_HARF, 9);
    yazD(VP_YON_KAPAK, 1);
    yazD(VP_YON_ISARET, 99);
  }
  if (evVar && konum && mesafeM(lat, lon, evLat, evLon) > 50.0) {
    halkaKonum(SP_EV_ISARET_P12, kerterizDerece(lat, lon, evLat, evLon));
    yazD(VP_EV_ISARET, 1);
  } else {
    yazD(VP_EV_ISARET, 0);
  }

  // HAVA: sicaklik (sensor > internet), buzlanma
  bool  netTaze = havaNet.gecerli && havaNetMs != 0 && now - havaNetMs < 2UL * 3600000UL;
  uint8_t kaynak;
  float t = havaSicaklik(kaynak);
  bool buz = !isnan(t) && t <= 3.0f;
  yazD(VP_YOL_KART2_ETIKET, buz ? 0 : 1);          // 0 BUZLANMA, 1 HAVA
  yazD(VP_YOL_KART2_KAPAK, buz ? 1 : 0);
  yazD(VP_YOL_KART2_BIRIM, birimUS ? 1 : 0);
  yazD(VP_YOL_KART2_TIRE, isnan(t) ? 1 : 0);
  yazD(VP_YOL_KART2_DEGER, isnan(t) ? 0 : i16(lroundf(sicaklikGoster(t))));
  yazD(VP_HAVA_KAYNAK, kaynak);
  if (netTaze) {
    uint8_t k = havaIkon(havaNet.kod);
    bool gece = !havaNet.gunduz;
    yazD(VP_HAVA_IKON, k == 0 ? (gece ? 9 : 1) : k == 1 ? (gece ? 10 : 2) : k + 1);
  } else {
    yazD(VP_HAVA_IKON, 0);
  }
  if (netTaze && havaNet.yagisIhtimali <= 100) { yazD(VP_HAVA_YAGIS, havaNet.yagisIhtimali); yazD(VP_HAVA_YAGIS_TIRE, 0); }
  else                                          yazD(VP_HAVA_YAGIS_TIRE, 1);

  // Basinc (deniz seviyesi) ve egilim
  if (!isnan(baroSonHpa)) {
    yazD(VP_BASINC_TIRE, 0);
    yazD(VP_BASINC_BIRIM, birimUS ? 1 : 0);
    if (birimUS) { haneler(SP_BASINC_P12, 2, 2); yazD(VP_BASINC, (uint16_t)lroundf(baroSonHpa * 0.02953f * 100)); }
    else         { haneler(SP_BASINC_P12, 4, 0); yazD(VP_BASINC, (uint16_t)lroundf(baroSonHpa)); }
    int8_t e = baroEgilim();
    yazD(VP_BASINC_EGILIM, e == 2 ? 0 : e > 0 ? 1 : e == 0 ? 2 : 3);
  } else {
    yazD(VP_BASINC_TIRE, 1);
    yazD(VP_BASINC_EGILIM, 0);
  }

  // Gun dogumu / batimi
  if (dogusDk >= 0 && batisDk >= 0) {
    uint16_t s[8] = { (uint16_t)(dogusDk / 600), (uint16_t)(dogusDk / 60 % 10), (uint16_t)(dogusDk % 60 / 10), (uint16_t)(dogusDk % 10),
                      (uint16_t)(batisDk / 600), (uint16_t)(batisDk / 60 % 10), (uint16_t)(batisDk % 60 / 10), (uint16_t)(batisDk % 10) };
    yazBlokD(VP_GUNES_DOGUS0, s, 8);
    yazD(VP_GUNES_TIRE, 0);
  } else {
    yazD(VP_GUNES_TIRE, 1);
  }
}
