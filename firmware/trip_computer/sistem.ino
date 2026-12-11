// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  DURUM > SISTEM (ekran resmi 17)
//
//  Kart ilk calistirilirken ve arizada neyin calistigi tek bakista: yazilim (calisiyor / yeni surum
//  deneniyor / son guncelleme geri alindi), son acilis sebebi, ECU USB baglantisi, GPS, WiFi, kayit
//  hafizasi, dis sensor (BME280) ve dort sensor girisinin voltaji. DURUM sekmesinin sag ustunde
//  ECU / SISTEM secimi (PERFORMANS'taki DRAG / TUR gibi; acilista ECU). 4 Hz yenilenir.
//  LED DENE: uyari LED'i 3 sn yanip soner (ses_gece.ino). SES DENE: ekranin buzzer'i (bipDene).
//  Sensor girisleri (GPIO4-7, TEMP1, TEMP2, PRESS1, PRESS2) kartta volt olarak okunur; direnc takili
//  degilken bosta dalgalanir. Super Mini'de bu pinler ekranda ve GPS'te: okunmaz, 0 gorunur.
// ════════════════════════════════════════════════════════════════

static uint8_t sisResetKod() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return 0;   // GUC VERILDI
    case ESP_RST_SW:       return 1;   // YENIDEN BASLATILDI (OTA, restart)
    case ESP_RST_PANIC:    return 2;   // COKME
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return 3;   // DONMA (BEKCI)
    case ESP_RST_BROWNOUT: return 4;   // VOLTAJ DUSTU
    default:               return 5;   // DIGER
  }
}

void sistemGuncelle() {
  yazD(VP_SIS_YAZILIM, korumaGeriAlinan()[0] ? 2 : korumaDeneniyor() ? 1 : 0);
  yazD(VP_SIS_RESET, sisResetKod());
#ifdef ECU_YOK
  uint8_t ecu = demoMode ? 4 : 5;
#else
  uint8_t ecu = !usbHostOk ? 0 : demoMode ? 4 : !core8Found ? 1 : (serialReady && lastGoodFrameMs != 0) ? 3 : 2;
#endif
  yazD(VP_SIS_ECU, ecu);
  GpsOrnek o;
  bool canli = gpsAlive(), ornek = gpsSonOrnek(o);
  yazD(VP_SIS_GPS, !canli ? 0 : gpsHasFix() ? 3 : (ornek && o.zamanGecerli) ? 2 : 1);
  yazD(VP_SIS_UYDU, canli ? gpsSatellites() : 0);
  bakimOzetYaz(VP_SIS_BAKIM, VP_SIS_BAKIM_DEGER, VP_SIS_BAKIM_BIRIM, VP_SIS_BAKIM_TIRE);
  yazD(VP_SIS_WIFI, !guncAcik ? 0 : WiFi.status() == WL_CONNECTED ? 2 : 1);
  yazD(VP_SIS_HAFIZA, kayitFs == 1 ? 1 : kayitFs == 2 ? 2 : 0);
  yazD(VP_SIS_HAFIZA_MB, (uint16_t)((kayitToplam + 50000) / 100000));      // 0,1 MB birim
  yazD(VP_SIS_DIS, bmeVar ? (bmeNem ? 1 : 2) : 0);
  yazD(VP_SIS_DIS_C, (bmeVar && !isnan(disSicaklik)) ? i16(lroundf(disSicaklik * 10)) : 0);
  uint16_t v[4] = { 0, 0, 0, 0 };
#ifndef SUPER_MINI
  static const uint8_t PIN[4] = { 4, 5, 6, 7 };   // TEMP1, TEMP2, PRESS1, PRESS2
  for (uint8_t k = 0; k < 4; k++) v[k] = (uint16_t)((analogReadMilliVolts(PIN[k]) + 5) / 10);   // 0,01 V
#endif
  yazBlokD(VP_SIS_GIRIS0, v, 4);
}

// DURUM sayfasinda kisa dokunus: ECU / SISTEM secimi, LED ve SES denemesi. Isledise true (sayfa degismesin).
bool durumDokunma(int16_t x, int16_t y) {
  if (y >= DURUM_MOD_Y0 && y < DURUM_MOD_Y0 + DURUM_MOD_H && x >= DURUM_MOD_X0 && x < DURUM_MOD_X0 + DURUM_MOD_W) {
    bool sistem = x >= DURUM_MOD_X0 + DURUM_MOD_W / 2;
    if (sistem != durumSistem) {
      durumSistem = sistem;
      sayfaYap(sayfaResmi(page));
      lastDisplayMs = 0;
      lastStatusMs = 0;
      Serial.printf("[durum] %s\n", sistem ? "SISTEM" : "ECU");
    }
    return true;
  }
  if (durumSistem && y >= SIS_DENE_Y0 && y < SIS_DENE_Y1) {
    if (x >= SIS_LED_X0 && x < SIS_LED_X1) { uyariLedDene(); return true; }
    if (x >= SIS_SES_X0 && x < SIS_SES_X1) { bipDene(); return true; }
  }
  return false;
}
