// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// DGUS ilk deneme: ekrandaki "SAYAC" kutusuna artan sayi yazar, "DOKUN" butonunu dinler.
// Ekranda (DGUS Tool):
//   Data Variable  : VP 0x5000, 2 bayt tam sayi, 5 hane, ondalik 0
//   Return Key Code: VP 0x5100, tus degeri 0x0001
// Kablo: Super Mini GPIO4 -> ekran RX2, GPIO5 <- ekran TX2 (buyuk kart/PCB'de 41 ve 42)
// DGUS butonu TP_Code 0xFD05 ("asla kendiliginden gonderme") uretmisti. 13TouchFile.bin'de 0xFE05 yapilinca
// ekran basinca 5A A5 06 83 51 00 01 00 01 yollar. YOKLA=true: eski yontem, VP'yi 100 ms'de bir oku.
static const bool YOKLA = false;
#include <Arduino.h>

static const int DWIN_TX = 4;   // PCB'de 41
static const int DWIN_RX = 5;   // PCB'de 42
static const uint16_t VP_SAYAC = 0x5000;
static const uint16_t VP_BUTON = 0x5100;

HardwareSerial Dwin(1);
static uint16_t sayac = 0;
static uint8_t gelen[32];
static size_t n = 0;

static bool yoklamaBekliyor = false;
static uint32_t basis = 0;
static uint32_t sonTespit = 0;

static void vpYaz(uint16_t vp, uint16_t deger);
static void basisGeldi(uint16_t deger, const char* kaynak) {
  if (deger == 0) return;
  if (millis() - sonTespit > 300) { basis++; Serial.printf(">> DOKUN butonuna basildi (%lu. basis, %s)\n", (unsigned long)basis, kaynak); }
  sonTespit = millis();
  vpYaz(VP_BUTON, 0);
}   // parmak basili kaldikca ekran degeri tekrar yaziyor: 300 ms sessizlik = yeni basis

static void vpOku(uint16_t vp) {
  uint8_t k[] = {0x5A, 0xA5, 0x04, 0x83, (uint8_t)(vp >> 8), (uint8_t)vp, 0x01};
  Dwin.write(k, sizeof(k));
}

static void vpYaz(uint16_t vp, uint16_t deger) {
  uint8_t k[] = {0x5A, 0xA5, 0x05, 0x82, (uint8_t)(vp >> 8), (uint8_t)vp, (uint8_t)(deger >> 8), (uint8_t)deger};
  Dwin.write(k, sizeof(k));
}

// Ekrandan gelen cerceveleri ayikla: dokunma 5A A5 06 83 51 00 01 00 01
static void dinle() {
  while (Dwin.available()) {
    uint8_t b = Dwin.read();
    if (n == 0 && b != 0x5A) continue;
    if (n == 1 && b != 0xA5) { n = 0; continue; }
    gelen[n++] = b;
    if (n >= 3 && n == (size_t)gelen[2] + 3) {
      if (gelen[3] == 0x83) {
        uint16_t vp = gelen[4] << 8 | gelen[5];
        uint16_t deger = gelen[7] << 8 | gelen[8];
        if (vp == VP_BUTON && yoklamaBekliyor) { yoklamaBekliyor = false; basisGeldi(deger, "yoklama"); }
        else if (vp == VP_BUTON) basisGeldi(deger, "ekran kendisi gonderdi");
        else Serial.printf("EKRANDAN: VP 0x%04X = 0x%04X\n", vp, deger);
      }
      n = 0;
    }
    if (n >= sizeof(gelen)) n = 0;
  }
}

void setup() {
  Serial.begin(115200);
  Dwin.begin(115200, SERIAL_8N1, DWIN_RX, DWIN_TX);
  delay(500);
  Serial.println("=== DGUS sayac testi ===");
}

void loop() {
  static uint32_t son = 0;
  if (millis() - son >= 500) {
    son = millis();
    vpYaz(VP_SAYAC, sayac);
    Serial.printf("sayac = %u\n", sayac);
    sayac++;
  }
  static uint32_t sonYoklama = 0;
  if (YOKLA && millis() - sonYoklama >= 100) { sonYoklama = millis(); yoklamaBekliyor = true; vpOku(VP_BUTON); }
  dinle();
}
