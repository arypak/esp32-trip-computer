// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ================================================================
//  SparkPerf - GPS ile performans olcumu: drag, fren, G-metre, tur
//
//  Arduino'ya bagimli degil; bilgisayarda derlenip test edilebilir
//  (test/perf_test.sh). Heap, istisna, iostream yok.
//
//  Girdi: NEO-M8N NAV-PVT, 10 Hz (bazen 5 Hz); her cozum bir PerfOrnek.
//  tMs GPS iTOW: hafta basinda (604800000 ms) sifira doner, farklar buna
//  gore alinir. Ayni zamanli ya da geriye giden (sirasi bozuk) ornek
//  yok sayilir; 5 sn'den fazla geri sicrama saat degisimi sayilir.
//
//  Siniflarin kendi saati yok, ornek geldikce ilerler. GPS tamamen
//  susarsa durum son ornekteki gibi kalir: cagiran o sirada
//  gecerli=false ornek beslemeli (ornegin gpsAlive() false iken).
//  Ornekler arasi 1 sn'den uzunsa gelen ilk ornekte kopukluk sayilir.
//
//  DragOlcer  0-100 ve 100-200 km/h, 0-60 ve 60-130 mph, 201 m, 402 m;
//             yaninda fren 100-0 km/h ve 60-0 mph.
//  GMetre     ileri / yanal ivme (g), hiz vektorunun degisiminden.
//  TurOlcer   pist tur zamani, baslangic/bitis cizgisinden.
// ================================================================

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <math.h>


// Bir GPS cozumu (NAV-PVT)
struct PerfOrnek {
  uint32_t tMs;           // GPS iTOW, ms; hafta basinda sifira doner
  bool     gecerli;       // 3D fix var ve hiz dogrulugu kullanilabilir
  float    hizMs;         // yer hizi, m/s (gSpeed)
  float    velN, velE;    // kuzey / dogu hiz, m/s
  float    sAccMs;        // hiz dogrulugu, m/s
  double   enlem, boylam; // derece
};


// ---------------- DRAG VE FREN ----------------

enum PerfOlcum : uint8_t {
  P_0_100,          // km/h, kalkistan (rollout aciksa rollout sonundan)
  P_100_200,        // km/h, iki gecis arasi (rollout'suz)
  P_0_60MPH,        // 96.56 km/h
  P_60_130MPH,      // 96.56 -> 209.21 km/h, iki gecis arasi
  P_201M,           // 1/8 mil, kalkistan; bitisHizKmh = cizgi hizi
  P_402M,           // 1/4 mil
  P_FREN_100_0,     // 100 km/h'nin altina inisten duruncaya
  P_FREN_60_0MPH,   // 60 mph'nin altina inisten duruncaya
  P_OLCUM_N
};

struct PerfSonuc {
  bool  var;           // olculdu mu (ulasilmadiysa false, digerleri 0)
  float sureSn;
  float mesafeM;       // olcum boyunca gidilen yol
  float bitisHizKmh;   // hiz hedeflerinde hedef hiz, mesafede cizgi hizi, frende 0
};

enum DragDurum : uint8_t {
  DRAG_GPS_YOK,     // son ornek gecersiz ya da sAcc > 0.5 m/s
  DRAG_DUR,         // arac hareketli: kurulmak icin 1 sn durmali
  DRAG_HAZIR,       // kuruldu, kalkis bekleniyor
  DRAG_OLCUYOR,     // kosu suruyor
  DRAG_BITTI        // kosu bitti; arac yeniden durunca HAZIR olur
};

// Drag kosusu:
//  - Arac 1 sn boyunca 0.5 km/h'nin altindaysa HAZIR (hiz 0.3 sn
//    suzulur: duruyorken tek ornekli gurultu sicramasi sayaci bozmaz).
//    1.5 km/h'yi asan ilk ornek kalkis; gercek kalkis ani (t0), kalkis
//    orneginden sonraki 0.6 sn'nin orneklerine (10 Hz'de 7, 5 Hz'de 4)
//    oturtulan hiz-zaman dogrusunun sifira uzatilmasiyla bulunur. Hemen
//    onceki yavas hareketli ornek (0.72 km/h ustu) bu dogruya uyuyorsa o
//    da katilir. Rollout aciksa baslangic, t0'dan 0.3048 m (1 ft)
//    gidildigi an; mesafe hedefleri de oradan olculur.
//  - Hedef gecisleri ornekler arasinda ara degerle bulunur: hiz
//    dogrusal, yol yamuk integraliyle; 5 Hz'de bile ornek araligindan
//    cok ince.
//  - Kosu biter: tum hedefler olculunce, hiz kosu maksimumunun 10 km/h
//    altina dusunce ya da 60 sn dolunca. Kosuda 300 ms'den uzun ara,
//    gecersiz ornek ya da sAcc > 0.5 m/s olursa kosu orada biter;
//    kalan hedefler var=false (uydurma sayi yok). Arac maksimumu
//    11.5 km/h'yi gecmeden yeniden 1.5 km/h'nin altina inerse kosu
//    yanlis kalkis sayilir: iptal, onceki sonuclar geri gelir, DUR.
//
// Fren: hiz 100 km/h'nin (ayrica 60 mph'nin) ustundeyken altina inince
//  olcum baslar (gecis ani ara degerle), 1 km/h'nin altina inince biter;
//  durma ani son yavaslamayla sifira uzatilir. Her durumda olcer (kosu
//  sonrasi da). Arada 2 km/h'den fazla hizlanma, hedefin ustune cikis,
//  10 sn'yi asan sure (fren testi degil) ya da kopukluk olcumu iptal eder.
class DragOlcer {
public:
  void rollout(bool acik);                    // 1 ft rollout (drag pisti / Dragy gibi); varsayilan kapali, sonraki kalkista gecerli
  void besle(const PerfOrnek &o);             // her ornekte
  DragDurum durum() const;
  float gecenSn() const;                      // OLCUYOR: canli sure; BITTI: ulasilan son hedefin suresi (hic yoksa kosu suresi); digerlerinde 0
  float hizKmh() const;                       // son gecerli hiz
  const PerfSonuc &sonuc(PerfOlcum m) const;  // son kosunun (frende son olcumun) sonuclari
  bool  yeniSonuc();                          // kosu bitince ya da fren olcumu tamamlaninca bir kez true (bip, rekor kaydi)
  void  sifirla();                            // sonuclar ve durum silinir, rollout ayari kalir

private:
  struct Fren {
    uint8_t  faz  = 0;      // 0 hedefin ustu bekleniyor, 1 ustte, 2 olcuyor
    uint32_t anaT = 0;      // gecisten onceki ornegin zamani (tMs)
    float    basT = 0;      // gecis ani, anaT'den s
    float    yol  = 0;      // gecisten onceki ornege kadar gidilen, m
    float    vMin = 0;
    uint8_t  n    = 0;      // son ornekler, duruma uzatmada yavaslama icin
    float    gT[3] = {};
    float    gV[3] = {};
  };

  static const uint8_t KALKIS_MAX_N = 10;

  bool      rolloutAcik = false;

  // Ornek zinciri
  bool      gpsIyi    = false;
  bool      oncekiVar = false;        // onceki ornek var ve arada kopukluk yok
  uint32_t  oncekiT   = 0;
  float     oncekiV   = 0;
  float     sonHiz    = 0;
  float     suzHiz    = 0;            // durma icin suzulmus hiz
  uint8_t   gecmisN   = 0;            // son iki ornek, eskisi [0]
  uint32_t  gecmisT[2] = {};
  float     gecmisV[2] = {};

  // Durum
  DragDurum faz       = DRAG_DUR;     // GPS_YOK disindaki durum
  bool      durgunVar = false;
  uint32_t  durgunT   = 0;            // durmanin basladigi ornek
  bool      yeni      = false;
  float     bitisSn   = 0;

  // Kosu; zamanlar kalkis orneginden (kosuT) s
  uint32_t  kosuT     = 0;
  bool      kRollout  = false;
  uint8_t   fitN      = 0;
  uint8_t   fitOn     = 0;            // fit dizisinin basindaki kalkis oncesi aday sayisi
  bool      fitTamam  = false;
  float     fitT[KALKIS_MAX_N] = {};
  float     fitV[KALKIS_MAX_N] = {};
  float     t0        = 0;            // gercek kalkis ani
  bool      basladi   = false;        // baslangic (rollout sonu) belli
  float     basT      = 0;
  float     basYol    = 0;
  float     yol       = 0;            // t0'dan son ornege yol, m
  float     sonT      = 0;
  float     sonV      = 0;
  float     vMax      = 0;
  uint8_t   hizBitti  = 0;            // bit: 100 km/h, 60 mph, 200 km/h, 130 mph
  uint8_t   yolBitti  = 0;            // bit: 201 m, 402 m
  float     hizT[4]   = {};
  float     hizYol[4] = {};

  PerfSonuc sonuclar[P_OLCUM_N] = {};
  PerfSonuc yedek[P_FREN_100_0] = {}; // iptal edilen kosu icin onceki drag sonuclari

  Fren      fren[2];                  // 100 km/h, 60 mph

  void  kopuk(bool gpsKayip);
  void  frenGuncelle(uint8_t i, bool surekli, uint32_t tMs, float v, int32_t dtMs);
  void  kalkis(uint32_t tMs, float v);
  void  kosuOrnek(uint32_t tMs, float v);
  float kalkisTahmin(uint8_t bas, float *egim = nullptr) const;
  void  kalkisBul();
  void  kosuSegment(float ta, float va, float tb, float vb);
  void  hizSonuc(uint8_t j);
  void  kosuBitir();
  void  kosuIptal();
};


// ---------------- G-METRE ----------------

struct GDeger { float ileri, yanal; };        // g; ileri + hizlanma, - fren; yanal + saga

// Ivme vektoru ardisik (velN, velE) farkindan / dt. Ileri bileseni hiz
// yonunde, yanal ona dik (gidis yonunun sagi +). Hiz 2 m/s'nin altinda
// yon son haliyle tutulur, yanal 0; arac duruyorsa (iki ornek de
// 0.5 m/s altinda) ivme 0. Hafif alcak geciren suzgec (0.2 sn, dt'ye
// gore). dt 0.04..0.5 sn disindaysa ornek kullanilmaz; uzun ara ya da
// gecersiz ornekte (sAcc > 0.5 m/s dahil) anlik deger sifirlanir.
class GMetre {
public:
  void besle(const PerfOrnek &o);
  GDeger anlik() const;                       // suzulmus anlik deger
  float maxIvme() const; float maxFren() const; float maxSol() const; float maxSag() const;  // suzulmus degerlerin en buyugu, pozitif
  void sifirla();                             // maksimumlari siler; anlik deger akmaya devam eder

private:
  bool     oncekiVar = false;
  uint32_t oncekiT   = 0;
  float    oN = 0, oE = 0, oHiz = 0;
  bool     yonVar = false;
  float    yonN = 1, yonE = 0;               // tutulan gidis yonu (birim)
  GDeger   deger = { 0, 0 };
  float    mIvme = 0, mFren = 0, mSol = 0, mSag = 0;

  void hesapla(const PerfOrnek &o, float dt);
};


// ---------------- TUR ----------------

enum TurDurum : uint8_t {
  TUR_GPS_YOK,      // son ornek gecersiz
  TUR_CIZGI_YOK,    // baslangic/bitis cizgisi konmadi
  TUR_BEKLIYOR,     // cizgi var, ilk gecis bekleniyor
  TUR_TURDA         // tur suruyor
};

// Cizgi, konuldugu noktada gidis yonune dik, 30 m (iki yana 15 m).
// Hesap cizgi noktasi etrafinda yerel duz (equirectangular) izdusumde,
// metre. Ardisik iki gecerli ornek arasindaki dogru parcasi cizgiyi
// konuldugu yonle ayni tarafa (90 derece icinde) keserse gecis; gecis
// ani parca boyunca ara degerle. Ilk gecis turu baslatir, sonrakiler
// turu tamamlar; oncekinden 10 sn'den yakin gecis yok sayilir.
// cizgiKoy aninda arac cizginin ustunde: bu ilk gecis sayilir, tur hemen
// baslar. cizgiYukle'den sonra ilk gecis beklenir. Ornekler arasi 2 sn'yi
// asan kopuklukta suren tur gecersiz olur (BEKLIYOR).
class TurOlcer {
public:
  bool cizgiKoy(const PerfOrnek &o);          // cizgiyi buraya koy; gecerli ornek ve hiz >= 3 m/s (yon belli) gerekir, yoksa false
  void besle(const PerfOrnek &o);
  TurDurum durum() const;
  float anlikTurSn() const;                   // suren turun suresi (turda degilse 0)
  float sonTurSn() const;                     // yoksa NAN
  float enIyiTurSn() const;                   // yoksa NAN
  float farkSn() const;                       // son tur - ondan onceki turlarin en iyisi (yeni rekorda negatif); 2 turdan azsa NAN
  uint16_t turSayisi() const;                 // tamamlanan tur
  bool yeniTur();                             // her tamamlanan turda bir kez true
  void sifirla();                             // turlari ve cizgiyi siler
  bool cizgi(double &enlem, double &boylam, float &yonDerece) const;  // flash'a kaydetmek icin; cizgi yoksa false
  void cizgiYukle(double enlem, double boylam, float yonDerece);

private:
  bool     gpsIyi    = false;
  bool     oncekiVar = false;
  uint32_t oncekiT   = 0;
  double   oEnlem = 0, oBoylam = 0;

  bool     cizgiVar = false;
  double   cEnlem = 0, cBoylam = 0, cKos = 1;
  float    cYon = 0;
  float    dE = 0, dN = 1;                    // gidis yonu (birim), dogu / kuzey

  bool     turda = false;
  uint32_t basT  = 0;                         // turun basladigi parcanin ilk ornegi
  float    basOfs = 0;                        // ondan gecise s
  float    sonTur = NAN, enIyi = NAN, oncekiEnIyi = NAN;
  uint16_t sayi = 0;
  uint8_t  yeni = 0;

  void cizgiAyarla(double enlem, double boylam, float yonDerece);
  void turlariSil();
  void yerel(double enlem, double boylam, float &x, float &y) const;
  void gecisBak(const PerfOrnek &o, int32_t dtMs);
  void gecis(uint32_t tMs, float ofs);
};
