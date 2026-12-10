// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  KENDINI KURTARMA: donma bekcisi ve bozuk guncellemeyi geri alma
//
//  Donma bekcisi: loop() 5 sn'den uzun takilirsa cip yeniden baslar (ESP-IDF gorev bekcisi; Arduino
//  cekirdeginde panik acik, sure 5 sn: CONFIG_ESP_TASK_WDT_PANIC / _TIMEOUT_S). setup() bekcisiz calisir
//  (acilis animasyonu uzun), sonunda bekciAc(). Bilerek uzun suren isler (WiFi'den yazilim alma, ekran
//  dosyasi yazma, buyuk kayit indirme, ekranin yeniden baslamasini bekleme) arada bekciBesle() cagirir.
//
//  Geri alma: WiFi'den gelen yazilim ilk acilista "deneniyor" durumunda baslar (bootloader'da geri alma
//  acik: CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE). 60 sn sorunsuz calisirsa kalici olur. Daha once cip
//  herhangi bir sebeple yeniden baslarsa (cokme, donma, guc kesilmesi) bootloader bir onceki surume doner.
//  Arduino cekirdegi normalde yeni surumu acilista hemen onayliyor; verifyRollbackLater() bunu kapatir.
//  Yeni bir yukleme baslarsa deneme hemen onaylanir: yukleme alabilen surum calisiyordur, iki onaysiz
//  surum de ust uste binmesin. USB'den yuklenen surum denemeye girmez (bootloader verisi sifirlanir).
//  Denenen surum NVS'e yazilir ("dene_surum"): geri donulunce eski surum bunu gorur, seri logda ve web
//  sayfasinda soyler ("geri_alinan", bir sonraki basarili guncellemeye kadar durur).
//
//  Masada deneme (USB seri): "cokme_dene" cipi cokertir, "donma_dene" loop'u dondurur.
// ════════════════════════════════════════════════════════════════

#include <esp_ota_ops.h>
#include <esp_task_wdt.h>

// Onayi cekirdek degil korumaGuncelle verir: verifyRollbackLater() koruma_cekirdek.cpp'de (.ino olsaydi Arduino'nun
// urettigi C++ bildirimiyle cakisirdi)

static const unsigned long ONAY_MS = 60000;
static bool bekciAcik = false, deneniyor = false;
static char geriAlinan[16] = "";

void bekciBesle() { if (bekciAcik) esp_task_wdt_reset(); }

void bekciAc() {
  enableLoopWDT();
  bekciAcik = true;
  Serial.println("[koruma] donma bekcisi acik (5 sn)");
}

bool korumaDeneniyor() { return deneniyor; }
const char *korumaGeriAlinan() { return geriAlinan; }

static void korumaOnayla(const char *neden) {
  if (!deneniyor) return;
  if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) { Serial.println("[koruma] onaylanamadi"); return; }
  deneniyor = false;
  uiPrefs.remove("dene_surum");
  uiPrefs.remove("geri_alinan");
  geriAlinan[0] = 0;
  Serial.printf("[koruma] surum %s onaylandi (%s), artik kalici\n", surumYazi().c_str(), neden);
}

// setup'ta, uiPrefs acildiktan sonra
void korumaBaslat() {
  String bu = surumYazi();
  const esp_partition_t *calisan = esp_ota_get_running_partition();
  esp_ota_img_states_t d;
  deneniyor = calisan && esp_ota_get_state_partition(calisan, &d) == ESP_OK && d == ESP_OTA_IMG_PENDING_VERIFY;
  char denenen[16] = "";
  if (uiPrefs.isKey("dene_surum")) uiPrefs.getString("dene_surum", denenen, sizeof denenen);
  if (deneniyor) {
    uiPrefs.putString("dene_surum", bu.c_str());
    Serial.printf("[koruma] yeni surum %s deneniyor: %lu sn sorunsuz calisirsa kalici, once yeniden baslarsa eski surume donulur\n",
                  bu.c_str(), ONAY_MS / 1000);
  } else if (denenen[0]) {
    uiPrefs.remove("dene_surum");
    if (strcmp(denenen, bu.c_str()) != 0 && esp_ota_get_last_invalid_partition() != nullptr) {
      uiPrefs.putString("geri_alinan", denenen);
      Serial.printf("[koruma] GERI ALINDI: %s acildiktan sonra %lu sn dolmadan yeniden basladi, %s surumune donuldu\n",
                    denenen, ONAY_MS / 1000, bu.c_str());
    }
  }
  if (uiPrefs.isKey("geri_alinan")) uiPrefs.getString("geri_alinan", geriAlinan, sizeof geriAlinan);
}

void korumaGuncelle() {
  if (deneniyor && millis() >= ONAY_MS) korumaOnayla("60 sn sorunsuz calisti");
}

// ArduinoOTA yuklemesi basladi (baglanti.ino)
void korumaYuklemeBasladi() { korumaOnayla("yeni yukleme basladi"); }

// USB seriden (masada): bekcinin ve geri almanin gercekten calistigini gormek icin
void korumaCokmeDene() {
  Serial.println("[koruma] cokme denemesi");
  Serial.flush();
  abort();
}

void korumaDonmaDene() {
  Serial.println("[koruma] donma denemesi: 5 sn icinde bekci yeniden baslatmali");
  Serial.flush();
  for (;;) {}
}
