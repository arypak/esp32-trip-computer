// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  SparkHesap · gunes, konum, barometre, hava durumu, BME280
//  Aciklamalar SparkHesap.h'da.
// ════════════════════════════════════════════════════════════════

#include "SparkHesap.h"

#include <math.h>
#include <string.h>

static const double PI_SAYI = 3.14159265358979323846;

static double rad(double d) { return d * (PI_SAYI / 180.0); }
static double der(double r) { return r * (180.0 / PI_SAYI); }


// ---------------- GUNES ----------------

// Gunun 0h UT'sindeki Julyen gun (proleptik Gregoryen takvim).
// 1970-01-01'den beri gun sayisi tamsayi ile (H. Hinnant, days_from_civil).
static double julyenGun0(int yil, int ay, int gun) {
  long y   = yil - (ay <= 2 ? 1 : 0);
  long era = (y >= 0 ? y : y - 399) / 400;
  long yoe = y - era * 400;                                    // 0..399
  long doy = (153L * (ay > 2 ? ay - 3 : ay + 9) + 2) / 5 + gun - 1;
  long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return 2440587.5 + (double)(era * 146097 + doe - 719468);
}


// T: J2000.0'dan beri Julyen yuzyil. Gunes deklinasyonu (derece) ve zaman
// denklemi (dakika; gercek gunes zamani - ortalama gunes zamani).
// NOAA Solar Calculator tablosundaki formuller.
static void gunesKonum(double T, double &dek, double &denklem) {

  double L0 = fmod(280.46646 + T * (36000.76983 + T * 0.0003032), 360.0);   // ort. boylam
  if (L0 < 0) L0 += 360.0;
  double M  = 357.52911 + T * (35999.05029 - 0.0001537 * T);               // ort. anomali
  double e  = 0.016708634 - T * (0.000042037 + 0.0000001267 * T);          // dis merkezlik
  double Mr = rad(M);

  double C = sin(Mr) * (1.914602 - T * (0.004817 + 0.000014 * T))          // merkez denklemi
           + sin(2.0 * Mr) * (0.019993 - 0.000101 * T)
           + sin(3.0 * Mr) * 0.000289;

  double omega   = rad(125.04 - 1934.136 * T);
  double gorunur = L0 + C - 0.00569 - 0.00478 * sin(omega);                 // gorunur boylam
  double eps0    = 23.0 + (26.0 + (21.448 - T * (46.815 + T * (0.00059 - T * 0.001813))) / 60.0) / 60.0;
  double eps     = rad(eps0 + 0.00256 * cos(omega));                        // egiklik

  dek = der(asin(sin(eps) * sin(rad(gorunur))));

  double y = tan(eps / 2.0);
  y *= y;
  double L0r = rad(L0);
  double E = y * sin(2.0 * L0r) - 2.0 * e * sin(Mr)
           + 4.0 * e * y * sin(Mr) * cos(2.0 * L0r)
           - 0.5 * y * y * sin(4.0 * L0r) - 1.25 * e * e * sin(2.0 * Mr);
  denklem = 4.0 * der(E);
}


// NOAA'nin yaklasik atmosferik kirilmasi (derece), geometrik yukseklige eklenir
static double kirilma(double yuk) {
  if (yuk > 85.0) return 0.0;
  double r;
  if (yuk > 5.0) {
    double t = tan(rad(yuk));
    r = 58.1 / t - 0.07 / (t * t * t) + 0.000086 / (t * t * t * t * t);
  } else if (yuk > -0.575) {
    r = 1735.0 + yuk * (-518.2 + yuk * (103.4 + yuk * (-12.79 + yuk * 0.711)));
  } else {
    r = -20.772 / tan(rad(yuk));
  }
  return r / 3600.0;
}


// Dogus ya da batis ani: gunun 0h UT'sinden dakika (negatif ya da 1440 ustu
// olabilir). Ilk tahmin gunes ogleni; gunes konumu olay aninda yeniden
// hesaplanarak 3 tur inceltilir. Gunes o gun dogmuyor / batmiyorsa NAN.
static double olayDakika(bool dogus, double jd0, double enlem, double boylam) {
  double dk = 720.0 - 4.0 * boylam;
  for (int i = 0; i < 3; i++) {
    double dek, denklem;
    gunesKonum((jd0 + dk / 1440.0 - 2451545.0) / 36525.0, dek, denklem);
    double cosH = (cos(rad(90.833)) - sin(rad(enlem)) * sin(rad(dek)))
                / (cos(rad(enlem)) * cos(rad(dek)));
    if (!(cosH >= -1.0 && cosH <= 1.0)) return (double)NAN;   // kutup gunu / gecesi
    double H = der(acos(cosH));
    dk = 720.0 - 4.0 * (boylam + (dogus ? H : -H)) - denklem;
  }
  return dk;
}


static float saat24(double dk) {
  double s = fmod(dk / 60.0, 24.0);
  if (s < 0) s += 24.0;
  float f = (float)s;
  if (f >= 24.0f) f -= 24.0f;                                  // 23.99999 float'ta 24 olur
  return f;
}


bool gunesSaatleri(double enlem, double boylam, int yil, int ay, int gun,
                   float &dogusUtcSaat, float &batisUtcSaat) {
  double jd0 = julyenGun0(yil, ay, gun);
  double d = olayDakika(true, jd0, enlem, boylam);
  double b = olayDakika(false, jd0, enlem, boylam);
  if (isnan(d) || isnan(b)) {
    dogusUtcSaat = NAN;
    batisUtcSaat = NAN;
    return false;
  }
  dogusUtcSaat = saat24(d);
  batisUtcSaat = saat24(b);
  return true;
}


float gunesYukseklik(double enlem, double boylam, int yil, int ay, int gun, float utcSaat) {
  double saat = (double)utcSaat;
  double dek, denklem;
  gunesKonum((julyenGun0(yil, ay, gun) + saat / 24.0 - 2451545.0) / 36525.0, dek, denklem);
  // gercek gunes zamani (dk) -> saat acisi (derece, oglende 0)
  double saatAcisi = (saat * 60.0 + denklem + 4.0 * boylam) / 4.0 - 180.0;
  double cz = sin(rad(enlem)) * sin(rad(dek))
            + cos(rad(enlem)) * cos(rad(dek)) * cos(rad(saatAcisi));
  if (cz > 1.0) cz = 1.0;
  if (cz < -1.0) cz = -1.0;
  double yuk = 90.0 - der(acos(cz));
  return (float)(yuk + kirilma(yuk));
}


// ---------------- KONUM ----------------

static const double DUNYA_R = 6371008.8;   // ortalama yaricap (IUGG), m

double mesafeM(double lat1, double lon1, double lat2, double lon2) {
  double f1 = rad(lat1), f2 = rad(lat2);
  double s1 = sin((f2 - f1) / 2.0);
  double s2 = sin(rad(lon2 - lon1) / 2.0);
  double a = s1 * s1 + cos(f1) * cos(f2) * s2 * s2;
  if (a > 1.0) a = 1.0;
  return 2.0 * DUNYA_R * atan2(sqrt(a), sqrt(1.0 - a));
}


float kerterizDerece(double lat1, double lon1, double lat2, double lon2) {
  double f1 = rad(lat1), f2 = rad(lat2), dl = rad(lon2 - lon1);
  double y = sin(dl) * cos(f2);
  // cos f1 sin f2 - sin f1 cos f2 cos dl, birbirini goturen carpimlar olmadan:
  // ayni noktada tam 0 (yoksa -1e-17 cikip 180 derece olur), yakin noktada hassas
  double s = sin(dl / 2.0);
  double x = sin(f2 - f1) + 2.0 * sin(f1) * cos(f2) * s * s;
  double d = der(atan2(y, x));
  if (d < 0) d += 360.0;
  float f = (float)d;
  if (f >= 360.0f) f -= 360.0f;                                // 359.999999 float'ta 360 olur
  if (f == 0.0f) f = 0.0f;                                     // -0 -> +0
  return f;
}


uint8_t yonSekiz(float derece) {
  if (!isfinite(derece)) return 0;
  float d = fmodf(derece, 360.0f);
  if (d < 0.0f) d += 360.0f;
  int s = (int)((d + 22.5f) / 45.0f);                          // 0..8, 8 = tekrar kuzey
  return (uint8_t)(s & 7);
}


// ---------------- BAROMETRE ----------------

float denizSeviyesiHpa(float istasyonHpa, float yukseklikM) {
  // 1 - L*h/T0, L = 0.0065 K/m, T0 = 288.15 K; us g*M/(R*L)
  float oran = 1.0f - yukseklikM / 44330.77f;
  if (!(oran > 0.0f)) return NAN;
  return istasyonHpa / powf(oran, 5.255877f);
}


int8_t basincEgilim(float simdiHpa, float onceHpa, float saatFark) {
  if (!(saatFark >= 1.0f && saatFark <= 12.0f)) return 0;
  float esik = 1.5f * saatFark / 3.0f;
  float fark = simdiHpa - onceHpa;
  if (fark >= esik) return 1;
  if (fark <= -esik) return -1;
  return 0;                                                    // NAN da buraya
}


// ---------------- HAVA DURUMU (Open-Meteo) ----------------

// Sinirli dizgi yazici: tasarsa yazmayi birakir, 'tasti' kalir.
// Isimsiz namespace: baska dosyadaki ayni adli yapiyla karismasin (ODR).
namespace {
struct Yazici {
  char  *buf;
  size_t n;
  size_t i;
  bool   tasti;

  void koy(char c) {
    if (i + 1 < n) buf[i++] = c;
    else tasti = true;
  }
  void ekle(const char *s) { while (*s) koy(*s++); }
  void tamsayi(long v) {                                       // v >= 0
    char t[12];
    int k = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 12);
    while (k) koy(t[--k]);
  }
  void ikiOndalik(double x) {                                  // 41.0082 -> "41.01"
    long v = lround(x * 100.0);
    if (v < 0) { koy('-'); v = -v; }
    tamsayi(v / 100);
    koy('.');
    koy((char)('0' + (v % 100) / 10));
    koy((char)('0' + v % 10));
  }
};
}  // namespace


bool openMeteoUrl(char *buf, size_t n, double enlem, double boylam) {
  if (!buf || n == 0) return false;
  buf[0] = 0;
  if (!(fabs(enlem) <= 90.0 && fabs(boylam) <= 180.0)) return false;   // NAN da

  Yazici y = { buf, n, 0, false };
  y.ekle("https://api.open-meteo.com/v1/forecast?latitude=");
  y.ikiOndalik(enlem);
  y.ekle("&longitude=");
  y.ikiOndalik(boylam);
  y.ekle("&current=temperature_2m,weather_code,wind_speed_10m,precipitation,is_day"
         "&hourly=precipitation_probability&forecast_hours=3&timezone=UTC");

  if (y.tasti) { buf[0] = 0; return false; }
  buf[y.i] = 0;
  return true;
}


// --- kucuk JSON tarayici: sadece okunacak alanlari bulur, dizgiyi degistirmez ---

static bool boslukMu(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

// Bir degerden sonra gelebilecek karakter. '\0' degil: tampon sayinin
// ortasinda kesildiyse ("35" yerine "3") deger kabul edilmez.
static bool ayiriciMi(char c) { return c == ',' || c == '}' || c == ']' || boslukMu(c); }

static const char *bosluk(const char *p) {
  while (boslukMu(*p)) p++;
  return p;
}


// p '"' uzerinde; kapanan tirnaktan sonrasini dondurur (kacislar atlanir)
static const char *dizgiSonu(const char *p) {
  p++;
  while (*p) {
    if (*p == '\\') {
      if (!p[1]) return nullptr;
      p += 2;
      continue;
    }
    if (*p == '"') return p + 1;
    p++;
  }
  return nullptr;
}


// p bir degerin basinda; degerin sonrasini dondurur, bozuk / yarim ise nullptr
static const char *degerAtla(const char *p) {
  if (*p == '"') return dizgiSonu(p);
  if (*p == '{' || *p == '[') {
    int derinlik = 0;
    while (*p) {
      char c = *p;
      if (c == '"') {
        p = dizgiSonu(p);
        if (!p) return nullptr;
        continue;
      }
      if (c == '{' || c == '[') derinlik++;
      else if ((c == '}' || c == ']') && --derinlik == 0) return p + 1;
      p++;
    }
    return nullptr;
  }
  const char *bas = p;                                         // sayi, true, false, null
  while (*p && !ayiriciMi(*p)) p++;
  return p == bas ? nullptr : p;
}


// obj '{' uzerinde; bu nesnenin kendi (ic ice olmayan) 'anahtar' alaninin
// degerinin basini dondurur, yoksa nullptr. Ayni anahtar iki kez varsa ilki.
static const char *anahtarBul(const char *obj, const char *anahtar) {
  if (!obj || *obj != '{') return nullptr;
  size_t n = strlen(anahtar);
  const char *p = bosluk(obj + 1);
  while (*p == '"') {
    const char *ad  = p + 1;
    const char *son = dizgiSonu(p);
    if (!son) return nullptr;
    size_t adUzun = (size_t)(son - 1 - ad);
    p = bosluk(son);
    if (*p != ':') return nullptr;
    p = bosluk(p + 1);
    if (adUzun == n && memcmp(ad, anahtar, n) == 0) return p;
    p = degerAtla(p);
    if (!p) return nullptr;
    p = bosluk(p);
    if (*p != ',') return nullptr;                             // '}' ya da bozuk
    p = bosluk(p + 1);
  }
  return nullptr;
}


// 10^e, 0 <= e <= 40
static double onUssu(int e) {
  double sonuc = 1.0, taban = 10.0;
  while (e > 0) {
    if (e & 1) sonuc *= taban;
    e >>= 1;
    if (e) taban *= taban;
  }
  return sonuc;
}


// JSON sayisi: [-]rakam[.rakam][e[+-]rakam], ardindan ayirici. Sayi degilse
// (null, dizgi, "12abc", yarim kalmis) nullptr, yoksa sayidan sonrasi.
// strtod kullanilmaz (newlib'de heap ister).
static const char *sayiOku(const char *p, double &v) {
  bool eksi = false;
  if (*p == '-' || *p == '+') { eksi = (*p == '-'); p++; }

  uint64_t m = 0;          // ilk 18 anlamli basamak
  int  basamak = 0;
  int  us = 0;             // ondalik us duzeltmesi
  bool rakamVar = false;

  while (*p >= '0' && *p <= '9') {
    rakamVar = true;
    if (basamak < 18) { m = m * 10 + (uint64_t)(*p - '0'); if (m) basamak++; }
    else us++;
    p++;
  }
  if (*p == '.') {
    p++;
    while (*p >= '0' && *p <= '9') {
      rakamVar = true;
      if (basamak < 18) { m = m * 10 + (uint64_t)(*p - '0'); if (m) basamak++; us--; }
      p++;
    }
  }
  if (!rakamVar) return nullptr;

  if (*p == 'e' || *p == 'E') {
    const char *q = p + 1;
    bool ueksi = false;
    if (*q == '-' || *q == '+') { ueksi = (*q == '-'); q++; }
    if (*q >= '0' && *q <= '9') {
      int e = 0;
      while (*q >= '0' && *q <= '9') { if (e < 1000) e = e * 10 + (*q - '0'); q++; }
      us += ueksi ? -e : e;
      p = q;
    }
  }
  if (!ayiriciMi(*p)) return nullptr;

  if (us > 40) us = 40;    // makul olmayan buyuklukler zaten reddedilir
  if (us < -40) us = -40;
  double d = (double)m;
  if (m) d = us >= 0 ? d * onUssu(us) : d / onUssu(-us);
  v = eksi ? -d : d;
  return p;
}


// Nesnedeki sayi alani; yoksa, null ise ya da makul degilse false
static bool sayiAl(const char *obj, const char *anahtar, double &v) {
  const char *p = anahtarBul(obj, anahtar);
  return p && sayiOku(p, v) && fabs(v) < 1e9;
}


// 0/1 ya da true/false; yoksa varsayilan
static bool mantikAl(const char *obj, const char *anahtar, bool varsayilan) {
  const char *p = anahtarBul(obj, anahtar);
  if (!p) return varsayilan;
  double v;
  if (sayiOku(p, v)) return v != 0.0;
  if (strncmp(p, "true", 4) == 0 && ayiriciMi(p[4])) return true;
  if (strncmp(p, "false", 5) == 0 && ayiriciMi(p[5])) return false;
  return varsayilan;
}


// Sayi dizisindeki en buyuk deger, 0..100'e kirpilir; null'lar atlanir.
// Dizi yoksa ya da hic sayi yoksa 255.
static uint8_t yuzdeEnBuyuk(const char *dizi) {
  if (!dizi || *dizi != '[') return 255;
  int enCok = -1;
  const char *p = bosluk(dizi + 1);
  while (*p && *p != ']') {
    double v;
    const char *q = sayiOku(p, v);
    if (q) {
      if (fabs(v) < 1e9) {
        int y = v <= 0.0 ? 0 : v >= 100.0 ? 100 : (int)(v + 0.5);
        if (y > enCok) enCok = y;
      }
    } else {
      q = degerAtla(p);                                        // null, dizgi ...
      if (!q) break;
    }
    p = bosluk(q);
    if (*p != ',') break;
    p = bosluk(p + 1);
  }
  return enCok < 0 ? 255 : (uint8_t)enCok;
}


bool openMeteoCoz(const char *json, HavaDurumu &h) {
  if (!json) return false;
  const char *kok = strchr(json, '{');
  const char *cur = anahtarBul(kok, "current");
  if (!cur || *cur != '{') return false;

  double sicaklik, kod;
  if (!sayiAl(cur, "temperature_2m", sicaklik)) return false;
  if (!sayiAl(cur, "weather_code", kod) || kod < 0.0 || kod > 65535.0) return false;

  HavaDurumu y;
  double v;
  y.gecerli   = true;
  y.sicaklikC = (float)sicaklik;
  y.kod       = (uint16_t)(kod + 0.5);
  y.ruzgarKmh = sayiAl(cur, "wind_speed_10m", v) ? (float)v : NAN;
  y.yagisMm   = sayiAl(cur, "precipitation", v) ? (float)v : NAN;
  y.gunduz    = mantikAl(cur, "is_day", true);

  const char *saatlik = anahtarBul(kok, "hourly");
  y.yagisIhtimali = (saatlik && *saatlik == '{')
                  ? yuzdeEnBuyuk(anahtarBul(saatlik, "precipitation_probability"))
                  : 255;

  h = y;
  return true;
}


uint8_t havaIkon(uint16_t k) {
  if (k == 0) return 0;                    // acik
  if (k <= 2) return 1;                    // 1, 2 parcali bulutlu
  if (k == 3) return 2;                    // kapali
  if (k >= 40 && k <= 49) return 3;        // 45, 48 sis
  if (k >= 50 && k <= 69) return 4;        // 51-57 cisenti, 61-67 yagmur
  if (k >= 70 && k <= 79) return 5;        // 71-77 kar
  if (k >= 80 && k <= 84) return 6;        // 80-82 saganak
  if (k == 85 || k == 86) return 5;        // kar saganagi: kar ikonu
  if (k >= 87 && k <= 90) return 6;        // dolu saganagi
  if (k >= 91 && k <= 99) return 7;        // 95, 96, 99 gok gurultulu firtina
  return 2;
}


// ---------------- BME280 / BMP280 ----------------

static uint16_t u16le(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

static int16_t s16le(const uint8_t *p) {
  int32_t v = p[0] | (p[1] << 8);
  return (int16_t)(v >= 32768 ? v - 65536 : v);
}

static int s8(uint8_t b) { return b >= 128 ? b - 256 : b; }


void bme280KalibCoz(const uint8_t *b88, const uint8_t *be1, Bme280Kalib &k) {
  memset(&k, 0, sizeof k);
  if (!b88) return;

  k.dig_T1 = u16le(b88 + 0);               // 0x88
  k.dig_T2 = s16le(b88 + 2);
  k.dig_T3 = s16le(b88 + 4);
  k.dig_P1 = u16le(b88 + 6);               // 0x8E
  k.dig_P2 = s16le(b88 + 8);
  k.dig_P3 = s16le(b88 + 10);
  k.dig_P4 = s16le(b88 + 12);
  k.dig_P5 = s16le(b88 + 14);
  k.dig_P6 = s16le(b88 + 16);
  k.dig_P7 = s16le(b88 + 18);
  k.dig_P8 = s16le(b88 + 20);
  k.dig_P9 = s16le(b88 + 22);              // 0x9E; 0xA0 bos
  k.dig_H1 = b88[25];                      // 0xA1

  if (!be1) return;
  k.dig_H2 = s16le(be1 + 0);               // 0xE1
  k.dig_H3 = be1[2];                       // 0xE3
  k.dig_H4 = (int16_t)(s8(be1[3]) * 16 + (be1[4] & 0x0F));   // E4[7:0] E5[3:0]
  k.dig_H5 = (int16_t)(s8(be1[5]) * 16 + (be1[4] >> 4));     // E6[7:0] E5[7:4]
  k.dig_H6 = (int8_t)s8(be1[6]);           // 0xE7
  k.nemVar = true;
}


void bme280Hesapla(const Bme280Kalib &k, int32_t adcT, int32_t adcP, int32_t adcH,
                   float &tC, float &pHpa, float &nemYuzde) {
  tC = NAN;
  pHpa = NAN;
  nemYuzde = NAN;
  if (k.dig_T1 == 0) return;               // kalibrasyon okunmamis

  // sicaklik
  double a  = adcT / 16384.0 - k.dig_T1 / 1024.0;
  double v1 = a * k.dig_T2;
  double b  = adcT / 131072.0 - k.dig_T1 / 8192.0;
  double v2 = b * b * k.dig_T3;
  double tFine = trunc(v1 + v2);           // Bosch: (int32_t)(var1 + var2)
  tC = (float)((v1 + v2) / 5120.0);

  // basinc, Pa
  double p1 = tFine / 2.0 - 64000.0;
  double p2 = p1 * p1 * k.dig_P6 / 32768.0;
  p2 = p2 + p1 * k.dig_P5 * 2.0;
  p2 = p2 / 4.0 + k.dig_P4 * 65536.0;
  p1 = (k.dig_P3 * p1 * p1 / 524288.0 + k.dig_P2 * p1) / 524288.0;
  p1 = (1.0 + p1 / 32768.0) * k.dig_P1;
  if (p1 != 0.0) {
    double p = 1048576.0 - adcP;
    p = (p - p2 / 4096.0) * 6250.0 / p1;
    double q1 = k.dig_P9 * p * p / 2147483648.0;
    double q2 = p * k.dig_P8 / 32768.0;
    p = p + (q1 + q2 + k.dig_P7) / 16.0;
    pHpa = (float)(p / 100.0);
  }

  // nem, %RH
  if (k.nemVar) {
    double h = tFine - 76800.0;
    h = (adcH - (k.dig_H4 * 64.0 + k.dig_H5 / 16384.0 * h))
      * (k.dig_H2 / 65536.0 * (1.0 + k.dig_H6 / 67108864.0 * h * (1.0 + k.dig_H3 / 67108864.0 * h)));
    h = h * (1.0 - k.dig_H1 * h / 524288.0);
    if (h > 100.0) h = 100.0;
    else if (h < 0.0) h = 0.0;
    nemYuzde = (float)h;
  }
}


// ---------------- Yakit depo kalibrasyonu ve menzil ----------------

// Oran: pompa / olculen (mevcut katsayiyla). Ilk kalibrasyonda enjektor ayari cok sasabilir: aralik genis.
static const float DOLUM_MIN_L = 5.0f, DOLUM_ORAN_MIN = 0.5f, DOLUM_ORAN_MAX = 2.0f, DOLUM_ILK_MIN = 0.25f, DOLUM_ILK_MAX = 4.0f,
                   DOLUM_MIN_KM = 20.0f;

YakitDolumSonuc yakitDolum(YakitKal &k, float olculenL, float pompaL, float yolKm) {
  if (!k.referans || !(pompaL > 0.0f)) { k.referans = true; k.ekL = 0.0f; return DOLUM_OLCUM_BASLADI; }
  if (!(olculenL >= DOLUM_MIN_L)) { k.referans = true; k.ekL = 0.0f; return DOLUM_OLCUM_AZ; }
  float alinan = pompaL + k.ekL;                   // bu depoda alinan: tam dolum + aradaki kismi dolumlar
  float oran = alinan / olculenL;
  float omin = k.dolum ? DOLUM_ORAN_MIN : DOLUM_ILK_MIN, omax = k.dolum ? DOLUM_ORAN_MAX : DOLUM_ILK_MAX;
  if (!(oran >= omin && oran <= omax)) return DOLUM_TUTARSIZ;
  k.pompaL += alinan;
  k.hamL   += olculenL / (k.katsayi > 0.0f ? k.katsayi : 1.0f);
  if (k.dolum < 255) k.dolum++;
  k.katsayi = k.pompaL / k.hamL;
  if (yolKm >= DOLUM_MIN_KM) k.sonDepoL100 = alinan / yolKm * 100.0f;
  k.referans = true;
  k.ekL = 0.0f;
  return DOLUM_KALIBRE;
}

bool yakitKismi(YakitKal &k, float pompaL) {
  if (!k.referans || !(pompaL > 0.0f)) return false;
  k.ekL += pompaL;
  return true;
}

float yakitMenzilKm(const YakitKal &k, float depoL, float harcananL, float yolKm, float simdikiL100) {
  if (!k.referans || !(depoL > 0.0f) || isnan(harcananL)) return NAN;
  float ort;
  if (yolKm >= 30.0f && simdikiL100 > 0.0f) ort = simdikiL100;
  else if (k.sonDepoL100 > 0.0f)              ort = k.sonDepoL100;
  else if (yolKm >= 5.0f && simdikiL100 > 0.0f) ort = simdikiL100;
  else return NAN;
  float kalan = depoL - harcananL + k.ekL;
  if (kalan > depoL) kalan = depoL;
  if (kalan <= 0.0f) return 0.0f;
  return kalan / ort * 100.0f;
}


// ---------------- Bakim hatirlatici ----------------

static const int32_t BAKIM_YAKIN_KM = 1000;
static const int16_t BAKIM_YAKIN_AY = 1;

BakimSonuc bakimHesapla(double odoKm, uint32_t sonrakiKm, uint16_t sonrakiAy, uint16_t araKm, uint8_t araAy, uint16_t bugunAy) {
  BakimSonuc s = { BAKIM_AYARSIZ, false, 0, false, 0 };
  bool kmAcik = araKm > 0 && sonrakiKm > 0, ayAcik = araAy > 0 && sonrakiAy > 0;
  if (!kmAcik && !ayAcik) return s;
  s.kmVar = kmAcik;
  if (kmAcik) s.kmKalan = (int32_t)sonrakiKm - (int32_t)lround(odoKm);
  s.ayVar = ayAcik && bugunAy > 0;
  if (s.ayVar) s.ayKalan = (int16_t)((int32_t)sonrakiAy - (int32_t)bugunAy);
  if ((s.kmVar && s.kmKalan <= 0) || (s.ayVar && s.ayKalan <= 0))                            s.durum = BAKIM_GELDI;
  else if ((s.kmVar && s.kmKalan <= BAKIM_YAKIN_KM) || (s.ayVar && s.ayKalan <= BAKIM_YAKIN_AY)) s.durum = BAKIM_YAKLASIYOR;
  else                                                                                          s.durum = BAKIM_VAKIT_VAR;
  return s;
}

bool bakimOzet(const BakimSonuc &s, uint8_t &tur, int32_t &deger) {
  if (s.durum == BAKIM_AYARSIZ || (!s.kmVar && !s.ayVar)) return false;
  int kmAcil = !s.kmVar ? -1 : s.kmKalan <= 0 ? 2 : s.kmKalan <= BAKIM_YAKIN_KM ? 1 : 0;
  int ayAcil = !s.ayVar ? -1 : s.ayKalan <= 0 ? 2 : s.ayKalan <= BAKIM_YAKIN_AY ? 1 : 0;
  if (kmAcil >= ayAcil) {                    // esitse km (daha somut)
    tur   = s.kmKalan >= 0 ? 0 : 1;
    deger = s.kmKalan >= 0 ? s.kmKalan : -s.kmKalan;
  } else {
    tur   = s.ayKalan > 0 ? 2 : s.ayKalan == 0 ? 4 : 3;
    deger = s.ayKalan >= 0 ? s.ayKalan : -s.ayKalan;
  }
  return true;
}
