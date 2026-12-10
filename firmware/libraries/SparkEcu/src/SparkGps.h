// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  SparkGps · NEO-M8N (u-blox M8) ile hiz, yol ve saat
//
//  UART1: modul TX -> rxPin (GPIO18), modul RX <- txPin (GPIO17).
//  Aciliste modul koddan ayarlanir: 115200 baud, 5 Hz, automotive
//  dinamik model, cikista sadece UBX NAV-PVT. Modul hangi hizda
//  acildiysa (9600 / 38400 / 57600 / 115200) ayar hepsinde gonderilir;
//  NAV-PVT gelmezse birkac kez tekrarlanir (modul gec acilmis olabilir).
//
//  Gidilen yol SparkEcu'nun yakit sayaciyla birlikte tutulur
//  (fuelAddKm): depo dolunca ikisi birlikte sifirlanir.
//
//  Her NAV-PVT bir GpsOrnek olarak baglanan fonksiyona da gider (performans
//  olcer, G-metre, yolculuk). Hizli mod: yalniz GPS uydulari, 10 Hz
//  (performans sayfasi acikken); normalde GPS + GLONASS, 5 Hz.
// ════════════════════════════════════════════════════════════════

#pragma once

#include <Arduino.h>

bool    gpsBegin(int8_t rxPin = 18, int8_t txPin = 17);
void    gpsPoll();                    // loop'tan her turda
bool    gpsAlive();                   // son 3 sn'de NAV-PVT geldi mi (kablo / besleme / ayar)
bool    gpsHasFix();                  // gecerli konum ve hiz cozumu var mi
float   gpsSpeedKmh();                // fix yoksa NAN
uint8_t gpsSatellites();              // cozumde kullanilan uydu
bool    gpsLocalTime(uint8_t &hour, uint8_t &minute);   // Turkiye saati (UTC+3)


// Ayar ekranindaki GPS durumu icin anlik ozet
struct GpsInfo {
  bool     alive;        // son 3 sn'de NAV-PVT geldi
  bool     fix;          // gpsHasFix()
  uint8_t  fixType;      // 0 yok, 2 2D, 3 3D, 4 GNSS+DR, 5 sadece zaman
  uint8_t  numSV;        // cozumde kullanilan uydu
  float    hAccM;        // konum dogrulugu, m
  float    sAccKmh;      // hiz dogrulugu, km/h
  float    speedKmh;     // fix yoksa NAN
  double   lat, lon;     // derece
  bool     timeValid;
  uint8_t  hour, minute, second;   // Turkiye saati
  uint32_t ageMs;        // son NAV-PVT'den beri; hic gelmediyse UINT32_MAX
  uint16_t configCount;  // modul kac kez ayarlandi
};

void gpsGetInfo(GpsInfo &info);


// Her cozum (5 ya da 10 Hz). Saat ve tarih UTC.
struct GpsOrnek {
  uint32_t iTOW;                 // GPS hafta ici zaman, ms
  bool     fix;                  // gpsHasFix() kosulu: gecerli konum ve hiz
  uint8_t  numSV;
  float    hizMs, velN, velE;    // m/s
  float    sAccMs;               // hiz dogrulugu, m/s
  double   enlem, boylam;        // derece
  float    yonDerece;            // hareket yonu (headMot), 0..360
  float    rakimM;               // deniz seviyesinden, m
  float    hAccM, vAccM;         // konum dogrulugu, m
  bool     zamanGecerli;         // tarih ve saat gecerli
  uint16_t yil;
  uint8_t  ay, gun, saat, dakika, saniye;
};

typedef void (*GpsOrnekCb)(const GpsOrnek &o);
void  gpsOrnekBagla(GpsOrnekCb cb);   // tek dinleyici; nullptr ile birakilir
void  gpsHizliMod(bool hizli);        // true: yalniz GPS, 10 Hz
bool  gpsHizliModda();
float gpsOlcumHz();                   // son cozumler arasi gercek hiz (0: veri yok)
bool  gpsSonOrnek(GpsOrnek &o);       // en son cozum (fix olmasa da); hic gelmediyse false
