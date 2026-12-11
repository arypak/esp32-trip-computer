// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  AYARLAR (DWIN sayfa 5..9)
//
//  Gosterge sayfalarinda ust barin sagindaki cark (ya da ust bara uzun basis)
//  acar; durum ekranindaki cark da. Solda bolumler:
//    GORUNUM   tema (simdilik tek: MODERN), renk: 8 hazir kombinasyon ya da OZEL
//              (OZEL RENK sayfasinda gosterge, cubuk, vurgu 7 renklik paletten)
//    EKRAN     gunduz / gece isigi (10 kademe), gece modu (KAPALI / OTOMATIK),
//              birimler (METRIK / US). Gece isigi ayarlanirken ekran onu gosterir.
//    GOSTERGE  devir gostergesi ust siniri (7000/8000/9000), kirmizi bolge
//    ALARMLAR  liste (anahtar = ac/kapa, satir = duzenle) ve duzenleme sayfasi
//    GPS       modul durumu
//    BAGLANTI  kablosuz guncelleme, hotspot, hava durumu, dis sensor (baglanti.ino)
//    KAYIT     surus kaydi ac / kapa, durum, doluluk (kayit.ino)
//  ALARMLAR'in altinda SESLI UYARI (ac / kapa, DENE).
//  Kirmizi bolge DEVIR alarminin ust siniriyla ayni deger: vites isigi ondan
//  2000 rpm once yanar. Alarm sinirlari metrik saklanir (TFT ile ortak NVS);
//  listede ve duzenlemede secili birimle gosterilir, MAP sinirlari BOOST olarak.
//
//  Dokunmayi handleTouch buraya yollar (basis / surukleme / birakma). +/-
//  basili tutulunca tekrar eder. Renk, isik ve ust sinir degisince NVS'e
//  yazilir; alarm sinirlari ayarlardan cikarken (alarmsSave).
//
//  Dosya alarmlar.ino'dan sonra birlestirilir: alarmCfg, ALARMS, alarmRun
//  burada dogrudan kullanilabilir.
// ════════════════════════════════════════════════════════════════

static const uint8_t SAYFA_GORUNUM = 5, SAYFA_OZEL = 6, SAYFA_EKRAN = 7, SAYFA_GOSTERGE = 8, SAYFA_ALARMLAR = 9,
                     SAYFA_DUZENLE = 10, SAYFA_GPS = 11, SAYFA_BAGLANTI = 15, SAYFA_KAYIT = 16,
                     SAYFA_DOLUM = 18,   // YAKIT ALIMI: yan menude yok, YAKIT'ta ortaya uzun basinca (yakit_dolum.ino)
                     SAYFA_BAKIM = 19, SAYFA_SAYI = 20, SAYFA_BAKIM_UYARI = 21;   // bakim.ino (20 ve 21 yan menusuz)

static bool          setOpen    = false;
static uint8_t       setPage    = SAYFA_GORUNUM;
static uint8_t       editIdx    = 0;
static int8_t        holdBtn    = -1;      // basili +/-: 0 alt-, 1 alt+, 2 ust-, 3 ust+, 4 kirmizi-, 5 kirmizi+, 6 isik-, 7 isik+,
                                               // 8 gece isigi-, 9 gece isigi+, 10-11 depo hacmi, 12-17 bakim (bakim.ino)
static unsigned long holdNextMs = 0;
static unsigned long setLastMs  = 0;
static unsigned long setBasMs   = 0;      // son dokunusun basladigi an ve yeri (KATSAYI'ya, BAKIM YAPILDI'ya uzun basis)
static int16_t       setBasX    = 0, setBasY = 0;

bool settingsIsOpen() { return setOpen; }
uint8_t settingsPage() { return setPage; }

void settingsOpen() {
  setOpen = true;
  setPage = SAYFA_GORUNUM;
  holdBtn = -1;
  Serial.println("[ayar] acildi");
}

// enterUiState(UI_SETTINGS) ve ekran kendiliginden sayfa degistirirse
void settingsEnter() {
  holdBtn = -1;
  sayfaYap(setPage);
  setLastMs = 0;
}

static void settingsGo(uint8_t p) {
  setPage = p;
  holdBtn = -1;
  sayfaYap(p);
  setLastMs = 0;
}

static void settingsClose() {
  if (alarmCfgDirty) alarmsSave();
  uiPrefs.putUChar("bl10", blSeviye);
  setOpen = false;
  holdBtn = -1;
  Serial.println("[ayar] kapandi");
}


// ---------------- DEVIR GOSTERGESI: kirmizi bolge ve skala ----------------

// DEVIR alarminin ust siniri; sinir yoksa kirmizi bolge yok (= ust sinir)
uint16_t kirmiziBolge() {
  uint16_t mx = RPM_MAX_DEG[rpmMaxIdx];
  float r = alarmCfg[AL_RPM].high;
  if (isnan(r)) return mx;
  return (uint16_t)constrain(lroundf(r), (long)SKALA_RED_MIN, (long)mx);
}

// Ekrandaki skala ikonu: ust sinir basina bir takim, kirmizi bolge 250'lik adimla
uint16_t skalaIndeksi() {
  static const uint16_t ofs[3] = { SKALA_RPM_OFS0, SKALA_RPM_OFS1, SKALA_RPM_OFS2 };
  return ofs[rpmMaxIdx] + (kirmiziBolge() - SKALA_RED_MIN + SKALA_RED_ADIM / 2) / SKALA_RED_ADIM;
}

static void kirmiziAdim(int dir) {
  float &v = alarmCfg[AL_RPM].high;
  uint16_t mx = RPM_MAX_DEG[rpmMaxIdx];
  float cur = isnan(v) ? mx : v;
  cur = roundf(cur / SKALA_RED_ADIM) * SKALA_RED_ADIM + dir * SKALA_RED_ADIM;
  v = constrain(cur, (float)SKALA_RED_MIN, (float)mx);
  alarmCfgDirty = true;
}

static void rpmMaxSec(uint8_t k) {
  if (k > 2) return;
  rpmMaxIdx = k;
  uiPrefs.putUChar("rpm_max", k);
  float &v = alarmCfg[AL_RPM].high;
  if (!isnan(v) && v > RPM_MAX_DEG[k]) { v = RPM_MAX_DEG[k]; alarmCfgDirty = true; }
  Serial.printf("[ayar] devir ust siniri %u\n", RPM_MAX_DEG[k]);
}

// Renk: hazir kombinasyon (0..RENK_HAZIR_N-1) ya da ozel (RENK_HAZIR_N)
static void renkSec(uint8_t k) {
  if (k > RENK_HAZIR_N || k == renkSecim) return;
  renkSecim = k;
  uiPrefs.putUChar("renk", k);
  Serial.printf("[ayar] renk %u\n", k);
}

// Ozel renk: satir 0 gosterge, 1 cubuk, 2 vurgu
static void ozelSec(uint8_t satir, uint8_t c) {
  if (satir > 2 || c >= PALET_N) return;
  ozelRenk[satir] = c;
  uiPrefs.putBytes("ozel", ozelRenk, 3);
  renkSec(RENK_HAZIR_N);
}


// METRIK (0) / US (1)
static void birimSec(uint8_t k) {
  if (k > 1 || (k == 1) == birimUS) return;
  birimUS = (k == 1);
  uiPrefs.putUChar("birim", k);
  Serial.printf("[ayar] birim %s\n", birimUS ? "US" : "METRIK");
}


// ---------------- ALARM SINIRLARI: ekrandaki birim ----------------
// Sinir metrik (C, kPa, km/h); ekranda secili birim: CLT/IAT C ya da F, MAP BOOST bar ya da psi (eksi = vakum),
// HIZ km/h ya da mph. Duzenleme ekranin biriminde adim adim; sonuc metrige cevrilip saklanir.

static float alarmGoster(uint8_t i, float v) {
  if (i == AL_CLT || i == AL_IAT) return sicaklikGoster(v);
  if (i == AL_MAP)                return boostGoster(v);
  if (i == AL_SPEED)              return hizGoster(v);
  return v;
}

static float alarmMetrik(uint8_t i, float g) {
  if (i == AL_CLT || i == AL_IAT) return birimUS ? (g - 32.0f) / 1.8f : g;
  if (i == AL_MAP)                return atmKpa + g / (birimUS ? KPA_PSI : 0.01f);
  if (i == AL_SPEED)              return birimUS ? g / KM_MI : g;
  return g;
}

// Ekran birimindeki adim, aralik ve ondalik
static void alarmAdim(uint8_t i, float &adim, float &enAz, float &enCok, uint8_t &ond) {
  const AlarmDef &d = ALARMS[i];
  adim = d.step; enAz = d.minV; enCok = d.maxV; ond = d.decimals;
  if (i == AL_MAP) {
    if (birimUS) { adim = 0.5f;  enAz = -7.5f; enCok = 29.0f; ond = 1; }
    else         { adim = 0.05f; enAz = -0.5f; enCok = 2.0f;  ond = 2; }
  }
  else if (birimUS && (i == AL_CLT || i == AL_IAT)) { adim = 1; enAz = roundf(sicaklikGoster(d.minV)); enCok = roundf(sicaklikGoster(d.maxV)); }
  else if (birimUS && i == AL_SPEED)                { adim = 5; enAz = 20; enCok = 155; }
}

static const float ONDALIK_CARP[3] = { 1.0f, 10.0f, 100.0f };

// Ekrana yazilacak sayi: secili birim, ondalik kadar carpilmis, isaretli
static uint16_t sinirGoster(uint8_t i, float v, uint8_t ond) { return i16(lroundf(alarmGoster(i, v) * ONDALIK_CARP[ond])); }

// Ortalamak icin metin: sayi ekranda nasil gorunecekse
static void ondalikMetin(char *buf, size_t n, int16_t v, uint8_t ond) {
  if (ond == 0) { snprintf(buf, n, "%d", v); return; }
  int p = ond == 1 ? 10 : 100;
  snprintf(buf, n, "%s%d.%0*d", v < 0 ? "-" : "", abs(v) / p, (int)ond, abs(v) % p);
}


// ---------------- ALARM SINIRI DUZENLEME (TFT'deki gibi) ----------------

// Kapali sinir (+/-): varsayilana (yoksa araligin ucuna) acilir. En alttan bir asagi: sinir kapali.
// Adim ekrandaki birimle (F'ta 1, psi'de 0.5); once adima yuvarlanir, float birikimi kalmaz.
static void editorStep(int8_t btn) {
  uint8_t i    = editIdx;
  bool    high = (btn >= 2);
  int     dir  = (btn % 2) ? 1 : -1;
  const AlarmDef &d = ALARMS[i];
  float &v = high ? alarmCfg[i].high : alarmCfg[i].low;
  float adim, enAz, enCok;
  uint8_t ond;
  alarmAdim(i, adim, enAz, enCok, ond);

  if (isnan(v)) {
    float dv = high ? d.defHigh : d.defLow;
    v = isnan(dv) ? alarmMetrik(i, high ? enCok : enAz) : dv;
  }
  else {
    float g = roundf(alarmGoster(i, v) / adim) * adim + dir * adim;
    v = (g < enAz - adim * 0.5f) ? NAN : alarmMetrik(i, min(g, enCok));
  }
  alarmCfgDirty = true;
}


// ---------------- SAYFALARIN DEGERLERI ----------------

static void gorunumYaz() {
  uint16_t sec[RENK_HAZIR_N + 1];
  for (uint8_t k = 0; k <= RENK_HAZIR_N; k++) sec[k] = (k == renkSecim) ? 1 : 0;
  yazBlokD(VP_RENK_KART0, sec, RENK_HAZIR_N + 1);
  uint16_t oz[3] = { ozelRenk[0], ozelRenk[1], ozelRenk[2] };    // OZEL kartindaki ornekler
  yazBlokD(VP_OZEL_ORNEK_YAY, oz, 3);
}

static void ozelYaz() {
  static const uint16_t SP_HALKA[3] = { SP_OZEL_HALKA0_P6, SP_OZEL_HALKA1_P6, SP_OZEL_HALKA2_P6 };
  for (uint8_t k = 0; k < 3; k++) {
    yazD(SP_HALKA[k] + 1, OZEL_NOKTA_X0 + ozelRenk[k] * OZEL_NOKTA_DX - 24);   // halkayi secili noktaya kaydir
    yazD(VP_OZEL_HALKA0 + k, ozelRenk[k]);
    yazD(VP_OZEL_AD0 + k, ozelRenk[k]);
  }
  uint16_t on[3] = { ozelRenk[0], ozelRenk[1], ozelRenk[2] };    // onizleme: gosterge, cubuk, sekme
  yazBlokD(VP_OZEL_ON_YAY, on, 3);
}

static void ekranYaz() {
  yazD(VP_AYAR_PARLAKLIK, blSeviye + 1);
  yazD(VP_AYAR_PARLAKLIK_YUZDE, (blSeviye + 1) * 10);
  yazD(VP_AYAR_BIRIM, birimUS ? 1 : 0);
  yazD(VP_AYAR_GECE, geceMod);
  yazD(VP_AYAR_GECE_PARLAKLIK, geceSeviye + 1);
  yazD(VP_AYAR_GECE_YUZDE, (geceSeviye + 1) * 10);
}

// Ayarlarken o seviyeyi goster (gece isigini gunduz de gorebilmek icin); birakinca etkin seviyeye doner
static void isikOnizle(uint8_t s) {
  uint16_t pct = (s + 1) * 10;
  uint16_t v = (pct << 8) | pct;
  dwYaz(0x0082, &v, 1);
}

static void gostergeYaz() {
  char buf[8];
  uint16_t red = kirmiziBolge();
  yazD(VP_AYAR_RPM_MAX, rpmMaxIdx);
  yazD(VP_AYAR_KIRMIZI, red);
  snprintf(buf, sizeof buf, "%u", red);
  ortalaMetin(SP_AYAR_KIRMIZI_P8, DIG_SPD_WHITE, buf, 504);
  yazD(VP_AYAR_ISIK, red > SHIFT_WINDOW_RPM ? red - SHIFT_WINDOW_RPM : 0);
  yazD(VP_AYAR_DEMO, core8Found ? 2 : demoMode ? 1 : 0);   // ECU bagliyken demo acilmaz
}

static void alarmListeYaz() {
  static const uint16_t SP_UST[AL_COUNT] = { SP_LISTE_UST0_P9, SP_LISTE_UST1_P9, SP_LISTE_UST2_P9, SP_LISTE_UST3_P9,
                                             SP_LISTE_UST4_P9, SP_LISTE_UST5_P9, SP_LISTE_UST6_P9 };
  static const uint16_t SP_ALT[AL_COUNT] = { SP_LISTE_ALT0_P9, SP_LISTE_ALT1_P9, SP_LISTE_ALT2_P9, SP_LISTE_ALT3_P9,
                                             SP_LISTE_ALT4_P9, SP_LISTE_ALT5_P9, SP_LISTE_ALT6_P9 };
  for (uint8_t i = 0; i < AL_COUNT; i++) {
    const AlarmCfg &c = alarmCfg[i];
    float adim, enAz, enCok;
    uint8_t ond;
    alarmAdim(i, adim, enAz, enCok, ond);
    uint8_t tam = ond == 0 ? 4 : ond == 1 ? 2 : 1;
    haneler(SP_UST[i], tam, ond);
    haneler(SP_ALT[i], tam, ond);
    yazD(VP_LISTE_ANAHTAR0 + i, c.on ? 1 : 0);
    yazD(VP_LISTE_UST0 + i,      isnan(c.high) ? 0 : sinirGoster(i, c.high, ond));
    yazD(VP_LISTE_UST_TIRE0 + i, isnan(c.high) ? 1 : 0);
    yazD(VP_LISTE_ALT0 + i,      isnan(c.low) ? 0 : sinirGoster(i, c.low, ond));
    yazD(VP_LISTE_ALT_TIRE0 + i, isnan(c.low) ? 1 : 0);
  }
  uint16_t b = birimUS ? 1 : 0;    // birimi degisen satirlar: CLT, IAT, MAP, HIZ
  yazD(VP_LISTE_BIRIM1, b); yazD(VP_LISTE_BIRIM2, b); yazD(VP_LISTE_BIRIM3, b); yazD(VP_LISTE_BIRIM6, b);
  yazD(VP_SES_ANAHTAR, sesAcik ? 1 : 0);
}

static void duzenleYaz() {
  uint8_t i = editIdx;
  const AlarmDef &d = ALARMS[i];
  const AlarmCfg &c = alarmCfg[i];
  float adim, enAz, enCok;
  uint8_t dec;
  alarmAdim(i, adim, enAz, enCok, dec);
  uint8_t tam = dec == 0 ? 4 : dec == 1 ? 3 : 1;
  char buf[12];

  yazD(VP_DUZ_AD, i);
  yazD(VP_DUZ_BIRIM, i + (birimUS ? AL_COUNT : 0));     // birim ikonlari: once metrik, sonra US
  yazD(VP_DUZ_ANAHTAR, c.on ? 1 : 0);

  // Su anki deger; rengi alarmin seviyesi
  float v;
  if (alarmLive(i, v)) {
    uint8_t lv = alarmRun[i].level;
    rakamTakimi(SP_DUZ_CANLI_P10, lv == BOX_ALARM ? DIG_CARD_DANGER : lv == BOX_WARN ? DIG_CARD_WARN : DIG_CARD_WHITE);
    haneler(SP_DUZ_CANLI_P10, tam, dec);
    yazD(VP_DUZ_CANLI, sinirGoster(i, v, dec));
    yazD(VP_DUZ_CANLI_TIRE, 0);
  } else {
    yazD(VP_DUZ_CANLI, 0);
    yazD(VP_DUZ_CANLI_TIRE, 1);
  }

  // Alt / ust sinir: deger ortada, KAPALI kapagi; altinda sarinin basladigi deger (DEVIR ustunde vites isigi)
  for (uint8_t k = 0; k < 2; k++) {
    bool     high = (k == 1);
    float    s    = high ? c.high : c.low;
    uint16_t vp   = high ? VP_DUZ_DEGER1 : VP_DUZ_DEGER0;      // +1 KAPALI, +2 ipucu, +3 ipucu etiketi
    uint16_t sp   = high ? SP_DUZ_DEGER1_P10 : SP_DUZ_DEGER0_P10;
    uint16_t spI  = high ? SP_DUZ_IPUCU1_P10 : SP_DUZ_IPUCU0_P10;
    if (isnan(s)) {
      yazD(vp, 0); yazD(vp + 1, 1); yazD(vp + 2, 0); yazD(vp + 3, 0);
      continue;
    }
    haneler(sp, tam, dec);
    uint16_t g = sinirGoster(i, s, dec);
    yazD(vp, g);
    ondalikMetin(buf, sizeof buf, (int16_t)g, dec);
    ortalaMetin(sp, DIG_CARD_WHITE, buf, 552);
    yazD(vp + 1, 0);

    float h;
    uint8_t etiket;
    if (i == AL_RPM && high) { h = s - SHIFT_WINDOW_RPM; etiket = 2; }    // IŞIK
    else                     { h = high ? s - d.warn : s + d.warn; etiket = 1; }   // SARI
    haneler(spI, tam, dec);
    yazD(vp + 2, sinirGoster(i, max(0.0f, h), dec));
    yazD(vp + 3, etiket);
  }
}

static void gpsYaz() {
  GpsInfo g;
  gpsGetInfo(g);

  yazD(VP_GPS_MODUL, g.alive ? 1 : 0);
  uint8_t fx;
  if      (!g.alive)        fx = 0;   // --
  else if (g.fixType == 3)  fx = g.fix ? 3 : 4;
  else if (g.fixType == 4)  fx = 5;   // 3D + DR
  else if (g.fixType == 2)  fx = 2;
  else if (g.fixType == 5)  fx = 6;   // sadece saat
  else                      fx = 1;   // yok
  yazD(VP_GPS_COZUM, fx);

  // Cozumde kullanilan uydu: 8+ iyi, 5-7 orta, daha azi zayif
  yazD(VP_GPS_UYDU, g.alive ? g.numSV : 0);
  yazD(VP_GPS_KALITE, !g.alive ? 0 : g.numSV >= 8 ? 1 : g.numSV >= 5 ? 2 : 3);

  yazD(VP_GPS_BIRIM_M,   birimUS ? 1 : 0);      // m / ft
  yazD(VP_GPS_BIRIM_HIZ, birimUS ? 1 : 0);      // km/h / mph
  yazD(VP_GPS_DOGRULUK,      g.fix ? (uint16_t)constrain(lroundf(g.hAccM * (birimUS ? 3.28084f : 1.0f) * 10), 0L, 999L) : 0);
  yazD(VP_GPS_DOGRULUK_TIRE, g.fix ? 0 : 1);
  bool hizOk = g.fix && !isnan(g.speedKmh);
  yazD(VP_GPS_HIZ,      hizOk ? (uint16_t)lroundf(hizGoster(g.speedKmh)) : 0);
  yazD(VP_GPS_HIZ_TIRE, hizOk ? 0 : 1);
  yaz32D(VP_GPS_ENLEM,  g.fix ? (uint32_t)llround(fabs(g.lat) * 1e6) : 0);
  yazD(VP_GPS_ENLEM_TIRE, g.fix ? 0 : 1);
  yaz32D(VP_GPS_BOYLAM, g.fix ? (uint32_t)llround(fabs(g.lon) * 1e6) : 0);
  yazD(VP_GPS_BOYLAM_TIRE, g.fix ? 0 : 1);

  if (g.timeValid) {
    uint16_t w[6] = { (uint16_t)(g.hour / 10), (uint16_t)(g.hour % 10), (uint16_t)(g.minute / 10),
                      (uint16_t)(g.minute % 10), (uint16_t)(g.second / 10), (uint16_t)(g.second % 10) };
    yazBlokD(VP_GPS_SAAT0, w, 6);
    yazD(VP_GPS_SAAT_TIRE, 0);
  } else {
    yazD(VP_GPS_SAAT_TIRE, 1);
  }

  // Son NAV-PVT ne zaman geldi (0.1 sn)
  bool yasOk = g.ageMs != UINT32_MAX;
  yazD(VP_GPS_YAS,      yasOk ? (uint16_t)min<uint32_t>(g.ageMs / 100, 9999) : 0);
  yazD(VP_GPS_YAS_TIRE, yasOk ? 0 : 1);
}

// loop'tan: basili +/- tekrari ve 20 Hz deger yazimi (degismeyen deger gitmez)
static void stepButton(int8_t b);

void settingsUpdate(unsigned long now) {
  if (holdBtn >= 0 && touchHeld && now >= holdNextMs) {
    stepButton(holdBtn);
    holdNextMs = now + 90;
  }
  if (setPage == SAYFA_BAKIM) bakimBasiliDenetle(now, setBasX, setBasY, setBasMs);
  if (now - setLastMs < 50) return;
  setLastMs = now;
  switch (setPage) {
    case SAYFA_GORUNUM:  gorunumYaz();    break;
    case SAYFA_OZEL:     ozelYaz();       break;
    case SAYFA_EKRAN:    ekranYaz();      break;
    case SAYFA_GOSTERGE: gostergeYaz();   break;
    case SAYFA_ALARMLAR: alarmListeYaz(); break;
    case SAYFA_DUZENLE:  duzenleYaz();    break;
    case SAYFA_GPS:      gpsYaz();        break;
    case SAYFA_BAGLANTI: baglantiYaz();   break;
    case SAYFA_KAYIT:    kayitYaz();      break;
    case SAYFA_DOLUM:    dolumYaz(now);   break;
    case SAYFA_BAKIM:    bakimYaz();      break;
    case SAYFA_SAYI:     sayiYaz();       break;
    case SAYFA_BAKIM_UYARI: uyariYaz(now); break;
  }
}


// ---------------- DOKUNMA (handleTouch'tan) ----------------

// Tus takimi 3 x 4 (YAKIT ALIMI ve SAYI GIRISI ayni yerde): 0..8 = 1..9, 9 nokta / C, 10 sifir, 11 sil; disinda -1
int8_t tusTakimiAt(int16_t x, int16_t y) {
  int16_t cx = x - DOLUM_TUS_X0, cy = y - DOLUM_TUS_Y0;
  const int16_t adx = DOLUM_TUS_W + DOLUM_TUS_ARA, ady = DOLUM_TUS_H + DOLUM_TUS_ARA;
  if (cx < 0 || cy < 0 || cx / adx >= 3 || cy / ady >= 4 || cx % adx >= DOLUM_TUS_W || cy % ady >= DOLUM_TUS_H) return -1;
  return (int8_t)((cy / ady) * 3 + cx / adx);
}

// +/- dugmeleri (arka planda cizili; koordinatlar arayuz.swift ile ayni)
static int8_t stepButtonAt(int16_t x, int16_t y) {
  if (setPage == SAYFA_DUZENLE) {
    for (uint8_t k = 0; k < 2; k++) {
      int16_t y0 = k ? 328 : 244;
      if (y >= y0 && y < y0 + 72) {
        if (x >= 410 && x < 494) return k * 2;
        if (x >= 610 && x < 694) return k * 2 + 1;
      }
    }
  }
  else if (setPage == SAYFA_GOSTERGE) {
    if (y >= 216 && y < 296) {
      if (x >= 220 && x < 308) return 4;
      if (x >= 700 && x < 788) return 5;
    }
  }
  else if (setPage == SAYFA_BAKIM) {
    int16_t i = (y - BAKIM_SATIR_Y0) / BAKIM_SATIR_ADIM;     // 2 sonraki bakim ayi, 3 km araligi, 4 ay araligi
    if (y >= BAKIM_SATIR_Y0 && i >= 2 && i <= 4 && (y - BAKIM_SATIR_Y0) % BAKIM_SATIR_ADIM < BAKIM_SATIR_H) {
      if (x >= BAKIM_EKSI_X0 && x < BAKIM_EKSI_X0 + BAKIM_PM_W) return 12 + (i - 2) * 2;
      if (x >= BAKIM_ARTI_X0 && x < BAKIM_ARTI_X0 + BAKIM_PM_W) return 13 + (i - 2) * 2;
    }
  }
  else if (setPage == SAYFA_DOLUM) {
    if (y >= DOLUM_DEPO_Y0 && y < DOLUM_DEPO_Y1) {
      if (x >= DOLUM_EKSI_X0 && x < DOLUM_EKSI_X0 + DOLUM_PM_W) return 10;
      if (x >= DOLUM_ARTI_X0 && x < DOLUM_ARTI_X0 + DOLUM_PM_W) return 11;
    }
  }
  else if (setPage == SAYFA_EKRAN) {
    if (y >= 92 && y < 156) {
      if (x >= 220 && x < 292) return 6;
      if (x >= 716 && x < 788) return 7;
    }
    if (y >= EKRAN_GBL_Y0 - 8 && y < EKRAN_GBL_Y0 + 56) {
      if (x >= 220 && x < 292) return 8;
      if (x >= 716 && x < 788) return 9;
    }
  }
  return -1;
}

static void stepButton(int8_t b) {
  if (b <= 3)      editorStep(b);
  else if (b <= 5) kirmiziAdim(b == 5 ? 1 : -1);
  else if (b <= 7) { blSeviye = b == 7 ? min<uint8_t>(blSeviye + 1, 9) : (blSeviye > 0 ? blSeviye - 1 : 0); isikOnizle(blSeviye); }
  else if (b <= 9) { geceSeviye = b == 9 ? min<uint8_t>(geceSeviye + 1, 9) : (geceSeviye > 0 ? geceSeviye - 1 : 0); isikOnizle(geceSeviye); }
  else if (b <= 11) depoAdim(b == 11 ? 1 : -1);
  else             bakimAdim(b);
  setLastMs = 0;                       // degeri hemen yaz
}

// Parlaklik cubuguna dokunma / surukleme: dokunulan kademe
static void parlaklikX(int16_t x) {
  blSeviye = (uint8_t)constrain((x - 300) * 10 / 408, 0, 9);
  isikOnizle(blSeviye);
  setLastMs = 0;
}
static void geceParlaklikX(int16_t x) {
  geceSeviye = (uint8_t)constrain((x - 300) * 10 / 408, 0, 9);
  isikOnizle(geceSeviye);
  setLastMs = 0;
}

void settingsTouchDown(int16_t x, int16_t y, unsigned long now) {
  setBasMs = now; setBasX = x; setBasY = y;
  int8_t b = stepButtonAt(x, y);
  if (b >= 0) {
    holdBtn = b;
    stepButton(b);
    holdNextMs = now + 450;
    return;
  }
  if (setPage == SAYFA_EKRAN && y >= 98 && y < 152 && x >= 296 && x < 712) parlaklikX(x);
  if (setPage == SAYFA_EKRAN && y >= EKRAN_GBL_Y0 - 2 && y < EKRAN_GBL_Y0 + 50 && x >= 296 && x < 712) geceParlaklikX(x);
}

void settingsTouchMove(int16_t x, int16_t y, unsigned long now) {
  if (setPage == SAYFA_EKRAN && holdBtn < 0 && y >= 84 && y < 168 && x >= 296 && x < 712) parlaklikX(x);
  if (setPage == SAYFA_EKRAN && holdBtn < 0 && y >= EKRAN_GBL_Y0 - 14 && y < EKRAN_GBL_Y0 + 62 && x >= 296 && x < 712) geceParlaklikX(x);
}

void settingsTouchUp(int16_t x, int16_t y, unsigned long now) {
  bool wasHold = holdBtn >= 0;
  holdBtn = -1;
  if (setPage == SAYFA_EKRAN) {
    uiPrefs.putUChar("bl10", blSeviye);
    uiPrefs.putUChar("gece_bl", geceSeviye);
    backlightApply();                  // onizlemeden etkin seviyeye don
  }
  if (setPage == SAYFA_DOLUM && wasHold) uiPrefs.putUChar("depo_l", depoL);
  if (setPage == SAYFA_BAKIM && wasHold) bakimKaydet();
  if (wasHold) return;

  // Bakim uyarisi (acilista): nereye dokunulursa kapanir
  if (setPage == SAYFA_BAKIM_UYARI) { settingsClose(); return; }

  // Geri: duzenlemeden listeye, ozel renkten gorunume, yoksa ayarlardan cikis
  if (y < 56 && x < 240) {
    if (setPage == SAYFA_DUZENLE)   settingsGo(SAYFA_ALARMLAR);
    else if (setPage == SAYFA_OZEL) settingsGo(SAYFA_GORUNUM);
    else if (setPage == SAYFA_SAYI) settingsGo(SAYFA_BAKIM);
    else                            settingsClose();
    return;
  }

  // YAKIT ALIMI'nda yan menu yok: alanlar, tus takimi, dugmeler
  if (setPage == SAYFA_DOLUM) {
    dolumDokun(x, y, now - setBasMs);
    setLastMs = 0;
    return;
  }
  if (setPage == SAYFA_SAYI) {
    sayiDokun(x, y);
    setLastMs = 0;
    return;
  }

  // Soldaki bolumler
  if (x < 212 && y >= AYAR_SB_Y0) {
    int k = (y - AYAR_SB_Y0) / AYAR_SB_ADIM;
    static const uint8_t hedef[AYAR_SB_N] = { SAYFA_GORUNUM, SAYFA_EKRAN, SAYFA_GOSTERGE, SAYFA_ALARMLAR, SAYFA_GPS, SAYFA_BAGLANTI,
                                              SAYFA_KAYIT, SAYFA_BAKIM };
    if (k >= 0 && k < AYAR_SB_N) settingsGo(hedef[k]);
    return;
  }

  switch (setPage) {
    case SAYFA_GORUNUM: {
      // Renk kartlari 3x3: 8 hazir + OZEL (OZEL sayfasini da acar)
      int cx = x - RENK_KART_X0, cy = y - RENK_KART_Y0;
      if (cx < 0 || cy < 0) break;
      int col = cx / RENK_KART_DX, row = cy / RENK_KART_DY;
      if (col > 2 || row > 2 || cx % RENK_KART_DX >= 184 || cy % RENK_KART_DY >= 64) break;
      int k = row * 3 + col;
      if (k < RENK_HAZIR_N) renkSec((uint8_t)k);
      else { renkSec(RENK_HAZIR_N); settingsGo(SAYFA_OZEL); }
      break;
    }

    case SAYFA_OZEL: {
      static const int16_t satirY[3] = { OZEL_SATIR0_Y, OZEL_SATIR1_Y, OZEL_SATIR2_Y };
      for (uint8_t k = 0; k < 3; k++) {
        if (abs(y - satirY[k]) <= 26) {
          int c = (x - OZEL_NOKTA_X0 + OZEL_NOKTA_DX / 2) / OZEL_NOKTA_DX;
          if (x >= OZEL_NOKTA_X0 - OZEL_NOKTA_DX / 2 && c >= 0 && c < PALET_N) ozelSec(k, (uint8_t)c);
          break;
        }
      }
      break;
    }

    case SAYFA_GOSTERGE:
      if (y >= 92 && y < 164 && x >= 228 && x < 786) rpmMaxSec((uint8_t)((x - 228) / 186));
      else if (y >= DEMO_SATIR_Y0 && y < DEMO_SATIR_Y0 + DEMO_SATIR_H && x >= 228) toggleDemo();   // ECU varken bir sey yapmaz
      break;

    case SAYFA_BAKIM:
      bakimDokun(x, y);
      break;

    case SAYFA_EKRAN:
      if (y >= EKRAN_BIRIM_Y0 && y < EKRAN_BIRIM_Y0 + 64 && x >= EKRAN_BIRIM_X0 && x < EKRAN_BIRIM_X0 + 2 * EKRAN_BIRIM_DX)
        birimSec((uint8_t)((x - EKRAN_BIRIM_X0) / EKRAN_BIRIM_DX));
      else if (y >= EKRAN_GECE_Y0 && y < EKRAN_GECE_Y0 + EKRAN_GECE_H && x >= EKRAN_BIRIM_X0 && x < EKRAN_BIRIM_X0 + 2 * EKRAN_BIRIM_DX) {
        uint8_t k = (x - EKRAN_BIRIM_X0) / EKRAN_BIRIM_DX;
        if (k != geceMod) {
          geceMod = k;
          uiPrefs.putUChar("gece", k);
          if (k == 0 && geceAktif) { geceAktif = false; backlightApply(); }
          geceGuncelle(0);             // OTOMATIK: hemen hesapla
          Serial.printf("[ayar] gece modu %s\n", k ? "OTOMATIK" : "KAPALI");
        }
      }
      break;

    case SAYFA_KAYIT:
      if (x >= 696 && y >= KAYIT_ANAHTAR_Y && y < KAYIT_ANAHTAR_Y + 44) kayitAcKapa();
      break;

    case SAYFA_BAGLANTI:
      if (x >= 696 && y >= BAG_GUNC_Y && y < BAG_GUNC_Y + BAG_SATIR_H) guncellemeModu(!guncAcikMi());
      else if (x >= 696 && y >= BAG_HAVA_Y && y < BAG_HAVA_Y + BAG_SATIR_H) havaAcKapa();
      break;

    case SAYFA_ALARMLAR: {
      if (y >= SES_SATIR_Y && y < SES_SATIR_Y + 44) {          // SESLI UYARI: DENE / ac-kapa
        if (x >= 588 && x < 684) bipDene();
        else if (x >= 696) { sesAcik = !sesAcik; uiPrefs.putUChar("ses", sesAcik ? 1 : 0); }
        break;
      }
      if (y < ALARM_SATIR_Y0 || x < 228) break;
      int r = (y - ALARM_SATIR_Y0) / ALARM_SATIR_ADIM;
      if (r >= AL_COUNT || (y - ALARM_SATIR_Y0) % ALARM_SATIR_ADIM >= 46) break;
      if (x >= 696) { alarmCfg[r].on = !alarmCfg[r].on; alarmCfgDirty = true; }
      else          { editIdx = (uint8_t)r; settingsGo(SAYFA_DUZENLE); }
      break;
    }

    case SAYFA_DUZENLE:
      if (y >= 180 && y < 232 && x >= 228) {
        alarmCfg[editIdx].on = !alarmCfg[editIdx].on;
        alarmCfgDirty = true;
      }
      else if (y >= 408 && y < 460 && x >= 224 && x < 400) {
        alarmDefaults(editIdx);
        alarmCfgDirty = true;
      }
      break;
  }
  setLastMs = 0;
}
