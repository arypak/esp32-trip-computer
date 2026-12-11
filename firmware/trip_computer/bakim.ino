// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  BAKIM HATIRLATICI (AYARLAR > BAKIM = ekran resmi 19; sayi girisi 20; acilis uyarisi 21)
//
//  Aracin kilometresi: kullanici bir kez girer (aracin gostergesindeki), GPS'in olctugu yol eklenir
//  (SparkEcu fuelTotalKm: park halindeki kayma suzulur). NVS "odo_m" metre, dakikada bir (elektrik kesilince
//  en cok son dakika kaybolur). Sonraki bakim: km'si (bakim etiketinden, tus takimiyla) ve ayi (-/+, ay
//  hassasiyeti: etiketler "km / ay" verir). KM / AY ARALIGI: BAKIM YAPILDI (1,5 sn basili) sonrakini bugunden
//  hesaplar; KAPALI olan olcu sayilmaz. Arac km'si girilmeden km olcusu sayilmaz.
//  Durum ve ozet SparkHesap bakimHesapla / bakimOzet (testli): 1000 km ya da 1 ay kala YAKLASIYOR, gelince
//  ZAMANI GELDI. Ikisinde de acilista 6 sn uyari sayfasi (dokununca kapanir); DURUM > SISTEM'de satir.
//  Bugunun ayi GPS'ten (UTC; NVS "bugun_ay"); GPS hic gelmediyse derleme ayi.
//  Icerde hep km; birimUS sadece ekranda (aralik US'de 1000 mil adimla).
// ════════════════════════════════════════════════════════════════

static double        odoKm         = 0.0;     // aracin kilometresi
static uint32_t      odoKayitliM   = 0;
static double        odoSonToplam  = 0.0;     // fuelTotalKm'nin son okunan degeri
static unsigned long odoSonKayitMs = 0, bakimGpsMs = 0;
static uint32_t      bakSonrakiKm  = 0;       // 0: ayarlanmadi
static uint16_t      bakSonrakiAy  = 0;       // yil * 12 + ay - 1; 0: ayarlanmadi
static uint16_t      bakAraKm      = 10000;   // 0: KAPALI
static uint8_t       bakAraAy      = 12;      // 0: KAPALI
static uint16_t      bugunAy       = 0;
static bool          bakYapildiOldu = false;  // basili tutarken bir kez
static uint8_t       sayiHedef     = 0;       // sayi girisi: 0 aracin km'si, 1 sonraki bakim km'si
static char          sayiMetin[8];
static unsigned long uyariBitisMs  = 0;

// __DATE__ ("Dec 11 2026") -> ay indeksi: cihaz derlendigi aydan once calisamaz
static uint16_t derlemeAyi() {
  static const char AYLAR[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char *d = __DATE__;
  char m[4] = { d[0], d[1], d[2], 0 };
  const char *f = strstr(AYLAR, m);
  return ayIndeks((uint16_t)atoi(d + 7), f ? (uint8_t)((f - AYLAR) / 3 + 1) : 1);
}

BakimSonuc bakimDurumu() {
  // Arac km'si girilmeden km olcusu anlamsiz (kalan = sonraki - 0)
  return bakimHesapla(odoKm, odoKm >= 1.0 ? bakSonrakiKm : 0, bakSonrakiAy, bakAraKm, bakAraAy, bugunAy);
}

static const char *bakimDurumAdi(uint8_t d) {
  static const char *const AD[] = { "ayarlanmadi", "vakit var", "YAKLASIYOR", "ZAMANI GELDI" };
  return AD[d & 3];
}

void bakimYazdir() {
  BakimSonuc s = bakimDurumu();
  Serial.printf("[bakim] arac %.1f km; sonraki %lu km (aralik %u), ay %u/%u (aralik %u); bugun %u/%u; %s",
                odoKm, (unsigned long)bakSonrakiKm, bakAraKm, bakSonrakiAy ? bakSonrakiAy % 12 + 1 : 0, bakSonrakiAy / 12, bakAraAy,
                bugunAy % 12 + 1, bugunAy / 12, bakimDurumAdi(s.durum));
  if (s.kmVar) Serial.printf(", %ld km", (long)s.kmKalan);
  if (s.ayVar) Serial.printf(", %d ay", s.ayKalan);
  Serial.println();
}

// setup'tan (NVS "sierraui" acildiktan sonra)
void bakimBaslat() {
  odoKayitliM  = uiPrefs.getULong("odo_m", 0);
  odoKm        = odoKayitliM / 1000.0;
  bakSonrakiKm = uiPrefs.getULong("bak_km", 0);
  bakSonrakiAy = uiPrefs.getUShort("bak_ay", 0);
  bakAraKm     = uiPrefs.getUShort("bak_ara_km", 10000);
  bakAraAy     = min<uint8_t>(uiPrefs.getUChar("bak_ara_ay", 12), 24);
  bugunAy      = max<uint16_t>(uiPrefs.getUShort("bugun_ay", 0), derlemeAyi());
  odoSonToplam = fuelTotalKm();
  bakimYazdir();
}

static void odoKaydet() {
  uint32_t m = (uint32_t)llround(odoKm * 1000.0);
  if (m != odoKayitliM) { uiPrefs.putULong("odo_m", m); odoKayitliM = m; }
  odoSonKayitMs = millis();
}

void bakimKaydet() {
  uiPrefs.putULong("bak_km", bakSonrakiKm);
  uiPrefs.putUShort("bak_ay", bakSonrakiAy);
  uiPrefs.putUShort("bak_ara_km", bakAraKm);
  uiPrefs.putUChar("bak_ara_ay", bakAraAy);
}

// loop'tan: GPS yolu km sayacina, bugunun ayi GPS'ten
void bakimGuncelle(unsigned long now) {
  double t = fuelTotalKm();
  if (t > odoSonToplam) { odoKm += t - odoSonToplam; odoSonToplam = t; }
  if ((long)(now - odoSonKayitMs) >= 60000 && fabs(odoKm * 1000.0 - odoKayitliM) >= 100.0) odoKaydet();

  if ((long)(now - bakimGpsMs) < 10000) return;
  bakimGpsMs = now;
  GpsOrnek o;
  if (!gpsSonOrnek(o) || !o.zamanGecerli || o.yil < 2024 || o.ay < 1 || o.ay > 12) return;
  uint16_t a = ayIndeks(o.yil, o.ay);
  if (a == bugunAy) return;
  bugunAy = a;
  uiPrefs.putUShort("bugun_ay", a);
  Serial.printf("[bakim] bugun %u/%u (GPS)\n", o.ay, o.yil);
}

// Masada: aracin km'sini elle ayarla (seri "odo N")
void bakimOdoAyarla(double km) {
  odoKm = max(0.0, km);
  odoKaydet();
  bakimYazdir();
}

// Ozet satiri: durum ikonu, sayi, birim (0 km kaldi, 1 km gecti, 2-3 mil, 4 ay kaldi, 5 ay gecti, 6 BU AY; 7 gizli)
// ve sayi ortusu. SISTEM, BAKIM ve uyari sayfalari ayni bicimde. vpDurum 0: yazilmaz.
void bakimOzetYaz(uint16_t vpDurum, uint16_t vpDeger, uint16_t vpBirim, uint16_t vpTire) {
  BakimSonuc s = bakimDurumu();
  uint8_t tur = 0;
  int32_t d = 0;
  bool var = bakimOzet(s, tur, d);
  uint8_t birim = 7;
  if (var) {
    if (tur <= 1) { birim = birimUS ? tur + 2 : tur; if (birimUS) d = lround(d * KM_MI); }
    else          birim = tur + 2;
  }
  if (vpDurum) yazD(vpDurum, s.durum);
  yazD(vpDeger, (uint16_t)constrain(d, 0L, 65535L));
  yazD(vpBirim, birim);
  yazD(vpTire, var && tur != 4 ? 0 : 1);
}


// ---------------- AYARLAR > BAKIM (resim 19) ----------------

void bakimYaz() {
  double f = birimUS ? KM_MI : 1.0;
  yaz32D(VP_BAK_ODO, (uint32_t)llround(odoKm * f));
  yaz32D(VP_BAK_SONRAKI, (uint32_t)llround(bakSonrakiKm * f));
  yazD(VP_BAK_BIRIM0, birimUS ? 1 : 0);                    // uc birim ikonu ayni VP
  yazD(VP_BAK_SONRAKI_TIRE, bakSonrakiKm ? 0 : 1);
  if (bakSonrakiAy) { yazD(VP_BAK_AY_ADI, bakSonrakiAy % 12); yazD(VP_BAK_AY_YIL, bakSonrakiAy / 12); }
  yazD(VP_BAK_AY_TIRE, bakSonrakiAy ? 0 : 1);
  yazD(VP_BAK_ARA_KM, (uint16_t)lround(bakAraKm * f));
  yazD(VP_BAK_ARA_KM_KAPALI, bakAraKm ? 0 : 1);
  yazD(VP_BAK_ARA_AY, bakAraAy);
  yazD(VP_BAK_ARA_AY_KAPALI, bakAraAy ? 0 : 1);
  bakimOzetYaz(VP_BAK_DURUM, VP_BAK_KALAN, VP_BAK_KALAN_BIRIM, VP_BAK_KALAN_TIRE);
}

// -/+ (ayarlar.ino stepButton, basili tutunca tekrar): 12-13 sonraki bakim ayi, 14-15 km araligi, 16-17 ay araligi
void bakimAdim(int8_t b) {
  int dir = (b & 1) ? 1 : -1;
  if (b <= 13) {
    if (!bakSonrakiAy) bakSonrakiAy = bugunAy + (bakAraAy ? bakAraAy : 12);   // ilk basis: bugunden bir aralik sonra
    else bakSonrakiAy = (uint16_t)constrain((long)bakSonrakiAy + dir, (long)bugunAy - 24, (long)bugunAy + 60);
  } else if (b <= 15) {
    double f = birimUS ? KM_MI : 1.0;                       // ekranda 1000'lik adim (US'de 1000 mil)
    long bin = constrain(lround(bakAraKm * f / 1000.0) + dir, 0L, 30L);
    bool acildi = bakAraKm == 0 && bin > 0;
    bakAraKm = (uint16_t)lround(bin * 1000.0 / f);
    if (acildi && !bakSonrakiKm && odoKm >= 1.0) bakSonrakiKm = (uint32_t)llround(odoKm) + bakAraKm;
  } else {
    bool acildi = bakAraAy == 0 && dir > 0;
    bakAraAy = (uint8_t)constrain((int)bakAraAy + dir, 0, 24);
    if (acildi && !bakSonrakiAy) bakSonrakiAy = bugunAy + bakAraAy;
  }
}

// BAKIM YAPILDI: sonraki bakim bugunden araliklarla (masada seri "bakimyapildi")
void bakimYapildi() {
  bakSonrakiKm = (bakAraKm && odoKm >= 1.0) ? (uint32_t)llround(odoKm) + bakAraKm : 0;
  bakSonrakiAy = bakAraAy ? bugunAy + bakAraAy : 0;
  bakimKaydet();
  bipCal(2, 80, 80);
  Serial.print("[bakim] BAKIM YAPILDI -> ");
  bakimYazdir();
}

// settingsUpdate'ten: BAKIM YAPILDI 1,5 sn basili tutulunca (birakmayi beklemeden, bip ile)
void bakimBasiliDenetle(unsigned long now, int16_t basX, int16_t basY, unsigned long basMs) {
  if (!touchHeld) { bakYapildiOldu = false; return; }
  if (bakYapildiOldu || basX < 228 || basY < BAKIM_YAPILDI_Y0 || basY >= BAKIM_YAPILDI_Y0 + BAKIM_YAPILDI_H) return;
  if ((long)(now - basMs) < 1500) return;
  bakYapildiOldu = true;
  bakimYapildi();
}

// settingsTouchUp'tan (kisa dokunus): ust iki satir sayi girisini acar
void bakimDokun(int16_t x, int16_t y) {
  if (x < 228 || y < BAKIM_SATIR_Y0) return;
  int16_t i = (y - BAKIM_SATIR_Y0) / BAKIM_SATIR_ADIM;
  if ((y - BAKIM_SATIR_Y0) % BAKIM_SATIR_ADIM >= BAKIM_SATIR_H || i > 1) return;
  sayiHedef = (uint8_t)i;
  sayiMetin[0] = 0;
  settingsGo(SAYFA_SAYI);
}


// ---------------- SAYI GIRISI (resim 20) ----------------

void sayiYaz() {
  double f = birimUS ? KM_MI : 1.0;
  yazD(VP_SAYI_BASLIK, sayiHedef);
  yaz32D(VP_SAYI_DEGER, (uint32_t)atol(sayiMetin));
  yazD(VP_SAYI_BIRIM, birimUS ? 1 : 0);
  yaz32D(VP_SAYI_SIMDI, (uint32_t)llround((sayiHedef == 0 ? odoKm : (double)bakSonrakiKm) * f));
}

static void sayiKaydet() {
  if (sayiMetin[0]) {                                       // bos: degisiklik yok
    double km = atol(sayiMetin) / (birimUS ? KM_MI : 1.0);
    if (sayiHedef == 0) { odoKm = km; odoKaydet(); }
    else                { bakSonrakiKm = (uint32_t)llround(km); bakimKaydet(); }
    bipCal(1, 80, 0);
    bakimYazdir();
  }
  settingsGo(SAYFA_BAKIM);
}

// settingsTouchUp'tan: tus takimi (0..8 = 1..9, 9 C, 10 sifir, 11 sil), IPTAL, KAYDET
void sayiDokun(int16_t x, int16_t y) {
  int8_t k = tusTakimiAt(x, y);
  if (k >= 0) {
    size_t n = strlen(sayiMetin);
    if (k == 11)     { if (n) sayiMetin[n - 1] = 0; }
    else if (k == 9) sayiMetin[0] = 0;
    else if (n < 6) {
      if (n == 1 && sayiMetin[0] == '0') n = 0;             // bastaki sifir
      sayiMetin[n] = k == 10 ? '0' : (char)('1' + k);
      sayiMetin[n + 1] = 0;
    }
    return;
  }
  if (y >= DOLUM_BTN_Y0 && y < DOLUM_BTN_Y0 + DOLUM_BTN_H) {
    if (x >= DOLUM_TUS_X0 && x < SAYI_IPTAL_X1) settingsGo(SAYFA_BAKIM);
    else if (x >= SAYI_KAYDET_X0)                sayiKaydet();
  }
}


// ---------------- ACILIS UYARISI (resim 21) ----------------

// setup'tan, acilis ekranindan sonra (zorla: masada seri "bakimuyari", durum ne olursa olsun)
void bakimUyariBaslat(bool zorla) {
  BakimSonuc s = bakimDurumu();
  if (s.durum < BAKIM_YAKLASIYOR && !zorla) return;
  setOpen = true;
  setPage = SAYFA_BAKIM_UYARI;
  holdBtn = -1;
  uyariBitisMs = millis() + 6000;
  Serial.printf("[bakim] acilis uyarisi: %s\n", bakimDurumAdi(s.durum));
}

void uyariYaz(unsigned long now) {
  if ((long)(now - uyariBitisMs) >= 0) { settingsClose(); return; }
  yazD(VP_UYARI_DURUM, bakimDurumu().durum == BAKIM_GELDI ? 1 : 0);
  bakimOzetYaz(0, VP_UYARI_DEGER, VP_UYARI_BIRIM, VP_UYARI_TIRE);
}
