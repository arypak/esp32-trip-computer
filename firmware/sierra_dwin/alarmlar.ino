// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  ALARMLAR VE VITES ISIGI (DWIN surumu)
//
//  Alarm mantigi TFT surumunun ayarlar.ino'sundan aynen alindi: ayni ALARMS
//  tablosu, ayni NVS kaydi ("sierraui" / "alarms", ALARM_STORE_VER), ayni
//  gecikme ve yanip sonme. Kontak acilinca TFT'de kaydedilmis sinirlar gecerli.
//
//  Ayar ekrani ayarlar.ino'da (DWIN sayfa 5..9): sinirlar oradan degisir, kapaninca
//  kaydedilir. DEVIR ust siniri devir gostergesinin kirmizi bolgesi de.
//
//  Kanal numaralari (AL_*) ve kutu gorunumleri (BOX_*) ana dosyada: ana dosya
//  once birlestirilir, buradaki degiskenlere degil fonksiyonlara erisir.
// ════════════════════════════════════════════════════════════════

#define SHIFT_WINDOW_RPM  2000   // vites isigi: ust sinirin son 2000 rpm'i
#define SHIFT_DOTS          10   // nokta basina 200 rpm
#define SHIFT_HYST_RPM     150   // seritten cikis payi: sinirda ust bar gidip gelmesin

struct AlarmDef {
  const char *name;
  const char *unit;
  float       minV, maxV, step;
  uint8_t     decimals;
  float       defLow, defHigh;   // NAN = sinir kapali
  bool        defOn;
  float       warn;              // sinira bu kadar kala sari
  uint16_t    debounceMs;        // deger bu kadar surerse sari / kirmizi
  int8_t      page;              // degerin kutusu hangi sayfada; -1 ust bar
};

static const AlarmDef ALARMS[AL_COUNT] = {
  // ad                    birim    min    max    adim  ond  alt    ust    acik   sari   gecikme sayfa
  { "DEVIR / VITES ISIGI", "rpm",   500,  9000,  100,   0, NAN,   6500,  true,   100,   1000,  0 },
  { "SU SICAKLIGI (CLT)",  "C",      40,   130,    1,   0, NAN,    105,  true,     5,   2000,  0 },
  { "EMME HAVASI (IAT)",   "C",       0,   100,    1,   0, NAN,     60,  true,    10,   2000,  0 },
  { "MAP (TURBO)",         "kPa",    50,   300,    5,   0, NAN,    220,  false,   20,    300,  0 },
  { "INJ DUTY (DOLULUK)",  "%",      50,   100,    1,   0, NAN,     85,  true,     5,   1000,  1 },
  { "AKU (SARJ)",          "V",   10.0f, 16.0f, 0.1f,   1, 12.8f, 15.0f, true,  0.2f,   5000, -1 },
  { "HIZ (GPS)",           "km/h",   30,   250,    5,   0, NAN,    120,  false,   10,   2000,  0 },
};

struct AlarmCfg { uint8_t on; float low; float high; };
struct AlarmRun { uint8_t level; uint8_t pending; bool acked; unsigned long pendingSince; float value; };

static AlarmCfg alarmCfg[AL_COUNT];
static AlarmRun alarmRun[AL_COUNT];
static bool     alarmCfgDirty = false;

// AlarmCfg ya da liste degisirse surumu artir. Surum 1: 8 alarm, 5.
// sirada LAMBDA (bu ECU'ya sonda baglanamiyor, cikti). Surum 2: 7 alarm.
static const uint8_t ALARM_STORE_VER = 2;
static const uint8_t ALARM_V1_COUNT  = 8;
static const uint8_t ALARM_V1_LAMBDA = 4;


// ---------------- AYAR KAYDI ----------------

static void alarmDefaults(uint8_t i) {
  alarmCfg[i].on   = ALARMS[i].defOn;
  alarmCfg[i].low  = ALARMS[i].defLow;
  alarmCfg[i].high = ALARMS[i].defHigh;
}


// uiPrefs backlightBegin()'de acildi; setup bu sirayla cagirir
void alarmsBegin() {

  // Eski (surum 1) kayit en buyugu
  uint8_t buf[1 + ALARM_V1_COUNT * sizeof(AlarmCfg)];
  size_t  len = uiPrefs.isKey("alarms") ? uiPrefs.getBytes("alarms", buf, sizeof(buf)) : 0;

  const char *src = "varsayilan";

  for (uint8_t i = 0; i < AL_COUNT; i++) alarmDefaults(i);

  if (len == 1 + sizeof(alarmCfg) && buf[0] == ALARM_STORE_VER) {
    memcpy(alarmCfg, buf + 1, sizeof(alarmCfg));
    src = "kayittan";
  }
  else if (len == 1 + ALARM_V1_COUNT * sizeof(AlarmCfg) && buf[0] == 1) {

    // Surum 1: LAMBDA atlanir, digerleri (vites isigi siniri dahil) korunur.
    // memcpy: buf+1 hizali degil, float'a dogrudan erisim ESP32'de coker.
    uint8_t n = 0;
    for (uint8_t j = 0; j < ALARM_V1_COUNT; j++) {
      if (j == ALARM_V1_LAMBDA) continue;
      memcpy(&alarmCfg[n++], buf + 1 + j * sizeof(AlarmCfg), sizeof(AlarmCfg));
    }
    alarmsSave();
    src = "surum 1'den tasindi";
  }

  memset(alarmRun, 0, sizeof(alarmRun));

  Serial.printf("[ayar] alarmlar: %s\n", src);
}


static void alarmsSave() {

  uint8_t buf[1 + sizeof(alarmCfg)];

  buf[0] = ALARM_STORE_VER;
  memcpy(buf + 1, alarmCfg, sizeof(alarmCfg));
  uiPrefs.putBytes("alarms", buf, sizeof(buf));

  alarmCfgDirty = false;
  Serial.println("[ayar] alarmlar kaydedildi");
}


// ---------------- OLCULEN DEGERLER ----------------

static bool ecuDataOk() {
  return demoMode || (core8Found && serialReady && lastGoodFrameMs != 0);
}


// Masada deneme (USB seriden "alarmdene"): 60 sn boyunca SU SICAKLIGI sinirin 5 derece ustunde sayilir.
// Butun zincir calisir: kutu kirmizi yanip soner, ses, uyari LED'i. Ekrandaki deger degismez.
static unsigned long alarmDeneBitis = 0;

void alarmDeneBaslat() {
  alarmDeneBitis = millis() + 60000;
  Serial.println("[alarm] deneme: 60 sn SU SICAKLIGI siniri asmis sayilir");
}


// Alarmin izledigi deger; veri yoksa false
static bool alarmLive(uint8_t i, float &v) {

  if (i == AL_SPEED) {
    v = gpsSpeedKmh();
    return !isnan(v);
  }

  if (!ecuDataOk()) return false;

  switch (i) {
    case AL_RPM:    v = getRPM();          return true;
    case AL_CLT:    v = getCLT();
                    if (alarmDeneBitis && (long)(millis() - alarmDeneBitis) < 0 && !isnan(alarmCfg[AL_CLT].high)) v = alarmCfg[AL_CLT].high + 5;
                    return true;
    case AL_IAT:    v = getIAT();          return true;
    case AL_MAP:    v = getMAP();          return true;
    case AL_DUTY:   v = getInjectorDuty(); return true;
    case AL_BAT:    v = getBattery();      return true;
  }

  return false;
}


// Bazi alarmlara sadece anlamli oldugu kosulda bakilir
static bool alarmCondition(uint8_t i) {

  switch (i) {
    case AL_BAT:    return getRPM() > 400;                        // sarj: motor calisirken
  }

  return true;
}








// ---------------- ALARM DEGERLENDIRME ----------------

// Anlik seviye: sinir disi kirmizi, sinira warn kala sari
static uint8_t alarmWant(uint8_t i, float v) {

  const AlarmCfg &c = alarmCfg[i];
  float w = ALARMS[i].warn;

  bool lo = !isnan(c.low);
  bool hi = !isnan(c.high) && i != AL_RPM;     // DEVIR ust = vites isigi, ayri

  if ((lo && v < c.low)      || (hi && v > c.high))      return BOX_ALARM;
  if ((lo && v <= c.low + w) || (hi && v >= c.high - w)) return BOX_WARN;

  return BOX_NORMAL;
}


void alarmsUpdate(unsigned long now) {

  static unsigned long lastMs = 0;

  if (now - lastMs < 100) return;
  lastMs = now;

  for (uint8_t i = 0; i < AL_COUNT; i++) {

    AlarmRun &r = alarmRun[i];

    float   v;
    uint8_t want = BOX_NORMAL;

    if (alarmCfg[i].on && alarmLive(i, v) && alarmCondition(i)) {
      r.value = v;
      want    = alarmWant(i, v);
    }

    if (want == r.level) {
      r.pending = want;
      continue;
    }

    if (want != r.pending) {
      r.pending      = want;
      r.pendingSince = now;
    }

    // Kotulesme gecikmeyle (anlik sicrama alarm olmasin), iyilesme 1 sn sonra
    unsigned long need = (want > r.level) ? ALARMS[i].debounceMs : 1000;
    if (now - r.pendingSince < need) continue;

    // Kotulesince susturma kalkar, yeniden yanip soner (ve bip, ses_gece.ino)
    if (want > r.level || want == BOX_NORMAL) r.acked = false;
    if (want > r.level) sesAlarm(want);

    r.level = want;

    Serial.printf("[alarm] %s %s %.2f\n", ALARMS[i].name,
                  want == BOX_ALARM ? "KIRMIZI" : want == BOX_WARN ? "SARI" : "normal", r.value);
  }
}


// Kirmizi 250 ms, sari 500 ms'de bir yanip soner; hepsi ayni saate
// bagli, birlikte yanarlar. Susturulmus alarm renkli kalir.
static uint8_t flashStyle(uint8_t level, bool acked) {

  if (level == BOX_NORMAL || acked) return level;

  unsigned long period = (level == BOX_ALARM) ? 250 : 500;
  return ((millis() / period) % 2 == 0) ? level : BOX_NORMAL;
}


// Degerin kutusu bu an nasil gorunsun (sayfa fonksiyonlari sorar)
uint8_t alarmBoxStyle(uint8_t i) {
  return flashStyle(alarmRun[i].level, alarmRun[i].acked);
}


// Alt sekme: o sayfadaki en kotu alarm; hepsi susturulduysa yanip sonmez
uint8_t alarmPageStyle(uint8_t p) {

  uint8_t lvl   = BOX_NORMAL;
  bool    acked = true;

  for (uint8_t i = 0; i < AL_COUNT; i++) {

    const AlarmRun &r = alarmRun[i];

    if (ALARMS[i].page != p || r.level == BOX_NORMAL) continue;

    if (r.level > lvl) {
      lvl   = r.level;
      acked = r.acked;
    }
    else if (r.level == lvl) {
      acked = acked && r.acked;
    }
  }

  return flashStyle(lvl, acked);
}


// Susturulmamis kirmizi alarm var mi (ses tekrari icin)
bool alarmKirmiziSuruyor() {
  for (uint8_t i = 0; i < AL_COUNT; i++) if (alarmRun[i].level == BOX_ALARM && !alarmRun[i].acked) return true;
  return false;
}


// Kirmizi alarm var mi, susturulmus olsa da (uyari LED'i sabit yanar, ses_gece.ino)
bool alarmKirmiziVar() {
  for (uint8_t i = 0; i < AL_COUNT; i++) if (alarmRun[i].level == BOX_ALARM) return true;
  return false;
}


// Ust bara kisa dokunus: yanip sonen alarmlari sustur. Yoksa false.
bool alarmAcknowledge() {

  bool any = false;

  for (uint8_t i = 0; i < AL_COUNT; i++) {
    if (alarmRun[i].level != BOX_NORMAL && !alarmRun[i].acked) {
      alarmRun[i].acked = true;
      any = true;
    }
  }

  if (any) Serial.println("[alarm] susturuldu");
  return any;
}

// ---------------- VITES ISIGI ----------------
//
// DEVIR UST siniri. Son 2000 rpm'de ust bar 10 noktali seride doner; her
// 200 rpm'de bir nokta (4 yesil, 3 sari, 3 kirmizi). Sinirda hepsi kirmizi,
// 100 ms'de yanip soner. Donus degeri ekrandaki vites isigi ikonunun degeri:
// 0 = serit yok (normal ust bar), 1 = hepsi sonuk, 2..11 = 1..10 nokta, 12 = hepsi kirmizi.

static bool shiftOn = false;

uint8_t shiftLightFrame(unsigned long now) {

  const AlarmCfg &c = alarmCfg[AL_RPM];

  float rpm   = 0;
  float start = c.high - SHIFT_WINDOW_RPM;
  bool  have  = c.on && !isnan(c.high) && alarmLive(AL_RPM, rpm);

  // Seride giris pencerenin basinda, cikis biraz altinda
  shiftOn = have && rpm >= (shiftOn ? start - SHIFT_HYST_RPM : start);

  if (!shiftOn) return 0;

  if (rpm >= c.high) return ((now / 100) % 2 == 0) ? 12 : 1;

  int lit = (int)floorf((rpm - start) / (SHIFT_WINDOW_RPM / SHIFT_DOTS)) + 1;

  return 1 + constrain(lit, 0, SHIFT_DOTS);
}
