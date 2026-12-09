// ════════════════════════════════════════════════════════════════
//  SESLI UYARI VE GECE MODU
//
//  Ses: ekranin kendi buzzer'i. Sistem degiskeni 0x00A0'a yazilan sayi bip
//  suresi (8 ms birim; T5L DGUS II kilavuzu: 5A A5 05 82 00A0 007D = 1 sn).
//  Tek komut, ekranin islemcisi calar: cizime ve ESP32'ye yuk getirmez.
//  Kirmizi alarm: 3 bip, susturulana kadar 20 sn'de bir 2 bip. Sari: 1 kisa.
//  AYARLAR > ALARMLAR > SESLI UYARI kapatir (DENE ayardan bagimsiz calar).
//
//  Gece modu (AYARLAR > EKRAN): OTOMATIK'te gunes ufkun 3 derece altina
//  inince gece isigi (geceSeviye), 2 dereceye cikinca gunduz isigi. Gunes
//  GPS'in konum ve saatinden hesaplanir (SparkHesap). Konum yoksa son
//  bilinen konum (yolculuk.ino, NVS), saat yoksa durum degismez.
// ════════════════════════════════════════════════════════════════

static uint8_t       bipKalan   = 0;
static uint16_t      bipSure    = 0, bipAra = 0;
static unsigned long bipSonraki = 0;
static unsigned long alarmTekrarMs = 0;

// n bip, her biri sureMs, araMs bosluk (oncekini keser)
static void bipBaslat(uint8_t n, uint16_t sureMs, uint16_t araMs) {
  bipKalan = n; bipSure = sureMs; bipAra = araMs; bipSonraki = 0;
}

void bipCal(uint8_t n, uint16_t sureMs, uint16_t araMs) {
  if (sesAcik) bipBaslat(n, sureMs, araMs);
}

// AYARLAR > DENE: ses kapaliyken de calar
void bipDene() { bipBaslat(3, 150, 120); }

// Alarm seviyesi yukselince (alarmlar.ino)
void sesAlarm(uint8_t seviye) {
  if (seviye == BOX_ALARM) { bipCal(3, 150, 120); alarmTekrarMs = millis(); }
  else if (seviye == BOX_WARN) bipCal(1, 80, 0);
}

void sesGuncelle(unsigned long now) {
  if (bipKalan && (bipSonraki == 0 || (long)(now - bipSonraki) >= 0)) {
    uint16_t v = (uint16_t)min<uint32_t>(255, (bipSure + 7) / 8);
    dwYaz(0x00A0, &v, 1);                     // onbellekten gecmez: ayni sure tekrar calabilsin
    bipKalan--;
    bipSonraki = now + bipSure + bipAra;
  }
  if (sesAcik && alarmKirmiziSuruyor() && (long)(now - alarmTekrarMs) >= 20000) {   // damga now'dan yeni olabilir
    alarmTekrarMs = now;
    bipCal(2, 150, 120);
  }
}


// ---------------- gece modu ----------------

static unsigned long geceSonMs = 0;

void geceGuncelle(unsigned long now) {
  if (geceSonMs != 0 && now - geceSonMs < 5000) return;
  geceSonMs = now;

  bool gece = false;
  if (geceMod == 1) {
    GpsOrnek o;
    double lat, lon;
    if (gpsSonOrnek(o) && o.zamanGecerli && konumBilinen(lat, lon)) {
      float saat = o.saat + o.dakika / 60.0f + o.saniye / 3600.0f;
      float y = gunesYukseklik(lat, lon, o.yil, o.ay, o.gun, saat);
      gece = geceAktif ? (y < -2.0f) : (y < -3.0f);
    }
    else gece = geceAktif;                    // saat ya da konum yok: degistirme
  }

  if (gece != geceAktif) {
    geceAktif = gece;
    backlightApply();
    Serial.printf("[gece] %s isigi\n", gece ? "gece" : "gunduz");
  }
}
