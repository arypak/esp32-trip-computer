// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  SparkEcu · Spark Core-8 R2 (VEMS 1.2.11) ile USB haberlesmesi
//
//  ESP32-S3 USB HOST -> FT232R -> 19200 8N1 -> 'A' -> 56 BYTE
//
//  firmware/trip_computer (DWIN 4.3") ve eski surumler firmware/legacy/
//  trip_oled, trip_tft hepsi bunu kullaniyor: USB/FTDI baglantisi,
//  durum LED'i, byte'larin gercek karsiliklari, paket okuma ve seri
//  teshis tek yerde. Sketch'lerde sadece ekran kodu var.
//
//  Kaynak: firmware/libraries/SparkEcu. arduino-cli icin
//  --libraries firmware/libraries; Arduino IDE icin bu klasoru
//  ~/Documents/Arduino/libraries/SparkEcu olarak kopyala ya da baglanti ver.
// ════════════════════════════════════════════════════════════════

#pragma once

#include <Arduino.h>


// ---------------- DURUM LED'I (kart uzerindeki RGB) ----------------

enum LedState {
  LED_BOOT,
  LED_OFFLINE,
  LED_WAITING,
  LED_ONLINE,
  LED_NODATA
};

void setStatusLed(LedState state);


// ---------------- BAGLANTI ----------------

// USB host'u acar. Kancalar FTDI takilinca / cikinca cagrilir;
// EspUsbHost'un kendi FreeRTOS gorevinden geldiklerini unutma.
// Kanca gerekmiyorsa nullptr.
bool ecuBegin(void (*onConnect)(), void (*onDisconnect)());

// REQUEST_INTERVAL_MS'de bir 'A' ister. Yeni paket geldiyse true.
// Seri monitorden bir sey gelirse 56 byte tabloyu, saniyede bir de
// ozet satirini yazar.
bool ecuPoll();

// Paket akisi OFFLINE_TIMEOUT_MS'den uzun kesildiyse bir kez true
// doner ve lastGoodFrameMs'yi sifirlar.
bool ecuDataLost();

extern volatile bool core8Found;
extern volatile bool serialReady;


// ---------------- PAKET ----------------

static const uint8_t FRAME_SIZE = 56;

static const unsigned long REQUEST_INTERVAL_MS = 100;

extern uint8_t frame[FRAME_SIZE];
extern unsigned long lastGoodFrameMs;   // 0: henuz paket yok ya da kesildi

// Seri monitordeki OK / TO / ARTIK sayaclari
extern unsigned long frameOkCount;
extern unsigned long frameTimeoutCount;
extern unsigned long strayByteCount;


// ============================================================
// TPS
//
// CANLI DAVRANISA GORE:
// pedal bos  ~= 28
// tam gaz    ~= 198
//
// Byte 8, ECU'nun kendi tps_low / tps_high ayariyla olcekledigi
// 0..255 TPS. VemsTune bunu ham * 100 / 256 diye gosterir; o
// formulle burada rolanti ~%11, tam gaz ~%77 cikiyor. O yuzden
// olcegi canli degerlerden kuruyoruz.
// ============================================================

static const int TPS_CLOSED = 28;
static const int TPS_OPEN   = 198;

static const float AFR_STOICH = 14.7f;


// ---------------- GERCEK DEGERLER ----------------

// Paketteki bir offset'in gercek degeri (byte tablosundan)
float frameValue(uint8_t offset);

int   getRPM();
float getMAP();
int   getIAT();
int   getCLT();
int   getTPS();
float getBattery();
int   getVE();
float getAdvance();
float getLambda();
float getAFR();
float getPulseWidth();
float getInjectorDuty();
float getLambdaTarget();
float getDwell();
bool  wbo2HeaterOn();


// ============================================================
// YAKIT TUKETIMI
//
// Enjektorun acik kalma suresinden (PW) hesaplanir:
//
//   L/saat = adet x debi(cc/dk) x (PW - olu zaman) x RPM x puskurtme / 2.000.000
//
// Enjektor debisi, adedi ve puskurtme sayisi formulde tek bir carpan
// olusturur. O carpan depo dolumuyla cihazda olculur (fuelFillUp; hesap
// SparkHesap yakitDolum, NVS "sparkfuel"); enjektorun ne oldugunu bilmek
// gerekmez. Ekranda: YAKIT sayfasinda ortaya uzun bas, YAKIT ALIMI sayfasina
// pompadaki litreyi gir. Ilk tam dolum olcumu baslatir, sonrakiler katsayiyi
// duzeltir (toplam pompa L / toplam ham L). Aradaki kismi dolumlar (KISMI) not
// edilir, sonraki tam dolumda sayilir. O zamana kadar ekran "TAHMINI" yazar.
//
// Alan tanimlari VemsTune'un kendi dosyasindan (vems.hu:
// vemsTune-v3-1.2.11.ini + include/page-config-*.ini), degerler ECU
// ayar dokumunden (read_config.py, 'Manmcd'):
//
//   inj_size  = 00C8 = 200 cc/dk. U16, olcek 1, "display only": ECU
//               yakit hesabinda KULLANMIYOR, muhtemelen hic ayarlanmamis.
//               Kullanici enjektorleri "400 kusur cc" hatirliyor; req_fuel
//               ile de 200 degil 300+ cc tutarli -> 440 (TAHMINI).
//   req_fuel  = 64 = 10.0 ms (0.1 ms birim)
//   config11  = 30 -> nCylinders (bit 4-7) + 1 = 4; bit 2 = 0: dort zamanli
//   alternate = 03 -> alternateCyl (bit 0-2) = 3: 4 enjektor kanali ("3..0")
//   divider   = 01 -> VemsTune: ccPerMin = rpm x (alternateCyl+1) / (divider x 2)
//               x PW x inj_size: cevrimde 4 puskurtme = 4 enjektor x 1.
//               VemsTune'un dutyCycle'i da PW x rpm / 1200 (bizimkiyle ayni).
//   injopen   = 00, config11 bit 1 = 0 -> inj_deadtime tablosu KAPALI: ECU
//               enjektore olu zaman eklemiyor. Enjektor fiziksel olarak yine
//               de ~1 ms gec aciliyor, yakit (PW - olu zaman) boyunca akar.
//               VemsTune da tuketimde (pulseWidth - 1) kullaniyor. Biz ECU'daki
//               (kapali) tablodan aku voltajina gore aradegerliyoruz.
//   speed_sensor = 00 -> ECU'da hiz sensoru yok; L/100 km icin GPS lazim
//
// 18.09 mars kaydi (RPM 0, VE 100): PW/MAP = 0.1000 = req_fuel x VE /
// 100 kPa, ofset yok -> ECU'nun olu zaman eklemedigiyle tutarli.
//
// INJ_CC_PER_MIN 0 yapilirsa hesap tamamen kapanir ("--").
// ============================================================

static const float INJ_CC_PER_MIN  = 440.0f;  // TAHMINI: kullanicinin hatirladigi "400 kusur"
static const int   INJ_COUNT       = 4;       // ECU: nCylinders 4, alternateCyl "3..0"
static const int   INJ_PER_CYCLE   = 1;       // ECU: (alternateCyl+1) / divider = 4 = 4 enjektor x 1

// ECU inj_deadtime (45 3F 38 32 2C x 16 us): 8, 10, 12, 14, 16 V
static const float INJ_DEAD_TABLE_MS[5] = { 1.104f, 1.008f, 0.896f, 0.800f, 0.704f };
bool  fuelConfigured();
float getFuelRateLph();     // anlik L/saat; ayarsizsa NAN
float getInjectorDeadMs();  // aku voltajina gore enjektor olu zamani, ms
float getFuelUsedL();       // son sifirlamadan beri litre (kontak kapaninca silinmez)
float getFuelAvgLph();      // motor calisirken ortalama L/saat; veri azsa NAN
float getEngineRunMin();    // son sifirlamadan beri motorun calistigi dakika
float getTripKm();          // son sifirlamadan beri GPS ile gidilen km (kontak kapaninca silinmez)
float getFuelAvgL100();     // son sifirlamadan beri ortalama L/100 km; 1 km'den azsa NAN
void  fuelAddKm(float km);  // SparkGps her GPS cozumunde cagirir
double fuelTotalKm();       // acilistan beri GPS yolu, km (hic sifirlanmaz; aracin km sayaci bundan ilerler)
void  resetFuelTrip();      // elle sifirlama: litre, yol ve sure 0; depo olcumu bozulur (kalibrasyona sayilmaz)

// Depo kalibrasyonu ve menzil (cihazda, NVS "sparkfuel"; ekran: YAKIT ALIMI sayfasi)
void    fuelBegin();             // sayaclari ve kalibrasyonu yukler (bir kez; ecuBegin de cagirir, ECU'suz kartta setup)
float   fuelCal();               // olcum katsayisi (1: kalibre edilmedi)
bool    fuelCalibrated();        // en az bir tam dolumla kalibre edildi mi
uint8_t fuelCalCount();          // kalibrasyona giren tam dolum sayisi
bool    fuelTankRef();           // sayac bir tam dolumda basladi mi (bu depodaki olcum ve menzil gecerli)
uint8_t fuelFillUp(float pumpL); // tam dolum, pompadaki L (0: girilmedi). YakitDolumSonuc; TUTARSIZ disinda sayaclar sifirlanir
bool    fuelPartial(float pumpL); // kismi dolum, pompadaki L: sonraki tam dolumda sayilir; depo olcumu yoksa false
void    fuelCalReset();          // katsayi 1'e doner, depo olcumu bozulur
float   fuelRangeKm(float tankL);  // kalan yakitla menzil, km; bilinmiyorsa NAN
void    fuelDebugSet(float usedL, float km);   // masada deneme: bu deponun litre ve km sayacini elle ayarla

// Yeni paket geldikce cagrilir (ecuPoll kendisi cagiriyor); gecen
// sureyle anlik tuketimi carpip toplar. 2 sn'den uzun bosluklar
// (baglanti koptu) toplanmaz.
void  fuelTick();
