// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  SparkHesap · gunes, konum, barometre, hava durumu, BME280
//
//  Arduino'ya bagimli degil; bilgisayarda derlenip test edilir
//  (test/hesap_test.sh). Heap, exception, iostream, printf yok;
//  fonksiyonlar durumsuz, her gorevden cagrilabilir.
//
//  Gunes  : NOAA gunes konumu formulleri; dogus / batis gunes merkezi
//           90.833 derece zenitte (kirilma + gunes yaricapi), ~1 dk.
//  Konum  : haversine, ortalama dunya yaricapi 6371008.8 m.
//  Basinc : standart atmosfer ile deniz seviyesine indirgeme.
//  Hava   : Open-Meteo (ucretsiz, anahtarsiz): URL kurar, JSON cevabi
//           kutuphanesiz cozer.
//  BME280 : Bosch veri sayfasindaki double formuller (BMP280 de olur).
//
//  Saatler UTC; Turkiye 2016'dan beri yaz-kis UTC+3.
//  Astronomi ve mesafe double ile (ESP32-S3'te yazilimla, ama seyrek
//  cagrildigi icin onemsiz): Julyen gun float'a sigmaz.
// ════════════════════════════════════════════════════════════════

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <math.h>                 // NAN (YakitKal)


// ---------------- GUNES ----------------

// Verilen takvim gunu icin dogus ve batis, UTC saat (0..24, ondalikli).
// Olaylar o boylamdaki gunes ogleninin iki yaninda aranir, yani gun yerel
// gun gibi dusunulur; sonuc 24'e gore sarilir (uzak dogu boylamlarinda
// dogus > batis olabilir). Kutup gunu / gecesinde false ve ciktilar NAN;
// hangisi oldugunu gunesYukseklik ogle saatinde gosterir.
bool  gunesSaatleri(double enlem, double boylam, int yil, int ay, int gun,
                    float &dogusUtcSaat, float &batisUtcSaat);

// Gunes merkezinin ufuktan yuksekligi (derece, NOAA kirilma duzeltmesiyle)
// verilen UTC anda. utcSaat 0..24 disinda da olabilir (komsu gune tasar).
// Dogus / batis aninda ~ -0.4; -6'nin alti sivil alacakaranlik sonrasi.
float gunesYukseklik(double enlem, double boylam, int yil, int ay, int gun, float utcSaat);


// ---------------- KONUM ----------------

// Iki nokta arasi buyuk daire mesafesi (haversine), metre. Girisler derece.
double  mesafeM(double lat1, double lon1, double lat2, double lon2);

// 1. noktadan 2. noktaya baslangic kerterizi: 0..360 (360 haric) derece,
// kuzeyden saat yonunde. Ayni nokta icin 0.
float   kerterizDerece(double lat1, double lon1, double lat2, double lon2);

// Dereceyi 8 yone boler (45'er derece, merkezler 0, 45, 90 ...):
// 0 K, 1 KD, 2 D, 3 GD, 4 G, 5 GB, 6 B, 7 KB. Tam sinir (22.5, 67.5 ...)
// saat yonundeki yone gider. Negatif ya da 360 ustu olur; NAN -> 0.
uint8_t yonSekiz(float derece);


// ---------------- BAROMETRE ----------------

// Istasyon (sensorun olctugu) basincini deniz seviyesine indirger,
// standart atmosfer: p0 = p / (1 - h / 44330.77) ^ 5.255877.
// yukseklikM: sensorun deniz seviyesinden yuksekligi (GPS hMSL gibi).
// h >= 44330 m ise NAN.
float  denizSeviyesiHpa(float istasyonHpa, float yukseklikM);

// Basinc egilimi: +1 yukseliyor, -1 dusuyor, 0 sabit. Esik 3 saatte
// 1.5 hPa, saatFark'a oranli (1 saatte 0.5 hPa); esige esit fark da
// sayilir. saatFark 1..12 disinda (ya da NAN) 0. Arac yukseklik
// degistirdiginden deniz seviyesi basinclarini kiyasla.
int8_t basincEgilim(float simdiHpa, float onceHpa, float saatFark);


// ---------------- HAVA DURUMU (Open-Meteo) ----------------

struct HavaDurumu {
  bool     gecerli;        // openMeteoCoz basarili olunca true
  float    sicaklikC;      // current.temperature_2m
  uint16_t kod;            // current.weather_code (WMO)
  float    ruzgarKmh;      // current.wind_speed_10m; yoksa / null ise NAN
  float    yagisMm;        // current.precipitation; yoksa / null ise NAN
  uint8_t  yagisIhtimali;  // hourly.precipitation_probability en buyugu (0..100); yoksa 255
  bool     gunduz;         // current.is_day; yoksa true
};

// Istek URL'sini buf'a yazar (HTTPS, tek satir, ~185 karakter; 256 byte
// yeter). Gizlilik icin enlem / boylam 2 ondaliga yuvarlanir (~1 km).
// Sigmazsa ya da koordinat gecersizse (NAN, |enlem| > 90, |boylam| > 180)
// false ve buf bos dizgi.
bool openMeteoUrl(char *buf, size_t n, double enlem, double boylam);

// Open-Meteo JSON cevabini cozer (kutuphanesiz, heap'siz, '\0' ile biten
// dizgi). Anahtar sirasi, bosluk, null, ic ice nesneler sorun degil;
// degerler "current" nesnesinden okunur ("current_units" degil).
// Zorunlu: current.temperature_2m ve current.weather_code (sayi).
// Basarida h tamamen yazilir (gecerli = true); basarisizsa false doner
// ve h'ye dokunulmaz (son iyi veri korunur).
bool openMeteoCoz(const char *json, HavaDurumu &h);

// WMO kodundan ikon grubu: 0 acik, 1 parcali bulutlu, 2 kapali, 3 sis,
// 4 cisenti / yagmur, 5 kar (85-86 kar saganagi dahil), 6 saganak
// (80-82, dolu saganagi), 7 gok gurultulu firtina. Bilinmeyen kod -> 2.
uint8_t havaIkon(uint16_t wmoKod);


// ---------------- BME280 / BMP280 ----------------

struct Bme280Kalib {
  uint16_t dig_T1;
  int16_t  dig_T2, dig_T3;
  uint16_t dig_P1;
  int16_t  dig_P2, dig_P3, dig_P4, dig_P5, dig_P6, dig_P7, dig_P8, dig_P9;
  uint8_t  dig_H1;
  int16_t  dig_H2;
  uint8_t  dig_H3;
  int16_t  dig_H4, dig_H5;   // 12 bit, isaretli
  int8_t   dig_H6;
  bool     nemVar;           // nem kalibrasyonu var (be1 verildi, BME280)
};

// b88: 0x88..0xA1 arasi 26 byte (son byte dig_H1; BMP280'de anlamsiz).
// be1: 0xE1..0xE7 arasi 7 byte; BMP280 icin nullptr (nem yok).
// b88 nullptr ise kalibrasyon sifirlanir (bme280Hesapla NAN verir).
void bme280KalibCoz(const uint8_t *b88, const uint8_t *be1, Bme280Kalib &k);

// Ham olcumlerden sicaklik (C), basinc (hPa), nem (%RH, 0..100'e kirpili).
// adcP = F7 << 12 | F8 << 4 | F9 >> 4, adcT ayni sekilde FA..FC (20 bit);
// adcH = FD << 8 | FE (16 bit). Nem kalibrasyonu yoksa nemYuzde = NAN.
// Kalibrasyon bos (dig_T1 == 0) ise ucu de NAN; dig_P1 == 0 ise basinc NAN.
void bme280Hesapla(const Bme280Kalib &k, int32_t adcT, int32_t adcP, int32_t adcH,
                   float &tC, float &pHpa, float &nemYuzde);


// ---------------- Yakit depo kalibrasyonu ve menzil ----------------
//
// Tuketim enjektor suresinden hesaplanir (SparkEcu). Enjektor debisi tahmini oldugu icin olcum bir katsayiyla
// duzeltilir: katsayi = toplam pompa litresi / toplam ham litre (katsayisiz olculen). Her tam dolum toplamlara
// eklenir; pompa farklari ortalanir, buyuk dolumlar daha cok agirlik tasir. Kalibrasyon icin sayacin bir tam
// dolumda baslamis olmasi gerekir (referans). Aradaki kismi dolumlar (depo dolmadan alinan yakit) not edilir ve
// sonraki tam dolumun pompa litresine eklenir: o depoda gercekte alinan yakit ikisinin toplami.

struct YakitKal {
  float   katsayi     = 1.0f;   // ham litre x katsayi = gercek litre
  float   pompaL      = 0.0f;   // kalibrasyona giren toplam pompa litresi
  float   hamL        = 0.0f;   // ayni depolarda katsayisiz olculen toplam
  uint8_t dolum       = 0;      // kalibrasyona giren tam dolum sayisi
  bool    referans    = false;  // sayac bir tam dolumda basladi: bu depodaki olcum gecerli
  float   sonDepoL100 = NAN;    // son olculen deponun gercek ortalamasi (pompa / yol), L/100 km
  float   ekL         = 0.0f;   // bu depoya kismi dolumlarla eklenen pompa litresi (sonraki tam dolumda sayilir)
};

enum YakitDolumSonuc : uint8_t {
  DOLUM_OLCUM_BASLADI = 0,   // referans yoktu ya da litre girilmedi: olcum simdi basliyor
  DOLUM_KALIBRE       = 1,   // katsayi guncellendi
  DOLUM_OLCUM_AZ      = 2,   // bu depoda 5 litreden az olculdu: kalibrasyona girmedi, olcum yeniden basliyor
  DOLUM_TUTARSIZ      = 3,   // pompa / olculen 0,5..2 disinda (ilk kalibrasyonda 0,25..4; yanlis tuslama?): hicbir sey degismedi
};

// Tam dolumda cagrilir. olculenL: bu depoda olculen litre (mevcut katsayiyla), pompaL: pompadaki litre
// (0: girilmedi), yolKm: bu depoda gidilen yol. TUTARSIZ disinda referans baslar; cagiran sayaclari sifirlar.
YakitDolumSonuc yakitDolum(YakitKal &k, float olculenL, float pompaL, float yolKm);

// Kismi dolum (depo dolmadi), pompadaki litre. Referans yoksa sayilmaz (false): depoda ne kadar oldugu bilinmiyor.
bool yakitKismi(YakitKal &k, float pompaL);

// Kalan yakitla gidilebilecek yol (km); bilinmiyorsa NAN, yakit bittiyse 0. Ortalama: bu depoda 30 km'den
// fazla gidildiyse bu deponunki, yoksa son olculen deponunki, o da yoksa 5 km'den sonra bu deponunki.
// Kalan = depo - harcanan + kismi dolumlar (depo hacmini asmaz).
float yakitMenzilKm(const YakitKal &k, float depoL, float harcananL, float yolKm, float simdikiL100);


// ---------------- Bakim hatirlatici ----------------
//
// Aracin kilometresi kullanicinin girdigi degerle GPS'in olctugu yoldan; tarih ay hassasiyetinde (bakim
// etiketleri "km / ay" verir). Ay indeksi: yil * 12 + ay - 1 (0: bilinmiyor / ayarlanmadi).

static inline uint16_t ayIndeks(uint16_t yil, uint8_t ay) { return (uint16_t)(yil * 12u + ay - 1u); }

enum BakimDurum : uint8_t {
  BAKIM_AYARSIZ    = 0,   // ne km ne ay ayarli (ya da araliklari KAPALI)
  BAKIM_VAKIT_VAR  = 1,
  BAKIM_YAKLASIYOR = 2,   // 1000 km ya da 1 ay kaldi
  BAKIM_GELDI      = 3,   // km'si ya da ayi geldi / gecti
};

struct BakimSonuc {
  BakimDurum durum;
  bool       kmVar;       // km olcusu acik ve ayarli
  int32_t    kmKalan;     // eksi: gecti
  bool       ayVar;       // ay olcusu acik, ayarli ve bugun biliniyor
  int16_t    ayKalan;     // 0: bu ay, eksi: gecti
};

// sonrakiKm / sonrakiAy 0: ayarlanmadi. araKm / araAy 0: o olcu KAPALI (sonraki degeri saklanir ama sayilmaz).
// bugunAy 0: tarih bilinmiyor (ay olcusu sayilmaz).
BakimSonuc bakimHesapla(double odoKm, uint32_t sonrakiKm, uint16_t sonrakiAy, uint16_t araKm, uint8_t araAy, uint16_t bugunAy);

// Ekrandaki tek satir ozet: en acil olcu. tur 0 km kaldi, 1 km gecti, 2 ay kaldi, 3 ay gecti, 4 bu ay;
// deger mutlak (km ya da ay). Gosterilecek bir sey yoksa false.
bool bakimOzet(const BakimSonuc &s, uint8_t &tur, int32_t &deger);
