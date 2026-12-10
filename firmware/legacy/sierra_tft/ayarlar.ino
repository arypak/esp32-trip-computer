// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  AYARLAR, ALARMLAR VE VITES ISIGI
//
//  Acmak: ust bara uzun bas (her ekranda). Ust bara kisa dokunus
//  parlaklik; alarm yanip sonerken kisa dokunus susturur (kutu renkli
//  kalir ama yanip sonmez; deger kotulesirse yeniden yanip soner).
//
//  Ayar ekrani: alt sekmeler ALARM 1-4 / ALARM 5-7 / GPS. Alarm
//  satirinda sagdaki ACIK/KAPALI'ya dokun = ac/kapa; satirin geri
//  kalanina dokun = duzenle. Duzenlemede ALT ve UST sinir: - / +
//  basili tutunca hizlanir; en alttan bir asagi "--" = o sinir kapali.
//  Ayarlar NVS'de ("sierraui" / "alarms"); TAMAM ve CIKIS'ta yazilir.
//
//  Vites isigi: DEVIR UST siniri. Son 2000 rpm'de ust bar 10 noktali
//  seride doner, her 200 rpm'de bir nokta yanar (yesil, sari,
//  kirmizi); sinirda hepsi kirmizi yanip soner.
//
//  Alarmlar kendi kutusunda yanip soner: sinira ALARMS[].warn kala
//  sari, sinir asilinca kirmizi. Kutu o an ekranda degilse kutunun
//  sayfasinin alt sekmesi yanip soner; aku kutusu ust barda.
//
//  Kanal numaralari (AL_*) ve kutu gorunumleri (BOX_*) ana dosyada
//  tanimli: ana dosya once birlestirilir. Ana dosya buradaki
//  degiskenlere degil, sadece fonksiyonlara erisir.
//  Yazi genislikleri FreeSans fontlarindan olculdu; kutulara sigiyor.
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
  { "DEVIR / VITES ISIGI", "rpm",   500,  8000,  100,   0, NAN,   6500,  true,   100,   1000,  0 },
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


// Alarmin izledigi deger; veri yoksa false
static bool alarmLive(uint8_t i, float &v) {

  if (i == AL_SPEED) {
    v = gpsSpeedKmh();
    return !isnan(v);
  }

  if (!ecuDataOk()) return false;

  switch (i) {
    case AL_RPM:    v = getRPM();          return true;
    case AL_CLT:    v = getCLT();          return true;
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


static const char *alarmNote(uint8_t i) {

  switch (i) {
    case AL_RPM:    return "UST = vites isigi";
    case AL_BAT:    return "motor calisirken";
    case AL_SPEED:  return "GPS gerekli";
  }

  return "";
}


// "105 C", "0.92", "13.4 V"; birimsiz degerde sonda bosluk kalmasin
static void fmtValue(char *buf, size_t n, uint8_t i, float v) {
  const char *u = ALARMS[i].unit;
  snprintf(buf, n, "%.*f%s%s", ALARMS[i].decimals, v, u[0] ? " " : "", u);
}


static void fmtLimit(char *buf, size_t n, uint8_t i, float v) {
  if (isnan(v)) snprintf(buf, n, "--");
  else          snprintf(buf, n, "%.*f", ALARMS[i].decimals, v);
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

    // Kotulesince susturma kalkar, yeniden yanip soner
    if (want > r.level || want == BOX_NORMAL) r.acked = false;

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


// ---------------- VITES ISIGI (UST BAR) ----------------

#define DOT_X0     25
#define DOT_PITCH  30
#define DOT_Y      11
#define DOT_R       9

static bool     shiftOn = false;
static uint16_t dotShown[SHIFT_DOTS];


bool shiftLightActive() {
  return shiftOn;
}


// drawDashboard ust bari normal cizdi; serit gerekiyorsa yeniden cizilsin
void shiftLightInvalidate() {
  shiftOn = false;
}


// 4 yesil, 3 sari, 3 kirmizi
static uint16_t dotColor(uint8_t k) {
  return k < 4 ? C_OK : k < 7 ? C_WARN : C_DANGER;
}


void shiftLightUpdate(unsigned long now) {

  const AlarmCfg &c = alarmCfg[AL_RPM];

  float rpm   = 0;
  float start = c.high - SHIFT_WINDOW_RPM;
  bool  have  = c.on && !isnan(c.high) && alarmLive(AL_RPM, rpm);

  // Seride giris pencerenin basinda, cikis biraz altinda
  bool want = have && rpm >= (shiftOn ? start - SHIFT_HYST_RPM : start);

  if (!want) {
    if (shiftOn) {
      shiftOn = false;
      drawTopBar();
      updateTopBar();
    }
    return;
  }

  if (!shiftOn) {
    shiftOn = true;
    tft.fillRect(0, 0, SCR_W, TB_H - 1, C_BG);
    tft.drawFastHLine(0, TB_H - 1, SCR_W, C_ACCENT);
    for (uint8_t k = 0; k < SHIFT_DOTS; k++) dotShown[k] = 0x0001;   // hepsi cizilsin
  }

  // Her 200 rpm'de bir nokta; sinirda hepsi kirmizi, 100 ms'de yanip soner
  bool over  = rpm >= c.high;
  bool flash = (now / 100) % 2 == 0;
  int  lit   = (int)floorf((rpm - start) / (SHIFT_WINDOW_RPM / SHIFT_DOTS)) + 1;

  for (uint8_t k = 0; k < SHIFT_DOTS; k++) {

    uint16_t col = over      ? (flash ? C_DANGER : C_TRACK) :
                   (k < lit) ? dotColor(k) : C_TRACK;

    // Sadece rengi degisen nokta cizilir
    if (col != dotShown[k]) {
      tft.fillSmoothCircle(DOT_X0 + k * DOT_PITCH, DOT_Y, DOT_R, col, C_BG);
      dotShown[k] = col;
    }
  }
}


// ---------------- AYAR EKRANI ----------------

#define SET_BTN_X    234      // ust bar sag dugme: CIKIS / TAMAM
#define SET_BTN_W     80
#define SET_ROW_Y0    28
#define SET_ROW_H     44
#define SET_ROW_GAP    4
#define SET_TXT_X     16
#define SET_PILL_X   226      // ozet en genis 205 px: 16 + 205 + 4 bosluk
#define SET_PILL_W    80

// Duzenleme ekrani
#define ED_NOW_Y      30
#define ED_LIVE_X     70
#define ED_LIVE_W     90
#define ED_ON_Y       58
#define ED_LOW_Y     104
#define ED_HIGH_Y    154
#define ED_ROW_H      42
#define ED_MINUS_X   118
#define ED_VAL_X     172
#define ED_VAL_W      90
#define ED_PLUS_X    266
#define ED_BTN_W      48
#define ED_DEF_Y     208

// GPS sekmesi
#define GPS_ROW_Y0    30
#define GPS_ROW_H     20
#define GPS_VAL_X    156
#define GPS_VAL_W    160

static bool          setOpen    = false;
static uint8_t       setTab     = 0;       // 0 alarm 1-4, 1 alarm 5-8, 2 GPS
static int8_t        editIdx    = -1;      // duzenlenen alarm; -1 liste
static bool          setDirty   = true;
static int8_t        holdBtn    = -1;      // basili +/-: 0 alt-, 1 alt+, 2 ust-, 3 ust+
static unsigned long holdNextMs = 0;
static unsigned long liveMs     = 0;


bool settingsIsOpen() {
  return setOpen;
}


void settingsOpen() {
  setOpen  = true;
  setTab   = 0;
  editIdx  = -1;
  holdBtn  = -1;
  setDirty = true;
  Serial.println("[ayar] acildi");
}


void settingsEnter() {
  holdBtn  = -1;
  setDirty = true;
}


static void settingsClose() {
  if (alarmCfgDirty) alarmsSave();
  setOpen = false;
  holdBtn = -1;
  Serial.println("[ayar] kapandi");
}


static void labelAt(int16_t x, int16_t y, uint8_t datum, const char *txt, const GFXfont *font, uint16_t col) {
  tft.setFreeFont(font);
  tft.setTextDatum(datum);
  tft.setTextColor(col);
  tft.drawString(txt, x, y);
}


static void setButton(int16_t x, int16_t y, int16_t w, int16_t h, const char *txt,
                      const GFXfont *font, uint16_t fg, uint16_t bg) {
  tft.fillRoundRect(x, y, w, h, 6, bg);
  labelAt(x + w / 2, y + h / 2, MC_DATUM, txt, font, fg);
}


// Fontun "-" isareti cok ince: arti/eksi elle cizilir
static void stepButton(int16_t x, int16_t y, bool plus) {

  tft.fillRoundRect(x, y, ED_BTN_W, ED_ROW_H, 6, C_SURFACE);

  int16_t cx = x + ED_BTN_W / 2;
  int16_t cy = y + ED_ROW_H / 2;

  tft.fillRect(cx - 8, cy - 2, 16, 4, C_TEXT);
  if (plus) tft.fillRect(cx - 2, cy - 8, 4, 16, C_TEXT);
}


static void setTopBar(const char *title, const char *btn) {
  tft.fillRect(0, 0, SCR_W, TB_H, C_SURFACE);
  tft.drawFastHLine(0, TB_H - 1, SCR_W, C_ACCENT);
  labelAt(10, TB_H / 2, ML_DATUM, title, FONT_LBLB, C_TEXT);
  setButton(SET_BTN_X, 3, SET_BTN_W, 18, btn, FONT_LBLB, C_TEXT, C_ACCENT2);
}


static void setTabs() {

  static const char *const TABS[3] = { "ALARM 1-4", "ALARM 5-7", "GPS" };

  tft.fillRect(0, BB_Y, SCR_W, BB_H, C_BG);
  tft.drawFastHLine(0, BB_Y, SCR_W, C_DIVIDER);

  int16_t bw = SCR_W / 3;

  for (int i = 0; i < 3; i++) {

    bool active = (i == setTab);

    labelAt(i * bw + bw / 2, BB_Y + BB_H / 2 - 1, MC_DATUM, TABS[i], FONT_LBL, active ? C_TEXT : C_MUTED);

    if (active) {
      tft.drawFastHLine(i * bw + 20, BB_Y + BB_H - 3, bw - 40, C_ACCENT);
      tft.drawFastHLine(i * bw + 20, BB_Y + BB_H - 2, bw - 40, C_ACCENT);
    }
  }
}


static void drawAlarmRow(uint8_t r) {

  uint8_t i  = setTab * 4 + r;
  int16_t y  = SET_ROW_Y0 + r * (SET_ROW_H + SET_ROW_GAP);
  bool    on = alarmCfg[i].on;

  card(8, y, SCR_W - 16, SET_ROW_H);

  labelAt(SET_TXT_X, y + 5, TL_DATUM, ALARMS[i].name, FONT_LBLB, on ? C_TEXT : C_DIM);

  // Sadece kurulu sinirlar: "ALT 12.8  UST 15.0 V", "UST 105 C"
  char lo[12], hi[12], sum[48];
  fmtLimit(lo, sizeof(lo), i, alarmCfg[i].low);
  fmtLimit(hi, sizeof(hi), i, alarmCfg[i].high);

  bool hasLo = !isnan(alarmCfg[i].low);
  bool hasHi = !isnan(alarmCfg[i].high);

  if      (hasLo && hasHi) snprintf(sum, sizeof(sum), "ALT %s  UST %s %s", lo, hi, ALARMS[i].unit);
  else if (hasLo)          snprintf(sum, sizeof(sum), "ALT %s %s", lo, ALARMS[i].unit);
  else if (hasHi)          snprintf(sum, sizeof(sum), "UST %s %s", hi, ALARMS[i].unit);
  else                     snprintf(sum, sizeof(sum), "sinir yok");

  labelAt(SET_TXT_X, y + 24, TL_DATUM, sum, FONT_LBL, on ? C_DIM : C_MUTED);

  setButton(SET_PILL_X, y + 10, SET_PILL_W, 24, on ? "ACIK" : "KAPALI", FONT_LBLB,
            on ? C_BG : C_DIM, on ? C_OK : C_TRACK);
}


// ---------------- GPS SEKMESI ----------------

static void drawGpsLabels() {

  static const char *const LABELS[9] = {
    "MODUL", "FIX", "UYDU", "HATA PAYI", "HIZ", "ENLEM", "BOYLAM", "SAAT (TR)", "SON MESAJ"
  };

  for (uint8_t k = 0; k < 9; k++) {
    labelAt(14, GPS_ROW_Y0 + k * GPS_ROW_H + GPS_ROW_H / 2, ML_DATUM, LABELS[k], FONT_LBL, C_DIM);
  }
}


static void gpsRow(uint8_t k, const char *txt, uint16_t col) {
  drawValue(GPS_VAL_X, GPS_ROW_Y0 + k * GPS_ROW_H, GPS_VAL_W, GPS_ROW_H, VA_LEFT, txt, FONT_LBLB, col, C_BG);
}


static void drawGpsValues() {

  GpsInfo g;
  gpsGetInfo(g);

  char b[32];

  gpsRow(0, g.alive ? "CEVAP VERIYOR" : "SESSIZ", g.alive ? C_OK : C_DANGER);

  const char *fx;
  uint16_t    fc;

  if      (!g.alive)       { fx = "--";          fc = C_MUTED;  }
  else if (g.fixType == 3) { fx = g.fix ? "3D" : "3D (zayif)"; fc = g.fix ? C_OK : C_WARN; }
  else if (g.fixType == 4) { fx = "3D + DR";     fc = C_OK;     }
  else if (g.fixType == 2) { fx = "2D";          fc = C_WARN;   }
  else if (g.fixType == 5) { fx = "SADECE SAAT"; fc = C_WARN;   }
  else                     { fx = "YOK";         fc = C_DANGER; }
  gpsRow(1, fx, fc);

  // Cozumde kullanilan uydu: 8+ iyi, 5-7 orta, daha azi zayif
  const char *q  = g.numSV >= 8 ? "IYI"  : g.numSV >= 5 ? "ORTA" : "ZAYIF";
  uint16_t    qc = g.numSV >= 8 ? C_OK   : g.numSV >= 5 ? C_WARN : C_DANGER;
  if (g.alive) snprintf(b, sizeof(b), "%u  %s", (unsigned)g.numSV, q);
  else         snprintf(b, sizeof(b), "--");
  gpsRow(2, b, g.alive ? qc : C_MUTED);

  if (g.fix) snprintf(b, sizeof(b), "%.1f m", g.hAccM);
  else       snprintf(b, sizeof(b), "--");
  gpsRow(3, b, C_TEXT);

  if (g.fix) snprintf(b, sizeof(b), "%.0f km/h  (+-%.1f)", g.speedKmh, g.sAccKmh);
  else       snprintf(b, sizeof(b), "--");
  gpsRow(4, b, C_TEXT);

  if (g.fix) snprintf(b, sizeof(b), "%.6f", g.lat);
  else       snprintf(b, sizeof(b), "--");
  gpsRow(5, b, C_TEXT);

  if (g.fix) snprintf(b, sizeof(b), "%.6f", g.lon);
  else       snprintf(b, sizeof(b), "--");
  gpsRow(6, b, C_TEXT);

  if (g.timeValid) snprintf(b, sizeof(b), "%02u:%02u:%02u", (unsigned)g.hour, (unsigned)g.minute, (unsigned)g.second);
  else             snprintf(b, sizeof(b), "--");
  gpsRow(7, b, C_TEXT);

  // Son NAV-PVT ne zaman geldi; "ayar" modulun kac kez ayarlandigi
  // (modul sessizken 5 sn'de bir artar)
  unsigned cfg = g.configCount;

  if      (g.ageMs == UINT32_MAX) snprintf(b, sizeof(b), "hic (ayar %u)", cfg);
  else if (g.ageMs < 10000)       snprintf(b, sizeof(b), "%.1f sn (ayar %u)", g.ageMs / 1000.0f, cfg);
  else if (g.ageMs < 60000)       snprintf(b, sizeof(b), "%u sn (ayar %u)", (unsigned)(g.ageMs / 1000), cfg);
  else                            snprintf(b, sizeof(b), "%u dk (ayar %u)", (unsigned)(g.ageMs / 60000), cfg);
  gpsRow(8, b, g.alive ? C_TEXT : C_DANGER);
}


// ---------------- DUZENLEME EKRANI ----------------

static void drawEditorToggle() {
  bool on = alarmCfg[editIdx].on;
  setButton(ED_MINUS_X, ED_ON_Y, SCR_W - 6 - ED_MINUS_X, 36, on ? "ACIK" : "KAPALI", FONT_LBLB,
            on ? C_BG : C_DIM, on ? C_OK : C_TRACK);
}


static void drawEditorValue(bool high) {

  char    b[12];
  uint8_t i = editIdx;

  fmtLimit(b, sizeof(b), i, high ? alarmCfg[i].high : alarmCfg[i].low);

  int16_t y = high ? ED_HIGH_Y : ED_LOW_Y;
  drawValue(ED_VAL_X, y + 6, ED_VAL_W, ED_ROW_H - 12, VA_CENTER, b, FONT_MED, C_TEXT, C_BG);
}


// Sinir etiketinin altinda sarinin basladigi deger; DEVIR ustunde
// vites isiginin ilk noktasi. Sinir kapaliysa sadece birim.
static void drawEditorHint(bool high) {

  uint8_t i = editIdx;
  int16_t y = (high ? ED_HIGH_Y : ED_LOW_Y) + 22;
  float   v = high ? alarmCfg[i].high : alarmCfg[i].low;

  tft.fillRect(10, y, ED_MINUS_X - 14, 18, C_BG);

  if (isnan(v)) {
    lblL(10, y, ALARMS[i].unit, C_MUTED);
    return;
  }

  char n[12], b[24];

  if (i == AL_RPM && high) {
    fmtLimit(n, sizeof(n), i, v - SHIFT_WINDOW_RPM);
    snprintf(b, sizeof(b), "isik: %s", n);
    lblL(10, y, b, C_OK);
  }
  else {
    fmtLimit(n, sizeof(n), i, high ? v - ALARMS[i].warn : v + ALARMS[i].warn);
    snprintf(b, sizeof(b), "sari: %s", n);
    lblL(10, y, b, C_WARN);
  }
}


static void drawEditorLive() {

  char    b[24];
  float   v;
  uint8_t i = editIdx;

  if (alarmLive(i, v)) fmtValue(b, sizeof(b), i, v);
  else                 snprintf(b, sizeof(b), "--");

  uint8_t  lv  = alarmRun[i].level;
  uint16_t col = lv == BOX_ALARM ? C_DANGER : lv == BOX_WARN ? C_WARN : C_ACCENT;

  drawValue(ED_LIVE_X, ED_NOW_Y, ED_LIVE_W, 22, VA_LEFT, b, FONT_LBLB, col, C_BG);
}


static void drawEditor() {

  uint8_t i = editIdx;

  setTopBar(ALARMS[i].name, "TAMAM");

  // Su anki deger; sagda alarmin ne zaman bakildigi
  labelAt(10,        ED_NOW_Y + 11, ML_DATUM, "SU AN",      FONT_LBL, C_DIM);
  labelAt(SCR_W - 8, ED_NOW_Y + 11, MR_DATUM, alarmNote(i), FONT_LBL, C_MUTED);

  labelAt(10, ED_ON_Y + 18, ML_DATUM, "ALARM", FONT_LBL, C_DIM);
  drawEditorToggle();

  for (uint8_t k = 0; k < 2; k++) {

    bool    high = (k == 1);
    int16_t y    = high ? ED_HIGH_Y : ED_LOW_Y;

    lblL(10, y + 4, high ? "UST SINIR" : "ALT SINIR", C_DIM);
    drawEditorHint(high);

    stepButton(ED_MINUS_X, y, false);
    stepButton(ED_PLUS_X,  y, true);

    drawEditorValue(high);
  }

  setButton(10, ED_DEF_Y, 130, 24, "VARSAYILAN", FONT_LBL, C_DIM, C_SURFACE);
}


// Kapali sinir (+/-): varsayilana (yoksa araligin ucuna) acilir.
// En alttan bir asagi: sinir kapali.
static void editorStep(int8_t btn) {

  uint8_t i    = editIdx;
  bool    high = (btn >= 2);
  int     dir  = (btn % 2) ? 1 : -1;

  const AlarmDef &d = ALARMS[i];
  float &v = high ? alarmCfg[i].high : alarmCfg[i].low;

  if (isnan(v)) {
    float dv = high ? d.defHigh : d.defLow;
    v = isnan(dv) ? (high ? d.maxV : d.minV) : dv;
  }
  else {
    v += dir * d.step;

    if (v < d.minV - d.step * 0.5f) {
      v = NAN;
    }
    else {
      if (v > d.maxV) v = d.maxV;
      v = roundf(v / d.step) * d.step;    // float birikimi temizlensin
    }
  }

  alarmCfgDirty = true;
  drawEditorValue(high);
  drawEditorHint(high);
}


static int8_t editorButtonAt(int16_t x, int16_t y) {

  bool lowRow  = y >= ED_LOW_Y  - 4 && y < ED_LOW_Y  + ED_ROW_H + 4;
  bool highRow = y >= ED_HIGH_Y - 4 && y < ED_HIGH_Y + ED_ROW_H + 4;

  if (!lowRow && !highRow) return -1;

  int8_t base = highRow ? 2 : 0;

  if (x >= ED_MINUS_X - 8 && x < ED_MINUS_X + ED_BTN_W + 4) return base;
  if (x >= ED_PLUS_X - 4)                                    return base + 1;

  return -1;
}


// ---------------- DOKUNMA (handleTouch'tan) ----------------

// +/- basilir basilmaz calisir; basili tutunca tekrarlar
void settingsTouchDown(int16_t x, int16_t y, unsigned long now) {

  if (editIdx < 0) return;

  int8_t b = editorButtonAt(x, y);
  if (b < 0) return;

  editorStep(b);
  holdBtn    = b;
  holdNextMs = now + 450;
}


void settingsTouchHold(int16_t x, int16_t y, unsigned long heldMs, unsigned long now) {

  (void)x; (void)y;

  if (holdBtn < 0 || now < holdNextMs) return;

  editorStep(holdBtn);
  holdNextMs = now + (heldMs > 2500 ? 35 : 110);
}


// Diger dugmeler parmak kalkinca
void settingsTouchUp(int16_t x, int16_t y, unsigned long now) {

  (void)now;

  if (holdBtn >= 0) {
    holdBtn = -1;
    return;
  }

  // Ust bar sag dugme: duzenlemede TAMAM, listede CIKIS
  if (y < TB_H + 8 && x >= SET_BTN_X - 8) {

    if (editIdx >= 0) {
      editIdx = -1;
      if (alarmCfgDirty) alarmsSave();
      setDirty = true;
    }
    else {
      settingsClose();
    }
    return;
  }

  if (editIdx >= 0) {

    uint8_t i = editIdx;

    if (y >= ED_ON_Y - 4 && y < ED_ON_Y + 40 && x >= ED_MINUS_X - 6) {
      alarmCfg[i].on = !alarmCfg[i].on;
      alarmCfgDirty  = true;
      drawEditorToggle();
    }
    else if (y >= ED_DEF_Y - 6 && x < 150) {
      alarmDefaults(i);
      alarmCfgDirty = true;
      setDirty      = true;
    }
    return;
  }

  // Alt sekmeler
  if (y >= BB_Y - 6) {

    uint8_t t = x / (SCR_W / 3);
    if (t > 2) t = 2;

    if (t != setTab) {
      setTab   = t;
      setDirty = true;
    }
    return;
  }

  // Alarm satirlari: sagdaki dugme ac/kapa, gerisi duzenle
  if (setTab < 2 && y >= SET_ROW_Y0) {

    uint8_t r = (y - SET_ROW_Y0) / (SET_ROW_H + SET_ROW_GAP);
    if (r > 3) return;

    uint8_t i = setTab * 4 + r;
    if (i >= AL_COUNT) return;

    if (x >= SET_PILL_X - 10) {
      alarmCfg[i].on = !alarmCfg[i].on;
      alarmCfgDirty  = true;
      drawAlarmRow(r);
    }
    else {
      editIdx  = i;
      setDirty = true;
    }
  }
}


// ---------------- CIZIM DONGUSU (loop'tan) ----------------

void settingsUpdate(unsigned long now) {

  if (setDirty) {

    setDirty = false;
    tft.fillScreen(C_BG);

    if (editIdx >= 0) {
      drawEditor();
    }
    else {
      setTopBar("AYARLAR", "CIKIS");
      setTabs();

      if (setTab < 2) {
        for (uint8_t r = 0; r < 4 && setTab * 4 + r < AL_COUNT; r++) drawAlarmRow(r);
      }
      else {
        drawGpsLabels();
      }
    }

    liveMs = 0;
  }

  // Canli degerler yarim saniyede bir
  if (now - liveMs >= 500) {

    liveMs = now;

    if      (editIdx >= 0) drawEditorLive();
    else if (setTab == 2)  drawGpsValues();
  }
}
