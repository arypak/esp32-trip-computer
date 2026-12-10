// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  PERFORMANS SAYFASI (ekran resmi 13 DRAG, 14 TUR)
//
//  Olcumler SparkPerf'te (bilgisayarda test edilir): GPS ornekleri her
//  cozumde DragOlcer, GMetre ve TurOlcer'e gider (sayfa acik olmasa da:
//  fren mesafesi ve G en yuksekleri her zaman tutulur). Sayfada 2 sn
//  kalininca GPS hizli moda gecer (yalniz GPS, 10 Hz), sayfadan cikinca
//  5 dk sonra normale doner: mod degisimi modulu birkac saniye konumsuz
//  birakir, sayfalar arasinda gezerken her seferinde olmasin. "GPS
//  HAZIRLANIYOR" gercek hiz 8 Hz'in altindayken.
//
//  DRAG: 0-100 / 100-200 km/h (US 0-60 / 60-130 mph), 201 / 402 m (1/8,
//  1/4 mil) ve cikis hizi, fren 100-0 (US 60-0) mesafesi. En iyiler NVS
//  "perf_eniyi" (sure; frende mesafe). ROLLOUT: ilk 30 cm sayilmaz.
//  TUR: CIZGI KOY o anki konumda, gidis yonune dik 30 m'lik cizgi (NVS
//  "tur_cizgi"). Tur bitince bip.
//  G-metre: nokta yukari ivme, asagi fren, saga / sola viraj; 1.2 g sinir.
//  Uzun basis: G-metre = en yuksekleri sil, tablo = en iyileri / turlari sil.
// ════════════════════════════════════════════════════════════════

static DragOlcer drag;
static GMetre    gmetre;
static TurOlcer  tur;
static float     perfEnIyi[P_OLCUM_N];
static bool      rolloutAcik = false;
static PerfOrnek perfSon;
static bool      perfSonVar = false;
static unsigned long perfSonMs = 0;

struct TurCizgi { double lat, lon; float yon; };

void perfGpsModu(unsigned long now) {
  static unsigned long girisMs = 0, sonGorulmeMs = 0;
  bool burada = uiState == UI_DASH && page == P_PERFORMANS;
  if (burada) {
    if (girisMs == 0) girisMs = now;
    sonGorulmeMs = now;
    if (!gpsHizliModda() && now - girisMs >= 2000) gpsHizliMod(true);
  } else {
    girisMs = 0;
    if (gpsHizliModda() && now - sonGorulmeMs >= 300000) gpsHizliMod(false);
  }

  // GPS sustuysa olcerlere saniyede bir gecersiz ornek: SparkPerf'in saati yok, kesintiyi ancak
  // yeni ornekle anlar (yoksa olcum OLCUYOR'da asili kalir)
  static unsigned long sessizMs = 0;
  if (perfSonVar && (long)(now - perfSonMs) > 1000 && now - sessizMs >= 1000) {   // perfSonMs now'dan yeni olabilir
    sessizMs = now;
    PerfOrnek p = perfSon;
    p.gecerli = false;
    p.tMs = perfSon.tMs + (uint32_t)(now - perfSonMs);
    drag.besle(p);
    tur.besle(p);
    gmetre.besle(p);
    if (drag.yeniSonuc()) perfSonucIsle();
  }
}

void perfBaslat() {
  rolloutAcik = uiPrefs.getUChar("rollout", 0) == 1;
  drag.rollout(rolloutAcik);
  perfTurModu = uiPrefs.getUChar("perf_tur", 0) == 1;
  if (uiPrefs.getBytes("perf_eniyi", perfEnIyi, sizeof perfEnIyi) != sizeof perfEnIyi)
    for (uint8_t i = 0; i < P_OLCUM_N; i++) perfEnIyi[i] = NAN;
  TurCizgi c;
  if (uiPrefs.getBytes("tur_cizgi", &c, sizeof c) == sizeof c) tur.cizgiYukle(c.lat, c.lon, c.yon);
}

static bool frenOlcumu(uint8_t m) { return m == P_FREN_100_0 || m == P_FREN_60_0MPH; }

// Kosu bitti: en iyileri guncelle (kisa sure / kisa fren mesafesi), kaydet, bip
static void perfSonucIsle() {
  bool degisti = false;
  for (uint8_t m = 0; m < P_OLCUM_N; m++) {
    const PerfSonuc &s = drag.sonuc((PerfOlcum)m);
    if (!s.var) continue;
    float v = frenOlcumu(m) ? s.mesafeM : s.sureSn;
    if (v > 0 && (isnan(perfEnIyi[m]) || v < perfEnIyi[m])) { perfEnIyi[m] = v; degisti = true; }
  }
  if (degisti) uiPrefs.putBytes("perf_eniyi", perfEnIyi, sizeof perfEnIyi);
  // Olcer her kalkisi ve 100'den her durusu olcer; bip sadece sayfa acikken (trafik isiginda otmesin)
  if (uiState == UI_DASH && page == P_PERFORMANS) bipCal(2, 80, 80);
  const PerfSonuc &a = drag.sonuc(P_0_100);
  Serial.printf("[perf] kosu bitti: 0-100 %s %.2f sn\n", a.var ? "" : "yok", a.var ? a.sureSn : 0.0f);
}

void perfOrnek(const GpsOrnek &o) {
  PerfOrnek p;
  p.tMs     = o.iTOW;
  p.gecerli = o.fix;
  p.hizMs   = o.hizMs;
  p.velN    = o.velN;
  p.velE    = o.velE;
  p.sAccMs  = o.sAccMs;
  p.enlem   = o.enlem;
  p.boylam  = o.boylam;
  perfSon = p;
  perfSonVar = true;
  perfSonMs = millis();
  drag.besle(p);
  gmetre.besle(p);
  tur.besle(p);
  if (drag.yeniSonuc()) perfSonucIsle();
  if (tur.yeniTur()) {
    bipCal(1, 120, 0);
    Serial.printf("[tur] %u. tur %.2f sn\n", tur.turSayisi(), tur.sonTurSn());
  }
}

// Kisa dokunus: DRAG / TUR secimi, ROLLOUT, CIZGI KOY. Islediyse true (sayfa degismesin).
bool perfDokunma(int16_t x, int16_t y) {
  if (y < PERF_MOD_Y0 || y >= PERF_MOD_Y0 + PERF_MOD_H) return false;
  if (x >= PERF_MOD_X0 && x < PERF_MOD_X0 + PERF_MOD_W) {
    bool turSec = x >= PERF_MOD_X0 + PERF_MOD_W / 2;
    if (turSec != perfTurModu) {
      perfTurModu = turSec;
      uiPrefs.putUChar("perf_tur", turSec ? 1 : 0);
      sayfaYap(sayfaResmi(page));
      lastDisplayMs = 0;
    }
    return true;
  }
  if (x >= PERF_SAG_X0 && x < 780) {
    if (!perfTurModu) {
      rolloutAcik = !rolloutAcik;
      drag.rollout(rolloutAcik);
      uiPrefs.putUChar("rollout", rolloutAcik ? 1 : 0);
    } else if (perfSonVar && tur.cizgiKoy(perfSon)) {
      TurCizgi c;
      tur.cizgi(c.lat, c.lon, c.yon);
      uiPrefs.putBytes("tur_cizgi", &c, sizeof c);
      bipCal(2, 80, 80);
      Serial.printf("[tur] cizgi %.6f %.6f yon %.0f\n", c.lat, c.lon, c.yon);
    } else {
      bipCal(1, 400, 0);       // konum ya da yon yok (durarak cizgi konmaz)
    }
    return true;
  }
  return false;
}

bool perfUzunBasis(int16_t x, int16_t y) {
  int32_t dx = x - GMETRE_CX, dy = y - GMETRE_CY;
  if (dx * dx + dy * dy <= (int32_t)GMETRE_R * GMETRE_R) {
    gmetre.sifirla();
    bipCal(1, 120, 0);
    return true;
  }
  if (x >= 430 && x < 780 && y >= PERF_TABLO_Y0 && y < PERF_TABLO_Y1) {
    if (perfTurModu) {
      tur.sifirla();
      uiPrefs.remove("tur_cizgi");
    } else {
      for (uint8_t i = 0; i < P_OLCUM_N; i++) perfEnIyi[i] = NAN;
      uiPrefs.putBytes("perf_eniyi", perfEnIyi, sizeof perfEnIyi);
      drag.sifirla();
    }
    bipCal(2, 120, 120);
    return true;
  }
  return false;
}

// Tablo satirlari: metrik / US
static PerfOlcum satirOlcum(uint8_t r) {
  static const PerfOlcum M[5] = { P_0_100, P_100_200, P_201M, P_402M, P_FREN_100_0 };
  static const PerfOlcum U[5] = { P_0_60MPH, P_60_130MPH, P_201M, P_402M, P_FREN_60_0MPH };
  return birimUS ? U[r] : M[r];
}

// Sure (sn x 100) ya da fren mesafesi (m / ft x 10)
static uint16_t perfDeger(uint8_t r, float v) {
  if (r == 4) return (uint16_t)constrain(lroundf(v * (birimUS ? 3.28084f : 1.0f) * 10), 0L, 9999L);
  return (uint16_t)constrain(lroundf(v * 100), 0L, 9999L);
}

// m:ss.ss -> dakika, saniyenin onlari, "s.ss"
static void sureYaz(float sn, uint16_t vpDk, uint16_t vpOn, uint16_t vpSn) {
  long cs = lroundf(sn * 100);
  long dk = cs / 6000, kalan = cs % 6000;
  yazD(vpDk, (uint16_t)min(dk, 99L));
  yazD(vpOn, (uint16_t)(kalan / 1000));
  yazD(vpSn, (uint16_t)(kalan % 1000));
}

static void dragYaz() {
  DragDurum d = drag.durum();
  uint16_t hap;
  if (d == DRAG_GPS_YOK)                             hap = 1;
  else if (gpsHizliModda() && gpsOlcumHz() < 8.0f)  hap = 2;
  else hap = d == DRAG_DUR ? 3 : d == DRAG_HAZIR ? 4 : d == DRAG_OLCUYOR ? 5 : 6;
  yazD(VP_DRAG_DURUM, hap);
  yazD(VP_DRAG_SURE, (uint16_t)constrain(lroundf(drag.gecenSn() * 100), 0L, 9999L));
  yazD(VP_DRAG_HIZ, (uint16_t)lroundf(hizGoster(drag.hizKmh())));
  yazD(VP_DRAG_HIZ_BIRIM, birimUS ? 1 : 0);
  yazD(VP_DRAG_ROLLOUT, rolloutAcik ? 1 : 0);

  static const uint16_t SP_SON[5]   = { SP_DRAG_SON0_P13, SP_DRAG_SON1_P13, SP_DRAG_SON2_P13, SP_DRAG_SON3_P13, SP_DRAG_SON4_P13 };
  static const uint16_t SP_ENIYI[5] = { SP_DRAG_ENIYI0_P13, SP_DRAG_ENIYI1_P13, SP_DRAG_ENIYI2_P13, SP_DRAG_ENIYI3_P13, SP_DRAG_ENIYI4_P13 };
  for (uint8_t r = 0; r < 5; r++) {
    PerfOlcum m = satirOlcum(r);
    const PerfSonuc &s = drag.sonuc(m);
    uint8_t tam = r == 4 ? 3 : 2, ond = r == 4 ? 1 : 2;
    haneler(SP_SON[r], tam, ond);
    haneler(SP_ENIYI[r], tam, ond);
    yazD(VP_DRAG_ETIKET0 + r, birimUS ? 1 : 0);
    float son = r == 4 ? s.mesafeM : s.sureSn;
    yazD(VP_DRAG_SON_TIRE0 + r, s.var ? 0 : 1);
    yazD(VP_DRAG_SON0 + r, s.var ? perfDeger(r, son) : 0);
    float e = perfEnIyi[m];
    yazD(VP_DRAG_ENIYI_TIRE0 + r, isnan(e) ? 1 : 0);
    yazD(VP_DRAG_ENIYI0 + r, isnan(e) ? 0 : perfDeger(r, e));
  }
  for (uint8_t r = 2; r <= 3; r++) {
    const PerfSonuc &s = drag.sonuc(satirOlcum(r));
    uint16_t vp = r == 2 ? VP_DRAG_CIKIS2 : VP_DRAG_CIKIS3, vpT = r == 2 ? VP_DRAG_CIKIS_TIRE2 : VP_DRAG_CIKIS_TIRE3;
    yazD(vpT, s.var ? 0 : 1);
    yazD(vp, s.var ? (uint16_t)lroundf(hizGoster(s.bitisHizKmh)) : 0);
  }
}

static void turYaz() {
  TurDurum d = tur.durum();
  uint16_t hap;
  if (d == TUR_GPS_YOK)                              hap = 1;
  else if (gpsHizliModda() && gpsOlcumHz() < 8.0f)  hap = 2;
  else hap = d == TUR_CIZGI_YOK ? 3 : d == TUR_BEKLIYOR ? 4 : 5;
  yazD(VP_TUR_DURUM, hap);
  sureYaz(tur.anlikTurSn(), VP_TUR_ANLIK_DK, VP_TUR_ANLIK_ON, VP_TUR_ANLIK_SN);
  yazD(VP_TUR_SAYI, tur.turSayisi());
  float son = tur.sonTurSn(), iyi = tur.enIyiTurSn(), fark = tur.farkSn();
  yazD(VP_TUR_ZAMAN0_TIRE, isnan(son) ? 1 : 0);
  if (!isnan(son)) sureYaz(son, VP_TUR_ZAMAN0_DK, VP_TUR_ZAMAN0_ON, VP_TUR_ZAMAN0_SN);
  yazD(VP_TUR_ZAMAN1_TIRE, isnan(iyi) ? 1 : 0);
  if (!isnan(iyi)) sureYaz(iyi, VP_TUR_ZAMAN1_DK, VP_TUR_ZAMAN1_ON, VP_TUR_ZAMAN1_SN);
  yazD(VP_TUR_FARK_TIRE, isnan(fark) ? 1 : 0);
  if (!isnan(fark)) {
    rakamTakimi(SP_TUR_FARK_P14, fark <= 0 ? DIG_TBL_OK : DIG_TBL_DANGER);   // eksi: en iyiden hizli
    yazD(VP_TUR_FARK, i16(lroundf(fark * 100)));
  }
}

void perfGuncelle() {
  // G-metre: nokta 1.2 g'lik daire icinde
  GDeger g = gmetre.anlik();
  float gx = g.yanal, gy = g.ileri, gr = sqrtf(gx * gx + gy * gy), gm = GMETRE_MAX_G100 / 100.0f;
  if (gr > gm) { gx *= gm / gr; gy *= gm / gr; }
  float k = GMETRE_R / gm;
  uint16_t sp = perfTurModu ? SP_G_NOKTA_P14 : SP_G_NOKTA_P13;
  uint16_t xy[2] = { (uint16_t)lroundf(GMETRE_CX + gx * k - 16), (uint16_t)lroundf(GMETRE_CY - gy * k - 16) };
  yazBlokD(sp + 1, xy, 2);
  yazD(VP_G_NOKTA, renkVurgu());
  yazD(VP_G_ANLIK, (uint16_t)lroundf(min(gr, 9.99f) * 100));
  yazD(VP_G_MAX_IVME, (uint16_t)lroundf(min(gmetre.maxIvme(), 9.99f) * 100));
  yazD(VP_G_MAX_FREN, (uint16_t)lroundf(min(gmetre.maxFren(), 9.99f) * 100));
  yazD(VP_G_MAX_SOL,  (uint16_t)lroundf(min(gmetre.maxSol(), 9.99f) * 100));
  yazD(VP_G_MAX_SAG,  (uint16_t)lroundf(min(gmetre.maxSag(), 9.99f) * 100));
  yazD(VP_PERF_HZ, (uint16_t)lroundf(gpsOlcumHz()));
  if (perfTurModu) turYaz(); else dragYaz();
}
