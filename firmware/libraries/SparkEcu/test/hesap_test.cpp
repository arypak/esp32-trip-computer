// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  SparkHesap birim testleri (bilgisayarda): ./hesap_test.sh
//  Hata varsa cikis kodu 1.
//
//  Beklenen gunes saatleri ve kerteriz baska bir yontemle (Astronomical
//  Almanac dusuk hassasiyet + yildiz zamani; 3B vektor ve WGS84 Vincenty)
//  ayrica hesaplandi. Istanbul'da Aralik dogusu 05:17 UTC = 08:17 yerel:
//  Turkiye 2016'dan beri kisin de UTC+3 (eski tablolar 07:13 EET der).
// ════════════════════════════════════════════════════════════════

#include "SparkHesap.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int toplam = 0;
static int hata = 0;


static void yakin(const char *ad, double deger, double beklenen, double tol) {
  toplam++;
  bool ok = fabs(deger - beklenen) <= tol;                    // NAN -> hata
  if (!ok) hata++;
  printf("%s %-44s %12.4f   (beklenen %.4f +-%g)\n", ok ? "OK  " : "HATA", ad, deger, beklenen, tol);
}


static void dogru(const char *ad, bool kosul) {
  toplam++;
  if (!kosul) hata++;
  printf("%s %s\n", kosul ? "OK  " : "HATA", ad);
}


static const char *ss(float saat, char *buf) {                // 5.2828 -> "05:16:58"
  if (isnan(saat)) return strcpy(buf, "--:--:--");
  long s = lround(saat * 3600.0);
  snprintf(buf, 16, "%02ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60);
  return buf;
}


// Gunes saatini dakika toleransiyla kontrol eder, HH:MM:SS de basar
static void saatYakin(const char *ad, float deger, float beklenen, float tolDk) {
  char a[16], b[16];
  toplam++;
  float fark = fabsf(deger - beklenen);
  if (fark > 12.0f) fark = 24.0f - fark;                       // gece yarisi sarmasi
  bool ok = fark * 60.0f <= tolDk;
  if (!ok) hata++;
  printf("%s %-44s %s UTC  (beklenen %s +-%g dk, fark %.2f dk)\n",
         ok ? "OK  " : "HATA", ad, ss(deger, a), ss(beklenen, b), (double)tolDk, (double)(fark * 60.0f));
}


static void le16(uint8_t *p, int v) {
  uint16_t u = (uint16_t)v;
  p[0] = (uint8_t)(u & 0xFF);
  p[1] = (uint8_t)(u >> 8);
}


// ---------------- GUNES ----------------

static void gunesTest() {
  printf("\n--- gunes ---\n");
  float d, b;

  bool ok = gunesSaatleri(41.0082, 28.9784, 2026, 12, 9, d, b);
  dogru("Istanbul 2026-12-09 dogus/batis var", ok);
  saatYakin("Istanbul 2026-12-09 dogus (yerel 08:17)", d, 5.2828f, 3);
  saatYakin("Istanbul 2026-12-09 batis (yerel 17:36)", b, 14.5934f, 3);
  float yuk = gunesYukseklik(41.0082, 28.9784, 2026, 12, 9, d);
  yakin("Istanbul dogus anindaki yukseklik", yuk, -0.44, 0.1);

  ok = gunesSaatleri(39.93, 32.86, 2026, 6, 21, d, b);
  dogru("Ankara 2026-06-21 dogus/batis var", ok);
  saatYakin("Ankara 2026-06-21 dogus (02:20)", d, 2.3350f, 3);
  saatYakin("Ankara 2026-06-21 batis (17:20)", b, 17.3439f, 3);

  // Istanbul yaz gun donumu ogle yuksekligi: 90 - 41.01 + 23.44 = 72.43
  float enYuk = -90.0f, enSaat = 0.0f;
  for (int dk = 0; dk < 1440; dk++) {
    float y = gunesYukseklik(41.0082, 28.9784, 2026, 6, 21, dk / 60.0f);
    if (y > enYuk) { enYuk = y; enSaat = dk / 60.0f; }
  }
  yakin("Istanbul 2026-06-21 ogle yuksekligi", enYuk, 72.43, 0.05);
  saatYakin("Istanbul 2026-06-21 ogle ani", enSaat, 10.1f, 2);
  ok = gunesSaatleri(41.0082, 28.9784, 2026, 6, 21, d, b);
  dogru("Istanbul 2026-06-21 dogus/batis var", ok);
  saatYakin("Istanbul ogle = (dogus + batis) / 2", (d + b) / 2.0f, enSaat, 2);

  // Uzak dogu: dogus onceki UTC gunune duser, 24'e gore sarilir
  ok = gunesSaatleri(35.68, 139.77, 2026, 12, 9, d, b);
  dogru("Tokyo 2026-12-09 var, dogus > batis (sarma)", ok && d > b);
  saatYakin("Tokyo 2026-12-09 dogus (yerel 06:38)", d, 21.6421f, 3);
  saatYakin("Tokyo 2026-12-09 batis (yerel 16:27)", b, 7.4577f, 3);

  // Kutup gecesi / gunu (Tromso 69.65 K)
  ok = gunesSaatleri(69.65, 18.96, 2026, 12, 21, d, b);
  dogru("Tromso 2026-12-21 kutup gecesi -> false, NAN", !ok && isnan(d) && isnan(b));
  yuk = gunesYukseklik(69.65, 18.96, 2026, 12, 21, 10.75f);
  dogru("Tromso aralik oglede gunes ufkun altinda", yuk < 0.0f);
  yakin("Tromso 2026-12-21 ogle yuksekligi", yuk, 90.0 - 69.65 - 23.44 + 0.0, 0.5);
  ok = gunesSaatleri(69.65, 18.96, 2026, 6, 21, d, b);
  dogru("Tromso 2026-06-21 kutup gunu -> false", !ok);
  yuk = gunesYukseklik(69.65, 18.96, 2026, 6, 21, 22.75f);
  dogru("Tromso haziran gece yarisi gunes ufkun ustunde", yuk > 0.0f);

  dogru("gecersiz koordinat (NAN) -> false", !gunesSaatleri(NAN, 0.0, 2026, 1, 1, d, b));
  dogru("gunesYukseklik(NAN) -> NAN", isnan(gunesYukseklik(NAN, 0.0, 2026, 1, 1, 12.0f)));
}


// ---------------- KONUM ----------------

static void konumTest() {
  printf("\n--- konum ---\n");
  yakin("Istanbul-Ankara mesafe (km)", mesafeM(41.0082, 28.9784, 39.9334, 32.8597) / 1000.0, 350.0, 2.0);
  yakin("Istanbul-Ankara mesafe (m), bagimsiz", mesafeM(41.0082, 28.9784, 39.9334, 32.8597), 349356.2, 1.0);
  // Buyuk daire baslangic kerterizi 108.7 (WGS84: 108.66, loksodrom: 110.0)
  yakin("Istanbul->Ankara kerteriz", kerterizDerece(41.0082, 28.9784, 39.9334, 32.8597), 108.735, 0.5);
  yakin("Ankara->Istanbul kerteriz", kerterizDerece(39.9334, 32.8597, 41.0082, 28.9784), 291.27, 0.5);
  yakin("ayni nokta mesafe", mesafeM(41.0, 29.0, 41.0, 29.0), 0.0, 1e-9);
  yakin("ayni nokta kerteriz", kerterizDerece(41.0, 29.0, 41.0, 29.0), 0.0, 1e-9);
  float sifir = kerterizDerece(-33.0, 0.0, -33.0, -0.0);
  dogru("ayni nokta, boylam -0: +0 doner (-0 degil)", sifir == 0.0f && !signbit(sifir));
  // GPS'te ardisik iki fix: 41 K'de ~0.84 m dogu / 1.1 m kuzey
  yakin("1 m dogudaki nokta kerterizi", kerterizDerece(41.0, 29.0, 41.0, 29.00001), 90.0, 0.001);
  yakin("1 m dogudaki nokta mesafesi (m)", mesafeM(41.0, 29.0, 41.0, 29.00001), 0.8391999, 1e-6);
  yakin("1.1 m kuzeydeki nokta kerterizi", kerterizDerece(41.0, 29.0, 41.00001, 29.0), 0.0, 1e-6);
  yakin("ekvatorda 1 derece boylam (m)", mesafeM(0, 0, 0, 1), 111195.08, 0.05);
  yakin("antipod (m) = pi * R", mesafeM(0, 0, 0, 180), 20015114.0, 2.0);
  yakin("kuzey", kerterizDerece(40, 30, 41, 30), 0.0, 1e-4);
  yakin("dogu (ekvator)", kerterizDerece(0, 30, 0, 31), 90.0, 1e-4);
  yakin("guney", kerterizDerece(41, 30, 40, 30), 180.0, 1e-4);
  yakin("bati (ekvator)", kerterizDerece(0, 31, 0, 30), 270.0, 1e-4);
  yakin("180. meridyeni gecen dogu", kerterizDerece(0, 179.5, 0, -179.5), 90.0, 1e-4);
  // -0.0000057 derece: double'da 359.9999943, float'ta 360.0'a yuvarlanir
  float kb = kerterizDerece(0, 0, 1, -1e-7);
  dogru("kerteriz float'ta 360 olmaz (0'a sarar)", kb >= 0.0f && kb < 360.0f);

  struct { float d; uint8_t y; } yonler[] = {
    { 0.0f, 0 }, { 22.4f, 0 }, { 22.5f, 1 }, { 22.6f, 1 }, { 67.6f, 2 }, { 135.0f, 3 },
    { 180.0f, 4 }, { 225.0f, 5 }, { 270.0f, 6 }, { 315.0f, 7 }, { 337.4f, 7 },
    { 337.6f, 0 }, { 359.9f, 0 }, { 360.0f, 0 }, { 450.0f, 2 }, { -22.4f, 0 },
    { -22.6f, 7 }, { -90.0f, 6 }, { 719.9f, 0 },
  };
  for (auto &t : yonler) {
    char ad[48];
    uint8_t y = yonSekiz(t.d);
    snprintf(ad, sizeof ad, "yonSekiz(%.1f) = %u", (double)t.d, y);
    dogru(ad, y == t.y);
  }
  dogru("yonSekiz(NAN) = 0", yonSekiz(NAN) == 0);
}


// ---------------- BAROMETRE ----------------

static void barometreTest() {
  printf("\n--- barometre ---\n");
  double ref = 950.0 / pow(1.0 - 540.0 / 44330.77, 5.255877);   // 1013.209
  yakin("950 hPa @ 540 m -> deniz seviyesi", denizSeviyesiHpa(950.0f, 540.0f), ref, 0.02);
  yakin("950 hPa @ 540 m ~ 1013", denizSeviyesiHpa(950.0f, 540.0f), 1013.0, 0.5);
  yakin("1013.25 hPa @ 0 m", denizSeviyesiHpa(1013.25f, 0.0f), 1013.25, 1e-3);
  yakin("Olu Deniz -430 m", denizSeviyesiHpa(1065.0f, -430.0f), 1065.0 / pow(1.0 + 430.0 / 44330.77, 5.255877), 0.02);
  dogru("gecersiz yukseklik (50 km) -> NAN", isnan(denizSeviyesiHpa(1.0f, 50000.0f)));

  dogru("egilim +2 hPa / 3 sa -> +1", basincEgilim(1015.0f, 1013.0f, 3.0f) == 1);
  dogru("egilim -2 hPa / 3 sa -> -1", basincEgilim(1011.0f, 1013.0f, 3.0f) == -1);
  dogru("egilim +1 hPa / 3 sa -> 0", basincEgilim(1014.0f, 1013.0f, 3.0f) == 0);
  dogru("egilim tam +1.5 hPa / 3 sa -> +1", basincEgilim(1014.5f, 1013.0f, 3.0f) == 1);
  dogru("egilim tam -1.5 hPa / 3 sa -> -1", basincEgilim(1011.5f, 1013.0f, 3.0f) == -1);
  dogru("egilim +0.6 hPa / 1 sa -> +1 (esik 0.5)", basincEgilim(1013.6f, 1013.0f, 1.0f) == 1);
  dogru("egilim +0.4 hPa / 1 sa -> 0", basincEgilim(1013.4f, 1013.0f, 1.0f) == 0);
  dogru("egilim -2.9 hPa / 6 sa -> 0 (esik 3)", basincEgilim(1010.1f, 1013.0f, 6.0f) == 0);
  dogru("egilim -3.1 hPa / 6 sa -> -1", basincEgilim(1009.9f, 1013.0f, 6.0f) == -1);
  dogru("egilim +7 hPa / 12 sa -> +1 (esik 6)", basincEgilim(1020.0f, 1013.0f, 12.0f) == 1);
  dogru("saatFark 0.5 -> 0", basincEgilim(1020.0f, 1013.0f, 0.5f) == 0);
  dogru("saatFark 12.5 -> 0", basincEgilim(1020.0f, 1013.0f, 12.5f) == 0);
  dogru("saatFark NAN -> 0", basincEgilim(1020.0f, 1013.0f, NAN) == 0);
  dogru("basinc NAN -> 0", basincEgilim(NAN, 1013.0f, 3.0f) == 0);
}


// ---------------- OPEN-METEO ----------------

// Gorevdeki ornek cevap (current_units'ta derece isareti UTF-8: C2 B0)
static const char *ORNEK =
  R"({"latitude":41.0,"longitude":29.0,"generationtime_ms":0.05,"utc_offset_seconds":0,"timezone":"GMT","timezone_abbreviation":"GMT","elevation":38.0,
 "current_units":{"time":"iso8601","interval":"seconds","temperature_2m":")" "\xC2\xB0" R"(C","weather_code":"wmo code","wind_speed_10m":"km/h","precipitation":"mm","is_day":""},
 "current":{"time":"2026-12-09T03:00","interval":900,"temperature_2m":7.3,"weather_code":3,"wind_speed_10m":12.4,"precipitation":0.0,"is_day":0},
 "hourly_units":{"time":"iso8601","precipitation_probability":"%"},
 "hourly":{"time":["2026-12-09T03:00","2026-12-09T04:00","2026-12-09T05:00"],"precipitation_probability":[10,35,null]}})";

// Farkli sira, eksi sicaklik, hourly yok
static const char *SIRA =
  R"({"current":{"is_day":1,"precipitation":0.4,"weather_code":71,"temperature_2m":-3.6,"wind_speed_10m":25,"time":"2026-12-09T06:00","interval":900},
"current_units":{"temperature_2m":"C","is_day":""},"latitude":39.93,"longitude":32.86})";

// Tuzaklar: current_units'ta sayilar, ic ice "current", kacisli tirnak ve
// parantezli dizgi, bosluk / satir sonu, us'lu sayi, null ruzgar, is_day false,
// hourly dizisi tamamen null
static const char *TUZAK =
  R"(  { "current_units" : { "temperature_2m" : 99, "weather_code" : 99, "is_day" : 1 },
    "note" : "a \"current\": {\"temperature_2m\": 55} ] }",
    "extra" : { "current" : { "temperature_2m" : 55, "weather_code" : 0 }, "list" : [ [1, {"a": "}"}], 2 ] },
    "current" :
    {
      "temperature_2m" : 1.25e1 ,
      "weather_code" : 95.0,
      "wind_speed_10m" : null,
      "precipitation" : 2.5E-1,
      "is_day" : false
    },
    "hourly" : { "precipitation_probability" : [ null , null ] }
  }
)";


static void havaKontrol(const char *ad, const HavaDurumu &h, float sicaklik, uint16_t kod,
                        float ruzgar, float yagis, uint8_t ihtimal, bool gunduz) {
  char t[96];
  snprintf(t, sizeof t, "%s: gecerli", ad);              dogru(t, h.gecerli);
  snprintf(t, sizeof t, "%s: sicaklik", ad);             yakin(t, h.sicaklikC, sicaklik, 1e-4);
  snprintf(t, sizeof t, "%s: kod = %u", ad, h.kod);      dogru(t, h.kod == kod);
  snprintf(t, sizeof t, "%s: ruzgar", ad);
  if (isnan(ruzgar)) dogru(t, isnan(h.ruzgarKmh)); else yakin(t, h.ruzgarKmh, ruzgar, 1e-4);
  snprintf(t, sizeof t, "%s: yagis", ad);
  if (isnan(yagis)) dogru(t, isnan(h.yagisMm)); else yakin(t, h.yagisMm, yagis, 1e-4);
  snprintf(t, sizeof t, "%s: yagis ihtimali = %u", ad, h.yagisIhtimali);
  dogru(t, h.yagisIhtimali == ihtimal);
  snprintf(t, sizeof t, "%s: gunduz = %d", ad, h.gunduz); dogru(t, h.gunduz == gunduz);
}


static void openMeteoTest() {
  printf("\n--- open-meteo ---\n");
  char url[256];

  bool ok = openMeteoUrl(url, sizeof url, 41.0082, 28.9784);
  printf("     URL (%zu karakter): %s\n", strlen(url), url);
  dogru("URL 256 byte'a sigdi", ok && strlen(url) < sizeof url);
  dogru("URL birebir", strcmp(url,
        "https://api.open-meteo.com/v1/forecast?latitude=41.01&longitude=28.98"
        "&current=temperature_2m,weather_code,wind_speed_10m,precipitation,is_day"
        "&hourly=precipitation_probability&forecast_hours=3&timezone=UTC") == 0);
  ok = openMeteoUrl(url, sizeof url, -33.8688, 151.2093);
  dogru("eksi enlem: latitude=-33.87&longitude=151.21", ok && strstr(url, "latitude=-33.87&longitude=151.21&"));
  ok = openMeteoUrl(url, sizeof url, -0.004, -179.999);
  dogru("-0.004 -> 0.00 (eksi sifir yok), -179.999 -> -180.00",
        ok && strstr(url, "latitude=0.00&longitude=-180.00&"));
  ok = openMeteoUrl(url, sizeof url, 5.0, -7.05);
  dogru("5 -> 5.00, -7.05 -> -7.05", ok && strstr(url, "latitude=5.00&longitude=-7.05&"));
  size_t gerek = strlen("https://api.open-meteo.com/v1/forecast?latitude=41.01&longitude=28.98"
                        "&current=temperature_2m,weather_code,wind_speed_10m,precipitation,is_day"
                        "&hourly=precipitation_probability&forecast_hours=3&timezone=UTC") + 1;
  ok = openMeteoUrl(url, gerek, 41.0082, 28.9784);
  dogru("tam sigan tampon -> true", ok);
  ok = openMeteoUrl(url, gerek - 1, 41.0082, 28.9784);
  dogru("1 byte kucuk tampon -> false, bos dizgi", !ok && url[0] == 0);
  dogru("gecersiz enlem 91 -> false", !openMeteoUrl(url, sizeof url, 91.0, 0.0));
  dogru("NAN boylam -> false", !openMeteoUrl(url, sizeof url, 41.0, NAN));
  dogru("n = 0 -> false", !openMeteoUrl(url, 0, 41.0, 29.0));

  HavaDurumu h;
  memset(&h, 0, sizeof h);
  ok = openMeteoCoz(ORNEK, h);
  dogru("ornek cevap cozuldu", ok);
  havaKontrol("ornek", h, 7.3f, 3, 12.4f, 0.0f, 35, false);

  memset(&h, 0, sizeof h);
  ok = openMeteoCoz(SIRA, h);
  dogru("farkli sira cozuldu", ok);
  havaKontrol("sira", h, -3.6f, 71, 25.0f, 0.4f, 255, true);

  memset(&h, 0, sizeof h);
  ok = openMeteoCoz(TUZAK, h);
  dogru("tuzakli cevap cozuldu", ok);
  havaKontrol("tuzak", h, 12.5f, 95, NAN, 0.25f, 255, false);

  // Basarisizliklar: false ve h degismez
  const char *bozuklar[] = {
    "",
    "merhaba",
    "{}",
    R"({"error":true,"reason":"Latitude must be in range of -90 to 90. Given: 91.0."})",
    R"({"current":{"temperature_2m":null,"weather_code":3}})",
    R"({"current":{"temperature_2m":"7.3","weather_code":3}})",
    R"({"current":{"temperature_2m":7.3}})",
    R"({"current":{"temperature_2m":7.3,"weather_code":-1}})",
    R"({"current":{"temperature_2m":7.3,"weather_code":70000}})",
    R"({"current":{"temperature_2m":1e99,"weather_code":3}})",
    R"({"current_units":{"temperature_2m":7.3,"weather_code":3}})",
    R"({"current":[7.3,3]})",
    R"({"current":{"temperature_2m":7.3,"weather_code":3)",          // yarim: "35" olabilirdi
    R"({"current":{"temperature_2m":12abc,"weather_code":3}})",
    R"({"a":"kapanmayan dizgi, "current":{"temperature_2m":7.3,"weather_code":3}})",
  };
  int i = 0;
  for (const char *j : bozuklar) {
    HavaDurumu eski;
    memset(&eski, 0, sizeof eski);
    eski.gecerli = true;
    eski.sicaklikC = 21.5f;
    eski.kod = 61;
    eski.yagisIhtimali = 42;
    HavaDurumu k = eski;
    char ad[64];
    snprintf(ad, sizeof ad, "bozuk cevap %d -> false, h degismedi", i++);
    bool sonuc = openMeteoCoz(j, k);
    bool ayni = k.gecerli == eski.gecerli && k.sicaklikC == eski.sicaklikC && k.kod == eski.kod &&
                k.ruzgarKmh == eski.ruzgarKmh && k.yagisMm == eski.yagisMm &&
                k.yagisIhtimali == eski.yagisIhtimali && k.gunduz == eski.gunduz;
    dogru(ad, !sonuc && ayni);
  }
  dogru("nullptr -> false", !openMeteoCoz(nullptr, h));

  // Ornegin "current" icinden kesilmis hali (HTTP tamponu kucuk kalmis)
  char kesik[2048];
  const char *cur = strstr(ORNEK, "\"current\":{");
  size_t kes = (size_t)(strstr(cur, "\"weather_code\"") - ORNEK);
  memcpy(kesik, ORNEK, kes);
  kesik[kes] = 0;
  dogru("weather_code'dan once kesik -> false", !openMeteoCoz(kesik, h));

  // "hourly" icinden kesilmis: current saglam, ihtimal yok
  kes = (size_t)(strstr(ORNEK, "\"hourly\":{") - ORNEK) + 20;
  memcpy(kesik, ORNEK, kes);
  kesik[kes] = 0;
  memset(&h, 0, sizeof h);
  ok = openMeteoCoz(kesik, h);
  dogru("hourly'de kesik -> true, sicaklik 7.3, ihtimal 255",
        ok && fabsf(h.sicaklikC - 7.3f) < 1e-4f && h.yagisIhtimali == 255);

  // Dizi sayinin ortasinda kesik ("95" yerine "9"): yarim sayi sayilmaz
  ok = openMeteoCoz(R"({"current":{"temperature_2m":0,"weather_code":0},"hourly":{"precipitation_probability":[1,9)", h);
  dogru("dizi [1,9 diye kesik -> 1 (yarim 9 atlandi)", ok && h.yagisIhtimali == 1);

  // Ihtimal 0..100'e kirpilir, ondalik yuvarlanir; dizide dizgi / bos dizi
  ok = openMeteoCoz(R"({"current":{"temperature_2m":0,"weather_code":0},"hourly":{"precipitation_probability":[-5,"x",99.6,150]}})", h);
  dogru("ihtimal kirpma: [-5,\"x\",99.6,150] -> 100", ok && h.yagisIhtimali == 100);
  ok = openMeteoCoz(R"({"current":{"temperature_2m":0,"weather_code":0},"hourly":{"precipitation_probability":[0,49.5,7]}})", h);
  dogru("ihtimal yuvarlama: [0,49.5,7] -> 50", ok && h.yagisIhtimali == 50);
  ok = openMeteoCoz(R"({"current":{"temperature_2m":0,"weather_code":0},"hourly":{"precipitation_probability":[]}})", h);
  dogru("bos dizi -> 255", ok && h.yagisIhtimali == 255);
  ok = openMeteoCoz(R"({"current":{"temperature_2m":0,"weather_code":0,"is_day":true}})", h);
  dogru("is_day true -> gunduz", ok && h.gunduz);
  ok = openMeteoCoz(R"(HTTP/1.1 200 OK

{"current":{"temperature_2m":-0.5,"weather_code":45}})", h);
  dogru("JSON'dan onceki cop atlanir (-0.5, 45)", ok && fabsf(h.sicaklikC + 0.5f) < 1e-6f && h.kod == 45);

  struct { uint16_t k; uint8_t ikon; } ikonlar[] = {
    { 0, 0 }, { 1, 1 }, { 2, 1 }, { 3, 2 }, { 45, 3 }, { 48, 3 },
    { 51, 4 }, { 53, 4 }, { 55, 4 }, { 56, 4 }, { 57, 4 },
    { 61, 4 }, { 63, 4 }, { 65, 4 }, { 66, 4 }, { 67, 4 },
    { 71, 5 }, { 73, 5 }, { 75, 5 }, { 77, 5 },
    { 80, 6 }, { 81, 6 }, { 82, 6 }, { 85, 5 }, { 86, 5 },
    { 95, 7 }, { 96, 7 }, { 99, 7 }, { 4, 2 }, { 100, 2 }, { 65535, 2 },
  };
  bool hepsi = true;
  for (auto &t : ikonlar) {
    if (havaIkon(t.k) != t.ikon) {
      printf("     havaIkon(%u) = %u, beklenen %u\n", t.k, havaIkon(t.k), t.ikon);
      hepsi = false;
    }
  }
  dogru("havaIkon: 31 kod dogru grupta", hepsi);
}


// ---------------- BME280 / BMP280 ----------------

static void bmeTest() {
  printf("\n--- bme280 ---\n");

  // BMP280 veri sayfasi ornegi (3.12): kalibrasyon -> 0x88..0xA1 baytlari
  const int deg[12] = { 27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000 };
  uint8_t b88[26];
  memset(b88, 0, sizeof b88);
  for (int i = 0; i < 12; i++) le16(b88 + 2 * i, deg[i]);
  b88[25] = 75;                                                // 0xA1: dig_H1

  Bme280Kalib k;
  bme280KalibCoz(b88, nullptr, k);
  bool alanlar = k.dig_T1 == 27504 && k.dig_T2 == 26435 && k.dig_T3 == -1000 &&
                 k.dig_P1 == 36477 && k.dig_P2 == -10685 && k.dig_P3 == 3024 &&
                 k.dig_P4 == 2855 && k.dig_P5 == 140 && k.dig_P6 == -7 &&
                 k.dig_P7 == 15500 && k.dig_P8 == -14600 && k.dig_P9 == 6000 &&
                 k.dig_H1 == 75 && !k.nemVar;
  dogru("BMP280 kalibrasyon baytlari dogru cozuldu (isaretler dahil)", alanlar);

  float t, p, n;
  bme280Hesapla(k, 519888, 415148, 0, t, p, n);
  yakin("BMP280 ornek sicaklik (C)", t, 25.08, 0.005);
  yakin("BMP280 ornek basinc (hPa)", p, 1006.5327, 0.005);
  dogru("BMP280: nem NAN", isnan(n));

  // BME280 nem: tipik bir kartin kalibrasyonu H1=75 H2=362 H3=0 H4=313 H5=50 H6=30
  uint8_t be1[7];
  le16(be1, 362);                                              // E1, E2
  be1[2] = 0;                                                  // E3
  be1[3] = 313 >> 4;                                           // E4 = 0x13
  be1[4] = (uint8_t)(((50 & 0x0F) << 4) | (313 & 0x0F));       // E5 = 0x29
  be1[5] = 50 >> 4;                                            // E6 = 0x03
  be1[6] = 30;                                                 // E7
  bme280KalibCoz(b88, be1, k);
  dogru("BME280 nem kalibrasyonu: H2=362 H3=0 H4=313 H5=50 H6=30, nemVar",
        k.dig_H2 == 362 && k.dig_H3 == 0 && k.dig_H4 == 313 && k.dig_H5 == 50 &&
        k.dig_H6 == 30 && k.dig_H1 == 75 && k.nemVar);

  bme280Hesapla(k, 519888, 415148, 28000, t, p, n);
  yakin("BME280 sicaklik ayni kaldi", t, 25.08, 0.005);
  yakin("BME280 nem, adcH 28000 (%RH)", n, 43.86, 0.05);
  bme280Hesapla(k, 519888, 415148, 0, t, p, n);
  yakin("BME280 nem, adcH 0 -> 0'a kirpildi", n, 0.0, 0.0);
  bme280Hesapla(k, 519888, 415148, 65535, t, p, n);
  yakin("BME280 nem, adcH 65535 -> 100'e kirpildi", n, 100.0, 0.0);
  bool araliktaHep = true;
  for (int32_t a = 0; a <= 65535; a += 97) {
    bme280Hesapla(k, 519888, 415148, a, t, p, n);
    if (!(n >= 0.0f && n <= 100.0f)) araliktaHep = false;
  }
  dogru("BME280 nem tum adcH icin 0..100", araliktaHep);

  // Isaretli 12 bit H4 / H5 ve isaretli H6
  uint8_t be1b[7] = { 0x00, 0x80, 200, 0xF0, 0x7A, 0x80, 0xE2 };
  bme280KalibCoz(b88, be1b, k);
  dogru("negatif H2=-32768 H3=200 H4=-246 H5=-2041 H6=-30",
        k.dig_H2 == -32768 && k.dig_H3 == 200 && k.dig_H4 == -246 && k.dig_H5 == -2041 && k.dig_H6 == -30);

  // Okunmamis kalibrasyon
  bme280KalibCoz(nullptr, nullptr, k);
  bme280Hesapla(k, 519888, 415148, 28000, t, p, n);
  dogru("bos kalibrasyon -> T, P, nem NAN", isnan(t) && isnan(p) && isnan(n));
  bme280KalibCoz(b88, nullptr, k);
  k.dig_P1 = 0;
  bme280Hesapla(k, 519888, 415148, 0, t, p, n);
  dogru("dig_P1 = 0 -> basinc NAN, sicaklik var", isnan(p) && fabsf(t - 25.08f) < 0.005f);
}


static void yakitTest() {
  YakitKal k;
  dogru("yeni kalibrasyon: katsayi 1, referans yok", k.katsayi == 1.0f && !k.referans && k.dolum == 0);
  dogru("ilk tam dolum (referans yok) -> OLCUM_BASLADI", yakitDolum(k, 0.0f, 43.0f, 0.0f) == DOLUM_OLCUM_BASLADI && k.referans && k.dolum == 0);
  dogru("ikinci dolum (40 L olculdu, pompada 44) -> KALIBRE", yakitDolum(k, 40.0f, 44.0f, 500.0f) == DOLUM_KALIBRE);
  yakin("katsayi 44 / 40", k.katsayi, 1.1, 1e-6);
  yakin("son depo ortalamasi 44 L / 500 km", k.sonDepoL100, 8.8, 1e-5);
  dogru("dolum sayisi 1", k.dolum == 1);
  dogru("ucuncu dolum (44 L olculdu = 40 ham, pompada 42) -> KALIBRE", yakitDolum(k, 44.0f, 42.0f, 480.0f) == DOLUM_KALIBRE);
  yakin("katsayi toplamlardan: 86 / 80", k.katsayi, 1.075, 1e-6);
  YakitKal once = k;
  dogru("yanlis tuslama 432.7 L -> TUTARSIZ", yakitDolum(k, 40.0f, 432.7f, 500.0f) == DOLUM_TUTARSIZ);
  dogru("TUTARSIZ hicbir seyi degistirmez", k.katsayi == once.katsayi && k.pompaL == once.pompaL && k.hamL == once.hamL &&
                                            k.dolum == once.dolum && k.referans == once.referans);
  dogru("oran 0.4 -> TUTARSIZ", yakitDolum(k, 40.0f, 16.0f, 500.0f) == DOLUM_TUTARSIZ);
  dogru("3 L olculdu -> OLCUM_AZ, katsayi ayni", yakitDolum(k, 3.0f, 5.0f, 30.0f) == DOLUM_OLCUM_AZ && k.katsayi == once.katsayi && k.referans);
  dogru("litre girilmedi -> OLCUM_BASLADI, katsayi ayni", yakitDolum(k, 30.0f, 0.0f, 300.0f) == DOLUM_OLCUM_BASLADI && k.katsayi == once.katsayi);
  float son = k.sonDepoL100;
  dogru("15 km'lik depo -> KALIBRE", yakitDolum(k, 10.0f, 10.5f, 15.0f) == DOLUM_KALIBRE);
  dogru("20 km altinda son depo ortalamasi degismez", k.sonDepoL100 == son);
  YakitKal n;
  n.referans = true;
  dogru("olculen NAN -> OLCUM_AZ", yakitDolum(n, NAN, 40.0f, 500.0f) == DOLUM_OLCUM_AZ);
  dogru("pompa NAN -> OLCUM_BASLADI", yakitDolum(n, 40.0f, NAN, 500.0f) == DOLUM_OLCUM_BASLADI);

  // Ilk kalibrasyon: enjektor ayari cok sasabilir, aralik 0,25..4; sonrakiler 0,5..2
  YakitKal ilk;
  ilk.referans = true;
  dogru("ilk kalibrasyonda oran 3 -> KALIBRE", yakitDolum(ilk, 20.0f, 60.0f, 500.0f) == DOLUM_KALIBRE);
  yakin("ilk kalibrasyon katsayisi 3", ilk.katsayi, 3.0, 1e-6);
  dogru("ikinci dolumda oran 3 -> TUTARSIZ", yakitDolum(ilk, 60.0f, 180.0f, 500.0f) == DOLUM_TUTARSIZ);
  YakitKal ilk2;
  ilk2.referans = true;
  dogru("ilk kalibrasyonda oran 5 -> TUTARSIZ", yakitDolum(ilk2, 10.0f, 50.0f, 500.0f) == DOLUM_TUTARSIZ);

  // Kismi dolum: sonraki tam dolumun pompa litresine eklenir
  YakitKal q;
  dogru("referans yokken kismi dolum sayilmaz", !yakitKismi(q, 20.0f) && q.ekL == 0.0f);
  q.referans = true;
  dogru("kismi dolum 20 L sayildi", yakitKismi(q, 20.0f) && q.ekL == 20.0f);
  dogru("kismi dolum 0 L sayilmaz", !yakitKismi(q, 0.0f) && q.ekL == 20.0f);
  dogru("tam dolum: 50 L olculdu, pompada 30 + kismi 20 -> KALIBRE", yakitDolum(q, 50.0f, 30.0f, 600.0f) == DOLUM_KALIBRE);
  yakin("katsayi (30 + 20) / 50", q.katsayi, 1.0, 1e-6);
  yakin("son depo ortalamasi 50 L / 600 km", q.sonDepoL100, 50.0 / 6.0, 1e-4);
  dogru("tam dolumdan sonra kismi toplam 0", q.ekL == 0.0f);
  yakitKismi(q, 15.0f);
  dogru("TUTARSIZ kismi toplami korur", yakitDolum(q, 40.0f, 400.0f, 500.0f) == DOLUM_TUTARSIZ && q.ekL == 15.0f);
  dogru("litre girilmedi -> kismi toplam silinir", yakitDolum(q, 40.0f, 0.0f, 500.0f) == DOLUM_OLCUM_BASLADI && q.ekL == 0.0f);

  YakitKal m;
  m.referans = true;
  yakin("menzil: 60 L depo, 20 L harcandi, 100 km'de 8 L/100 -> 500 km", yakitMenzilKm(m, 60.0f, 20.0f, 100.0f, 8.0f), 500.0, 1e-3);
  dogru("menzil: ortalama yokken (yol 3 km) NAN", isnan(yakitMenzilKm(m, 60.0f, 1.0f, 3.0f, 33.0f)));
  m.sonDepoL100 = 9.0f;
  yakin("menzil: yol 10 km, son deponun ortalamasi", yakitMenzilKm(m, 60.0f, 2.0f, 10.0f, 20.0f), 58.0 / 9.0 * 100.0, 1e-3);
  yakin("menzil: yol 40 km, bu deponun ortalamasi", yakitMenzilKm(m, 60.0f, 2.8f, 40.0f, 7.0f), 57.2 / 7.0 * 100.0, 1e-2);
  yakin("menzil: harcanan depodan fazla -> 0", yakitMenzilKm(m, 60.0f, 61.0f, 700.0f, 8.0f), 0.0, 1e-9);
  m.ekL = 20.0f;
  yakin("menzil: kismi 20 L -> kalan 60 - 50 + 20", yakitMenzilKm(m, 60.0f, 50.0f, 600.0f, 10.0f), 300.0, 1e-3);
  yakin("menzil: kalan depo hacmini asmaz", yakitMenzilKm(m, 60.0f, 10.0f, 100.0f, 10.0f), 600.0, 1e-3);
  m.ekL = 0.0f;
  m.referans = false;
  dogru("menzil: referans yok -> NAN", isnan(yakitMenzilKm(m, 60.0f, 20.0f, 100.0f, 8.0f)));
}


static void bakimTest() {
  const uint16_t BUGUN = ayIndeks(2026, 12);
  dogru("ay indeksi: Aralik 2026 + 3 ay = Mart 2027", BUGUN + 3 == ayIndeks(2027, 3));
  BakimSonuc s = bakimHesapla(100000.0, 0, 0, 10000, 12, BUGUN);
  dogru("hicbiri ayarli degil -> AYARSIZ", s.durum == BAKIM_AYARSIZ);
  s = bakimHesapla(100000.0, 110000, 0, 10000, 12, BUGUN);
  dogru("10000 km kaldi -> VAKIT VAR", s.durum == BAKIM_VAKIT_VAR && s.kmVar && s.kmKalan == 10000 && !s.ayVar);
  s = bakimHesapla(109200.4, 110000, 0, 10000, 12, BUGUN);
  dogru("800 km kaldi -> YAKLASIYOR", s.durum == BAKIM_YAKLASIYOR && s.kmKalan == 800);
  s = bakimHesapla(110320.0, 110000, 0, 10000, 12, BUGUN);
  dogru("320 km gecti -> GELDI", s.durum == BAKIM_GELDI && s.kmKalan == -320);
  s = bakimHesapla(110320.0, 110000, 0, 0, 12, BUGUN);
  dogru("km araligi KAPALI -> km sayilmaz, AYARSIZ", s.durum == BAKIM_AYARSIZ && !s.kmVar);
  s = bakimHesapla(100000.0, 0, ayIndeks(2027, 6), 10000, 12, BUGUN);
  dogru("6 ay kaldi -> VAKIT VAR", s.durum == BAKIM_VAKIT_VAR && s.ayVar && s.ayKalan == 6);
  s = bakimHesapla(100000.0, 0, ayIndeks(2027, 1), 10000, 12, BUGUN);
  dogru("gelecek ay -> YAKLASIYOR", s.durum == BAKIM_YAKLASIYOR && s.ayKalan == 1);
  s = bakimHesapla(100000.0, 0, BUGUN, 10000, 12, BUGUN);
  dogru("bu ay -> GELDI", s.durum == BAKIM_GELDI && s.ayKalan == 0);
  s = bakimHesapla(100000.0, 0, ayIndeks(2027, 6), 10000, 12, 0);
  dogru("tarih bilinmiyor -> ay sayilmaz ama ayarli: VAKIT VAR", s.durum == BAKIM_VAKIT_VAR && !s.ayVar);
  s = bakimHesapla(105000.0, 110000, ayIndeks(2027, 1), 10000, 12, BUGUN);
  dogru("km uzak, ay yakin -> YAKLASIYOR", s.durum == BAKIM_YAKLASIYOR);

  uint8_t tur = 9; int32_t d = -1;
  dogru("ozet: ayarsizken yok", !bakimOzet(bakimHesapla(1.0, 0, 0, 10000, 12, BUGUN), tur, d));
  dogru("ozet: km uzak, ay yakin -> 1 ay kaldi", bakimOzet(s, tur, d) && tur == 2 && d == 1);
  s = bakimHesapla(105000.0, 110000, ayIndeks(2027, 6), 10000, 12, BUGUN);
  dogru("ozet: ikisi de uzak -> km (5000 km kaldi)", bakimOzet(s, tur, d) && tur == 0 && d == 5000);
  s = bakimHesapla(110320.0, 110000, ayIndeks(2027, 1), 10000, 12, BUGUN);
  dogru("ozet: km gecti -> 320 km gecti", bakimOzet(s, tur, d) && tur == 1 && d == 320);
  s = bakimHesapla(100000.0, 0, BUGUN, 10000, 12, BUGUN);
  dogru("ozet: bu ay", bakimOzet(s, tur, d) && tur == 4 && d == 0);
  s = bakimHesapla(100000.0, 0, ayIndeks(2026, 10), 10000, 12, BUGUN);
  dogru("ozet: 2 ay gecti", bakimOzet(s, tur, d) && tur == 3 && d == 2);
  s = bakimHesapla(100000.0, 0, ayIndeks(2027, 6), 10000, 12, 0);
  dogru("ozet: sadece ay ayarli, tarih yok -> gosterilecek yok", !bakimOzet(s, tur, d));
}


int main() {
  gunesTest();
  konumTest();
  barometreTest();
  openMeteoTest();
  bmeTest();
  yakitTest();
  bakimTest();
  printf("\n%d / %d test gecti%s\n", toplam - hata, toplam, hata ? "  <-- HATA VAR" : "");
  return hata ? 1 : 0;
}
