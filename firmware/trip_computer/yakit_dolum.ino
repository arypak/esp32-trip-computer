// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  YAKIT ALIMI (AYARLAR alt sayfasi, ekran resmi 18): tam ve kismi dolum, yakit kalibrasyonu
//
//  YAKIT sayfasinda ortaya uzun basinca acilir (dolumAc). Tus takimiyla pompadaki miktar (L, US'de gal) ve
//  istege bagli odenen tutar (TL) girilir. TAM DOLUM SparkEcu'ya bildirir (fuelFillUp): ilk tam dolum olcumu
//  baslatir, sonrakiler katsayiyi duzeltir (hesap SparkHesap yakitDolum, testli). Miktar bos birakilirsa sadece
//  olcum yeniden baslar. KISMI (depo dolmadi): miktar not edilir, sonraki tam dolumda pompadakine eklenir ve
//  menzile katilir (fuelPartial). Tutar da girildiyse litre fiyati kaydedilir: YAKIT'ta bu depoda harcanan para.
//  DEPO HACMI (NVS "depo_l") menzil icin. KATSAYI satirina 1,2 sn basili tutmak kalibrasyonu sifirlar.
//  Sonuc 3 sn gosterilir, sonra YAKIT'a donulur (TUTARSIZ'da sayfa acik kalir: duzeltip yeniden kaydet).
// ════════════════════════════════════════════════════════════════

static char          dolumMetin[2][10];          // 0 miktar ("43.27"), 1 tutar ("2154.40")
static uint8_t       dolumAlan    = 0;
static int8_t        dolumSonuc   = -1;          // son islem: 0..3 YakitDolumSonuc, 7 kalibrasyon sifirlandi,
                                                 // 8 kismi dolum eklendi, 9 kismi sayilmadi; -1 yok
static unsigned long dolumKapanMs = 0;

void dolumAc() {
  dolumMetin[0][0] = dolumMetin[1][0] = 0;
  dolumAlan = 0;
  dolumSonuc = -1;
  dolumKapanMs = 0;
  setOpen = true;
  setPage = SAYFA_DOLUM;
  holdBtn = -1;
  Serial.println("[yakit] YAKIT ALIMI acildi");
}

// "43.27" -> 43.27; bos -> 0
static float dolumSayi(const char *s) {
  float v = 0.0f, ond = 0.0f;
  for (; *s; s++) {
    if (*s == '.') { ond = 0.1f; continue; }
    int d = *s - '0';
    if (ond == 0.0f) v = v * 10.0f + d;
    else { v += d * ond; ond /= 10.0f; }
  }
  return v;
}

// 0..8 -> 1..9, 9 nokta, 10 sifir, 11 sil
static void dolumTus(uint8_t k) {
  char *m = dolumMetin[dolumAlan];
  size_t n = strlen(m);
  const char *nokta = strchr(m, '.');
  dolumSonuc = -1;                                 // yeni giris: eski sonuc mesaji gitsin
  if (k == 11) { if (n) m[n - 1] = 0; return; }
  if (k == 9) {
    if (nokta) return;
    if (!n) { m[0] = '0'; n = 1; }
    m[n] = '.'; m[n + 1] = 0;
    return;
  }
  char c = k == 10 ? '0' : (char)('1' + k);
  if (nokta) { if (strlen(nokta) > 2) return; }   // noktadan sonra en cok 2 hane
  else if (n >= (dolumAlan == 0 ? 3u : 5u)) return; // miktar 999, tutar 99999
  if (n == 1 && m[0] == '0') { m[0] = c; return; } // bastaki sifir
  m[n] = c; m[n + 1] = 0;
}

// tam: TAM DOLUM (depo doldu), degilse KISMI
static void dolumKaydet(bool tam) {
  float miktar = dolumSayi(dolumMetin[0]);
  float litre  = birimUS ? miktar / L_GAL : miktar;
  float tutar  = dolumSayi(dolumMetin[1]);
  if (tam) {
    dolumSonuc = (int8_t)fuelFillUp(litre);
    if (dolumSonuc == DOLUM_TUTARSIZ) { bipCal(2, 120, 100); return; }
  } else {
    if (!(litre > 0.0f)) { dolumAlan = 0; bipCal(2, 60, 60); return; }   // kismi dolumda miktar sart
    dolumSonuc = fuelPartial(litre) ? 8 : 9;
  }
  if (litre > 0.0f && tutar > 0.0f) {
    yakitFiyat = (uint32_t)lroundf(tutar / litre * 100.0f);    // kurus / L
    uiPrefs.putULong("yakit_fiyat", yakitFiyat);
    Serial.printf("[yakit] fiyat %.2f TL/L\n", yakitFiyat / 100.0f);
  }
  dolumMetin[0][0] = dolumMetin[1][0] = 0;
  dolumKapanMs = millis() + 3000;
  bipCal(1, 80, 0);
}

// Durum satiri: son islemin sonucu ya da TAM DOLUM'da ne olacagi
static uint8_t dolumDurum() {
  if (dolumSonuc >= 7) return dolumSonuc;
  if (dolumSonuc >= 0) return dolumSonuc == DOLUM_KALIBRE ? 3 : dolumSonuc == DOLUM_OLCUM_BASLADI ? 4 : dolumSonuc == DOLUM_OLCUM_AZ ? 5 : 6;
  if (!fuelTankRef()) return 0;
  return getFuelUsedL() < 5.0f ? 2 : 1;
}

// DEPO HACMI -/+ (basili tutunca tekrar, ayarlar.ino stepButton); metrikte 1 L, US'de 1 gal
void depoAdim(int dir) {
  if (birimUS) depoL = (uint8_t)constrain(lroundf((lroundf(depoL * L_GAL) + dir) / L_GAL), 10L, 150L);
  else         depoL = (uint8_t)constrain((int)depoL + dir, 10, 150);
}

// settingsUpdate'ten (20 Hz)
void dolumYaz(unsigned long now) {
  if (dolumKapanMs && (long)(now - dolumKapanMs) >= 0) { dolumKapanMs = 0; settingsClose(); return; }
  yazD(VP_DOLUM_SECIM0, dolumAlan == 0 ? 1 : 0);
  yazD(VP_DOLUM_SECIM1, dolumAlan == 1 ? 1 : 0);
  yaz32D(VP_DOLUM_LITRE, (uint32_t)lroundf(dolumSayi(dolumMetin[0]) * 100.0f));
  yazD(VP_DOLUM_BIRIM, birimUS ? 1 : 0);
  yaz32D(VP_DOLUM_TUTAR, (uint32_t)lroundf(dolumSayi(dolumMetin[1]) * 100.0f));
  yazD(VP_DOLUM_DURUM, dolumDurum());
  yazD(VP_DOLUM_KATSAYI, (uint16_t)lroundf(fuelCal() * 1000.0f));
  yazD(VP_DOLUM_ADET, fuelCalCount());
  yazD(VP_DOLUM_DEPO, birimUS ? (uint16_t)lroundf(depoL * L_GAL) : depoL);
  yazD(VP_DOLUM_DEPO_BIRIM, birimUS ? 1 : 0);
}

// settingsTouchUp'tan (kisa dokunus; basiliMs: ne kadar basili tutuldu)
void dolumDokun(int16_t x, int16_t y, unsigned long basiliMs) {
  if (x < DOLUM_ALAN_X1) {
    if (y >= DOLUM_ALAN0_Y0 && y < DOLUM_ALAN0_Y0 + DOLUM_ALAN_H) dolumAlan = 0;
    else if (y >= DOLUM_ALAN1_Y0 && y < DOLUM_ALAN1_Y0 + DOLUM_ALAN_H) dolumAlan = 1;
    else if (y >= DOLUM_KATSAYI_Y0 && y < DOLUM_KATSAYI_Y1 && basiliMs >= 1200) {
      fuelCalReset();
      dolumSonuc = 7;
      bipCal(2, 80, 80);
    }
    return;
  }
  int16_t cx = x - DOLUM_TUS_X0, cy = y - DOLUM_TUS_Y0;
  const int16_t adx = DOLUM_TUS_W + DOLUM_TUS_ARA, ady = DOLUM_TUS_H + DOLUM_TUS_ARA;
  if (cx >= 0 && cy >= 0 && cx / adx < 3 && cy / ady < 4 && cx % adx < DOLUM_TUS_W && cy % ady < DOLUM_TUS_H) {
    if (!dolumKapanMs) dolumTus((uint8_t)((cy / ady) * 3 + cx / adx));
    return;
  }
  if (y >= DOLUM_BTN_Y0 && y < DOLUM_BTN_Y0 + DOLUM_BTN_H && !dolumKapanMs) {
    if (x < DOLUM_IPTAL_X1) settingsClose();
    else if (x >= DOLUM_KISMI_X0 && x < DOLUM_KISMI_X1) dolumKaydet(false);
    else if (x >= DOLUM_KAYDET_X0) dolumKaydet(true);
  }
}
