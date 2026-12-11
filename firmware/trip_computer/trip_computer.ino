// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

#include <Arduino.h>
#include <SparkEcu.h>
#include <SparkGps.h>
#include <SparkPerf.h>
#include <SparkHesap.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoOTA.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Wire.h>
#include <esp_littlefs.h>
#include <esp_partition.h>
#include <nvs.h>             // ayar yedegi (yedek.ino); tipleri Arduino'nun urettigi prototiplerden once bilinmeli
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include "dwin_arayuz.h"
#include "surum.h"

// ============================================================
// ESP32 TRIP COMPUTER / SPARK CORE-8 R2 (VEMS)  -  DWIN 4.3" SURUMU
// (yazarin Ford Sierra'sinda gelistirildi; acilis animasyonu o araba)
// ESP32-S3 N16R8 (v2-S3 tasiyici kart) + DWIN DMG80480C043_01WTC (800x480, T5L)
// USB HOST -> FT232R -> 19200 -> 'A' -> 56 BYTE
//
// ECU, GPS, yakit/yol sayaclari ve alarmlar TFT surumuyle ayni (SparkEcu
// kutuphanesi, alarmlar.ino). Fark sadece ekran: cizim ESP32'de degil, ekranin
// icinde. Arayuz dosyalari display/build/DWIN_SET (uretici/uret.sh) SD
// kartla ekrana yuklenir; ESP32 sadece degerleri (VP) ve gorunum ayarlarini
// (SP) seri hattan yazar. VP/SP adresleri dwin_arayuz.h'da (uretilir).
//
// Baglanti (v2-S3 kart):
//   Ekran (HMI soketi)  RX2 <- GPIO41, TX2 -> GPIO42 (R15 1k), 115200 8N1
//   GPS (NEO-M8N)       TX -> GPIO18, RX -> GPIO17 (UART1)
//   ECU                 USB1 soketi (GPIO19/20, USB host)
//   Uyari LED'i         EXT pin 3 (GPIO2) -> 150 ohm -> LED -> EXT pin 2 (GND), istege bagli
//   Dis sensor BME280   OLED soketi (SDA 8, SCL 9), istege bagli; pin sirasi modulden farkli, kabloyla
// Masa denemesi: ESP32-S3 Super Mini, ekran GPIO4/5, GPS GPIO6/7 (istege bagli), ECU yok
//   (derlerken -DSUPER_MINI; ECU USB'si yok, demo AYARLAR > GOSTERGE'den).
//
// Dokunma:
//   ust bar sag ucu (cark): AYARLAR (ayarlar.ino); ust barin geri kalani dokunmaya kapali
//   sekme: o sayfa (sola / saga dokunup sayfa degistirme, ust bardan isik 1.4.1'de; ust bara uzun basis
//   ve alarm susturma 1.5.0'da kalkti: alarm deger normale donene kadar surer)
//   orta uzun: YAKIT'ta YAKIT ALIMI (yakit kalibrasyonu, yakit_dolum.ino). Demo AYARLAR > GOSTERGE'de.
//   kart uzun (MOTOR, HARITA): o kartin MAX degeri sifirlanir
//   YOLCULUK: yolculuk kartina uzun = sifirla, rakim kartina uzun = evi kaydet
//   PERFORMANS: DRAG/TUR secimi, ROLLOUT, CIZGI KOY; G-metreye uzun = en yuksekleri sil,
//   tabloya uzun = en iyileri / turlari sil
//
// Arayuz v2: tema MODERN (simdilik tek); renkler 7 renklik paletten: 8 hazir kombinasyon ya da ozel
// (gosterge, cubuk, vurgu ayri ayri). Her renk ekranda ayri ikon; ESP32 deger ya da SP ile secer.
// Gosterge yayi 64 px karolara bolunmus (flash'a tum renkler sigsin diye): deger = renk * durum sayisi + durum.
// Devir gostergesinin ust siniri ve kirmizi bolgesi ayarlanabilir (kirmizi bolge = DEVIR alarminin ust siniri).
// Birimler METRIK ya da US (AYARLAR > EKRAN): icerde hep metrik, ekrana yazarken cevrilir. MAP kartinda BOOST /
// VAKUM; sag yaridaki kartlarin MAX'i kontaktan beri tutulur.
// ============================================================

#if defined(SUPER_MINI)
static const int DWIN_TX = 4, DWIN_RX = 5;
static const int GPS_RX = 6, GPS_TX = 7;      // masada: GPS'in TX'i -> 6, RX'i <- 7 (Super Mini'de 17/18 yok)
#define ECU_YOK
#else
static const int DWIN_TX = 41, DWIN_RX = 42;
static const int GPS_RX = 18, GPS_TX = 17;     // kart: GPS soketi
#endif

HardwareSerial Dwin(2);   // UART1 GPS'te (SparkGps: Serial1)

// Yerlesim (uretici/arayuz.swift ile ayni)
static const int GCX = 226;          // gosterge merkezi
static const int TOP_TOUCH_H = 60;   // ust bar 52 px + dokunma payi
static const int GEAR_X0 = 728;      // ust barin sag ucu: cark (ayarlar)
static const int TAB_Y = 412;
static const int MID_X0 = 250, MID_X1 = 550;
static const int KART_X0 = 430, KART_X1 = 780, KART_H = 108;   // sag yaridaki kartlar
static const int KART_Y[3] = { 66, 182, 298 };

#define DEBOUNCE_MS   200
#define LONGPRESS_MS  800

// .ino otomatik prototipleri ilk fonksiyondan once eklenir: tipler burada
struct Smooth { float val; bool init; };

// Surus kaydi (kayit.ino): satir ve dosya basi. Ayrintilar kayit.ino'da.
struct __attribute__((packed)) KayitSatir {
  uint32_t ms;          // kayit basindan
  uint16_t rpm;
  uint16_t map10;       // kPa x10
  int16_t  clt;         // C
  int8_t   iat;         // C
  uint8_t  tps;         // %
  uint8_t  aku10;       // V x10
  uint8_t  ve;          // %
  uint16_t pw100;       // ms x100
  uint8_t  duty;        // %
  int16_t  avans10;     // derece x10
  uint8_t  ego;         // %
  uint8_t  isinma;      // %
  uint8_t  dwell10;     // ms x10
  uint16_t bitler;      // ECU motor bitleri, bit 8 kapali cevrim
  uint16_t yakit100;    // L/saat x100, 0xFFFF yok
  uint16_t hiz10;       // km/h x10 (GPS), 0xFFFF yok
  int32_t  enlem, boylam;   // 1e-7 derece
  int16_t  rakim;       // m
  uint8_t  uydu;
};
static_assert(sizeof(KayitSatir) == 39, "kayit satiri 39 bayt");

// Dosya basi. Saat: ilk gecerli GPS saati (UTC) ve o andaki satirin ms'i; satir saati = saat + (ms - zamanMs)
struct __attribute__((packed)) KayitBaslik {
  char     imza[4];     // "SRK1"
  uint8_t  surum, satirBoy, demo, zamanVar;
  uint16_t yil;
  uint8_t  ay, gun, saat, dakika, saniye;
  uint32_t zamanMs;
  uint8_t  parca;       // 0 surusun ilk dosyasi; 1, 2...: ayni surusun devami (dosya bolumun 1/4'unu asinca)
  uint8_t  bos[12];
};
static_assert(sizeof(KayitBaslik) == 32, "kayit basligi 32 bayt");

// Kayit ozeti (/kayit/kNNNNN.ozt): kayit gorevi arka planda bir kez hesaplar, web listesi gosterir (kayit.ino)
struct __attribute__((packed)) KayitOzet {
  char     imza[4];     // "OZT1"
  uint32_t satir, sureMs;
  float    km, litre;   // GPS hizindan yol (>= 2 km/h), anlik yakittan litre
  uint16_t maxRpm, maxHiz10, maxMap10;
  int16_t  maxClt;
  uint8_t  hizVar, gps;  // GPS hizi / konumu olan satir var mi
  uint8_t  bos[2];
};
static_assert(sizeof(KayitOzet) == 32, "kayit ozeti 32 bayt");

enum UiState : uint8_t { UI_BOOT, UI_WAITING, UI_CONNECTED, UI_NODATA, UI_DASH, UI_SETTINGS };

// Alarm kanallari ve kutu gorunumleri (alarmlar.ino). Ana dosya once birlestirildigi icin burada.
#define AL_RPM      0
#define AL_CLT      1
#define AL_IAT      2
#define AL_MAP      3
#define AL_DUTY     4
#define AL_BAT      5
#define AL_SPEED    6
#define AL_COUNT    7

#define BOX_NORMAL  0
#define BOX_WARN    1     // sari: sinira yaklasti
#define BOX_ALARM   2     // kirmizi: sinir asildi

// Alt sekmeler: MOTOR, HARITA, YAKIT, YOLCULUK, PERFORMANS, DURUM. Ekrandaki resim numaralari farkli
// (sayfalar sonradan eklendi); PERFORMANS TUR modunda 14.
static const int PAGE_COUNT = 6;
static const uint8_t PAGE_STATUS = 4;    // acilis ve durum ekrani
static const uint8_t SAYFA_RESIM[PAGE_COUNT] = { 0, 1, 2, 12, 13, 3 };
static const uint8_t P_YOLCULUK = 3, P_PERFORMANS = 4, P_DURUM = 5;

bool usbHostOk = false;
bool hadData   = false;
bool demoMode  = false;
Preferences uiPrefs;
UiState uiState = UI_BOOT;
uint8_t page = 0;

// Gorunum ayarlari (AYARLAR > GORUNUM / EKRAN / GOSTERGE), NVS 'sierraui'
uint8_t renkSecim = 0;               // 0..RENK_HAZIR_N-1 hazir kombinasyon, RENK_HAZIR_N = ozel
uint8_t ozelRenk[3] = { 0, 0, 0 };   // ozel: gosterge, cubuk, vurgu (palet sirasi)
uint8_t blSeviye = 9;      // ekran isigi 0..9 = %10..%100
uint8_t rpmMaxIdx = 1;     // devir gostergesi ust siniri: RPM_MAX_DEG[]
static const uint16_t RPM_MAX_DEG[3] = { 7000, 8000, 9000 };
bool birimUS = false;      // AYARLAR > EKRAN > BIRIMLER: ekranda US birimleri. Icerde (ECU, alarm, NVS) hep metrik.
uint8_t  depoL      = 60;  // YAKIT ALIMI > DEPO HACMI, litre (NVS "depo_l"): menzil icin
uint32_t yakitFiyat = 0;   // litre fiyati, kurus (YAKIT ALIMI'nda odenen tutardan; NVS "yakit_fiyat"): harcanan para
float atmKpa = 101.3f;     // BOOST sifiri: kontak acik, motor dururken olculen MAP (yukseklik, sensor sapmasi)
unsigned long atmOlcumMs = 0;   // atmKpa en son ne zaman olculdu (barometre)

// Ses ve gece modu (AYARLAR > ALARMLAR / EKRAN), NVS 'sierraui'
bool    sesAcik    = true;       // kirmizi alarmda ekranin buzzer'i
uint8_t geceMod    = 0;          // 0 KAPALI, 1 OTOMATIK (gunes batinca)
uint8_t geceSeviye = 2;          // gece isigi 0..9 = %10..%100
bool    geceAktif  = false;      // su an gece isigi mi

// PERFORMANS sayfasi TUR modunda mi (resim 14)
bool perfTurModu = false;
bool durumSistem = false;      // DURUM sekmesi: ECU (resim 3) ya da SISTEM (resim 17), sistem.ino

// Dis sensor (BME280, PCB'deki OLED soketi) ve internetten hava durumu (baglanti.ino)
bool  bmeVar = false;
float disSicaklik = NAN, disBasincHpa = NAN, disNem = NAN;
HavaDurumu havaNet = { false, 0, 0, 0, 0, 255, true };
unsigned long havaNetMs = 0;     // son basarili hava cekimi (millis)


// ============================================================
// DWIN HABERLESME
// ============================================================

static void dwYaz(uint16_t vp, const uint16_t *w, uint8_t n) {
  uint8_t b[6 + 2 * 40];
  b[0] = 0x5A; b[1] = 0xA5; b[2] = 3 + 2 * n; b[3] = 0x82; b[4] = vp >> 8; b[5] = vp;
  for (uint8_t i = 0; i < n; i++) { b[6 + 2 * i] = w[i] >> 8; b[7 + 2 * i] = w[i]; }
  Dwin.write(b, 6 + 2 * n);
}

static void dwOku(uint16_t vp, uint8_t n) {
  uint8_t b[] = {0x5A, 0xA5, 0x04, 0x83, (uint8_t)(vp >> 8), (uint8_t)vp, n};
  Dwin.write(b, sizeof b);
}

// Degismeyen degeri tekrar yollama: saniyede yuzlerce komut ekrani bogar (olculdu: %70 mesgul).
// Her adresin son degeri burada; 2 sn'de bir ve sayfa degisince sifirlanir.
static const int ONB_N = 200;
static uint16_t onbAdr[ONB_N], onbDeger[ONB_N];
static int onbSayi = 0;

static void onbellekSifirla() { onbSayi = 0; }

static bool degisti(uint16_t adr, uint16_t v) {
  for (int i = 0; i < onbSayi; i++) {
    if (onbAdr[i] == adr) {
      if (onbDeger[i] == v) return false;
      onbDeger[i] = v;
      return true;
    }
  }
  if (onbSayi < ONB_N) { onbAdr[onbSayi] = adr; onbDeger[onbSayi] = v; onbSayi++; }
  return true;
}

static void yazD(uint16_t vp, uint16_t v) { if (degisti(vp, v)) dwYaz(vp, &v, 1); }

static void yazBlokD(uint16_t vp, const uint16_t *w, uint8_t n) {
  int ilk = -1, son = -1;
  for (int i = 0; i < n; i++) if (degisti(vp + i, w[i])) { if (ilk < 0) ilk = i; son = i; }
  if (ilk >= 0) dwYaz(vp + ilk, w + ilk, son - ilk + 1);
}

static void yaz32D(uint16_t vp, uint32_t v) {
  uint16_t w[2] = {(uint16_t)(v >> 16), (uint16_t)v};
  yazBlokD(vp, w, 2);
}

static unsigned long sayfaYapMs = 0;      // son sayfa komutu (sayfa bekcisi bundan once sorulan cevabi saymaz)

static void sayfaYap(uint8_t p) {
  uint16_t w[2] = {0x5A01, p};
  dwYaz(0x0084, w, 2);
  onbellekSifirla();   // SP'ler sayfa acilinca dosyadan yeniden yuklenir
  sayfaYapMs = millis();
}

// Gelen cerceveler: "OK" cevaplari atlanir, 0x0016 dokunma durumu islenir
static uint8_t fr[48];
static uint8_t fn = 0;
static uint8_t tpDurum = 0;
static uint16_t tpX = 0, tpY = 0;
static bool tpYeni = false;
static int16_t ekranSayfasi = -1;     // 0x0014 PIC_Now; ekran yeniden baslarsa beklenenden farkli cikar
static unsigned long sonSayfaSorMs = 0;   // sayfa bekcisi son soru (ekran guncellemesinden sonra hemen sorulsun)

static void dwDinle() {
  while (Dwin.available()) {
    uint8_t c = Dwin.read();
    if (fn == 0 && c != 0x5A) continue;
    if (fn == 1 && c != 0xA5) { fn = 0; continue; }
    fr[fn++] = c;
    if (fn >= 3 && fn == fr[2] + 3) {
      if (fr[3] == 0x83 && fr[4] == 0x00 && fr[5] == 0x14 && fn >= 9) ekranSayfasi = fr[7] << 8 | fr[8];
      if (fr[3] == 0x83 && fr[4] == 0x00 && fr[5] == 0x16 && fn >= 13) {
        tpDurum = fr[8];
        tpX = fr[9] << 8 | fr[10];
        tpY = fr[11] << 8 | fr[12];
        tpYeni = true;
      }
      fn = 0;
    }
    if (fn >= sizeof fr) fn = 0;
  }
}

// Ekran ESP32'den gec acilir; erken yollanan degerler kaybolur. Surum sorusuna cevap gelene kadar bekle.
static void ekranHazirBekle() {
  unsigned long t0 = millis();
  while (millis() - t0 < 6000) {
    bekciBesle();                       // 6 sn bekcinin 5 sn'sinden uzun
    while (Dwin.available()) Dwin.read();
    dwOku(0x000F, 1);
    unsigned long t1 = millis();
    while (millis() - t1 < 100) {
      if (Dwin.available() >= 9) {
        Serial.printf("[ekran] hazir (%lu ms)\n", millis() - t0);
        while (Dwin.available()) Dwin.read();
        return;
      }
    }
  }
  Serial.println("[ekran] cevap vermedi, yine de basliyor");
}


// ---------------- gorunum yardimcilari ----------------

static int metinGenisligi(const DwinDigits &d, const char *s) {
  int w = 0;
  for (; *s; s++) w += (*s == '-') ? d.w[10] : (*s == '.') ? d.w[11] : d.w[*s - '0'];
  return w;
}

// Sola hizali sanatsal degiskeni cx etrafinda ortala (SP+1 = x)
static void ortalaMetin(uint16_t sp, const DwinDigits &d, const char *s, int cx) { yazD(sp + 1, cx - metinGenisligi(d, s) / 2); }

static void rakamTakimi(uint16_t sp, const DwinDigits &d) { yazD(sp + 3, d.icon0); }           // SP+3: ICON0
static void haneler(uint16_t sp, uint8_t tam, uint8_t ondalik) { yazD(sp + 5, (tam << 8) | ondalik); }

static void ikonAraligi(uint16_t sp, uint16_t ilk, uint16_t son) {   // degisken ikon SP+5/6
  uint16_t w[2] = {ilk, son};
  yazBlokD(sp + 5, w, 2);
}

static uint16_t yayKaresi(float norm) {
  if (isnan(norm) || norm < 0) norm = 0;
  if (norm > 1) norm = 1;
  return (uint16_t)(norm * (DWIN_ARC_N - 1) + 0.5f);
}

static uint16_t cubukKaresi(float norm) {
  if (isnan(norm) || norm < 0) norm = 0;
  if (norm > 1) norm = 1;
  return (uint16_t)(norm * (CUBUK_N - 1) + 0.5f);
}

static uint16_t i16(long v) { return (uint16_t)(int16_t)constrain(v, -32768L, 32767L); }
static uint16_t olcekli(float v, float carp) { return isnan(v) ? 0 : i16(lroundf(v * carp)); }   // NAN -> 0

// Birimler: metrik degerin ekranda gosterilecek hali (US secildiyse cevrilir)
static const float KPA_PSI = 0.145038f, KPA_INHG = 0.2953f, KM_MI = 0.621371f, L_GAL = 0.264172f, MPG_L100 = 235.215f;
static float sicaklikGoster(float c) { return birimUS ? c * 1.8f + 32.0f : c; }
static float hizGoster(float kmh)    { return birimUS ? kmh * KM_MI : kmh; }
static float boostGoster(float kpa)  { return (kpa - atmKpa) * (birimUS ? KPA_PSI : 0.01f); }   // bar / psi, eksi = vakum
static float mpg(float l100)         { return l100 > MPG_L100 / 99.9f ? MPG_L100 / l100 : 99.9f; }

// Renkler (palet sirasi, arayuz.swift ile ayni)
static uint8_t renkGosterge() { return renkSecim < RENK_HAZIR_N ? RENK_HAZIR[renkSecim][0] : ozelRenk[0]; }
static uint8_t renkCubuk()    { return renkSecim < RENK_HAZIR_N ? RENK_HAZIR[renkSecim][1] : ozelRenk[1]; }
static uint8_t renkVurgu()    { return renkSecim < RENK_HAZIR_N ? RENK_HAZIR[renkSecim][2] : ozelRenk[2]; }
static_assert(PALET_N == 7, "DIG_MID_ACC listesi ve NVS tasima tablosu paletle ayni boyda olmali");
static const DwinDigits *const DIG_MID_ACC[PALET_N] = { &DIG_MID_ACC0, &DIG_MID_ACC1, &DIG_MID_ACC2, &DIG_MID_ACC3, &DIG_MID_ACC4,
                                                        &DIG_MID_ACC5, &DIG_MID_ACC6 };

// Gosterge yayi: KARO_N karo, her biri kendi degisken ikonu (VP_KARO0..). Uc gosterge sayfasi ayni VP'ler.
static void yayYaz(uint16_t kare, uint8_t renk) {
  if (kare >= DWIN_ARC_N) kare = DWIN_ARC_N - 1;
  uint16_t v[KARO_N];
  for (uint8_t t = 0; t < KARO_N; t++) v[t] = renk * KARO_DURUM_N[t] + KARO_TABLO[kare][t];
  yazBlokD(VP_KARO0, v, KARO_N);
}
static void cubukTakimi(uint16_t sp, uint8_t p) { ikonAraligi(sp, ICON_CUBUK + p * CUBUK_N, ICON_CUBUK + p * CUBUK_N + CUBUK_N - 1); }

// Kart: alarm kapagi (1 sari / 2 kirmizi), rakam ve cubuk rengi. renk: degerin kendi araligina gore
// RENK_NORMAL (secili cubuk rengi), PALET_AMBER ya da PALET_KIRMIZI; alarm varsa alarm rengi baskin.
static const uint8_t RENK_NORMAL = 255;
static void kartStil(uint16_t vpKapak, uint16_t spDeger, uint16_t spCubuk, uint8_t st, uint8_t renk) {
  if (vpKapak) yazD(vpKapak, st);
  uint8_t r = st == BOX_WARN ? PALET_AMBER : st == BOX_ALARM ? PALET_KIRMIZI : renk;
  rakamTakimi(spDeger, r == PALET_AMBER ? DIG_CARD_WARN : r == PALET_KIRMIZI ? DIG_CARD_DANGER : DIG_CARD_WHITE);
  if (spCubuk) cubukTakimi(spCubuk, r == RENK_NORMAL ? renkCubuk() : r);
}

// Sayfa acilinca yay bir kez tam dolup degerine iner (gostergelerdeki ibre selami gibi)
static unsigned long supurmeMs = 0;
static uint16_t supur(uint16_t kare) {
  unsigned long t = millis() - supurmeMs;
  if (t >= 520) return kare;
  if (t < 260) return (uint16_t)((DWIN_ARC_N - 1) * t / 260);
  return (uint16_t)((DWIN_ARC_N - 1) + ((long)kare - (DWIN_ARC_N - 1)) * (long)(t - 260) / 260);
}

// ============================================================
// YUMUSAK GECIS (TFT ile ayni): ECU 10 paket/sn, ekran 20 kare/sn
// ============================================================

Smooth smRpm, smTps, smSpd, smMap, smClt, smIat, smAdv, smVe, smPw, smDuty, smFuel;

static const float TAU_FAST = 80.0f;
static const float TAU_MED  = 150.0f;
static const float TAU_SLOW = 400.0f;

float smoothTo(Smooth &s, float target, float dtMs, float tauMs) {
  if (!s.init || isnan(target) || isnan(s.val)) {
    s.val  = target;
    s.init = !isnan(target);
    return target;
  }
  s.val += (target - s.val) * (1.0f - expf(-dtMs / tauMs));
  return s.val;
}

void smoothReset() {
  Smooth *all[] = { &smRpm, &smTps, &smSpd, &smMap, &smClt, &smIat, &smAdv, &smVe, &smPw, &smDuty, &smFuel };
  for (Smooth *s : all) s->init = false;
}

// ---------------- MAX degerleri ve BOOST sifiri ----------------
// Sag yaridaki kartlarin en yuksek degeri (ham ECU degeri, metrik): kontaktan beri, hangi sayfa acik olursa olsun.
// Karta uzun basinca o kartinki sifirlanir. Sira: MOTOR MAP (kPa), CLT, IAT; HARITA VE, INJ PW, INJ DUTY.
static const uint8_t PIK_N = 6;
static float pik[PIK_N] = { NAN, NAN, NAN, NAN, NAN, NAN };

static float pikOlcum(uint8_t k) {
  switch (k) {
    case 0:  return getMAP();
    case 1:  return (float)getCLT();
    case 2:  return (float)getIAT();
    case 3:  return (float)getVE();
    case 4:  return getPulseWidth();
    default: return getInjectorDuty();
  }
}

static void pikSifirla(int8_t k) {   // -1: hepsi
  for (uint8_t i = 0; i < PIK_N; i++) if (k < 0 || i == k) pik[i] = NAN;
  if (k >= 0) Serial.printf("[pik] kart %d sifirlandi\n", k);
}

// Her dongude: MAX'lar ve motor dururken atmosfer basinci (MAP 70..110 kPa ise)
static void olcumTakip() {
  if (!(demoMode || (core8Found && serialReady && lastGoodFrameMs != 0))) return;
  if (getRPM() == 0) {
    float m = getMAP();
    if (m > 70.0f && m < 110.0f) { atmKpa = m; atmOlcumMs = millis(); }
  }
  for (uint8_t k = 0; k < PIK_N; k++) {
    float v = pikOlcum(k);
    if (!isnan(v) && (isnan(pik[k]) || v > pik[k])) pik[k] = v;
  }
}

static uint8_t sayfaResmi(uint8_t p) {
  if (p == P_PERFORMANS && perfTurModu) return 14;
  if (p == P_DURUM && durumSistem) return 17;
  return SAYFA_RESIM[p];
}

static int8_t kartAt(int16_t x, int16_t y) {
  if (x < KART_X0 || x >= KART_X1) return -1;
  for (int8_t i = 0; i < 3; i++) if (y >= KART_Y[i] && y < KART_Y[i] + KART_H) return i;
  return -1;
}


// ============================================================
// UST BAR VE SEKMELER (her gosterge sayfasinda ayni VP'ler)
// ============================================================

// Saat ve aku rakamlarinin SP'leri her resimde ayri (resim numarasina gore)
static uint16_t spSaat(uint8_t resim, uint8_t k) {
  static const uint16_t T[7][4] = {
    { SP_SAAT0_P0, SP_SAAT1_P0, SP_SAAT2_P0, SP_SAAT3_P0 },
    { SP_SAAT0_P1, SP_SAAT1_P1, SP_SAAT2_P1, SP_SAAT3_P1 },
    { SP_SAAT0_P2, SP_SAAT1_P2, SP_SAAT2_P2, SP_SAAT3_P2 },
    { SP_SAAT0_P3, SP_SAAT1_P3, SP_SAAT2_P3, SP_SAAT3_P3 },
    { SP_SAAT0_P12, SP_SAAT1_P12, SP_SAAT2_P12, SP_SAAT3_P12 },
    { SP_SAAT0_P13, SP_SAAT1_P13, SP_SAAT2_P13, SP_SAAT3_P13 },
    { SP_SAAT0_P14, SP_SAAT1_P14, SP_SAAT2_P14, SP_SAAT3_P14 },
  };
  uint8_t i = resim <= 3 ? resim : resim - 8;
  return T[i][k];
}
static uint16_t spAku(uint8_t resim) {
  static const uint16_t T[7] = { SP_AKU_P0, SP_AKU_P1, SP_AKU_P2, SP_AKU_P3, SP_AKU_P12, SP_AKU_P13, SP_AKU_P14 };
  return T[resim <= 3 ? resim : resim - 8];
}

// GPS: Turkiye saati ve yaninda uydu sayisi (konum varsa yesil, sadece saat sari). Saat yokken ortada
// "UYDU ARANIYOR n"; modul sessizse "GPS YOK".
static void ustBarGps() {
  uint8_t h, m;
  uint8_t n = (uint8_t)min<int>(gpsSatellites(), 30);
  if (!gpsAlive()) {
    uint16_t w[5] = {10, 10, 10, 10, 0};     // saat haneleri gizli
    yazBlokD(VP_SAAT0, w, 5);
    yazD(VP_UYDU, 0);
    yazD(VP_GPS, 1);
  }
  else if (gpsLocalTime(h, m)) {
    bool fix = gpsHasFix();
    const DwinDigits &d = fix ? DIG_TOP_WHITE : DIG_TOP_DIM;
    for (uint8_t k = 0; k < 4; k++) ikonAraligi(spSaat(sayfaResmi(page), k), d.icon0, d.icon0 + 9);
    uint16_t w[5] = {(uint16_t)(h / 10), (uint16_t)(h % 10), (uint16_t)(m / 10), (uint16_t)(m % 10), 1};
    yazD(VP_GPS, 0);
    yazBlokD(VP_SAAT0, w, 5);
    yazD(VP_UYDU, (fix ? 1 : 32) + n);
  }
  else {
    uint16_t w[5] = {10, 10, 10, 10, 0};
    yazBlokD(VP_SAAT0, w, 5);
    yazD(VP_UYDU, 0);
    yazD(VP_GPS, 2 + n);
  }
}

// Aku: renk voltaja gore, alarmda renkli hap (sari / kirmizi) yanip soner
static void ustBarAku() {
  float v = getBattery();
  uint8_t st = alarmBoxStyle(AL_BAT);
  const DwinDigits &normal = (v < 11.5f || v > 15.2f) ? DIG_BAT_DANGER : (v < 12.2f) ? DIG_BAT_WARN : DIG_BAT_OK;
  yazD(VP_AKUBOX, st);
  rakamTakimi(spAku(sayfaResmi(page)), st == BOX_WARN ? DIG_BAT_ONWARN : st == BOX_ALARM ? DIG_BAT_ONDANGER : normal);
  yazD(VP_AKU, (uint16_t)constrain(lroundf(v * 10), 0, 999));
}

static void ustBarVeSekmeler(unsigned long now) {
  ustBarGps();
  ustBarAku();
  yazD(VP_VITES_ISIGI, shiftLightFrame(now));
  yazD(VP_TEMA_SEKME, renkVurgu());

  // Kutusu baska sayfadaki alarm o sayfanin sekmesini yakip sondurur
  uint16_t sekme[PAGE_COUNT];
  for (uint8_t p = 0; p < PAGE_COUNT; p++) sekme[p] = (p == page) ? BOX_NORMAL : alarmPageStyle(p);
  yazBlokD(VP_SEKME_ALARM0, sekme, PAGE_COUNT);
}


// ============================================================
// SAYFALAR
// ============================================================

float frameDtMs = 0.0f;

// ---------------- MOTOR: devir gostergesi, gaz, hiz; MAP, CLT, IAT ----------------
//
// Gosterge ust siniri ve kirmizi bolge ayardan (kirmiziBolge(), skalaIndeksi(): ayarlar.ino). Yay kirmizi
// bolgenin son 1000 rpm'inde amber, bolgede kirmizi; yoksa secili gosterge renginde.

static void motorGuncelle() {
  char buf[16];
  uint16_t mx  = RPM_MAX_DEG[rpmMaxIdx];
  uint16_t red = kirmiziBolge();

  float rpmS = smoothTo(smRpm, (float)getRPM(), frameDtMs, TAU_FAST);
  uint8_t renk = renkGosterge();
  if (red < mx) {
    if (rpmS >= red)               renk = PALET_KIRMIZI;
    else if (rpmS >= red - 1000)   renk = PALET_AMBER;
  }
  yayYaz(supur(yayKaresi(rpmS / mx)), renk);
  yazD(VP_MOTOR_SKALA, skalaIndeksi());

  // Rakamlar 10'luk adimla: hizli degisirken okunsun
  long rpm = (lroundf(rpmS) + 5) / 10 * 10;
  uint8_t rpmSt = alarmBoxStyle(AL_RPM);
  const DwinDigits &rpmT = rpmSt == BOX_WARN ? DIG_BIG_WARN : rpmSt == BOX_ALARM ? DIG_BIG_DANGER : DIG_BIG_WHITE;
  yazD(VP_RPM, i16(rpm));
  rakamTakimi(SP_RPM_P0, rpmT);
  snprintf(buf, sizeof buf, "%ld", rpm);
  ortalaMetin(SP_RPM_P0, rpmT, buf, GCX);

  float tps = smoothTo(smTps, (float)getTPS(), frameDtMs, TAU_FAST);
  ikonAraligi(SP_GAZ_CUBUK_P0, ICON_GAZ + renkCubuk() * GAZ_N, ICON_GAZ + renkCubuk() * GAZ_N + GAZ_N - 1);
  yazD(VP_GAZ_CUBUK, (uint16_t)constrain(lroundf(tps / 100.0f * (GAZ_N - 1)), 0L, (long)(GAZ_N - 1)));
  yazD(VP_TPS, i16(lroundf(tps)));

  // GPS hizi (km/h ya da mph); cozum yoksa "--"
  float spd = smoothTo(smSpd, gpsSpeedKmh(), frameDtMs, TAU_MED);
  yazD(VP_HIZ_BIRIM, birimUS ? 1 : 0);
  if (isnan(spd)) {
    yazD(VP_HIZ_TIRE, 1);
    yazD(VP_HIZ, 0);
  } else {
    uint8_t st = alarmBoxStyle(AL_SPEED);
    yazD(VP_HIZ_TIRE, 0);
    rakamTakimi(SP_HIZ_P0, st == BOX_WARN ? DIG_SPD_WARN : st == BOX_ALARM ? DIG_SPD_DANGER : DIG_SPD_WHITE);
    yazD(VP_HIZ, spd < 2.0f ? 0 : (uint16_t)lroundf(hizGoster(spd)));
  }

  // MAP: atmosfere gore BOOST / VAKUM (etiket degisir). Metrik bar (vakum eksi), US boost psi, vakum inHg.
  // Cubuk mutlak basinc, 250 kPa'ya kadar; %40'taki isaret atmosfer. MAX en yuksek boost.
  float mapKpa = smoothTo(smMap, getMAP(), frameDtMs, TAU_FAST);
  static bool vakum = false;
  if (vakum ? mapKpa > atmKpa + 0.5f : mapKpa < atmKpa - 0.5f) vakum = !vakum;
  kartStil(VP_KART0_KAPAK, SP_KART0_DEGER_P0, SP_KART0_CUBUK_P0, alarmBoxStyle(AL_MAP), RENK_NORMAL);
  yazD(VP_KART0_ETIKET, vakum ? 1 : 0);
  float fark = mapKpa - atmKpa;
  if (!birimUS) {
    haneler(SP_KART0_DEGER_P0, 1, 2);
    haneler(SP_KART0_PIK_P0, 1, 2);
    yazD(VP_KART0_BIRIM, 0);
    yazD(VP_KART0_DEGER, i16(lroundf(fark)));                // kPa farki = bar x 100
    yazD(VP_KART0_PIK, olcekli(pik[0] - atmKpa, 1.0f));
  } else {
    haneler(SP_KART0_DEGER_P0, 2, 1);
    haneler(SP_KART0_PIK_P0, 2, 1);
    yazD(VP_KART0_BIRIM, vakum ? 2 : 1);
    yazD(VP_KART0_DEGER, i16(lroundf(max(0.0f, vakum ? -fark * KPA_INHG : fark * KPA_PSI) * 10)));
    yazD(VP_KART0_PIK, olcekli(pik[0] - atmKpa, KPA_PSI * 10));
  }
  yazD(VP_KART0_CUBUK, cubukKaresi(mapKpa / 250.0f));

  // Su sicakligi 60..120: %80 ustu kirmizi, %60 ustu sari
  float clt = smoothTo(smClt, (float)getCLT(), frameDtMs, TAU_SLOW);
  float cN  = (clt - 60.0f) / 60.0f;
  kartStil(VP_KART1_KAPAK, SP_KART1_DEGER_P0, SP_KART1_CUBUK_P0, alarmBoxStyle(AL_CLT),
           cN > 0.80f ? PALET_KIRMIZI : cN > 0.60f ? PALET_AMBER : RENK_NORMAL);
  yazD(VP_KART1_BIRIM, birimUS ? 1 : 0);
  yazD(VP_KART1_DEGER, i16(lroundf(sicaklikGoster(clt))));
  yazD(VP_KART1_PIK, olcekli(sicaklikGoster(pik[1]), 1.0f));
  yazD(VP_KART1_CUBUK, cubukKaresi(cN));

  // Emme havasi 0..80: 65 ustu kirmizi, 50 ustu sari
  float iat = smoothTo(smIat, (float)getIAT(), frameDtMs, TAU_SLOW);
  kartStil(VP_KART2_KAPAK, SP_KART2_DEGER_P0, SP_KART2_CUBUK_P0, alarmBoxStyle(AL_IAT),
           iat > 65.0f ? PALET_KIRMIZI : iat > 50.0f ? PALET_AMBER : RENK_NORMAL);
  yazD(VP_KART2_BIRIM, birimUS ? 1 : 0);
  yazD(VP_KART2_DEGER, i16(lroundf(sicaklikGoster(iat))));
  yazD(VP_KART2_PIK, olcekli(sicaklikGoster(pik[2]), 1.0f));
  yazD(VP_KART2_CUBUK, cubukKaresi(iat / 80.0f));
}

// ---------------- HARITA: avans gostergesi, devir; VE, INJ PW, INJ DUTY ----------------

static void haritaGuncelle() {
  char buf[16];

  // Avans 0..40: eksi (UON sonrasi, kesicideki ALS) yayda bos, sayida gorunur
  float adv = smoothTo(smAdv, getAdvance(), frameDtMs, TAU_FAST);
  long adv10 = lroundf(adv * 10);
  yayYaz(supur(yayKaresi(adv / 40.0f)), renkGosterge());
  yazD(VP_HAR_SKALA, 0);
  yazD(VP_ADV, i16(adv10));
  snprintf(buf, sizeof buf, "%.1f", adv10 / 10.0f);
  ortalaMetin(SP_ADV_P1, DIG_BIG_WHITE, buf, GCX);

  long rpm = (lroundf(smoothTo(smRpm, (float)getRPM(), frameDtMs, TAU_FAST)) + 5) / 10 * 10;
  rakamTakimi(SP_HAR_RPM_P1, *DIG_MID_ACC[renkVurgu()]);
  yazD(VP_HAR_RPM, i16(rpm));

  float ve = smoothTo(smVe, (float)getVE(), frameDtMs, TAU_MED);
  cubukTakimi(SP_HAR_KART0_CUBUK_P1, renkCubuk());
  yazD(VP_HAR_KART0_DEGER, i16(lroundf(ve)));
  yazD(VP_HAR_KART0_PIK, olcekli(pik[3], 1.0f));
  yazD(VP_HAR_KART0_CUBUK, cubukKaresi(ve / 100.0f));

  float pw = smoothTo(smPw, getPulseWidth(), frameDtMs, TAU_MED);
  cubukTakimi(SP_HAR_KART1_CUBUK_P1, renkCubuk());
  yazD(VP_HAR_KART1_DEGER, i16(lroundf(pw * 100)));
  yazD(VP_HAR_KART1_PIK, olcekli(pik[4], 100.0f));
  yazD(VP_HAR_KART1_CUBUK, cubukKaresi(pw / 15.0f));

  // Enjektor doluluk: turboda sinira dayanirsa once burada gorunur
  float duty = smoothTo(smDuty, getInjectorDuty(), frameDtMs, TAU_MED);
  kartStil(VP_HAR_KART2_KAPAK, SP_HAR_KART2_DEGER_P1, SP_HAR_KART2_CUBUK_P1, alarmBoxStyle(AL_DUTY),
           duty > 90.0f ? PALET_KIRMIZI : duty > 80.0f ? PALET_AMBER : RENK_NORMAL);
  yazD(VP_HAR_KART2_DEGER, i16(lroundf(duty)));
  yazD(VP_HAR_KART2_PIK, olcekli(pik[5], 1.0f));
  yazD(VP_HAR_KART2_CUBUK, cubukKaresi(duty / 100.0f));
}

// ---------------- YAKIT: tuketim gostergesi; harcanan, ortalama, yol ----------------
//
// Enjektor suresinden hesaplanan tuketim (formul SparkEcu.h'da). GPS hizi 10 km/h ustunde yol tuketimi,
// durunca ya da GPS yokken saatlik. Metrik L/100 km (skala 0..30) ve L/saat (0..20); US MPG (0..50, yuksek
// iyi) ve gal/saat (0..5). Skala ve birim yazisi ayni sirada: 0 L/100 km, 1 L/saat, 2 MPG, 3 gal/saat.

static const float FUEL_ARC_MAX[4]   = { 30.0f, 20.0f, 50.0f, 5.0f };
static const float FUEL_MIN_KMH      = 10.0f;
static int8_t fuelModeShown = -1;

static void yakitGuncelle() {
  char buf[16];
  bool ok = fuelConfigured();

  // Alt yazi: ayar yoksa AYAR GEREKLI, kalibrasyona kadar TAHMINI
  yazD(VP_YAK_ETIKET, !ok ? 1 : (fuelCalibrated() ? 0 : 2));

  float spd    = gpsSpeedKmh();
  bool  moving = !isnan(spd) && spd >= FUEL_MIN_KMH;
  float lph    = ok ? getFuelRateLph() : 0.0f;
  float val    = moving ? lph / spd * 100.0f : lph;      // metrik; yumusatma da metrikte
  if (isnan(val)) val = 0;
  if (val > 99.9f) val = 99.9f;

  // Mod degisince deger kaymadan yerine otursun
  if ((int8_t)moving != fuelModeShown) { fuelModeShown = moving; smFuel.init = false; }
  val = smoothTo(smFuel, val, frameDtMs, TAU_SLOW);
  uint8_t yMod = (moving ? 0 : 1) + (birimUS ? 2 : 0);
  float goster = !ok ? 0.0f : !birimUS ? val : moving ? mpg(val) : val * L_GAL;
  yazD(VP_YAK_SKALA, yMod);
  yazD(VP_YAK_BIRIM, yMod);
  yayYaz(supur(yayKaresi(goster / FUEL_ARC_MAX[yMod])), renkGosterge());

  long v10 = lroundf(goster * 10);
  yazD(VP_YAK_TIRE, ok ? 0 : 1);
  yazD(VP_YAK_DEGER, i16(v10));
  snprintf(buf, sizeof buf, "%.1f", v10 / 10.0f);
  ortalaMetin(SP_YAK_DEGER_P2, DIG_BIG_WHITE, buf, GCX);

  // HARCANAN (L / gal): <10 -> 2 ondalik, <100 -> 1, sonra tam sayi
  float used = getFuelUsedL() * (birimUS ? L_GAL : 1.0f);
  yazD(VP_YAK_KART0_BIRIM, birimUS ? 1 : 0);
  yazD(VP_YAK_KART0_TIRE, ok ? 0 : 1);
  if (used < 10.0f)       { haneler(SP_YAK_KART0_DEGER_P2, 1, 2); yazD(VP_YAK_KART0_DEGER, i16(lroundf(used * 100))); }
  else if (used < 100.0f) { haneler(SP_YAK_KART0_DEGER_P2, 2, 1); yazD(VP_YAK_KART0_DEGER, i16(lroundf(used * 10))); }
  else                    { haneler(SP_YAK_KART0_DEGER_P2, 3, 0); yazD(VP_YAK_KART0_DEGER, i16(lroundf(used))); }

  float avg = getFuelAvgL100();
  bool avgOk = ok && !isnan(avg);
  if (avgOk && birimUS) avg = mpg(avg);
  yazD(VP_YAK_KART1_BIRIM, birimUS ? 1 : 0);
  yazD(VP_YAK_KART1_TIRE, avgOk ? 0 : 1);
  yazD(VP_YAK_KART1_DEGER, avgOk ? i16(lroundf(avg * 10)) : 0);

  float km = getTripKm() * (birimUS ? KM_MI : 1.0f);
  yazD(VP_YAK_KART2_BIRIM, birimUS ? 1 : 0);
  if (km < 1000.0f) { haneler(SP_YAK_KART2_DEGER_P2, 3, 1); yazD(VP_YAK_KART2_DEGER, i16(lroundf(km * 10))); }
  else              { haneler(SP_YAK_KART2_DEGER_P2, 4, 0); yazD(VP_YAK_KART2_DEGER, i16(lroundf(km))); }

  // Kart koseleri: bu depoda harcanan para (fiyat YAKIT ALIMI'ndaki tutardan) ve kalan menzil (DEPO HACMI'yle)
  bool tutarOk = ok && yakitFiyat > 0;
  yazD(VP_YAK_TUTAR_TIRE, tutarOk ? 0 : 1);
  yazD(VP_YAK_KART0_PIK, tutarOk ? (uint16_t)min(65535L, lroundf(getFuelUsedL() * yakitFiyat / 100.0f)) : 0);
  float menzil = ok ? fuelRangeKm(depoL) : NAN;
  if (!isnan(menzil) && birimUS) menzil *= KM_MI;
  yazD(VP_YAK_MENZIL_TIRE, isnan(menzil) ? 1 : 0);
  yazD(VP_YAK_KART2_PIK, isnan(menzil) ? 0 : (uint16_t)min(9999L, lroundf(menzil)));
}

// ---------------- DURUM: ECU isiklari, baglanti ve tablo (4 Hz) ----------------

static void durumGuncelle() {
  // engine bitleri + kapali cevrim (Python monitoru gibi)
  uint16_t bits = frame[2] | (((frame[47] >> 2) & 1) << 8);
  uint16_t isik[9];
  for (uint8_t i = 0; i < 9; i++) isik[i] = (bits >> i) & 1;
  yazBlokD(VP_DURUM_ISIK0, isik, 9);

  uint16_t tablo[7] = {
    frame[8],                                   // TPS ham
    (uint16_t)getVE(),                          // VE %
    i16(lroundf(frameValue(11))),               // EGO %
    i16(lroundf(frameValue(13))),               // isinma %
    i16(lroundf(getAdvance() * 10)),            // avans, 1 ondalik
    i16(lroundf(frameValue(18) * 10)),          // baro %, 1 ondalik
    i16(lroundf(frameValue(19) * 10)),          // gamma %, 1 ondalik
  };
  yazBlokD(VP_DURUM_TABLO0, tablo, 7);
  yaz32D(VP_DURUM_SAYAC0, frameOkCount);
  yaz32D(VP_DURUM_SAYAC1, frameTimeoutCount);
  yaz32D(VP_DURUM_SAYAC2, strayByteCount);
  yazD(VP_DURUM_BAG, (demoMode || lastGoodFrameMs != 0) ? 1 : 0);
}

static unsigned long lastDisplayMs = 0, lastStatusMs = 0;

static void dashboardGuncelle(unsigned long now) {
  if (now - lastDisplayMs < 25) return;   // 40 kare/sn (ekran 20 ms'de bir tazeleniyor)
  frameDtMs     = (float)min(now - lastDisplayMs, 200UL);
  lastDisplayMs = now;

  ustBarVeSekmeler(now);

  if      (page == 0) motorGuncelle();
  else if (page == 1) haritaGuncelle();
  else if (page == 2) yakitGuncelle();
  else if (page == P_YOLCULUK) yolculukGuncelle();
  else if (page == P_PERFORMANS) perfGuncelle();
  else if (now - lastStatusMs >= 250) { lastStatusMs = now; if (durumSistem) sistemGuncelle(); else durumGuncelle(); }
}

void changePage(uint8_t p) {
  page = p;
  sayfaYap(sayfaResmi(p));
  smoothReset();
  fuelModeShown = -1;
  lastDisplayMs = 0;
  supurmeMs = millis();
  Serial.printf("[page] %u\n", p);
}


// ============================================================
// ACILIS VE DURUM EKRANI (sayfa 4)
// ============================================================

// Acilis: Sapphire farlari acik soldan gelir, fren yapip durur (burun dalar), yerinde lastik yakar
// (duman, egzoz alevi, stoplar), ustte SIERRA yazisi belirir. Kareler ekranda (23/33.ICL); hangi anda
// hangi kare gosterilecek dwin_arayuz.h'deki 10 ms adimli tablolarda (uretici/acilis.swift).
// Surus 50, lastik yakma 25 kare/sn. Sahnenin iki yarisi (VP_ACILIS_SOL/SAG yan yana) tek komutla
// yazilir: ikisi ayni ekran tazelemesinde degisir.
void showBootScreen() {
  setStatusLed(LED_BOOT);
  sayfaYap(PAGE_STATUS);
  yazD(VP_DURUM_MESAJ, 0);
  yazD(VP_DEMO_IPUCU, 0);

  unsigned long start = millis(), t;
  while ((t = millis() - start) < ACILIS_SURE_MS) {
    uint16_t i = min<uint16_t>(t / 10, ACILIS_ADIM_N - 1);
    uint16_t sahne[2] = {ACILIS_SOL[i], ACILIS_SAG[i]};
    yazBlokD(VP_ACILIS_SOL, sahne, 2);
    yazD(VP_ACILIS_ROZET, ACILIS_ROZET[i]);
    float p = min(1.0f, t / (float)(ACILIS_SURE_MS - 100));
    p = p * p * (3.0f - 2.0f * p);
    uint16_t pct = (uint16_t)lroundf(p * 100);
    yazD(VP_ACILIS_CUBUK, pct);
    yazD(VP_ACILIS_YUZDE, pct);
    dwDinle();
    delay(2);
  }
}

// Durum mesaji: 1 CORE-8 BEKLENIYOR, 2 CORE-8 BULUNDU, 3 ECU CEVAP VERMIYOR, 4 USB HOST HATASI
static uint8_t durumMesaji = 0;

static void durumYaz() {
  uint16_t sahne[2] = {ACILIS_SOL_SON, ACILIS_SAG_SON};   // duran araba, farlar acik
  yazBlokD(VP_ACILIS_SOL, sahne, 2);
  yazD(VP_ACILIS_ROZET, ACILIS_ROZET_SON);
  yazD(VP_DURUM_MESAJ, durumMesaji);
  yazD(VP_DEMO_IPUCU, core8Found ? 0 : 1);   // demo ipucu: sadece ECU yokken
}

static void durumEkrani(uint8_t mesaj) {
  if (uiState == UI_DASH || uiState == UI_SETTINGS || uiState == UI_BOOT) sayfaYap(PAGE_STATUS);
  durumMesaji = mesaj;
  durumYaz();
}



// ============================================================
// DEMO: ECU olmadan masada arayuzu gormek icin sahte paket (TFT ile ayni)
// ============================================================

static unsigned long lastDemoMs = 0;

void setBe16(uint8_t offset, uint16_t value) {
  frame[offset]     = value >> 8;
  frame[offset + 1] = value & 0xFF;
}

void updateDemoFrame() {
  float t = millis() / 1000.0f;

  // rolanti -> gaz -> birak, ~7 sn'lik dongu
  float gas = 0.5f - 0.5f * cosf(t * 0.9f);
  gas = gas * gas;

  int   rpm    = 850 + (int)(5600 * gas);
  float lambda = 1.00f - 0.18f * gas + 0.015f * sinf(t * 6.0f);
  float target = 1.00f - 0.16f * gas;
  float pwMs   = 2.2f + 9.0f * gas;

  memset(frame, 0, FRAME_SIZE);

  frame[2]  = (1 << 0) | (1 << 6) | (gas < 0.05f ? (1 << 7) : 0);   // calisiyor, WBO2, rolanti
  setBe16(4, (uint16_t)((32.0f + 180.0f * gas) * 4));                  // MAP kPa * 4
  // Sicakliklar yavas degisir: gazi ~3 sn gecikmeyle izler, ustune yavas salinim. Uyari esiklerinin altinda
  // kalir (kart CLT 96, IAT 50 C'de sariya doner): CLT 84..95, IAT 32..45.
  static float yuk = 0;
  yuk += (gas - yuk) * 0.03f;                                          // 10 paket/sn
  float clt = 88.0f + 4.0f * sinf(t * 0.31f) + 3.0f * yuk;
  float mat = 35.0f + 3.0f * sinf(t * 0.21f + 1.0f) + 7.0f * yuk;
  frame[6]  = (uint8_t)(lroundf(mat) + 100);                           // MAT
  frame[7]  = (uint8_t)(lroundf(clt) + 100);                           // CLT
  frame[8]  = TPS_CLOSED + (uint8_t)((TPS_OPEN - TPS_CLOSED) * gas);
  frame[9]  = (uint8_t)(13.9f * 255 / 30);
  frame[10] = (uint8_t)(lambda * 470 - 306);
  frame[11] = 100;                                                     // EGO duzeltme
  frame[13] = 5;                                                       // isinma %100
  setBe16(14, rpm);
  setBe16(16, (uint16_t)(pwMs / 0.004f));
  frame[18] = 128;                                                     // baro %100
  frame[19] = 101;                                                     // gamma
  frame[20] = 60 + (uint8_t)(35 * gas);                                // VE
  frame[21] = 50;                                                      // dwell 3.2 ms
  frame[22] = (uint8_t)((12.0f + 16.0f * (1.0f - gas)) * 2 + 128);     // avans
  frame[23] = 90;                                                      // rolanti valfi
  frame[40] = (uint8_t)(256.0f / target - 200.0f);                     // lambda hedef
  frame[47] = gas < 0.6f ? (1 << 2) : 0;                               // kapali cevrim

  lastGoodFrameMs = millis();
}

void toggleDemo() {
  if (core8Found) return;   // gercek ECU varken demoya gecilmez
  demoMode = !demoMode;
  if (!demoMode) lastGoodFrameMs = 0;
  pikSifirla(-1);
  Serial.printf("[demo] %s\n", demoMode ? "acik" : "kapali");
}


// ============================================================
// EKRAN ISIGI (DWIN 0x0082) VE GORUNUM AYARLARI (NVS 'sierraui')
// ============================================================

// Etkin seviye: gece modunda gunes batinca gece isigi
void backlightApply() {
  uint16_t pct = ((geceAktif ? geceSeviye : blSeviye) + 1) * 10;
  uint16_t v = (pct << 8) | pct;     // calisma / bekleme parlakligi
  dwYaz(0x0082, &v, 1);
}

void backlightBegin() {
  uiPrefs.begin("sierraui", false);
  blSeviye  = uiPrefs.getUChar("bl10", 9);    if (blSeviye > 9)  blSeviye = 9;
  rpmMaxIdx = uiPrefs.getUChar("rpm_max", 1); if (rpmMaxIdx > 2) rpmMaxIdx = 1;
  // Renk: yoksa eski "tema" kaydindan (0 camgobegi -> BUZ, 1 beyaz-kirmizi -> KLASIK)
  if (uiPrefs.isKey("renk")) renkSecim = uiPrefs.getUChar("renk", 0);
  else                       renkSecim = uiPrefs.getUChar("tema", 0) == 1 ? 1 : 0;
  if (renkSecim > RENK_HAZIR_N) renkSecim = 0;
  if (uiPrefs.getBytes("ozel", ozelRenk, 3) != 3) { ozelRenk[0] = 0; ozelRenk[1] = 0; ozelRenk[2] = 0; }
  // Palet 10 renkten 7'ye indi (2026-12-09): eski kayittaki ozel renkler en yakin renge tasinir
  // (MAVI -> CAMGOBEGI, TURUNCU -> AMBER, LIMON -> YESIL)
  if (uiPrefs.getUChar("pal", 10) == 10) {
    static const uint8_t ESKI10[10] = { 0, 0, 1, 2, 3, 4, 4, 5, 5, 6 };
    for (uint8_t k = 0; k < 3; k++) ozelRenk[k] = ozelRenk[k] < 10 ? ESKI10[ozelRenk[k]] : 0;
    uiPrefs.putBytes("ozel", ozelRenk, 3);
    uiPrefs.putUChar("pal", PALET_N);
  }
  for (uint8_t k = 0; k < 3; k++) if (ozelRenk[k] >= PALET_N) ozelRenk[k] = 0;
  birimUS = uiPrefs.getUChar("birim", 0) == 1;
  depoL      = (uint8_t)constrain(uiPrefs.getUChar("depo_l", 60), 10, 150);
  yakitFiyat = uiPrefs.getULong("yakit_fiyat", 0);
  sesAcik    = uiPrefs.getUChar("ses", 1) == 1;
  geceMod    = uiPrefs.getUChar("gece", 0) == 1 ? 1 : 0;
  geceSeviye = min<uint8_t>(uiPrefs.getUChar("gece_bl", 2), 9);
  backlightApply();
  Serial.printf("[ayar] isik %%%u, renk %u, devir ust %u, birim %s\n", (blSeviye + 1) * 10, renkSecim, RPM_MAX_DEG[rpmMaxIdx],
                birimUS ? "US" : "METRIK");
}

void backlightSet(uint8_t s, bool kaydet) {
  blSeviye = min<uint8_t>(s, 9);
  backlightApply();
  if (kaydet) uiPrefs.putUChar("bl10", blSeviye);
}

// ============================================================
// DOKUNMA: ekranin 0x0016 durumu 40 ms'de bir okunur
// (1 ilk temas, 3 basili, 2 birakildi; x,y ekran pikseli)
// ============================================================

static bool touchHeld = false, touchLongDone = false;
static unsigned long touchDownMs = 0, lastTouchMs = 0, lastTpPollMs = 0;
static int16_t touchX = 0, touchY = 0;

void handleTouch(unsigned long now) {
  if (now - lastTpPollMs >= 40) { lastTpPollMs = now; dwOku(0x0016, 4); }
  if (!tpYeni) return;
  tpYeni = false;

  bool pressed = (tpDurum == 1 || tpDurum == 3);

  // Ayarlar: basis, surukleme ve birakma ayarlar.ino'ya
  if (uiState == UI_SETTINGS) {
    if (pressed) {
      if (!touchHeld) {
        if (now - lastTouchMs >= 80) {
          touchHeld = true; touchLongDone = false; touchDownMs = now; touchX = tpX; touchY = tpY;
          settingsTouchDown(touchX, touchY, now);
        }
      } else if (!touchLongDone) {
        touchX = tpX; touchY = tpY;
        settingsTouchMove(touchX, touchY, now);
      }
    }
    else if (touchHeld) {
      touchHeld = false;
      lastTouchMs = now;
      // Ayarlar gosterge sayfasinda uzun basisla acildiysa (ust bar, YAKIT ALIMI) o parmagin kalkmasi ayarlarda
      // dokunus sayilmaz: yoksa ust barin solunda acilan ayarlar hemen kapanir, YAKIT ALIMI'nda tutar alani secilirdi
      if (!touchLongDone) settingsTouchUp(touchX, touchY, now);
    }
    return;
  }

  if (pressed) {
    if (!touchHeld) {
      if (now - lastTouchMs >= DEBOUNCE_MS) {
        touchHeld = true; touchLongDone = false; touchDownMs = now;
        touchX = tpX; touchY = tpY;
      }
    }
    else if (!touchLongDone && now - touchDownMs >= LONGPRESS_MS && touchY >= TOP_TOUCH_H) {
      if (uiState == UI_DASH && page <= 1 && kartAt(touchX, touchY) >= 0) {
        touchLongDone = true;
        pikSifirla(page * 3 + kartAt(touchX, touchY));   // karta uzun basis: MAX sifirlanir
      }
      else if (uiState == UI_DASH && page == P_YOLCULUK && yolUzunBasis(touchX, touchY)) {
        touchLongDone = true;
      }
      else if (uiState == UI_DASH && page == P_PERFORMANS && perfUzunBasis(touchX, touchY)) {
        touchLongDone = true;
      }
      else if (uiState == UI_DASH && page == 2 && touchY < TAB_Y && touchX >= MID_X0 && touchX <= MID_X1) {
        touchLongDone = true;
        dolumAc();                      // YAKIT ALIMI (pompadaki litre, kalibrasyon; yakit_dolum.ino)
      }
    }
  }
  else if (touchHeld) {
    touchHeld = false;
    lastTouchMs = now;
    if (touchLongDone) return;

    if (touchY < TOP_TOUCH_H && touchX >= GEAR_X0) {
      settingsOpen();                   // cark: gosterge sayfalarinda ve durum ekraninda
    }
    else if (touchY < TOP_TOUCH_H) {
      // ust barin geri kalani bos: isik AYARLAR > EKRAN'da, alarm deger normale donene kadar surer
    }
    else if (uiState == UI_DASH && page == P_PERFORMANS && perfDokunma(touchX, touchY)) {
      // DRAG/TUR, ROLLOUT, CIZGI KOY
    }
    else if (uiState == UI_DASH && page == P_DURUM && durumDokunma(touchX, touchY)) {
      // ECU/SISTEM, LED DENE, SES DENE
    }
    else if (uiState == UI_DASH && touchY >= TAB_Y) {
      changePage(constrain(touchX * PAGE_COUNT / 800, 0, PAGE_COUNT - 1));   // alt sekmeler
    }
  }
}

// ============================================================
// EKRAN DURUMU (TFT ile ayni)
// ============================================================

UiState wantedUiState() {
  if (settingsIsOpen()) return UI_SETTINGS;
  if (demoMode) return UI_DASH;
  if (!core8Found || !serialReady) return UI_WAITING;
  if (lastGoodFrameMs == 0) return hadData ? UI_NODATA : UI_CONNECTED;
  return UI_DASH;
}

void enterUiState(UiState next) {
  switch (next) {
    case UI_WAITING:   setStatusLed(LED_OFFLINE); durumEkrani(1); break;
    case UI_CONNECTED: setStatusLed(LED_WAITING); durumEkrani(2); break;
    case UI_NODATA:    setStatusLed(LED_NODATA);  durumEkrani(3); break;
    case UI_DASH:      changePage(page); break;
    case UI_SETTINGS:  settingsEnter(); break;
    default: break;
  }
  uiState = next;
}

// Her GPS cozumu (5 / 10 Hz)
void gpsOrnekGeldi(const GpsOrnek &o) {
  perfOrnek(o);
  yolOrnek(o);
}

void onEcuConnected() {
  hadData = false;
  pikSifirla(-1);
}


// ============================================================
// SETUP / LOOP
// ============================================================

static const char *resetSebebi() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "guc verildi";
    case ESP_RST_SW:       return "yazilim (OTA / restart)";
    case ESP_RST_PANIC:    return "COKME";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "BEKCI (donma)";
    case ESP_RST_BROWNOUT: return "VOLTAJ DUSTU";
    case ESP_RST_DEEPSLEEP: return "uyku";
    case ESP_RST_EXT:      return "reset pini";
    case ESP_RST_USB:      return "USB";
    default:               return "bilinmiyor";
  }
}

// USB seri komutlari (masada): "gunc" guncelleme modunu acar, "surum" yazar, "demo" demoyu ac / kapa
static void seriKomut() {
  static char satir[24];
  static uint8_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      satir[n] = 0;
      if (strcmp(satir, "gunc") == 0) guncellemeModu(true);
      else if (strcmp(satir, "gunc 0") == 0) guncellemeModu(false);
      else if (strcmp(satir, "surum") == 0) Serial.printf("[surum] %d.%d.%d\n", SURUM_ANA, SURUM_ALT, SURUM_YAMA);
      else if (strcmp(satir, "demo") == 0) toggleDemo();
      else if (strncmp(satir, "sayfa ", 6) == 0) {                                  // sekmeye dokunmak gibi (demo ya da ECU)
        int p = atoi(satir + 6);
        if (uiState == UI_DASH && p >= 0 && p < PAGE_COUNT) changePage((uint8_t)p);
      }
      else if (strcmp(satir, "bakim") == 0) bakimYazdir();
      else if (strcmp(satir, "wifidene") == 0) wifiDene();                           // kayitli aga baglanip ayril (baglanti.ino)
      else if (strncmp(satir, "odo ", 4) == 0) bakimOdoAyarla(atof(satir + 4));     // aracin km'si (masada)
      else if (strcmp(satir, "bakimuyari") == 0) bakimUyariBaslat(true);            // acilis uyarisini simdi goster
      else if (strcmp(satir, "bakimyapildi") == 0) bakimYapildi();                   // BAKIM YAPILDI dugmesi gibi
      else if (strcmp(satir, "yeniden") == 0) { Serial.println("[seri] yeniden baslatiliyor"); delay(100); ESP.restart(); }
      else if (strcmp(satir, "kayit") == 0) kayitDurumYaz();
      else if (strcmp(satir, "alarmdene") == 0) alarmDeneBaslat();
      else if (strcmp(satir, "yakitdene") == 0) fuelDebugSet(40.0f, 500.0f);     // bu depo: 40 L, 500 km
      else if (strncmp(satir, "dolum ", 6) == 0) fuelFillUp((float)atof(satir + 6));   // tam dolum, pompadaki L
      else if (strncmp(satir, "kismi ", 6) == 0) fuelPartial((float)atof(satir + 6));  // kismi dolum, pompadaki L
      else if (strcmp(satir, "cokme_dene") == 0) korumaCokmeDene();
      else if (strcmp(satir, "donma_dene") == 0) korumaDonmaDene();
      n = 0;
    } else if (n < sizeof satir - 1) {
      satir[n++] = c;
    }
  }
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  // Yerel USB seri (Super Mini): Mac portu okumazken printf donguyu saniyelerce kilitler
  Serial.setTxTimeoutMs(0);
#endif
  Serial.println("[boot] ESP32 Trip Computer (C) 2026 Arda, GPL-3.0-or-later, github.com/arypak/esp32-trip-computer");
  Serial.printf("[boot] surum %d.%d.%d, reset sebebi: %s\n", SURUM_ANA, SURUM_ALT, SURUM_YAMA, resetSebebi());

  Dwin.setRxBufferSize(1024);     // ekran dosyasi yazarken geri okunan 247 baytlik cevaplar
  Dwin.begin(115200, SERIAL_8N1, DWIN_RX, DWIN_TX);
  ekranHazirBekle();

  backlightBegin();   // NVS 'sierraui' acilir
  alarmsBegin();      // ayni alanda alarm sinirlari (TFT ile ortak)
  perfBaslat();       // en iyi dereceler, rollout, tur cizgisi
  yolBaslat();        // yolculuk, ev, son konum, barometre gecmisi
  baglantiBaslat();   // WiFi kapali baslar; BME280 aranir
  kayitBaslat();      // surus kaydi: dosya sistemi ayri gorevde baglanir
  fuelBegin();        // yakit sayaclari ve kalibrasyon (ECU'suz kartta da; ecuBegin yeniden yuklemez)
  bakimBaslat();      // arac km'si ve sonraki bakim (bakim.ino)
  korumaBaslat();     // WiFi'den gelen yeni surum mu, onceki geri mi alindi (koruma.ino)
  gpsOrnekBagla(gpsOrnekGeldi);

  setStatusLed(LED_BOOT);
  uyariLedBaslat();   // EXT pin 3 (GPIO2): lamba testi acilis ekrani boyunca
  gpsBegin(GPS_RX, GPS_TX);   // UART1; NAV-PVT gelmezse gpsPoll ayari tekrarlar

  showBootScreen();
  bakimUyariBaslat(false);   // bakim yaklastiysa ya da geldiyse 6 sn uyari (bakim.ino)
  bekciAc();          // bundan sonra loop 5 sn'den uzun takilirsa cip yeniden baslar

#ifndef ECU_YOK
  if (!ecuBegin(onEcuConnected, nullptr)) {
    durumEkrani(4);
    Serial.println("[usb] host acilamadi");
    return;
  }
#endif

  usbHostOk = true;
}

void loop() {
  if (!usbHostOk) { dwDinle(); delay(10); return; }

  unsigned long now = millis();
  dwDinle();

  // 2 sn'de bir her seyi bastan yolla: ekran sonradan yeniden baslasa da toparlar
  static unsigned long sonTazele = 0;
  if (now - sonTazele >= 2000) { sonTazele = now; onbellekSifirla(); }

  if (core8Found && serialReady) {
    if (demoMode) demoMode = false;     // gercek ECU gelince demo biter
    if (ecuPoll()) { hadData = true; kayitCerceve(); }
    ecuDataLost();                      // veri kesilirse lastGoodFrameMs = 0
  }
  else if (demoMode && now - lastDemoMs >= REQUEST_INTERVAL_MS) {
    lastDemoMs = now;
    updateDemoFrame();
    kayitCerceve();
  }

  gpsPoll();
  seriKomut();
  alarmsUpdate(now);
  olcumTakip();
  sesGuncelle(now);
  uyariLedGuncelle(now);
  korumaGuncelle();   // yeni surum 60 sn sorunsuz calistiysa kalici
  geceGuncelle(now);
  perfGpsModu(now);
  baglantiGuncelle(now);
  // Ekran dosyasi WiFi'den yaziliyor: cizim, dokunma ve sayfa bekcisi dursun (baglanti.ino)
  if (ekranGuncellemede()) { delay(1); return; }
  yolKaydet(now);
  kayitGuncelle(now);
  bakimGuncelle(now);
  handleTouch(now);

  UiState wanted = wantedUiState();
  if (wanted != uiState) enterUiState(wanted);
  else if (uiState != UI_DASH && uiState != UI_SETTINGS) durumYaz();   // degisen yoksa komut gitmez

  // Ekran tek basina yeniden baslarsa (gevsek kablo, voltaj dususu) dogru sayfaya don
  // Cevap 2 sn once sorulana ait: arada sayfa degistiyse eskidir, sayilmaz (1.4.1'e kadar her sayfa degisiminden
  // sonra yanlis "duzeltme" sayfayi yeniden gonderiyor, degerleri bastan yaziyor, gostergeyi sicratiyordu)
  if (now - sonSayfaSorMs >= 2000) {
    int16_t bekl = (uiState == UI_DASH) ? sayfaResmi(page) : (uiState == UI_SETTINGS) ? settingsPage() : PAGE_STATUS;
    bool eski = (long)(sayfaYapMs - sonSayfaSorMs) >= 0;
    sonSayfaSorMs = now;
    if (!eski && ekranSayfasi >= 0 && ekranSayfasi != bekl) {
      Serial.printf("[ekran] sayfa %d bekleniyordu, %d gorunuyor: duzeltiliyor\n", bekl, ekranSayfasi);
      sayfaYap(bekl);
      if (uiState == UI_DASH) { smoothReset(); lastDisplayMs = 0; }
      if (uiState == UI_SETTINGS) settingsEnter();
    }
    ekranSayfasi = -1;
    dwOku(0x0014, 1);
  }

  if (uiState == UI_DASH) dashboardGuncelle(now);
  else if (uiState == UI_SETTINGS) settingsUpdate(now);

  delay(1);
}
