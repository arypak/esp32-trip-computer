// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// SparkPerf: aciklama ve API SparkPerf.h'da.

#include "SparkPerf.h"

#include <math.h>
#include <string.h>

namespace {

// ---------------- ORTAK ----------------

const uint32_t HAFTA_MS    = 604800000UL;   // iTOW burada sifira doner
const int32_t  GERI_MAX_MS = 5000;          // bundan az geri giden ornek sirasi bozuk: yok say;
                                            // daha fazlasi saat sicramasi: zincir bastan
const float    KMH         = 1.0f / 3.6f;   // km/h -> m/s
const float    MPH         = 0.44704f;      // mph -> m/s
const float    G           = 9.80665f;
const float    SACC_MAX    = 0.5f;          // m/s; hiz dogrulugu bundan kotuyse ornek gecersiz
const double   PI_D        = 3.14159265358979323846;


// yeni - eski (ms), hafta donusune dayanikli: (-hafta/2, hafta/2]
int32_t zamanFarkMs(uint32_t yeni, uint32_t eski) {
  int32_t d = (int32_t)(yeni % HAFTA_MS) - (int32_t)(eski % HAFTA_MS);
  if (d >   (int32_t)(HAFTA_MS / 2)) d -= (int32_t)HAFTA_MS;
  if (d <= -(int32_t)(HAFTA_MS / 2)) d += (int32_t)HAFTA_MS;
  return d;
}

// ms -> s (kisa araliklar, float'a tam sigar)
float sn(int32_t ms) {
  return (float)ms * 0.001f;
}


// Yeni ornegin zamani oncekine gore
enum ZamanDurum : uint8_t { Z_SIRADA, Z_YOKSAY, Z_SICRAMA };

ZamanDurum zamanDurum(int32_t dtMs) {
  if (dtMs > 0)            return Z_SIRADA;
  if (dtMs > -GERI_MAX_MS) return Z_YOKSAY;     // ayni ya da biraz eski ornek
  return Z_SICRAMA;
}


bool ornekIyi(const PerfOrnek &o) {
  return o.gecerli && o.sAccMs <= SACC_MAX && isfinite(o.hizMs) && o.hizMs >= 0;
}


// ---------------- DRAG ----------------

const int32_t KOPUK_MS       = 300;          // kosuda / frende / durma sayacinda en uzun ara
const int32_t KAYIP_MS       = 1000;         // bundan uzun ara GPS kaybi: HAZIR da biter
const float   V_DURGUN       = 0.5f * KMH;   // suzulmus hiz bunun altindaysa duruyor
const float   DURGUN_TAU     = 0.3f;         // s; durma icin hiz suzgeci (tek ornekli gurultu
                                             // sicramasi 1 sn'lik sayaci bozmasin)
const int32_t DURGUN_MS      = 1000;         // HAZIR icin bu kadar durmali
const float   V_KALKIS       = 1.5f * KMH;   // HAZIR'dan sonra bunu asan ilk ornek kalkis
const float   V_HAREKET      = 0.72f * KMH;  // kalkistan hemen onceki ornek bunun ustundeyse
                                             // ve kalkis dogrusuna uyuyorsa o da girer
const float   ON_UYUM        = 0.15f;        // m/s; onceki ornegin dogrudan en cok sapmasi
                                             // (duruyorken gurultu sicramasi girmesin)
const float   KALKIS_PENCERE = 0.58f;        // s; kalkis orneginden sonra dogru icin bu kadar...
const uint8_t KALKIS_MIN_N   = 3;            // ...ve en az bu kadar ornek (iki hizda da 0.6 sn:
                                             // 10 Hz'de 7, 5 Hz'de 4 ornek)
const float   A_MIN          = 1.0f;         // m/s2, kalkis dogrusu egimi icin sinirlar
const float   A_MAX          = 15.0f;
const float   A_TAHMIN       = 3.0f;         // tek ornekle canli sure tahmini
const float   ROLLOUT_M      = 0.3048f;      // 1 ft
const float   DUSUS          = 10.0f * KMH;  // kosu maksimumundan bu kadar dusunce kosu biter
const float   KOSU_MAX_SN    = 60.0f;

// Hiz esikleri: hizBitti bitleri bu sirada
const float   HIZ_ESIK[4]    = { 100.0f * KMH, 60.0f * MPH, 200.0f * KMH, 130.0f * MPH };
const float   MESAFE[2]      = { 201.168f, 402.336f };      // 1/8 ve 1/4 mil
const uint8_t HIZ_TUMU       = 0x0F;
const uint8_t YOL_TUMU       = 0x03;

const float   FREN_ESIK[2]   = { 100.0f * KMH, 60.0f * MPH };
const PerfOlcum FREN_OLCUM[2] = { P_FREN_100_0, P_FREN_60_0MPH };
const float   V_FREN_DUR     = 1.0f * KMH;   // bunun alti durdu
const float   FREN_ARTIS     = 2.0f * KMH;   // en dusukten bu kadar hizlanma olcumu iptal eder
const float   FREN_MAX_SN    = 10.0f;        // daha uzun suren yavaslama fren testi degil
const float   FREN_A_MIN     = 0.5f;         // m/s2, duruma uzatmada en kucuk yavaslama

const PerfSonuc BOS = { false, 0, 0, 0 };


// Hiz ta..ta+dt arasinda dogrusal (va -> vb): ta'dan 'yol' metre gidilen
// ana kadar gecen sure (yamuk integralinin tersi). Kok, va ~ 0 ve
// yavaslamada da kararli bicimde.
float segSure(float va, float vb, float dt, float yol) {
  if (yol <= 0) return 0;
  float k    = (vb - va) / dt;
  float disk = va * va + 2.0f * k * yol;
  if (disk < 0) disk = 0;
  float pay  = va + sqrtf(disk);
  float tau  = pay > 1e-6f ? 2.0f * yol / pay : dt;
  return tau > dt ? dt : tau;
}

// Ayni dogrusal hizla ta'dan tau sure sonra gidilen yol
float segYol(float va, float vb, float dt, float tau) {
  return va * tau + 0.5f * (vb - va) / dt * tau * tau;
}


// ---------------- G-METRE ----------------

const float   G_TAU      = 0.2f;     // s, suzgec zaman sabiti
const int32_t G_DT_MIN   = 40;       // ms
const int32_t G_DT_MAX   = 500;
const float   G_V_YON    = 2.0f;     // m/s; altinda yon tutulur, yanal 0
const float   G_V_DURGUN = 0.5f;     // m/s; iki ornek de altindaysa arac duruyor


// ---------------- TUR ----------------

const float   TUR_V_MIN     = 3.0f;           // m/s, cizgi koymak icin
const float   CIZGI_YARIM   = 15.0f;          // m, cizginin iki yani
const float   TUR_MIN_SN    = 10.0f;          // oncekinden yakin gecis yok sayilir
const int32_t TUR_BOSLUK_MS = 2000;           // ornekler arasi bundan uzunsa tur gecersiz
const double  M_DERECE      = 6371000.0 * PI_D / 180.0;   // m / derece (ortalama yaricap)

}  // namespace


// ================================================================
//  DragOlcer
// ================================================================

void DragOlcer::rollout(bool acik) {
  rolloutAcik = acik;
}


DragDurum DragOlcer::durum() const {
  return gpsIyi ? faz : DRAG_GPS_YOK;
}


float DragOlcer::hizKmh() const {
  return sonHiz * 3.6f;
}


const PerfSonuc &DragOlcer::sonuc(PerfOlcum m) const {
  return m < P_OLCUM_N ? sonuclar[m] : BOS;
}


bool DragOlcer::yeniSonuc() {
  bool r = yeni;
  yeni = false;
  return r;
}


void DragOlcer::sifirla() {
  bool r = rolloutAcik;
  *this = DragOlcer();
  rolloutAcik = r;
}


float DragOlcer::gecenSn() const {

  if (faz == DRAG_BITTI) return bitisSn;
  if (faz != DRAG_OLCUYOR) return 0;

  float bas;
  if (basladi) {
    bas = basT;
  }
  else if (fitTamam) {
    return 0;                                  // rollout'un 1 ft'i henuz gidilmedi
  }
  else {
    // Kalkis dogrusu daha kurulmadi: gecici tahmin (rollout: sabit ivmeyle 1 ft)
    float a;
    bas = kalkisTahmin(fitOn, &a);
    if (kRollout) bas += sqrtf(2.0f * ROLLOUT_M / (a < A_MIN ? A_MIN : (a > A_MAX ? A_MAX : a)));
  }

  float g = sonT - bas;
  return g > 0 ? g : 0;
}


// Zincir koptu: suren kosu orada biter, fren olcumu ve durma sayaci silinir.
// GPS kaybinda (gecersiz ornek, 1 sn'den uzun ara) HAZIR da duser.
void DragOlcer::kopuk(bool gpsKayip) {
  if (faz == DRAG_OLCUYOR) kosuBitir();
  if (gpsKayip && faz == DRAG_HAZIR) faz = DRAG_DUR;
  durgunVar   = false;
  fren[0].faz = 0;
  fren[1].faz = 0;
  oncekiVar   = false;
  gecmisN     = 0;
}


void DragOlcer::besle(const PerfOrnek &o) {

  if (!ornekIyi(o)) {
    gpsIyi = false;
    kopuk(true);
    return;
  }

  int32_t dtMs = 0;

  if (oncekiVar) {
    dtMs = zamanFarkMs(o.tMs, oncekiT);
    ZamanDurum z = zamanDurum(dtMs);
    if (z == Z_YOKSAY) return;
    if (z == Z_SICRAMA || dtMs > KAYIP_MS) kopuk(true);
    else if (dtMs > KOPUK_MS)              kopuk(false);
  }

  bool  surekli = oncekiVar;
  float v       = o.hizMs;

  gpsIyi = true;
  sonHiz = v;

  if (surekli) {
    float dt = sn(dtMs);
    suzHiz += dt / (DURGUN_TAU + dt) * (v - suzHiz);
  }
  else {
    suzHiz = v;
  }

  for (uint8_t i = 0; i < 2; i++) frenGuncelle(i, surekli, o.tMs, v, dtMs);

  switch (faz) {

    case DRAG_DUR:
    case DRAG_BITTI:
      if (suzHiz < V_DURGUN && v < V_KALKIS) {
        if (!durgunVar) {
          durgunVar = true;
          durgunT   = o.tMs;
        }
        else if (zamanFarkMs(o.tMs, durgunT) >= DURGUN_MS) {
          faz       = DRAG_HAZIR;
          durgunVar = false;
        }
      }
      else {
        durgunVar = false;
      }
      break;

    case DRAG_HAZIR:
      if (v >= V_KALKIS) kalkis(o.tMs, v);
      break;

    case DRAG_OLCUYOR:
      kosuOrnek(o.tMs, v);     // kopukluk olsaydi kosu bitmis olurdu: surekli
      break;

    default:
      break;
  }

  oncekiVar = true;
  oncekiT   = o.tMs;
  oncekiV   = v;

  // Son iki ornek (kalkistan onceki yavas hareket icin)
  gecmisT[0] = gecmisT[1];
  gecmisV[0] = gecmisV[1];
  gecmisT[1] = o.tMs;
  gecmisV[1] = v;
  if (gecmisN < 2) gecmisN++;
}


// ---------------- kosu ----------------

void DragOlcer::kalkis(uint32_t tMs, float v) {

  memcpy(yedek, sonuclar, sizeof(yedek));
  for (uint8_t i = 0; i < P_FREN_100_0; i++) sonuclar[i] = BOS;

  faz      = DRAG_OLCUYOR;
  kosuT    = tMs;
  kRollout = rolloutAcik;
  fitTamam = false;

  // Kalkis orneginden hemen onceki yavas hareketli ornekler (V_HAREKET
  // ustu) aday olarak dizinin basina: t0'a en yakin onlar. Dogruya uyup
  // uymadiklari kalkisBul'da denetlenir. gecmis kalkis ornegini henuz
  // icermiyor (besle sonunda eklenir).
  uint8_t on = 0;
  while (on < gecmisN && gecmisV[1 - on] >= V_HAREKET) on++;
  fitN = 0;
  for (uint8_t i = on; i > 0; i--) {
    fitT[fitN] = sn(zamanFarkMs(gecmisT[2 - i], tMs));
    fitV[fitN] = gecmisV[2 - i];
    fitN++;
  }
  fitOn = fitN;
  fitT[fitN] = 0;
  fitV[fitN] = v;
  fitN++;

  t0       = 0;
  basladi  = false;
  basT     = 0;
  basYol   = 0;
  yol      = 0;
  sonT     = 0;
  sonV     = v;
  vMax     = v;
  hizBitti = 0;
  yolBitti = 0;
  bitisSn  = 0;
}


void DragOlcer::kosuOrnek(uint32_t tMs, float v) {

  float t = sn(zamanFarkMs(tMs, kosuT));

  if (v > vMax) vMax = v;

  if (!fitTamam) {
    fitT[fitN] = t;
    fitV[fitN] = v;
    fitN++;
    if ((fitN - fitOn >= KALKIS_MIN_N && t >= KALKIS_PENCERE) || fitN >= KALKIS_MAX_N) {
      kalkisBul();
      fitTamam = true;
    }
  }
  else {
    kosuSegment(sonT, sonV, t, v);
  }

  sonT = t;
  sonV = v;

  if (fitTamam && hizBitti == HIZ_TUMU && yolBitti == YOL_TUMU) { kosuBitir(); return; }
  if (vMax - v > DUSUS)                                           { kosuBitir(); return; }

  // Maksimum 11.5 km/h'yi gecmeden yeniden durdu: yanlis kalkis / kaydirma
  if (v < V_KALKIS) {
    kosuIptal();
    if (v < V_DURGUN) {
      durgunVar = true;
      durgunT   = tMs;
    }
    return;
  }

  if (t - t0 > KOSU_MAX_SN) kosuBitir();
}


// fit[bas..fitN) orneklerine en kucuk karelerle v = a (t - t0); egim ve
// sonuc makul sinirlarda tutulur. Tek ornekte tipik ivmeyle tahmin.
float DragOlcer::kalkisTahmin(uint8_t bas, float *egim) const {

  float enGec   = fitT[bas] - fitV[bas] / A_MAX;
  float enErken = fitT[bas] - fitV[bas] / A_MIN;
  float t       = fitT[bas] - fitV[bas] / A_TAHMIN;
  float a       = A_TAHMIN;
  uint8_t n     = (uint8_t)(fitN - bas);

  if (n >= 2) {

    float tm = 0, vm = 0;
    for (uint8_t i = bas; i < fitN; i++) { tm += fitT[i]; vm += fitV[i]; }
    tm /= n;
    vm /= n;

    float sxx = 0, sxy = 0;
    for (uint8_t i = bas; i < fitN; i++) {
      float d = fitT[i] - tm;
      sxx += d * d;
      sxy += d * (fitV[i] - vm);
    }

    if (sxx > 0) {
      a = sxy / sxx;
      t = a > A_MIN ? tm - vm / a : enErken;
    }
  }

  if (egim) *egim = a;
  return t < enErken ? enErken : (t > enGec ? enGec : t);
}


// Kalkis ani belli oldu: (t0, 0) noktasindan itibaren biriken ornekleri isle
void DragOlcer::kalkisBul() {

  // Once kalkis ve sonrasindaki orneklerle; onceki adaylar ancak bu dogruya
  // uyuyorsa (t0'dan sonra ve hizi dogrudan ON_UYUM'dan az sapiyor) eklenir.
  float   a;
  float   tk  = kalkisTahmin(fitOn, &a);
  uint8_t bas = fitOn;
  while (bas > 0) {
    float tp = fitT[bas - 1];
    if (!(tp > tk && fabsf(fitV[bas - 1] - a * (tp - tk)) <= ON_UYUM)) break;
    bas--;
  }

  t0  = bas < fitOn ? kalkisTahmin(bas) : tk;
  yol = 0;

  if (!kRollout) {
    basladi = true;
    basT    = t0;
    basYol  = 0;
  }

  kosuSegment(t0, 0, fitT[bas], fitV[bas]);
  for (uint8_t i = bas + 1; i < fitN; i++) kosuSegment(fitT[i - 1], fitV[i - 1], fitT[i], fitV[i]);
}


// Iki ornek arasi: hiz dogrusal, yol yamuk. Baslangic (rollout), hiz ve
// mesafe hedeflerinin gecisleri bu parcanin icinde ara degerle bulunur.
void DragOlcer::kosuSegment(float ta, float va, float tb, float vb) {

  float dt = tb - ta;
  if (!(dt > 0)) return;

  float dA = yol;
  float dB = yol + 0.5f * (va + vb) * dt;

  if (!basladi && dB >= ROLLOUT_M) {
    basladi = true;
    basT    = ta + segSure(va, vb, dt, ROLLOUT_M - dA);
    basYol  = ROLLOUT_M;
  }

  if (basladi) {

    for (uint8_t j = 0; j < 4; j++) {
      float h = HIZ_ESIK[j];
      if ((hizBitti & (1 << j)) || !(va < h && vb >= h)) continue;
      float tau = (h - va) / (vb - va) * dt;
      if (ta + tau < basT) continue;
      hizBitti |= 1 << j;
      hizT[j]   = ta + tau;
      hizYol[j] = dA + segYol(va, vb, dt, tau);
      hizSonuc(j);
    }

    for (uint8_t k = 0; k < 2; k++) {
      float hedef = basYol + MESAFE[k];
      if ((yolBitti & (1 << k)) || dB < hedef) continue;
      float tau    = segSure(va, vb, dt, hedef - dA);
      PerfSonuc &s = sonuclar[P_201M + k];
      s.var         = true;
      s.sureSn      = ta + tau - basT;
      s.mesafeM     = MESAFE[k];
      s.bitisHizKmh = (va + (vb - va) * tau / dt) * 3.6f;
      yolBitti |= 1 << k;
    }
  }

  yol = dB;
}


void DragOlcer::hizSonuc(uint8_t j) {

  // j: 0 100 km/h, 1 60 mph, 2 200 km/h, 3 130 mph
  PerfOlcum m;
  float     sure, mesafe;

  if (j < 2) {
    m      = j == 0 ? P_0_100 : P_0_60MPH;
    sure   = hizT[j] - basT;
    mesafe = hizYol[j] - basYol;
  }
  else {
    uint8_t i = (uint8_t)(j - 2);            // ayni ailenin alt esigi
    if (!(hizBitti & (1 << i))) return;
    m      = j == 2 ? P_100_200 : P_60_130MPH;
    sure   = hizT[j] - hizT[i];
    mesafe = hizYol[j] - hizYol[i];
  }

  PerfSonuc &s = sonuclar[m];
  s.var         = true;
  s.sureSn      = sure;
  s.mesafeM     = mesafe;
  s.bitisHizKmh = HIZ_ESIK[j] * 3.6f;
}


void DragOlcer::kosuBitir() {

  // Gosterilecek sure: ulasilan son hedefin ani; hic yoksa kosunun suresi
  float son = -1;

  if (basladi) {
    for (uint8_t j = 0; j < 4; j++) {
      if ((hizBitti & (1 << j)) && hizT[j] - basT > son) son = hizT[j] - basT;
    }
    for (uint8_t k = 0; k < 2; k++) {
      const PerfSonuc &s = sonuclar[P_201M + k];
      if (s.var && s.sureSn > son) son = s.sureSn;
    }
    if (son < 0) son = sonT - basT;
  }

  bitisSn   = son > 0 ? son : 0;
  faz       = DRAG_BITTI;
  yeni      = true;
  durgunVar = false;
}


void DragOlcer::kosuIptal() {
  memcpy(sonuclar, yedek, sizeof(yedek));
  faz       = DRAG_DUR;
  durgunVar = false;
  bitisSn   = 0;
}


// ---------------- fren ----------------

void DragOlcer::frenGuncelle(uint8_t i, bool surekli, uint32_t tMs, float v, int32_t dtMs) {

  Fren       &f     = fren[i];
  const float hedef = FREN_ESIK[i];

  if (!surekli) {
    f.faz = v > hedef ? 1 : 0;
    return;
  }

  float dt = sn(dtMs);

  switch (f.faz) {

    case 0:
      if (v > hedef) f.faz = 1;
      break;

    case 1:
      // onceki ornek >= hedef: altina indiyse olcum baslar
      if (v < hedef) {
        f.anaT  = oncekiT;
        f.basT  = (oncekiV - hedef) / (oncekiV - v) * dt;
        f.yol   = 0.5f * (hedef + v) * (dt - f.basT);
        f.vMin  = v;
        f.n     = 1;
        f.gT[0] = dt;
        f.gV[0] = v;
        f.faz   = 2;
      }
      break;

    case 2: {

      float t = sn(zamanFarkMs(tMs, f.anaT));

      if (v >= hedef)            { f.faz = 1; break; }     // yeniden hedefin ustunde
      if (v > f.vMin + FREN_ARTIS) { f.faz = 0; break; }   // fren degil, hizlaniyor

      if (v < V_FREN_DUR) {

        // Durma: onceki ornekten (oncekiV, son kayit) sabit yavaslamayla
        // sifira. Durma iki ornek arasinda olunca bu ornegin hizi (~0)
        // kirilmadan sonraya duser; yavaslama ondan onceki orneklerden.
        float a = 0;

        if (f.n >= 2) {
          float tm = 0, vm = 0;
          for (uint8_t k = 0; k < f.n; k++) { tm += f.gT[k]; vm += f.gV[k]; }
          tm /= f.n;
          vm /= f.n;
          float sxx = 0, sxy = 0;
          for (uint8_t k = 0; k < f.n; k++) {
            float d = f.gT[k] - tm;
            sxx += d * d;
            sxy += d * (f.gV[k] - vm);
          }
          if (sxx > 0) a = -sxy / sxx;
        }
        if (a < FREN_A_MIN) a = (oncekiV - v) / dt;
        if (a < FREN_A_MIN) a = FREN_A_MIN;

        float tDur   = t - dt + oncekiV / a;
        float yolDur = f.yol + oncekiV * oncekiV / (2.0f * a);
        float sure   = tDur - f.basT;

        if (sure <= FREN_MAX_SN) {
          PerfSonuc &s = sonuclar[FREN_OLCUM[i]];
          s.var         = true;
          s.sureSn      = sure;
          s.mesafeM     = yolDur;
          s.bitisHizKmh = 0;
          yeni          = true;
        }
        f.faz = 0;
        break;
      }

      if (t - f.basT > FREN_MAX_SN) { f.faz = 0; break; }

      f.yol += 0.5f * (oncekiV + v) * dt;
      if (v < f.vMin) f.vMin = v;

      if (f.n < 3) f.n++;
      else {
        f.gT[0] = f.gT[1];  f.gV[0] = f.gV[1];
        f.gT[1] = f.gT[2];  f.gV[1] = f.gV[2];
      }
      f.gT[f.n - 1] = t;
      f.gV[f.n - 1] = v;
      break;
    }

    default:
      f.faz = 0;
      break;
  }
}


// ================================================================
//  GMetre
// ================================================================

void GMetre::besle(const PerfOrnek &o) {

  if (!ornekIyi(o) || !isfinite(o.velN) || !isfinite(o.velE)) {
    oncekiVar = false;
    deger     = { 0, 0 };
    return;
  }

  if (oncekiVar) {
    int32_t    dtMs = zamanFarkMs(o.tMs, oncekiT);
    ZamanDurum z    = zamanDurum(dtMs);
    if (z == Z_YOKSAY) return;
    if (z == Z_SIRADA && dtMs < G_DT_MIN) return;      // cok yakin: bir sonrakiyle hesaplanir
    if (z == Z_SIRADA && dtMs <= G_DT_MAX) hesapla(o, sn(dtMs));
    else deger = { 0, 0 };                              // uzun ara: suzgec bastan
  }

  oncekiVar = true;
  oncekiT   = o.tMs;
  oN        = o.velN;
  oE        = o.velE;
  oHiz      = o.hizMs;
}


void GMetre::hesapla(const PerfOrnek &o, float dt) {

  float aN = (o.velN - oN) / dt;
  float aE = (o.velE - oE) / dt;

  // Ivme iki ornegin ortasina ait: yon de ortalama hizdan
  float mN = 0.5f * (o.velN + oN);
  float mE = 0.5f * (o.velE + oE);
  float vm = sqrtf(mN * mN + mE * mE);

  if (vm >= G_V_YON) {
    yonN   = mN / vm;
    yonE   = mE / vm;
    yonVar = true;
  }

  float ileri = 0, yanal = 0;

  if (o.hizMs >= G_V_DURGUN || oHiz >= G_V_DURGUN) {
    if (yonVar) {
      ileri = aN * yonN + aE * yonE;
      if (vm >= G_V_YON) yanal = aE * yonN - aN * yonE;   // saga +
    }
    else if (vm > 0) {
      ileri = (aN * mN + aE * mE) / vm;                   // henuz yon yok: anlik hiz yonu
    }
  }

  float k = dt / (G_TAU + dt);
  deger.ileri += k * (ileri / G - deger.ileri);
  deger.yanal += k * (yanal / G - deger.yanal);

  if ( deger.ileri > mIvme) mIvme =  deger.ileri;
  if (-deger.ileri > mFren) mFren = -deger.ileri;
  if ( deger.yanal > mSag)  mSag  =  deger.yanal;
  if (-deger.yanal > mSol)  mSol  = -deger.yanal;
}


GDeger GMetre::anlik() const   { return deger; }
float  GMetre::maxIvme() const { return mIvme; }
float  GMetre::maxFren() const { return mFren; }
float  GMetre::maxSol() const  { return mSol; }
float  GMetre::maxSag() const  { return mSag; }


void GMetre::sifirla() {
  mIvme = 0;
  mFren = 0;
  mSol  = 0;
  mSag  = 0;
}


// ================================================================
//  TurOlcer
// ================================================================

void TurOlcer::cizgiAyarla(double enlem, double boylam, float yonDerece) {

  float yon = fmodf(yonDerece, 360.0f);
  if (yon < 0) yon += 360.0f;

  cizgiVar = true;
  cEnlem   = enlem;
  cBoylam  = boylam;
  cKos     = cos(enlem * PI_D / 180.0);
  cYon     = yon;

  float r  = yon * (float)(PI_D / 180.0);
  dE       = sinf(r);
  dN       = cosf(r);
}


void TurOlcer::turlariSil() {
  turda       = false;
  sonTur      = NAN;
  enIyi       = NAN;
  oncekiEnIyi = NAN;
  sayi        = 0;
  yeni        = 0;
}


// Cizgi noktasina gore yerel metre: x dogu, y kuzey
void TurOlcer::yerel(double enlem, double boylam, float &x, float &y) const {
  double dLon = boylam - cBoylam;
  if (dLon >  180.0) dLon -= 360.0;
  if (dLon < -180.0) dLon += 360.0;
  x = (float)(dLon * cKos * M_DERECE);
  y = (float)((enlem - cEnlem) * M_DERECE);
}


bool TurOlcer::cizgiKoy(const PerfOrnek &o) {

  if (!o.gecerli || !isfinite(o.enlem) || !isfinite(o.boylam) ||
      !isfinite(o.velN) || !isfinite(o.velE)) return false;

  float v = sqrtf(o.velN * o.velN + o.velE * o.velE);
  if (!(v >= TUR_V_MIN)) return false;

  float yon = atan2f(o.velE, o.velN) * (float)(180.0 / PI_D);

  cizgiAyarla(o.enlem, o.boylam, yon);
  turlariSil();

  // Arac su an cizginin ustunde: ilk gecis bu, tur buradan baslar.
  // Ornek zinciri de buradan devam eder (ayni ornek sonra beslenirse yok sayilir).
  turda     = true;
  basT      = o.tMs;
  basOfs    = 0;
  gpsIyi    = true;
  oncekiVar = true;
  oncekiT   = o.tMs;
  oEnlem    = o.enlem;
  oBoylam   = o.boylam;

  return true;
}


void TurOlcer::cizgiYukle(double enlem, double boylam, float yonDerece) {

  if (!isfinite(enlem) || !isfinite(boylam) || !isfinite(yonDerece) ||
      fabs(enlem) > 90.0 || fabs(boylam) > 180.0) return;

  cizgiAyarla(enlem, boylam, yonDerece);
  turlariSil();
}


bool TurOlcer::cizgi(double &enlem, double &boylam, float &yonDerece) const {
  if (!cizgiVar) return false;
  enlem     = cEnlem;
  boylam    = cBoylam;
  yonDerece = cYon;
  return true;
}


void TurOlcer::besle(const PerfOrnek &o) {

  if (!o.gecerli || !isfinite(o.enlem) || !isfinite(o.boylam)) {
    gpsIyi = false;            // parca bir sonraki gecerli ornege kadar uzar
    return;
  }

  if (oncekiVar) {
    int32_t    dtMs = zamanFarkMs(o.tMs, oncekiT);
    ZamanDurum z    = zamanDurum(dtMs);
    if (z == Z_YOKSAY) return;
    if (z == Z_SIRADA && dtMs <= TUR_BOSLUK_MS) {
      if (cizgiVar) gecisBak(o, dtMs);
    }
    else {
      turda = false;           // uzun kopukluk: gecis kacmis olabilir, tur gecersiz
    }
  }

  gpsIyi    = true;
  oncekiVar = true;
  oncekiT   = o.tMs;
  oEnlem    = o.enlem;
  oBoylam   = o.boylam;
}


void TurOlcer::gecisBak(const PerfOrnek &o, int32_t dtMs) {

  float x1, y1, x2, y2;
  yerel(oEnlem, oBoylam, x1, y1);
  yerel(o.enlem, o.boylam, x2, y2);

  // Gidis yonunde cizgiye uzaklik: eksiden arti tarafa gecmeli
  float a1 = x1 * dE + y1 * dN;
  float a2 = x2 * dE + y2 * dN;
  if (!(a1 < 0 && a2 >= 0)) return;

  float s  = -a1 / (a2 - a1);

  // Cizgi boyunca (gidis yonunun sagi +) gecis noktasi
  float l1 = x1 * dN - y1 * dE;
  float l2 = x2 * dN - y2 * dE;
  float l  = l1 + s * (l2 - l1);
  if (fabsf(l) > CIZGI_YARIM) return;

  gecis(oncekiT, s * sn(dtMs));
}


void TurOlcer::gecis(uint32_t tMs, float ofs) {

  if (!turda) {
    turda  = true;
    basT   = tMs;
    basOfs = ofs;
    return;
  }

  float tur = sn(zamanFarkMs(tMs, basT)) + (ofs - basOfs);
  if (tur < TUR_MIN_SN) return;

  oncekiEnIyi = enIyi;
  sonTur      = tur;
  if (isnan(enIyi) || tur < enIyi) enIyi = tur;
  if (sayi < 0xFFFF) sayi++;
  if (yeni < 0xFF) yeni++;

  basT   = tMs;
  basOfs = ofs;
}


TurDurum TurOlcer::durum() const {
  if (!gpsIyi)   return TUR_GPS_YOK;
  if (!cizgiVar) return TUR_CIZGI_YOK;
  return turda ? TUR_TURDA : TUR_BEKLIYOR;
}


float TurOlcer::anlikTurSn() const {
  if (!turda) return 0;
  float t = sn(zamanFarkMs(oncekiT, basT)) - basOfs;
  return t > 0 ? t : 0;
}


float TurOlcer::sonTurSn() const   { return sonTur; }
float TurOlcer::enIyiTurSn() const { return enIyi; }
uint16_t TurOlcer::turSayisi() const { return sayi; }


float TurOlcer::farkSn() const {
  return sayi < 2 ? NAN : sonTur - oncekiEnIyi;
}


bool TurOlcer::yeniTur() {
  if (!yeni) return false;
  yeni--;
  return true;
}


void TurOlcer::sifirla() {
  turlariSil();
  cizgiVar = false;
}
