// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ================================================================
//  perf_test - SparkPerf masaustu testi
//
//  Sabit tohumlu gurultuyle sentetik NAV-PVT akislari uretir, SparkPerf
//  sonuclarini analitik degerlerle karsilastirir. Calistirma:
//  test/perf_test.sh (bir kontrol tutmazsa cikis kodu 1).
// ================================================================

#include "SparkPerf.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static const double   PI_     = 3.14159265358979323846;
static const uint32_t HAFTA   = 604800000u;
static const double   KMH     = 1.0 / 3.6;
static const double   MPH     = 0.44704;
static const double   GRAV    = 9.80665;
static const double   ROLL    = 0.3048;
static const double   ENLEM0  = 41.0;      // sentetik konumlar bunun etrafinda
static const double   BOYLAM0 = 29.0;
static const uint32_t TABAN   = 100000000u;   // varsayilan iTOW baslangici

static const double   MESAFE[2] = { 201.168, 402.336 };
static const char    *AD[P_OLCUM_N] = { "0-100", "100-200", "0-60mph", "60-130mph", "201m", "402m", "fren100-0", "fren60-0" };

static PerfOrnek buf[8000];
static PerfOrnek buf2[8000];

static int kontrolSay = 0, hataSay = 0;


// ---------------- kontrol ----------------

static void baslik(const char *s) {
  printf("\n== %s ==\n", s);
}

// Basarili kontrolu sadece 'yaz' ise yazar; hatayi her zaman
static bool yakin(const char *ad, double olcum, double beklenen, double tol, bool yaz = true) {
  double h  = olcum - beklenen;
  bool   ok = fabs(h) <= tol;          // NAN -> hata
  kontrolSay++;
  if (!ok) hataSay++;
  if (yaz || !ok) {
    printf("  %-4s %-40s olcum %10.4f  beklenen %10.4f  hata %+8.4f  (tol %.3f)\n",
           ok ? "ok" : "HATA", ad, olcum, beklenen, h, tol);
  }
  return ok;
}

static bool dogru(const char *ad, bool kosul) {
  kontrolSay++;
  if (!kosul) hataSay++;
  printf("  %-4s %s\n", kosul ? "ok" : "HATA", ad);
  return kosul;
}


// ---------------- rastgele ----------------

struct Rng {
  uint64_t s;
  explicit Rng(uint64_t tohum) : s(tohum) {}

  uint64_t sonraki() {                       // splitmix64
    uint64_t z = (s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
  }
  double esit() { return (double)(sonraki() >> 11) * (1.0 / 9007199254740992.0); }
  double gauss() {
    double u1 = esit(), u2 = esit();
    if (u1 < 1e-300) u1 = 1e-300;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * PI_ * u2);
  }
};


// ---------------- istatistik ----------------

static int karsilastir(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b;
  return x < y ? -1 : (x > y ? 1 : 0);
}

struct Istat {
  double x[4000];
  int    n = 0;

  void   ekle(double v) { if (n < 4000) x[n++] = v; }
  double rms() const {
    double t = 0;
    for (int i = 0; i < n; i++) t += x[i] * x[i];
    return n ? sqrt(t / n) : NAN;
  }
  double ort() const {
    double t = 0;
    for (int i = 0; i < n; i++) t += x[i];
    return n ? t / n : NAN;
  }
  // |hata| yuzdeligi
  double yuzde(double p) const {
    static double a[4000];
    for (int i = 0; i < n; i++) a[i] = fabs(x[i]);
    qsort(a, (size_t)n, sizeof(double), karsilastir);
    if (!n) return NAN;
    int k = (int)ceil(p / 100.0 * n) - 1;
    if (k < 0) k = 0;
    if (k >= n) k = n - 1;
    return a[k];
  }
  int asan(double tol) const {
    int c = 0;
    for (int i = 0; i < n; i++) if (!(fabs(x[i]) <= tol)) c++;
    return c;
  }
};


// ---------------- konum ----------------

// Yerel metre (x dogu, y kuzey) -> derece; WGS84 egrilik yaricaplari
// (modul ortalama yaricap kullaniyor, olcek farki bilerek birakildi)
static void metreDerece(double x, double y, double &enlem, double &boylam) {
  const double a = 6378137.0, e2 = 6.69437999014e-3;
  double phi = ENLEM0 * PI_ / 180.0, s = sin(phi);
  double w   = sqrt(1.0 - e2 * s * s);
  double M   = a * (1.0 - e2) / (w * w * w);
  double N   = a / w;
  enlem  = ENLEM0  + y / M * 180.0 / PI_;
  boylam = BOYLAM0 + x / (N * cos(phi)) * 180.0 / PI_;
}


// ---------------- hiz profilleri ----------------

// Duz yolda: TL'ye kadar duruyor, sonra a1 ile V1'e, ondan sonra a2
struct Kalkis {
  double TL, a1, V1, a2;

  double T1() const { return V1 / a1; }
  double D1() const { return 0.5 * a1 * T1() * T1(); }

  double hiz(double t) const {
    double u = t - TL;
    if (u <= 0) return 0;
    if (u <= T1()) return a1 * u;
    return V1 + a2 * (u - T1());
  }
  double yol(double t) const {
    double u = t - TL;
    if (u <= 0) return 0;
    if (u <= T1()) return 0.5 * a1 * u * u;
    double w = u - T1();
    return D1() + V1 * w + 0.5 * a2 * w * w;
  }
  double hizAni(double v) const {          // kalkistan sure
    if (v <= V1) return v / a1;
    return T1() + (v - V1) / a2;
  }
  double yolAni(double d) const {
    if (d <= D1()) return sqrt(2.0 * d / a1);
    double r = d - D1();
    return T1() + (-V1 + sqrt(V1 * V1 + 2.0 * a2 * r)) / a2;
  }
};

// Hiz-zaman noktalari arasi dogrusal hiz
struct Parcali {
  int    n;
  double t[16], v[16];

  double hiz(double x) const {
    if (x <= t[0]) return v[0];
    for (int i = 1; i < n; i++) {
      if (x <= t[i]) return v[i - 1] + (v[i] - v[i - 1]) * (x - t[i - 1]) / (t[i] - t[i - 1]);
    }
    return v[n - 1];
  }
  double yol(double x) const {
    double d = 0;
    if (x <= t[0]) return v[0] * x;
    d = v[0] * t[0];
    for (int i = 1; i < n; i++) {
      double b = x < t[i] ? x : t[i];
      double vb = v[i - 1] + (v[i] - v[i - 1]) * (b - t[i - 1]) / (t[i] - t[i - 1]);
      d += 0.5 * (v[i - 1] + vb) * (b - t[i - 1]);
      if (x <= t[i]) return d;
    }
    return d + v[n - 1] * (x - t[n - 1]);
  }
};


// ---------------- ornek akisi ----------------

struct AkisAyar {
  int      periyotMs = 100;
  int      ilkMs     = 0;           // ilk ornegin zamani: kalkisa gore ornek fazi
  double   sigma     = 0.05;        // hiz gurultusu, her eksen, m/s
  uint64_t tohum     = 1;
  uint32_t taban     = TABAN;       // iTOW = taban + ms (hafta donusuyle)
  double   sureSn    = 30;
  double   yonDer    = 30;          // gidis yonu
};

template <class P>
static int akisUret(PerfOrnek *o, int maxN, const P &p, const AkisAyar &a) {
  Rng    r(a.tohum);
  double ys = sin(a.yonDer * PI_ / 180.0), yc = cos(a.yonDer * PI_ / 180.0);
  int    n  = 0;
  for (long ms = a.ilkMs; ms <= (long)(a.sureSn * 1000.0) && n < maxN; ms += a.periyotMs) {
    double t  = ms / 1000.0, v = p.hiz(t), d = p.yol(t);
    double vn = v * yc + a.sigma * r.gauss();
    double ve = v * ys + a.sigma * r.gauss();
    PerfOrnek &s = o[n++];
    s.tMs     = (uint32_t)(((uint64_t)a.taban + (uint64_t)ms) % HAFTA);
    s.gecerli = true;
    s.velN    = (float)vn;
    s.velE    = (float)ve;
    s.hizMs   = (float)sqrt(vn * vn + ve * ve);
    s.sAccMs  = 0.15f;
    metreDerece(d * ys, d * yc, s.enlem, s.boylam);
  }
  return n;
}

// Daire: merkez yerel (0,0), yaricap r, hiz v; cw = saat yonu (yukaridan)
struct DaireAyar {
  double   r = 100, v = 20;
  bool     cw = true;
  double   phi0Der = 0;             // baslangic acisi (doguya gore, saat tersi)
  int      periyotMs = 100;
  int      ilkMs = 0;
  double   sureSn = 60;
  double   sigmaV = 0, sigmaP = 0;  // hiz ve konum gurultusu
  uint64_t tohum = 7;
  uint32_t taban = TABAN;
};

static int daireUret(PerfOrnek *o, int maxN, const DaireAyar &a) {
  Rng    rn(a.tohum);
  double w = a.v / a.r;
  int    n = 0;
  for (long ms = a.ilkMs; ms <= (long)(a.sureSn * 1000.0) && n < maxN; ms += a.periyotMs) {
    double t   = ms / 1000.0;
    double phi = a.phi0Der * PI_ / 180.0 + (a.cw ? -w : w) * t;
    double x   = a.r * cos(phi), y = a.r * sin(phi);
    double ve  = a.cw ?  a.v * sin(phi) : -a.v * sin(phi);
    double vn  = a.cw ? -a.v * cos(phi) :  a.v * cos(phi);
    ve += a.sigmaV * rn.gauss();
    vn += a.sigmaV * rn.gauss();
    x  += a.sigmaP * rn.gauss();
    y  += a.sigmaP * rn.gauss();
    PerfOrnek &s = o[n++];
    s.tMs     = (uint32_t)(((uint64_t)a.taban + (uint64_t)ms) % HAFTA);
    s.gecerli = true;
    s.velN    = (float)vn;
    s.velE    = (float)ve;
    s.hizMs   = (float)sqrt(vn * vn + ve * ve);
    s.sAccMs  = 0.15f;
    metreDerece(x, y, s.enlem, s.boylam);
  }
  return n;
}


// ---------------- drag yardimcilari ----------------

struct DragCikti {
  PerfSonuc r[P_OLCUM_N];
  DragDurum durum;
  int       yeniSay;
  float     gecen;
};

static void dragKos(DragOlcer &d, const PerfOrnek *o, int n, DragCikti &c) {
  c.yeniSay = 0;
  for (int i = 0; i < n; i++) {
    d.besle(o[i]);
    if (d.yeniSonuc()) c.yeniSay++;
  }
  for (int m = 0; m < P_OLCUM_N; m++) c.r[m] = d.sonuc((PerfOlcum)m);
  c.durum = d.durum();
  c.gecen = d.gecenSn();
}

struct DragBeklenen {
  double sure[P_FREN_100_0];
  double trap[2];
  double son;                               // ulasilan son hedefin ani (baslangictan)
};

static void dragBeklenen(const Kalkis &p, bool rollout, DragBeklenen &b) {
  double tr   = rollout ? p.yolAni(ROLL) : 0;
  double dr   = rollout ? ROLL : 0;
  double t100 = p.hizAni(100 * KMH), t60 = p.hizAni(60 * MPH);
  double t200 = p.hizAni(200 * KMH), t130 = p.hizAni(130 * MPH);
  b.sure[P_0_100]     = t100 - tr;
  b.sure[P_0_60MPH]   = t60 - tr;
  b.sure[P_100_200]   = t200 - t100;
  b.sure[P_60_130MPH] = t130 - t60;
  b.son = (t200 > t130 ? t200 : t130) - tr;
  for (int k = 0; k < 2; k++) {
    double tk = p.yolAni(dr + MESAFE[k]);
    b.sure[P_201M + k] = tk - tr;
    b.trap[k]          = p.hiz(p.TL + tk) / KMH;
    if (tk - tr > b.son) b.son = tk - tr;
  }
}

// Kalkis profilini uret, besle; hatalar e[6] (s), trap h[2] (km/h)
static void dragHata(const Kalkis &p, const AkisAyar &a, bool rollout, double e[6], double h[2],
                     DragCikti *cikti = nullptr) {
  int n = akisUret(buf, 8000, p, a);
  DragOlcer d;
  d.rollout(rollout);
  DragCikti c;
  dragKos(d, buf, n, c);
  DragBeklenen b;
  dragBeklenen(p, rollout, b);
  for (int m = 0; m < P_FREN_100_0; m++) e[m] = c.r[m].var ? c.r[m].sureSn - b.sure[m] : NAN;
  for (int k = 0; k < 2; k++) h[k] = c.r[P_201M + k].var ? c.r[P_201M + k].bitisHizKmh - b.trap[k] : NAN;
  if (cikti) *cikti = c;
}


// ================================================================
//  DRAG DOGRULUGU
// ================================================================

static const Kalkis PROFIL_A = { 3.0, 4.0, 1e9, 4.0 };            // sabit 4 m/s2
static const Kalkis PROFIL_B = { 3.0, 4.0, 150 * KMH, 2.0 };      // 150 km/h'ye kadar 4, sonra 2

static const Kalkis *PROFIL[2]    = { &PROFIL_A, &PROFIL_B };
static const char   *PROFIL_AD[2] = { "A (sabit 4 m/s2)", "B (4 m/s2, 150 km/h'den sonra 2 m/s2)" };
static const int     PERIYOT[2]   = { 100, 200 };
static const double  HEDEF[2]     = { 0.03, 0.06 };     // istenen: 10 Hz'de 0.03 s, 5 Hz'de 0.06 s


// Gurultusuz akis: hata yalnizca algoritmadan (ara deger, kalkis uzatmasi,
// yamuk integrali). Ornek fazi 7 ms adimla taranir.
static void testDragTemiz() {

  baslik("Drag, gurultusuz: tum ornek fazlarinda algoritma hatasi");

  char ad[96];

  for (int pi = 0; pi < 2; pi++) {

    DragBeklenen b0;
    dragBeklenen(*PROFIL[pi], false, b0);
    printf(" Profil %s analitik: 0-100 %.3f, 100-200 %.3f, 0-60mph %.3f, 60-130mph %.3f, 201m %.3f s / %.1f km/h, 402m %.3f s / %.1f km/h\n",
           PROFIL_AD[pi], b0.sure[0], b0.sure[1], b0.sure[2], b0.sure[3], b0.sure[4], b0.trap[0], b0.sure[5], b0.trap[1]);

    for (int ri = 0; ri < 2; ri++) {
      for (int ro = 0; ro < 2; ro++) {

        DragBeklenen b;
        dragBeklenen(*PROFIL[pi], ro == 1, b);

        double enBuyuk = 0, enBuyukTrap = 0;
        int    eksik = 0, kosu = 0;
        bool   bitis = true;

        for (int faz = 0; faz < PERIYOT[ri]; faz += 7) {
          AkisAyar a;
          a.periyotMs = PERIYOT[ri];
          a.ilkMs     = faz;
          a.sigma     = 0;
          a.sureSn    = PROFIL[pi]->TL + b.son + 2.0;
          double    e[6], h[2];
          DragCikti c;
          dragHata(*PROFIL[pi], a, ro == 1, e, h, &c);
          for (int m = 0; m < 6; m++) {
            if (isnan(e[m])) eksik++;
            else if (fabs(e[m]) > enBuyuk) enBuyuk = fabs(e[m]);
          }
          for (int k = 0; k < 2; k++) if (!isnan(h[k]) && fabs(h[k]) > enBuyukTrap) enBuyukTrap = fabs(h[k]);
          if (c.durum != DRAG_BITTI || c.yeniSay != 1) bitis = false;
          kosu++;
        }

        snprintf(ad, sizeof(ad), "%c %2d Hz rollout %-6s: en buyuk hata, s", 'A' + pi, 1000 / PERIYOT[ri], ro ? "acik" : "kapali");
        yakin(ad, enBuyuk, 0, 0.001);
        snprintf(ad, sizeof(ad), "%c %2d Hz rollout %-6s: en buyuk trap hatasi, km/h", 'A' + pi, 1000 / PERIYOT[ri], ro ? "acik" : "kapali");
        yakin(ad, enBuyukTrap, 0, 0.01, false);
        snprintf(ad, sizeof(ad), "  %d kosuda tum hedefler olculdu, BITTI, yeniSonuc bir kez", kosu);
        if (eksik || !bitis) dogru(ad, false);
        else kontrolSay++;
      }
    }
  }
}


// Istenen senaryo: hiz gurultusu 0.05 m/s (her eksen, beyaz), sabit tohum,
// 6 ornek fazi. Tek ornegin gurultusu gecis anini sigma/a kaydirir: 4 m/s2'de
// ~12 ms, 2 m/s2'de ~25 ms; ornek hizindan bagimsiz. Bu yuzden kontrol
// siniri istenenin 2 kati; istenen siniri asanlar ayrica sayilip yazilir.
static void testDragGurultulu() {

  baslik("Drag, hiz gurultusu 0.05 m/s, sabit tohum, 6 ornek fazi (hata ms, trap km/h)");

  const int faz[2][6] = { { 0, 17, 33, 50, 71, 94 }, { 0, 37, 81, 120, 163, 199 } };
  char ad[96];

  for (int pi = 0; pi < 2; pi++) {

    DragBeklenen b;
    dragBeklenen(*PROFIL[pi], false, b);
    printf(" Profil %s\n", PROFIL_AD[pi]);

    for (int ri = 0; ri < 2; ri++) {

      double enBuyuk = 0, enBuyukTrap = 0;
      int    asan = 0, toplam = 0;

      for (int fi = 0; fi < 6; fi++) {

        AkisAyar a;
        a.periyotMs = PERIYOT[ri];
        a.ilkMs     = faz[ri][fi];
        a.tohum     = 1000 + pi * 100 + ri * 10 + fi;
        a.sureSn    = PROFIL[pi]->TL + b.son + 2.0;

        double    e[6], h[2];
        DragCikti c;
        dragHata(*PROFIL[pi], a, false, e, h, &c);

        printf("  %2d Hz ilk ornek %3d ms:", 1000 / PERIYOT[ri], faz[ri][fi]);
        for (int m = 0; m < 6; m++) printf(" %s %+5.1f", AD[m], e[m] * 1000.0);
        printf(" | trap %+.2f %+.2f\n", h[0], h[1]);

        for (int m = 0; m < 6; m++) {
          snprintf(ad, sizeof(ad), "%s %d Hz faz %d", AD[m], 1000 / PERIYOT[ri], faz[ri][fi]);
          yakin(ad, c.r[m].sureSn, b.sure[m], 2 * HEDEF[ri], false);
          if (!(fabs(e[m]) <= HEDEF[ri])) asan++;
          if (!(fabs(e[m]) <= enBuyuk)) enBuyuk = fabs(e[m]);
          toplam++;
        }
        for (int k = 0; k < 2; k++) {
          snprintf(ad, sizeof(ad), "trap %s %d Hz faz %d", AD[P_201M + k], 1000 / PERIYOT[ri], faz[ri][fi]);
          yakin(ad, c.r[P_201M + k].bitisHizKmh, b.trap[k], 0.5, false);
          if (!(fabs(h[k]) <= enBuyukTrap)) enBuyukTrap = fabs(h[k]);
        }
        if (c.durum != DRAG_BITTI || c.yeniSay != 1) dogru("kosu bitti, yeniSonuc bir kez", false);
        else kontrolSay++;
      }

      printf("  -> %2d Hz: en buyuk |hata| %.1f ms, istenen %.0f ms'yi asan %d / %d; trap en cok %.2f km/h\n",
             1000 / PERIYOT[ri], enBuyuk * 1000.0, HEDEF[ri] * 1000.0, asan, toplam, enBuyukTrap);
    }
  }
}


// Rastgele faz ve tohumla 2000'er kosu: hata dagilimi
static void testDragMonteCarlo() {

  baslik("Drag hata dagilimi: rastgele ornek fazi ve gurultu (0.05 m/s), 2000'er kosu, ms");

  static Istat ist[6], trap[2];
  Rng  faz(424242);
  char ad[96];

  for (int pi = 0; pi < 2; pi++) {
    for (int ri = 0; ri < 2; ri++) {
      for (int ro = 0; ro < 2; ro++) {

        DragBeklenen b;
        dragBeklenen(*PROFIL[pi], ro == 1, b);
        for (int m = 0; m < 6; m++) ist[m].n = 0;
        for (int k = 0; k < 2; k++) trap[k].n = 0;

        for (int i = 0; i < 2000; i++) {
          AkisAyar a;
          a.periyotMs = PERIYOT[ri];
          a.ilkMs     = (int)(faz.esit() * PERIYOT[ri]);
          a.tohum     = 50000 + (uint64_t)i * 7 + (uint64_t)ri * 100000 + (uint64_t)ro * 200000 + (uint64_t)pi * 400000;
          a.sureSn    = PROFIL[pi]->TL + b.son + 2.0;
          double e[6], h[2];
          dragHata(*PROFIL[pi], a, ro == 1, e, h);
          for (int m = 0; m < 6; m++) ist[m].ekle(e[m]);
          for (int k = 0; k < 2; k++) trap[k].ekle(h[k]);
        }

        printf(" Profil %c %2d Hz rollout %-6s   ort    rms    p95    p99    max  >%.0fms\n",
               'A' + pi, 1000 / PERIYOT[ri], ro ? "acik" : "kapali", HEDEF[ri] * 1000);
        for (int m = 0; m < 6; m++) {
          const Istat &s = ist[m];
          printf("   %-10s                %+6.1f %6.1f %6.1f %6.1f %6.1f %4.1f%%\n", AD[m], s.ort() * 1000, s.rms() * 1000,
                 s.yuzde(95) * 1000, s.yuzde(99) * 1000, s.yuzde(100) * 1000, 100.0 * s.asan(HEDEF[ri]) / s.n);
          snprintf(ad, sizeof(ad), "rms %s profil %c %d Hz rollout %s", AD[m], 'A' + pi, 1000 / PERIYOT[ri], ro ? "acik" : "kapali");
          yakin(ad, s.rms(), 0, HEDEF[ri], false);
        }
        for (int k = 0; k < 2; k++) {
          const Istat &s = trap[k];
          printf("   trap %-5s km/h           %+6.2f %6.2f %6.2f %6.2f %6.2f\n", AD[P_201M + k], s.ort(), s.rms(),
                 s.yuzde(95), s.yuzde(99), s.yuzde(100));
          snprintf(ad, sizeof(ad), "trap %s profil %c %d Hz p99", AD[P_201M + k], 'A' + pi, 1000 / PERIYOT[ri]);
          yakin(ad, s.yuzde(99), 0, 0.5, false);
        }
      }
    }
  }
}


static void testRollout() {

  baslik("Rollout acik / kapali: ayni akis, fark = 0.3048 m'yi gitme suresi");

  double tr = PROFIL_A.yolAni(ROLL);
  printf("  analitik 1 ft suresi (4 m/s2): %.4f s\n", tr);

  const int    per[2] = { 100, 200 };
  const double tol[2] = { 0.03, 0.06 };
  const int    faz[2][4] = { { 0, 29, 58, 87 }, { 0, 53, 111, 170 } };

  for (int ri = 0; ri < 2; ri++) {
    for (int fi = 0; fi < 4; fi++) {

      AkisAyar a;
      a.periyotMs = per[ri];
      a.ilkMs     = faz[ri][fi];
      a.tohum     = 777 + ri * 10 + fi;
      a.sureSn    = 20;
      int n = akisUret(buf, 8000, PROFIL_A, a);

      DragOlcer kapali, acik;
      acik.rollout(true);
      DragCikti c1, c2;
      dragKos(kapali, buf, n, c1);
      dragKos(acik, buf, n, c2);

      char ad[80];
      snprintf(ad, sizeof(ad), "fark 0-100 %d Hz faz %d", 1000 / per[ri], faz[ri][fi]);
      yakin(ad, c1.r[P_0_100].sureSn - c2.r[P_0_100].sureSn, tr, tol[ri]);
      snprintf(ad, sizeof(ad), "fark 0-60mph %d Hz faz %d", 1000 / per[ri], faz[ri][fi]);
      yakin(ad, c1.r[P_0_60MPH].sureSn - c2.r[P_0_60MPH].sureSn, tr, tol[ri], false);

      // Rollout'lu sonuclar analitik (mesafe rollout sonundan); gurultulu
      // tek kosu oldugu icin sinir testDragGurultulu'daki gibi 2 kat
      DragBeklenen b;
      dragBeklenen(PROFIL_A, true, b);
      for (int m = 0; m < 6; m++) {
        snprintf(ad, sizeof(ad), "rollout %s %d Hz faz %d", AD[m], 1000 / per[ri], faz[ri][fi]);
        yakin(ad, c2.r[m].sureSn, b.sure[m], 2 * tol[ri], false);
      }
      snprintf(ad, sizeof(ad), "fark 100-200 (rollout'suz olmali) %d Hz", 1000 / per[ri]);
      yakin(ad, c1.r[P_100_200].sureSn - c2.r[P_100_200].sureSn, 0, 1e-5, false);
    }
  }
}


// ================================================================
//  FREN
// ================================================================

struct FrenProfil {
  double V0, TB, a;
  double hiz(double t) const {
    if (t <= TB) return V0;
    double v = V0 - a * (t - TB);
    return v > 0 ? v : 0;
  }
  double yol(double t) const {
    if (t <= TB) return V0 * t;
    double u = t - TB, ts = V0 / a;
    if (u > ts) u = ts;
    return V0 * TB + V0 * u - 0.5 * a * u * u;
  }
};

static void testFren() {

  baslik("Fren: 120 km/h'den 9 m/s2 ile durus, hiz gurultusu 0.05 m/s");

  const FrenProfil f = { 120 * KMH, 5.0, 9.0 };
  const double     V[2]  = { 100 * KMH, 60 * MPH };
  const PerfOlcum  M[2]  = { P_FREN_100_0, P_FREN_60_0MPH };
  double bt[2], bd[2];
  for (int i = 0; i < 2; i++) {
    bt[i] = V[i] / f.a;
    bd[i] = V[i] * V[i] / (2 * f.a);
    printf("  analitik %s: %.4f s, %.3f m\n", AD[M[i]], bt[i], bd[i]);
  }

  const int    per[2]  = { 100, 200 };
  const int    faz[2][4] = { { 0, 23, 61, 94 }, { 0, 47, 133, 181 } };
  char ad[80];

  for (int ri = 0; ri < 2; ri++) {
    for (int fi = 0; fi < 4; fi++) {
      AkisAyar a;
      a.periyotMs = per[ri];
      a.ilkMs     = faz[ri][fi];
      a.tohum     = 9000 + ri * 10 + fi;
      a.sureSn    = 12;
      int n = akisUret(buf, 8000, f, a);
      DragOlcer d;
      DragCikti c;
      dragKos(d, buf, n, c);
      for (int i = 0; i < 2; i++) {
        snprintf(ad, sizeof(ad), "%s sure %d Hz faz %d", AD[M[i]], 1000 / per[ri], faz[ri][fi]);
        yakin(ad, c.r[M[i]].sureSn, bt[i], 0.05);
        snprintf(ad, sizeof(ad), "%s mesafe %d Hz faz %d", AD[M[i]], 1000 / per[ri], faz[ri][fi]);
        yakin(ad, c.r[M[i]].mesafeM, bd[i], 0.5);
      }
      if (ri == 0 && fi == 0) {
        dogru("fren sonucu yeniSonuc'u tetikledi", c.yeniSay >= 1);
        dogru("drag sonuclari bos (kosu yok)", !c.r[P_0_100].var && !c.r[P_402M].var);
        dogru("durduktan 1 sn sonra HAZIR", c.durum == DRAG_HAZIR);
      }
    }
  }

  // Dagilim
  static Istat st[2][2], sd[2][2];
  Rng faz2(99);
  for (int ri = 0; ri < 2; ri++) {
    for (int i = 0; i < 1000; i++) {
      AkisAyar a;
      a.periyotMs = per[ri];
      a.ilkMs     = (int)(faz2.esit() * per[ri]);
      a.tohum     = 300000 + (uint64_t)i + (uint64_t)ri * 5000;
      a.sureSn    = 12;
      int n = akisUret(buf, 8000, f, a);
      DragOlcer d;
      DragCikti c;
      dragKos(d, buf, n, c);
      for (int k = 0; k < 2; k++) {
        st[ri][k].ekle(c.r[M[k]].var ? c.r[M[k]].sureSn - bt[k] : NAN);
        sd[ri][k].ekle(c.r[M[k]].var ? c.r[M[k]].mesafeM - bd[k] : NAN);
      }
    }
    for (int k = 0; k < 2; k++) {
      printf("  dagilim %2d Hz %-9s sure: ort %+5.1f rms %4.1f max %4.1f ms | mesafe: ort %+5.2f rms %4.2f max %4.2f m\n",
             1000 / per[ri], AD[M[k]], st[ri][k].ort() * 1000, st[ri][k].rms() * 1000, st[ri][k].yuzde(100) * 1000,
             sd[ri][k].ort(), sd[ri][k].rms(), sd[ri][k].yuzde(100));
      snprintf(ad, sizeof(ad), "fren %s %d Hz 1000 kosu max sure hatasi", AD[M[k]], 1000 / per[ri]);
      yakin(ad, st[ri][k].yuzde(100), 0, 0.05, false);
      snprintf(ad, sizeof(ad), "fren %s %d Hz 1000 kosu max mesafe hatasi", AD[M[k]], 1000 / per[ri]);
      yakin(ad, sd[ri][k].yuzde(100), 0, 0.5, false);
    }
  }

  // Kosu bittikten sonra da olcer: profil A kosusu, sonra 9 m/s2 ile durus
  {
    // 0..3 s dur, 4 m/s2 ile 150 km/h'ye, 1 sn sabit, 9 m/s2 ile dur, 3 sn bekle
    double v1 = 150 * KMH, tA = 3.0 + v1 / 4.0, tB = tA + 1.0, tC = tB + v1 / 9.0;
    Parcali q = { 5, { 0, 3.0, tA, tB, tC }, { 0, 0, v1, v1, 0 } };
    AkisAyar a;
    a.sureSn = tC + 3.0;
    a.tohum  = 4242;
    int n = akisUret(buf, 8000, q, a);
    DragOlcer d;
    DragCikti c;
    dragKos(d, buf, n, c);
    printf("  kosu + fren: 0-100 %.3f s (beklenen %.3f), fren 100-0 %.3f s / %.2f m, durum %d, yeniSonuc %d kez\n",
           c.r[P_0_100].sureSn, 100 * KMH / 4, c.r[P_FREN_100_0].sureSn, c.r[P_FREN_100_0].mesafeM, c.durum, c.yeniSay);
    yakin("kosu sonrasi fren 100-0 sure", c.r[P_FREN_100_0].sureSn, 100 * KMH / 9.0, 0.05);
    yakin("kosu sonrasi fren 100-0 mesafe", c.r[P_FREN_100_0].mesafeM, pow(100 * KMH, 2) / 18.0, 0.5);
    dogru("kosu ve fren ayri ayri yeniSonuc verdi (2 kez)", c.yeniSay == 2);
    dogru("kosu sonuclari fren sonrasi da duruyor", c.r[P_0_100].var && c.r[P_201M].var);
  }

  // Hafif yavaslama (fren testi degil) ve arada hizlanma: sonuc yok
  {
    Parcali q = { 4, { 0, 2.0, 2.0 + 100 * KMH / 1.5, 30 }, { 110 * KMH, 110 * KMH, 0, 0 } };   // 1.5 m/s2: 18.5 sn
    AkisAyar a;
    a.sureSn = 25;
    int n = akisUret(buf, 8000, q, a);
    DragOlcer d;
    DragCikti c;
    dragKos(d, buf, n, c);
    dogru("10 sn'den uzun yavaslama fren sonucu vermez", !c.r[P_FREN_100_0].var && !c.r[P_FREN_60_0MPH].var);

    Parcali r = { 6, { 0, 2.0, 3.5, 4.5, 6.0, 10.0 }, { 110 * KMH, 110 * KMH, 70 * KMH, 75 * KMH, 75 * KMH, 0 } };
    n = akisUret(buf, 8000, r, a);
    DragOlcer d2;
    dragKos(d2, buf, n, c);
    dogru("arada 5 km/h hizlanma fren olcumunu iptal eder", !c.r[P_FREN_100_0].var);
  }
}


// ================================================================
//  KOPUKLUK, DURUM, ZAMAN
// ================================================================

static void testKopukluk() {

  baslik("Kosuda kopukluk / gecersiz ornek: sonuc uydurulmaz");

  AkisAyar a;
  a.tohum  = 31337;
  a.sureSn = 20;
  int n = akisUret(buf, 8000, PROFIL_A, a);

  // Ayni akisin kesintisiz hali: kesintiden once biten hedefler aynen kalmali
  DragOlcer tam;
  DragCikti ref;
  dragKos(tam, buf, n, ref);

  // t = TL + 8.0 civari: 0-100 (6.94 s) ve 0-60 bitmis, 201 m (10.03 s) daha yok
  const double tKes = PROFIL_A.TL + 8.0;
  const char  *durumAd[3] = { "700 ms bosluk", "gecersiz ornek", "sAcc 0.8 m/s" };

  for (int tip = 0; tip < 3; tip++) {

    bool gpsYokGoruldu = false;
    DragOlcer d;
    int yeniSay = 0;

    for (int i = 0; i < n; i++) {
      double t = (buf[i].tMs - TABAN) / 1000.0;
      PerfOrnek o = buf[i];
      if (tip == 0 && t > tKes && t < tKes + 0.65) continue;
      if (tip == 1 && fabs(t - tKes) < 0.001) o.gecerli = false;
      if (tip == 2 && fabs(t - tKes) < 0.001) o.sAccMs = 0.8f;
      d.besle(o);
      if (d.yeniSonuc()) yeniSay++;
      if (d.durum() == DRAG_GPS_YOK) gpsYokGoruldu = true;
    }

    printf(" %s:\n", durumAd[tip]);
    yakin("  0-100 korunur (kesintisizle ayni)", d.sonuc(P_0_100).sureSn, ref.r[P_0_100].sureSn, 1e-6);
    yakin("  0-60mph korunur (kesintisizle ayni)", d.sonuc(P_0_60MPH).sureSn, ref.r[P_0_60MPH].sureSn, 1e-6);
    dogru("  201m, 402m, 100-200, 60-130 yok", !d.sonuc(P_201M).var && !d.sonuc(P_402M).var &&
                                               !d.sonuc(P_100_200).var && !d.sonuc(P_60_130MPH).var);
    dogru("  durum BITTI, yeniSonuc bir kez", d.durum() == DRAG_BITTI && yeniSay == 1);
    if (tip > 0) dogru("  gecersiz ornekte durum GPS_YOK", gpsYokGoruldu);
  }

  // 300 ms (10 Hz'de 2 eksik ornek) kosuyu bitirmez, sonuclar yine dogru
  {
    DragOlcer d;
    int yeniSay = 0;
    for (int i = 0; i < n; i++) {
      double t = (buf[i].tMs - TABAN) / 1000.0;
      if (t > tKes + 0.05 && t < tKes + 0.25) continue;     // 2 ornek
      d.besle(buf[i]);
      if (d.yeniSonuc()) yeniSay++;
    }
    printf(" 300 ms bosluk (sinirda, kosu surer; kesintisiz akisla fark):\n");
    for (int mm = 0; mm < 6; mm++) {
      char ad[48];
      snprintf(ad, sizeof(ad), "  %s", AD[mm]);
      yakin(ad, d.sonuc((PerfOlcum)mm).var ? d.sonuc((PerfOlcum)mm).sureSn : NAN, ref.r[mm].sureSn, 0.002);
    }
    dogru("  yeniSonuc bir kez", yeniSay == 1);
  }

  // Kalkis dogrusu kurulmadan (ilk 0.4 s) gecersiz ornek: hic sonuc yok
  {
    DragOlcer d;
    int yeniSay = 0;
    for (int i = 0; i < n; i++) {
      double t = (buf[i].tMs - TABAN) / 1000.0;
      PerfOrnek o = buf[i];
      if (fabs(t - (PROFIL_A.TL + 0.3)) < 0.001) o.gecerli = false;
      d.besle(o);
      if (d.yeniSonuc()) yeniSay++;
    }
    bool hicYok = true;
    for (int mm = 0; mm < P_FREN_100_0; mm++) if (d.sonuc((PerfOlcum)mm).var) hicYok = false;
    dogru("kalkis aninda kopukluk: hic sonuc yok, BITTI", hicYok && d.durum() == DRAG_BITTI && yeniSay == 1);
  }

  // HAZIR'ken 1 sn'den uzun GPS kaybi: yeniden 1 sn durmak gerekir
  {
    DragOlcer d;
    PerfOrnek o = buf[0];
    for (int i = 0; i < 15; i++) { o.tMs = TABAN + i * 100; o.hizMs = 0.02f; d.besle(o); }
    bool hazir1 = d.durum() == DRAG_HAZIR;
    o.tMs = TABAN + 14 * 100 + 1500;       // 1.5 s sessizlik
    d.besle(o);
    bool dur = d.durum() == DRAG_DUR;
    for (int i = 1; i <= 10; i++) { o.tMs = TABAN + 2900 + i * 100; d.besle(o); }
    bool hazir2 = d.durum() == DRAG_HAZIR;
    dogru("HAZIR -> 1.5 s ornek yok -> DUR -> 1 s durunca HAZIR", hazir1 && dur && hazir2);
  }
}


static void testDurumMakinesi() {

  baslik("Durum makinesi");

  DragOlcer d;
  dogru("baslangicta GPS_YOK, sure 0, sonuc yok", d.durum() == DRAG_GPS_YOK && d.gecenSn() == 0 && !d.sonuc(P_0_100).var);
  dogru("gecersiz olcum indeksi bos sonuc", !d.sonuc(P_OLCUM_N).var);

  // Kalkis A, sonra 150 km/h'de birak ve dur, 3 s bekle; sonra kaydirma; sonra 30 km/h'ye cikip birak
  double v1 = 210 * KMH, tA = 3.0 + v1 / 4.0, tB = tA + 0.5, tC = tB + v1 / 8.0, tD = tC + 3.0;
  Parcali q = { 9,
                { 0, 3.0, tA, tB, tC, tD, tD + 0.4, tD + 0.8, tD + 4.0 },
                { 0, 0,   v1, v1, 0,  0,  3 * KMH,  0,        0 } };
  AkisAyar a;
  a.sureSn = tD + 4.0;
  a.tohum  = 5;
  int n = akisUret(buf, 8000, q, a);

  DragBeklenen b;
  dragBeklenen(PROFIL_A, false, b);

  bool dur = false, hazir = false, olcuyor = false, bitti = false, hazirSonra = false;
  bool canliOk = true, iptalOk = true, iptalGoruldu = false;
  int  yeniSay = 0, yeniSay2 = 0;
  float bitisGecen = -1;

  for (int i = 0; i < n; i++) {
    double t = (buf[i].tMs - TABAN) / 1000.0;
    d.besle(buf[i]);
    DragDurum s = d.durum();
    if (t < 0.95 && s == DRAG_DUR) dur = true;
    if (t > 1.05 && t < 3.0 && s != DRAG_HAZIR) hazir = false;
    else if (t > 1.05 && t < 3.0) hazir = true;
    if (t > 3.5 && t < 10 && s == DRAG_OLCUYOR) olcuyor = true;
    if (fabs(t - 8.0) < 0.001 && fabs(d.gecenSn() - 5.0) > 0.05) canliOk = false;    // canli sure
    if (d.yeniSonuc()) {
      yeniSay++;
      if (yeniSay == 1) { bitti = s == DRAG_BITTI; bitisGecen = d.gecenSn(); }
      if (d.yeniSonuc()) yeniSay2++;     // ikinci cagri false olmali
    }
    if (t > tC + 1.2 && t < tD && s == DRAG_HAZIR) hazirSonra = true;
    if (t > tD + 0.1 && t < tD + 0.9 && s == DRAG_OLCUYOR) iptalGoruldu = true;
    if (t > tD + 1.0 && t < tD + 1.7 && s != DRAG_DUR) iptalOk = false;
  }

  dogru("durmaya baslayinca DUR", dur);
  dogru("1 s durunca HAZIR", hazir);
  dogru("kalkista OLCUYOR", olcuyor);
  dogru("canli sure (t = 5 s) dogru", canliOk);
  dogru("kosu bitince BITTI, yeniSonuc bir kez true", bitti && yeniSay2 == 0);
  // tum hedefler (130 mph 14.53 s) olculunce biter: gosterilen sure son hedefin
  // (130 mph) baslangictan ani = 0-60 + 60-130
  yakin("BITTI'de gecenSn = 0-60mph + 60-130mph", bitisGecen,
        d.sonuc(P_0_60MPH).sureSn + d.sonuc(P_60_130MPH).sureSn, 1e-4);
  yakin("  ve analitik 130 mph anina yakin (gurultulu tek kosu)", bitisGecen, b.son, 0.06);
  dogru("durunca yeniden HAZIR", hazirSonra);
  dogru("kaydirma (3 km/h) kalkis gibi basladi", iptalGoruldu);
  dogru("kaydirma iptal: DUR, sonra 1 s'de HAZIR", iptalOk && d.durum() == DRAG_HAZIR);
  dogru("kaydirma sonrasi onceki sonuclar geri geldi", d.sonuc(P_0_100).var && d.sonuc(P_402M).var);
  dogru("kaydirma yeniSonuc vermedi (kosu + fren: 2)", yeniSay == 2);

  // Hareketliyken HAZIR olmaz
  {
    Parcali m = { 2, { 0, 10 }, { 50 * KMH, 50 * KMH } };
    AkisAyar a2;
    a2.sureSn = 10;
    int n2 = akisUret(buf2, 8000, m, a2);
    DragOlcer d2;
    bool hep = true;
    for (int i = 0; i < n2; i++) { d2.besle(buf2[i]); if (d2.durum() != DRAG_DUR) hep = false; }
    dogru("sabit 50 km/h'de hep DUR", hep);
  }

  // Kalkis, 30 km/h, gaz birakildi (10 km/h dusus): sonucsuz BITTI
  {
    Parcali m = { 5, { 0, 3.0, 5.0, 7.0, 12.0 }, { 0, 0, 30 * KMH, 15 * KMH, 0 } };
    AkisAyar a2;
    a2.sureSn = 12;
    int n2 = akisUret(buf2, 8000, m, a2);
    DragOlcer d2;
    DragCikti c;
    dragKos(d2, buf2, n2, c);
    bool hicYok = true;
    for (int mm = 0; mm < P_FREN_100_0; mm++) if (c.r[mm].var) hicYok = false;
    dogru("30 km/h'de birakilan kosu: sonucsuz bitti, yeniSonuc 1", hicYok && c.yeniSay == 1);
  }

  // sifirla: sonuclar gider, rollout ayari kalir
  {
    DragOlcer d2;
    d2.rollout(true);
    AkisAyar a2;
    a2.sureSn = 20;
    int n2 = akisUret(buf2, 8000, PROFIL_A, a2);
    for (int i = 0; i < n2; i++) d2.besle(buf2[i]);
    double once = d2.sonuc(P_0_100).sureSn;
    d2.sifirla();
    bool temiz = d2.durum() == DRAG_GPS_YOK && !d2.sonuc(P_0_100).var && !d2.yeniSonuc();
    for (int i = 0; i < n2; i++) d2.besle(buf2[i]);
    dogru("sifirla: sonuclar silindi, rollout ayari kaldi", temiz && fabs(d2.sonuc(P_0_100).sureSn - once) < 1e-6);
  }
}


static void testHaftaDonusu() {

  baslik("iTOW hafta donusu ve tekrar / sirasi bozuk ornekler");

  AkisAyar a;
  a.tohum  = 2024;
  a.sureSn = 25;
  int n = akisUret(buf, 8000, PROFIL_B, a);
  DragOlcer d1;
  DragCikti c1;
  dragKos(d1, buf, n, c1);

  a.taban = HAFTA - 6000;        // kalkistan 3 s sonra iTOW sifira doner
  n = akisUret(buf2, 8000, PROFIL_B, a);
  DragOlcer d2;
  DragCikti c2;
  dragKos(d2, buf2, n, c2);

  double enBuyuk = 0;
  bool   hepsi   = true;
  for (int m = 0; m < P_FREN_100_0; m++) {
    if (!c1.r[m].var || !c2.r[m].var) hepsi = false;
    double f = fabs(c1.r[m].sureSn - c2.r[m].sureSn);
    if (f > enBuyuk) enBuyuk = f;
  }
  printf("  donuslu ve donussuz akis farki en cok %.2g s\n", enBuyuk);
  dogru("hafta donusu sonuclari degistirmez", hepsi && enBuyuk < 1e-5);

  // Her ornek iki kez, her 7. ornekten sonra 3 ornek onceki tekrar
  int k = 0;
  for (int i = 0; i < n && k < 7990; i++) {
    buf[k++] = buf2[i];
    buf[k++] = buf2[i];
    if (i % 7 == 0 && i >= 3) buf[k++] = buf2[i - 3];
  }
  DragOlcer d3;
  DragCikti c3;
  dragKos(d3, buf, k, c3);
  enBuyuk = 0;
  for (int m = 0; m < P_FREN_100_0; m++) {
    double f = fabs(c3.r[m].sureSn - c2.r[m].sureSn);
    if (!(f <= enBuyuk)) enBuyuk = f;
  }
  dogru("tekrar ve geri giden ornekler yok sayilir (sonuc ayni)", enBuyuk < 1e-6 && c3.yeniSay == c2.yeniSay);
}


// ================================================================
//  G-METRE
// ================================================================

// Akisi besle; [t1, t2] araligindaki anlik degerlerin ortalamasi ve standart sapmasi
struct GOzet {
  double ileriOrt, yanalOrt, ileriSd, yanalSd;
  int    n;
};

static void gKos(GMetre &g, const PerfOrnek *o, int n, uint32_t taban, double t1, double t2, GOzet &z) {
  double si = 0, sy = 0, si2 = 0, sy2 = 0;
  int    c  = 0;
  for (int i = 0; i < n; i++) {
    g.besle(o[i]);
    double t = (double)((o[i].tMs + HAFTA - taban) % HAFTA) / 1000.0;
    if (t >= t1 && t <= t2) {
      GDeger v = g.anlik();
      si += v.ileri; sy += v.yanal; si2 += v.ileri * v.ileri; sy2 += v.yanal * v.yanal;
      c++;
    }
  }
  z.n        = c;
  z.ileriOrt = si / c;
  z.yanalOrt = sy / c;
  z.ileriSd  = sqrt(fabs(si2 / c - z.ileriOrt * z.ileriOrt));
  z.yanalSd  = sqrt(fabs(sy2 / c - z.yanalOrt * z.yanalOrt));
}

static void testGMetre() {

  baslik("G-metre");

  const double gYanal = 15.0 * 15.0 / 50.0 / GRAV;
  printf("  beklenen daire yanal ivmesi: %.4f g\n", gYanal);

  const int per[2] = { 100, 200 };

  for (int ri = 0; ri < 2; ri++) {

    for (int gur = 0; gur < 2; gur++) {

      double sigma = gur ? 0.05 : 0.0;
      double tolO  = gur ? 0.01 : 0.003;   // ortalama icin
      char   ad[96];

      // 30 m/s'den 0.5 g frenleme, yon 30 derece
      Parcali f = { 4, { 0, 2.0, 2.0 + 30.0 / (0.5 * GRAV), 12 }, { 30, 30, 0, 0 } };
      AkisAyar a;
      a.periyotMs = per[ri];
      a.sigma     = sigma;
      a.sureSn    = 10;
      a.tohum     = 61 + ri;
      int n = akisUret(buf, 8000, f, a);
      GMetre g;
      GOzet  z;
      gKos(g, buf, n, TABAN, 3.0, 7.5, z);
      snprintf(ad, sizeof(ad), "%d Hz %s: 0.5 g fren ileri (ort)", 1000 / per[ri], gur ? "gurultulu" : "temiz");
      yakin(ad, z.ileriOrt, -0.5, tolO);
      snprintf(ad, sizeof(ad), "%d Hz %s: 0.5 g fren yanal (ort)", 1000 / per[ri], gur ? "gurultulu" : "temiz");
      yakin(ad, z.yanalOrt, 0, tolO);
      if (gur) printf("       anlik degerin sapmasi: ileri %.3f g, yanal %.3f g; maxFren %.3f\n", z.ileriSd, z.yanalSd, g.maxFren());
      else {
        snprintf(ad, sizeof(ad), "%d Hz temiz: maxFren", 1000 / per[ri]);
        yakin(ad, g.maxFren(), 0.5, 0.005);
        dogru("  durunca ileri 0'a iner, maxIvme ~0", fabs(g.anlik().ileri) < 0.01 && g.maxIvme() < 0.01);
      }

      // Daire r = 50 m, 15 m/s, saat yonu ve tersi
      for (int cw = 1; cw >= 0; cw--) {
        DaireAyar d;
        d.r = 50; d.v = 15; d.cw = cw == 1; d.phi0Der = 200;
        d.periyotMs = per[ri]; d.sureSn = 20; d.sigmaV = sigma; d.tohum = 71 + ri * 2 + cw;
        n = daireUret(buf, 8000, d);
        GMetre g2;
        gKos(g2, buf, n, TABAN, 2.0, 20.0, z);
        double bek = cw ? gYanal : -gYanal;
        snprintf(ad, sizeof(ad), "%d Hz %s: daire %s yanal (ort)", 1000 / per[ri], gur ? "gurultulu" : "temiz",
                 cw ? "saat yonu" : "saat tersi");
        yakin(ad, z.yanalOrt, bek, tolO);
        snprintf(ad, sizeof(ad), "%d Hz %s: daire %s ileri (ort)", 1000 / per[ri], gur ? "gurultulu" : "temiz",
                 cw ? "saat yonu" : "saat tersi");
        yakin(ad, z.ileriOrt, 0, tolO);
        if (!gur) {
          snprintf(ad, sizeof(ad), "%d Hz temiz: daire %s anlik yanal", 1000 / per[ri], cw ? "saat yonu" : "saat tersi");
          yakin(ad, g2.anlik().yanal, bek, 0.003);
          snprintf(ad, sizeof(ad), "%d Hz temiz: %s", 1000 / per[ri], cw ? "maxSag" : "maxSol");
          yakin(ad, cw ? g2.maxSag() : g2.maxSol(), gYanal, 0.003);
          dogru("  karsi taraf maksimumu ~0", (cw ? g2.maxSol() : g2.maxSag()) < 0.003);
        }
        else {
          printf("       anlik degerin sapmasi: yanal %.3f g\n", z.yanalSd);
        }
      }
    }
  }

  // 2 m/s altinda yanal 0
  {
    DaireAyar d;
    d.r = 4; d.v = 1.5; d.sureSn = 10;
    int n = daireUret(buf, 8000, d);
    GMetre g;
    double enBuyuk = 0;
    for (int i = 0; i < n; i++) { g.besle(buf[i]); if (fabs(g.anlik().yanal) > enBuyuk) enBuyuk = fabs(g.anlik().yanal); }
    dogru("1.5 m/s'de (2 m/s alti) yanal hep 0", enBuyuk == 0);
  }

  // Uzun ara (0.6 s) ve gecersiz ornek: deger sifirlanir, sicrama yok
  {
    DaireAyar d;
    d.r = 50; d.v = 15; d.sureSn = 10;
    int n = daireUret(buf, 8000, d);
    GMetre g;
    double enBuyuk = 0;
    bool   sifirlandi = false;
    for (int i = 0; i < n; i++) {
      if (i >= 40 && i < 46) continue;                     // 0.6 s bosluk
      PerfOrnek o = buf[i];
      if (i == 70) o.gecerli = false;
      g.besle(o);
      if (i == 46 || i == 70) sifirlandi = g.anlik().yanal == 0;
      if (fabs(g.anlik().yanal) > enBuyuk) enBuyuk = fabs(g.anlik().yanal);
    }
    dogru("0.6 s bosluk / gecersiz ornek: anlik 0, sicrama yok", sifirlandi && enBuyuk < gYanal + 0.01);
    g.sifirla();
    dogru("sifirla maksimumlari siler", g.maxSag() == 0 && g.maxSol() == 0 && g.maxIvme() == 0 && g.maxFren() == 0);
  }
}


// ================================================================
//  TUR
// ================================================================

struct TurOzet {
  int    tur;
  double enBuyukHata;
  int    yeniSay;
};

// Akisi besle; 'koyIdx' orneginde cizgiyi koy; tamamlanan turlari beklenenle karsilastir
static void turKos(TurOlcer &tr, const PerfOrnek *o, int n, int koyIdx, double bekTur, TurOzet &z) {
  z.tur = 0;
  z.enBuyukHata = 0;
  z.yeniSay = 0;
  for (int i = 0; i < n; i++) {
    tr.besle(o[i]);
    if (i == koyIdx) tr.cizgiKoy(o[i]);
    if (tr.yeniTur()) {
      z.yeniSay++;
      double h = fabs(tr.sonTurSn() - bekTur);
      if (!(h <= z.enBuyukHata)) z.enBuyukHata = h;
    }
  }
  z.tur = tr.turSayisi();
}

static void testTur() {

  baslik("Tur zamani: r = 100 m daire, 20 m/s");

  const double bek = 2.0 * PI_ * 100.0 / 20.0;
  printf("  beklenen tur: %.4f s\n", bek);

  // Temiz, 10 Hz ve 5 Hz, saat yonu ve tersi
  for (int ri = 0; ri < 2; ri++) {
    for (int cw = 1; cw >= 0; cw--) {
      DaireAyar d;
      d.cw = cw == 1; d.phi0Der = 30; d.periyotMs = ri ? 200 : 100; d.sureSn = 5 * bek + 3;
      int n = daireUret(buf, 8000, d);
      TurOlcer tr;
      TurOzet  z;
      turKos(tr, buf, n, 7, bek, z);
      char ad[80];
      snprintf(ad, sizeof(ad), "%d Hz %s: 5 tur, en buyuk tur hatasi", ri ? 5 : 10, cw ? "saat yonu" : "saat tersi");
      yakin(ad, z.enBuyukHata, 0, 0.05);
      dogru("  5 tur, yeniTur 5 kez", z.tur == 5 && z.yeniSay == 5);
      if (ri == 0 && cw == 1) {
        yakin("  enIyiTurSn", tr.enIyiTurSn(), bek, 0.05);
        dogru("  farkSn ~0 ve TURDA", fabs(tr.farkSn()) < 0.01 && tr.durum() == TUR_TURDA);
      }
    }
  }

  // Gurultulu konum (0.3 m) ve hiz, hafta donusuyle
  {
    DaireAyar d;
    d.phi0Der = 75; d.sureSn = 6 * bek; d.sigmaP = 0.3; d.sigmaV = 0.05; d.tohum = 1234;
    d.taban = HAFTA - 50000;
    int n = daireUret(buf, 8000, d);
    TurOlcer tr;
    TurOzet  z;
    turKos(tr, buf, n, 12, bek, z);
    yakin("gurultulu (konum 0.3 m), hafta donuslu: en buyuk tur hatasi", z.enBuyukHata, 0, 0.05);
    dogru("  5 tur", z.tur == 5);
  }

  // Ters yonde gecisler sayilmaz: cizgi saat yonunde konur, araba saat tersine doner
  {
    DaireAyar d;
    d.cw = true; d.phi0Der = 30; d.sureSn = 2;
    int n = daireUret(buf, 8000, d);
    TurOlcer tr;
    for (int i = 0; i < n; i++) tr.besle(buf[i]);
    bool koydu = tr.cizgiKoy(buf[n - 1]);
    // ayni noktadan saat tersine
    double phiSon = 30.0 - (20.0 / 100.0) * 2.0 * 180.0 / PI_;
    DaireAyar e;
    e.cw = false; e.phi0Der = phiSon; e.ilkMs = 100; e.sureSn = 3 * bek; e.taban = TABAN + 2000;
    int m = daireUret(buf2, 8000, e);
    for (int i = 0; i < m; i++) tr.besle(buf2[i]);
    dogru("ters yonde 3 gecis: tur sayilmaz", koydu && tr.turSayisi() == 0 && tr.durum() == TUR_TURDA);
  }

  // Cizgi 30 m: 20 m disaridan gecen sayilmaz, 10 m iceriden gecen sayilir
  {
    DaireAyar d;
    d.cw = true; d.phi0Der = 30; d.sureSn = 1;
    daireUret(buf, 8000, d);                  // 11 ornek; cizgi 5.'de
    TurOlcer t1, t2;
    t1.cizgiKoy(buf[5]);
    t2.cizgiKoy(buf[5]);
    double phi5 = 30.0 - (20.0 / 100.0) * 0.5 * 180.0 / PI_;
    DaireAyar e;
    e.cw = true; e.phi0Der = phi5 + 1.0; e.ilkMs = 600; e.sureSn = 3 * bek;
    e.r = 120; e.v = 24;          // ayni acisal hiz
    int m = daireUret(buf2, 8000, e);
    for (int i = 0; i < m; i++) t1.besle(buf2[i]);
    e.r = 110; e.v = 22;
    m = daireUret(buf2, 8000, e);
    for (int i = 0; i < m; i++) t2.besle(buf2[i]);
    dogru("cizgi noktasindan 20 m uzaktan gecis sayilmaz", t1.turSayisi() == 0);
    dogru("10 m uzaktan gecis sayilir (2 tur)", t2.turSayisi() == 2);
  }

  // 10 sn kurali: 7 sn'lik kucuk daire -> turlar 14 sn
  {
    DaireAyar d;
    d.r = 20.0 * 7.0 / (2.0 * PI_); d.v = 20; d.phi0Der = 10; d.sureSn = 60;
    int n = daireUret(buf, 8000, d);
    TurOlcer tr;
    TurOzet  z;
    turKos(tr, buf, n, 3, 14.0, z);
    yakin("7 sn'lik daire: 10 sn'den yakin gecis atlanir, tur 14 sn", tr.sonTurSn(), 14.0, 0.05);
    dogru("  4 tur", z.tur == 4);
  }

  // cizgi() / cizgiYukle: BEKLIYOR, ilk gecis turu baslatir
  {
    DaireAyar d;
    d.phi0Der = 30; d.sureSn = 3 * bek + 2;
    int n = daireUret(buf, 8000, d);
    TurOlcer kaynak;
    kaynak.besle(buf[0]);
    kaynak.cizgiKoy(buf[0]);
    double la, lo;
    float  yon;
    bool   var = kaynak.cizgi(la, lo, yon);
    printf("  cizgi: %.7f %.7f yon %.2f derece\n", la, lo, yon);

    TurOlcer tr;
    bool bos = tr.durum() == TUR_GPS_YOK && !tr.cizgi(la, lo, yon) && isnan(tr.sonTurSn()) && isnan(tr.farkSn());
    tr.cizgiYukle(la, lo, yon);
    bool bekliyor = false, basladi = false;
    TurOzet z;
    z.tur = 0; z.enBuyukHata = 0; z.yeniSay = 0;
    for (int i = 1; i < n; i++) {
      tr.besle(buf[i]);
      if (i == 5) bekliyor = tr.durum() == TUR_BEKLIYOR && tr.anlikTurSn() == 0;
      if (tr.durum() == TUR_TURDA) basladi = true;
      if (tr.yeniTur()) { double h = fabs(tr.sonTurSn() - bek); if (h > z.enBuyukHata) z.enBuyukHata = h; }
    }
    dogru("cizgi() kaydi var, yeni olcer bos", var && bos);
    dogru("cizgiYukle sonrasi BEKLIYOR, gecisle TURDA", bekliyor && basladi);
    dogru("  ilk gecis turu baslatir: 3 turdan 2 tamamlanir", tr.turSayisi() == 2);
    yakin("  yuklenen cizgiyle tur hatasi", z.enBuyukHata, 0, 0.05);
    tr.sifirla();
    dogru("sifirla: cizgi ve turlar silindi", tr.durum() == TUR_CIZGI_YOK && tr.turSayisi() == 0 && !tr.cizgi(la, lo, yon));
  }

  // Turda 2 sn'den uzun GPS kesintisi: tur gecersiz, sonraki gecis yeniden baslatir
  {
    DaireAyar d;
    d.phi0Der = 30; d.sureSn = 4 * bek;
    int n = daireUret(buf, 8000, d);
    TurOlcer tr;
    int yeni = 0;
    bool bekledi = false;
    for (int i = 0; i < n; i++) {
      if (i > 100 && i < 130) continue;                 // 3 s kesinti (ilk turda)
      tr.besle(buf[i]);
      if (i == 0) tr.cizgiKoy(buf[0]);
      if (i == 130 && tr.durum() == TUR_BEKLIYOR) bekledi = true;
      if (tr.yeniTur()) yeni++;
    }
    dogru("3 s kesinti: tur gecersiz (BEKLIYOR), sonra 2 tur", bekledi && tr.turSayisi() == 2 && yeni == 2);
  }

  // Yavas ya da gecersiz ornekte cizgi konmaz
  {
    TurOlcer tr;
    PerfOrnek o = buf[0];
    o.velN = 1.0f; o.velE = 1.0f; o.hizMs = 1.41f;
    bool yavas = tr.cizgiKoy(o);
    o = buf[0];
    o.gecerli = false;
    bool gecersiz = tr.cizgiKoy(o);
    dogru("3 m/s alti ya da gecersiz ornekte cizgiKoy false", !yavas && !gecersiz && tr.durum() == TUR_GPS_YOK);
  }
}


int main() {

  testDragTemiz();
  testDragGurultulu();
  testDragMonteCarlo();
  testRollout();
  testFren();
  testKopukluk();
  testDurumMakinesi();
  testHaftaDonusu();
  testGMetre();
  testTur();

  printf("\n%d kontrol, %d hata\n", kontrolSay, hataSay);
  return hataSay ? 1 : 0;
}
