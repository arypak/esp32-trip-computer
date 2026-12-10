// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// DWIN arayuz demosu (4 sayfa): ECU olmadan sahte degerlerle MOTOR, HARITA, YAKIT, DURUM.
// Ibre, rakamlar, kartlar, alarm renkleri, vites isigi, saat/GPS, sekmeye dokununca sayfa degisir.
// Ekrandaki dosyalar: display/build/DWIN_SET (uretici/uret.sh). Baslik: dwin_arayuz.h
//
// Kablo: Super Mini GPIO4 -> ekran RX2, GPIO5 <- ekran TX2. PCB'de 41/42 (DWIN_PCB tanimla).
#include <Arduino.h>
#include "dwin_arayuz.h"

#if defined(DWIN_PCB)
static const int DWIN_TX = 41, DWIN_RX = 42;
#else
static const int DWIN_TX = 4, DWIN_RX = 5;
#endif

HardwareSerial Dwin(1);

// .ino otomatik prototipleri ilk fonksiyondan once eklenir: tip burada tanimli olmali
struct Durum { int rpm, tps, hiz, map, clt, iat, aku10; float f; };

// RGB565 (TFT paletiyle ayni)
static const uint16_t C_TEXT = 0xFFFF, C_ACC = 0x05FF, C_WARN = 0xFCE0, C_DANGER = 0xFA06, C_TRACK = 0x2124, C_BLACK = 0x0000;
static const int GCX = 222;

// ---------------- DWIN haberlesme ----------------

static void yaz(uint16_t vp, const uint16_t *w, uint8_t n) {
  uint8_t b[6 + 2 * 40];
  b[0] = 0x5A; b[1] = 0xA5; b[2] = 3 + 2 * n; b[3] = 0x82; b[4] = vp >> 8; b[5] = vp;
  for (uint8_t i = 0; i < n; i++) { b[6 + 2 * i] = w[i] >> 8; b[7 + 2 * i] = w[i]; }
  Dwin.write(b, 6 + 2 * n);
}
static void yaz1(uint16_t vp, uint16_t v) { yaz(vp, &v, 1); }
static void oku(uint16_t vp, uint8_t n) {
  uint8_t b[] = {0x5A, 0xA5, 0x04, 0x83, (uint8_t)(vp >> 8), (uint8_t)vp, n};
  Dwin.write(b, sizeof b);
}
static void sayfaYap(uint8_t p) { uint16_t w[2] = {0x5A01, p}; yaz(0x0084, w, 2); }

// Degismeyen degeri tekrar yollama: saniyede yuzlerce komut ekrani bogar. Her adresin son degeri
// burada; 2 sn'de bir (ve sayfa degisince) sifirlanir, ekran yeniden baslasa da toparlar.
static const int ONB_N = 160;
static uint16_t onbAdr[ONB_N], onbDeger[ONB_N]; static int onbSayi = 0;
static void onbellekSifirla() { onbSayi = 0; }
static bool degisti(uint16_t adr, uint16_t v) {
  for (int i = 0; i < onbSayi; i++) if (onbAdr[i] == adr) { if (onbDeger[i] == v) return false; onbDeger[i] = v; return true; }
  if (onbSayi < ONB_N) { onbAdr[onbSayi] = adr; onbDeger[onbSayi] = v; onbSayi++; }
  return true;
}
static void yazD(uint16_t vp, uint16_t v) { if (degisti(vp, v)) yaz1(vp, v); }
static void yazBlokD(uint16_t vp, const uint16_t *w, uint8_t n) {
  int ilk = -1, son = -1;
  for (int i = 0; i < n; i++) if (degisti(vp + i, w[i])) { if (ilk < 0) ilk = i; son = i; }
  if (ilk >= 0) yaz(vp + ilk, w + ilk, son - ilk + 1);
}
static void yaz32D(uint16_t vp, uint32_t v) { uint16_t w[2] = {(uint16_t)(v >> 16), (uint16_t)v}; yazBlokD(vp, w, 2); }

// Gelen cerceveler: OK cevaplari atlanir, 0x0016 dokunma durumu islenir
static uint8_t fr[48]; static uint8_t fn = 0;
static uint8_t tpDurum = 0; static uint16_t tpX = 0, tpY = 0; static bool tpYeni = false;
static void dinle() {
  while (Dwin.available()) {
    uint8_t c = Dwin.read();
    if (fn == 0 && c != 0x5A) continue;
    if (fn == 1 && c != 0xA5) { fn = 0; continue; }
    fr[fn++] = c;
    if (fn >= 3 && fn == fr[2] + 3) {
      if (fr[3] == 0x83 && fr[4] == 0x00 && fr[5] == 0x16 && fn >= 13) {
        tpDurum = fr[8]; tpX = fr[9] << 8 | fr[10]; tpY = fr[11] << 8 | fr[12]; tpYeni = true;
      }
      fn = 0;
    }
    if (fn >= sizeof fr) fn = 0;
  }
}

// ---------------- yardimcilar ----------------

static int metinGenisligi(const DwinDigits &d, const char *s) {
  int w = 0;
  for (; *s; s++) w += (*s == '-') ? d.w[10] : (*s == '.') ? d.w[11] : d.w[*s - '0'];
  return w;
}
// Sola hizali sanatsal degiskeni cx etrafinda ortala (SP+1 = x)
static void ortalaMetin(uint16_t sp, const DwinDigits &d, const char *s, int cx) { yazD(sp + 1, cx - metinGenisligi(d, s) / 2); }
static void ortala(uint16_t sp, const DwinDigits &d, int deger, int cx) { char s[12]; snprintf(s, sizeof s, "%d", deger); ortalaMetin(sp, d, s, cx); }
static void rakamTakimi(uint16_t sp, const DwinDigits &d) { yazD(sp + 3, d.icon0); }
static void haneler(uint16_t sp, uint8_t tam, uint8_t ondalik) { yazD(sp + 5, (tam << 8) | ondalik); }   // SP+5: tam/ondalik hane
static void cubukRenk(uint16_t sp, uint16_t fg, uint16_t bg) { uint16_t w[2] = {fg, bg}; yazBlokD(sp + 6, w, 2); }
static void ikonAraligi(uint16_t sp, uint16_t ilk, uint16_t son) { uint16_t w[2] = {ilk, son}; yazBlokD(sp + 5, w, 2); }   // degisken ikon SP+5/6
static int yayKaresi(float norm) { norm = constrain(norm, 0.0f, 1.0f); return (int)(norm * (DWIN_ARC_N - 1) + 0.5f); }

// ---------------- demo verisi ----------------

static uint8_t sayfa = 0;
static float yakitHarcanan = 12.3f, yolKm = 138.0f;
static uint32_t paket = 15000;

static Durum hesapla(uint32_t t) {
  Durum d;
  d.f = (1 - cosf(t / 1000.0f * 2 * PI / 9.0f)) / 2;          // 9 sn'lik devir dalgasi
  d.rpm = 800 + (int)(d.f * 6600);
  d.tps = (int)(d.f * 100);
  d.hiz = (int)(d.f * 140);
  d.map = 35 + (int)(d.f * 205);
  float g = (1 - cosf(t / 1000.0f * 2 * PI / 40.0f)) / 2;     // 40 sn'lik isinma
  d.clt = 70 + (int)(g * 45);
  d.iat = 25 + (int)(g * 45);
  d.aku10 = (t / 15000) % 4 == 3 ? 120 : 138;
  return d;
}

// ---------------- sayfalar ----------------

static void ustBar(uint32_t t, const Durum &d, bool yanip, uint8_t mapAl, uint8_t dutyAl) {
  if ((t / 10000) % 2 == 0) {      // 10 sn saat, 10 sn "UYDU n"
    uint32_t dk = 14 * 60 + 35 + t / 60000;
    uint16_t w[5] = {(uint16_t)(dk / 60 % 24 / 10), (uint16_t)(dk / 60 % 24 % 10), (uint16_t)(dk % 60 / 10), (uint16_t)(dk % 60 % 10), 1};
    yazD(VP_GPS, 0);
    yazBlokD(VP_SAAT0, w, 5);
  } else {
    uint16_t w[5] = {10, 10, 10, 10, 0};
    yazBlokD(VP_SAAT0, w, 5);
    yazD(VP_GPS, 2 + 7);            // UYDU 7
  }
  yazD(VP_AKU, d.aku10);
  yazD(VP_AKUBOX, 0);
  rakamTakimi(sayfa == 0 ? SP_AKU_P0 : sayfa == 1 ? SP_AKU_P1 : sayfa == 2 ? SP_AKU_P2 : SP_AKU_P3, d.aku10 < 122 ? DIG_BAT_WARN : DIG_BAT_OK);

  // Vites isigi: sinir 7000, pencere 2000 rpm; sinirda 100 ms'de yanip soner
  uint16_t vites = 0;
  if (d.rpm >= 5000) vites = d.rpm >= 7000 ? (((t / 100) % 2) ? 12 : 1) : 1 + min(10, (d.rpm - 5000) / 200 + 1);
  yazD(VP_VITES_ISIGI, vites);

  // Kutusu baska sayfadaki alarm o sayfanin sekmesini yakip sondurur
  uint16_t sekme[4] = {0, 0, 0, 0};
  if (sayfa != 0 && mapAl && yanip) sekme[0] = mapAl;
  if (sayfa != 1 && dutyAl && yanip) sekme[1] = dutyAl;
  yazBlokD(VP_SEKME_ALARM0, sekme, 4);
}

static void sayfaMotor(const Durum &d, bool yanip, uint8_t mapAl) {
  uint8_t mapG = (mapAl && yanip) ? mapAl : 0;
  uint8_t cltAl = d.clt > 110 ? 2 : 0;
  uint8_t cltG = (cltAl && yanip) ? cltAl : 0;
  uint16_t blok[13] = {
    (uint16_t)yayKaresi(d.rpm / 8000.0f), (uint16_t)d.rpm, (uint16_t)d.tps, (uint16_t)d.hiz,
    mapG, (uint16_t)d.map, (uint16_t)d.map,
    cltG, (uint16_t)d.clt, (uint16_t)d.clt,
    0, (uint16_t)d.iat, (uint16_t)d.iat
  };
  yazBlokD(VP_MOTOR_YAY, blok, 13);
  ortala(SP_RPM_P0, DIG_BIG_WHITE, d.rpm, GCX);
  ortala(SP_TPS_P0, DIG_MID_ACC, d.tps, GCX);

  rakamTakimi(SP_KART0_DEGER_P0, mapG == 1 ? DIG_CARD_ONWARN : mapG == 2 ? DIG_CARD_ONDANGER : DIG_CARD_WHITE);
  cubukRenk(SP_KART0_CUBUK_P0, mapG == 1 ? C_BLACK : mapG == 2 ? C_TEXT : C_ACC, C_TRACK);

  uint16_t cRenk = d.clt > 108 ? C_DANGER : d.clt > 96 ? C_WARN : C_ACC;
  rakamTakimi(SP_KART1_DEGER_P0, cltG == 2 ? DIG_CARD_ONDANGER : d.clt > 108 ? DIG_CARD_DANGER : d.clt > 96 ? DIG_CARD_WARN : DIG_CARD_ACC);
  cubukRenk(SP_KART1_CUBUK_P0, cltG == 2 ? C_TEXT : cRenk, C_TRACK);

  rakamTakimi(SP_KART2_DEGER_P0, d.iat > 65 ? DIG_CARD_DANGER : d.iat > 50 ? DIG_CARD_WARN : DIG_CARD_ACC);
  cubukRenk(SP_KART2_CUBUK_P0, d.iat > 65 ? C_DANGER : d.iat > 50 ? C_WARN : C_ACC, C_TRACK);
}

static void sayfaHarita(const Durum &d, bool yanip, uint8_t dutyAl, float adv, int ve, int pw100, int duty) {
  yazD(VP_HAR_YAY, yayKaresi(adv / 40.0f));
  yazD(VP_ADV, (uint16_t)(int16_t)lroundf(adv * 10));
  char s[12]; snprintf(s, sizeof s, "%.1f", adv);
  ortalaMetin(SP_ADV_P1, DIG_BIG_WHITE, s, GCX);
  yazD(VP_HAR_RPM, d.rpm);
  ortala(SP_HAR_RPM_P1, DIG_MID_ACC, d.rpm, GCX);

  yazD(VP_HAR_KART0_DEGER, ve);
  yazD(VP_HAR_KART1_DEGER, pw100);

  uint8_t dG = (dutyAl && yanip) ? dutyAl : 0;
  yazD(VP_HAR_KART2_KAPAK, dG);
  yazD(VP_HAR_KART2_DEGER, duty);
  yazD(VP_HAR_KART2_CUBUK, duty);
  uint16_t dRenk = duty > 90 ? C_DANGER : duty > 80 ? C_WARN : C_ACC;
  rakamTakimi(SP_HAR_KART2_DEGER_P1, dG == 1 ? DIG_CARD_ONWARN : dG == 2 ? DIG_CARD_ONDANGER :
                                     duty > 90 ? DIG_CARD_DANGER : duty > 80 ? DIG_CARD_WARN : DIG_CARD_ACC);
  cubukRenk(SP_HAR_KART2_CUBUK_P1, dG == 1 ? C_BLACK : dG == 2 ? C_TEXT : dRenk, C_TRACK);
}

static void sayfaYakit(const Durum &d) {
  // GPS hizi 10 km/h ustunde L/100 km, altinda L/saat (TFT ile ayni)
  bool gidiyor = d.hiz >= 10;
  float lph = 0.8f + 14.0f * d.f;
  float val = gidiyor ? lph / d.hiz * 100.0f : lph;
  if (val > 99.9f) val = 99.9f;
  float norm = val / (gidiyor ? 30.0f : 20.0f);
  uint16_t ilk = gidiyor ? ICON_YAKIT_L100 : ICON_YAKIT_LSAAT;

  ikonAraligi(SP_YAK_YAY_P2, ilk, ilk + DWIN_ARC_N - 1);
  yazD(VP_YAK_YAY, yayKaresi(norm));
  yazD(VP_YAK_DEGER, (uint16_t)lroundf(val * 10));
  char s[12]; snprintf(s, sizeof s, "%.1f", val);
  ortalaMetin(SP_YAK_DEGER_P2, DIG_BIG_WHITE, s, GCX);
  yazD(VP_YAK_TIRE, 0);
  yazD(VP_YAK_ETIKET, 2);          // TAHMINI

  // HARCANAN: <10 -> 2 ondalik, <100 -> 1, sonra tam sayi
  if (yakitHarcanan < 10)       { haneler(SP_YAK_KART0_DEGER_P2, 1, 2); yazD(VP_YAK_KART0_DEGER, (uint16_t)lroundf(yakitHarcanan * 100)); }
  else if (yakitHarcanan < 100) { haneler(SP_YAK_KART0_DEGER_P2, 2, 1); yazD(VP_YAK_KART0_DEGER, (uint16_t)lroundf(yakitHarcanan * 10)); }
  else                          { haneler(SP_YAK_KART0_DEGER_P2, 3, 0); yazD(VP_YAK_KART0_DEGER, (uint16_t)lroundf(yakitHarcanan)); }
  yazD(VP_YAK_KART0_TIRE, 0);
  yazD(VP_YAK_KART1_DEGER, 91);    // ortalama 9.1
  yazD(VP_YAK_KART1_TIRE, 0);
  if (yolKm < 1000) { haneler(SP_YAK_KART2_DEGER_P2, 3, 1); yazD(VP_YAK_KART2_DEGER, (uint16_t)lroundf(yolKm * 10)); }
  else              { haneler(SP_YAK_KART2_DEGER_P2, 4, 0); yazD(VP_YAK_KART2_DEGER, (uint16_t)lroundf(yolKm)); }
}

static void sayfaDurum(const Durum &d, float adv, int ve) {
  static int sonTps = 0;
  uint16_t isik[9] = {
    1,                                   // Calisiyor
    0, 0, 0,                             // Mars, Mars sonrasi, Uyari
    (uint16_t)(d.tps > sonTps + 2),      // Hizlanma zenginlestirme
    (uint16_t)(d.tps < sonTps - 2),      // Yavaslama
    0,                                   // WBO2 isitici
    (uint16_t)(d.rpm < 1000),            // Rolanti
    0                                    // Kapali cevrim
  };
  sonTps = d.tps;
  yazBlokD(VP_DURUM_ISIK0, isik, 9);
  uint16_t tablo[7] = {
    (uint16_t)(d.tps * 255 / 100), (uint16_t)ve, 100, (uint16_t)(100 + max(0, 85 - d.clt)),
    (uint16_t)(int16_t)lroundf(adv * 10), 1000, 1042
  };
  yazBlokD(VP_DURUM_TABLO0, tablo, 7);
  yaz32D(VP_DURUM_TABLO7, paket);
  yaz32D(VP_DURUM_TABLO8, 2);
  yaz32D(VP_DURUM_TABLO9, 0);
}

// Ekran ESP32'den gec acilir; erken yollanan degerler kaybolur. Surum sorusuna cevap gelene kadar bekle.
static void ekranHazirBekle() {
  uint32_t t0 = millis();
  while (millis() - t0 < 6000) {
    while (Dwin.available()) Dwin.read();
    oku(0x000F, 1);
    uint32_t t1 = millis();
    while (millis() - t1 < 100) {
      if (Dwin.available() >= 9) { Serial.printf("ekran hazir (%lu ms)\n", (unsigned long)(millis() - t0)); while (Dwin.available()) Dwin.read(); return; }
    }
  }
  Serial.println("ekran cevap vermedi, yine de basliyor");
}

void setup() {
  Serial.begin(115200);
  // Super Mini'de Serial yerel USB (HWCDC): Mac portu okumazken her printf tampon dolunca
  // beklemeye girer ve dongu saniyelerce donar (olculdu: 16 sn). 0 = asla bekleme, yaz ya da at.
  Serial.setTxTimeoutMs(0);
  Dwin.begin(115200, SERIAL_8N1, DWIN_RX, DWIN_TX);
  Serial.println("=== DWIN arayuz demosu ===");
  ekranHazirBekle();
  sayfaYap(0);
}

void loop() {
  uint32_t t = millis();
  dinle();

  // 2 sn'de bir her seyi bastan yolla
  static uint32_t sonTazele = 0;
  if (t - sonTazele >= 2000) { sonTazele = t; onbellekSifirla(); }

  // Dokunma: 50 ms'de bir 0x0016; sekmeye ilk basista sayfa degisir
  static uint32_t sonTp = 0; static bool basili = false;
  if (t - sonTp >= 50) { sonTp = t; oku(0x0016, 4); }
  if (tpYeni) {
    tpYeni = false;
    bool simdi = (tpDurum == 1 || tpDurum == 3);
    if (simdi && !basili && tpY > 416 && tpX < 800) {
      uint8_t p = tpX / 200;
      if (p != sayfa) { sayfa = p; sayfaYap(p); onbellekSifirla(); Serial.printf("[page] %u\n", p); }
    }
    basili = simdi;
  }

  // 20 Hz guncelleme (DURUM 4 Hz, TFT'deki gibi)
  static uint32_t sonKare = 0;
  if (t - sonKare < 50) return;
  float dt = (t - sonKare) / 1000.0f;
  sonKare = t;

  Durum d = hesapla(t);
  bool yanip = (t / 300) % 2;          // alarm kutulari yanip soner
  // Avans: rolantide eksiye iner (-3), orta devirde ~30, tam yukte ~20
  float adv = -3.0f + 33.0f * sinf(d.f * PI * 0.85f) + 6.0f * d.f;
  int ve = 40 + (int)(45 * d.f);
  int pw100 = 150 + (int)(820 * d.f);
  int duty = 8 + (int)(88 * d.f * d.f);
  uint8_t mapAl = d.map > 230 ? 2 : d.map > 200 ? 1 : 0;
  uint8_t dutyAl = duty > 90 ? 2 : 0;

  // Sayaclar her sayfada ilerler (demoda 20 kat hizli)
  float lph = 0.8f + 14.0f * d.f;
  yakitHarcanan += lph * dt / 3600.0f * 20;
  yolKm += d.hiz * dt / 3600.0f * 20;
  paket += (uint32_t)(10 * dt + 0.5f);

  ustBar(t, d, yanip, mapAl, dutyAl);

  if (sayfa == 0)      sayfaMotor(d, yanip, mapAl);
  else if (sayfa == 1) sayfaHarita(d, yanip, dutyAl, adv, ve, pw100, duty);
  else if (sayfa == 2) sayfaYakit(d);
  else {
    static uint32_t sonDurum = 0;
    if (t - sonDurum >= 250) { sonDurum = t; sayfaDurum(d, adv, ve); }
  }
}
