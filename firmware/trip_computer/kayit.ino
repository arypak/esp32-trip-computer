// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  SURUS KAYDI (AYARLAR > KAYIT, ekran resmi 16)
//
//  ECU'dan her yeni pakette (10 Hz) bir satir: devir, MAP, TPS, CLT, IAT, aku, VE, enjektor suresi
//  ve dolulugu, avans, EGO ve isinma duzeltmesi, ates suresi (dwell), anlik yakit, motor bitleri;
//  GPS'ten hiz, konum, rakim, uydu. Satir 39 bayt (ikili), saatte ~1,4 MB.
//  Her surus ayri dosya /kayit/kNNNNN.srk (NNNNN: NVS "kayit_no"): ECU verisi gelince baslar, 5 sn
//  kesilince kapanir. Demo modunda da kaydeder (baslikta isaretli; masada denemek icin).
//  Uzun surus parcalara bolunur: dosya bolumun 1/4'une ulasinca (PCB ~1 sa 45 dk, Super Mini ~80 sn)
//  kapanir, surus yeni dosyada surer (baslikta parca no, listede "devam"). Boylece en eski parca silinip
//  yer acilabilir; tek surus hafizayi doldurup kaydi durduramaz (1.1.1'de 128 KB'yi doldurup bozuyordu).
//
//  Dosya sistemi LittleFS (ani guc kesilmesine dayanikli), ESP32 flash'inin veri bolumunde: PCB'de
//  "ffat" (9,9 MB, ~7 saat), Super Mini'de "spiffs" (128 KB, ~5 dk). Bolum etiketle degil dogrudan
//  verilir (alt tipi fat olsa da). Baglama / ilk bicimlendirme ayri gorevde: acilis beklemez.
//  Tampon 3 sn'de bir kalici yazilir (fsync): kontak kapaninca en fazla son 3 sn gider.
//  Doluluk %85'i gecince en eski kayitlar silinir (%70'e inene kadar; acik kayit silinmez). Doluluk
//  dakikada bir olculur, arada yazilan bayt sayilir: %85'e yaklasinca hemen olculur.
//  Yazma hatasinda dosya kapanir, 30 sn sonra yeni parca acilir: yarim yazilan satir sonraki satirlari
//  kaydirip bozmasin (1.1.1'de hafiza dolunca boyle oldu).
//
//  GPS saati: dosya acilirken saat biliniyorsa basliga hemen yazilir. Sonradan gelirse baslik yeniden
//  yazilir, ama yalniz dosya 16 KB'tan kucukken: LittleFS dosyanin basini degistirince dosyanin geri
//  kalanini da kopyalar (buyuk dosyada saniyeler surer). Daha buyukse yeni parca acilir. Baslik bellekte
//  tutulur (dosya "wb" acik, geri okunamaz; 1.1.1 okumaya calisip basligi sifirliyordu).
//
//  Indirme (guncelleme modunda, baglanti.ino'daki web sunucusu): http://trip.local/kayit
//    bicim=csv  Excel (Turkce): ; ayirici, virgul ondalik
//    bicim=msl  MegaLogViewer: sekme ayirici, nokta ondalik, ad ve birim satiri
//    bicim=gpx  GPS izi, saniyede bir nokta (harita uygulamalari)
//  Grafik (1.6.0): /kayit/grafik?no=N sabit sayfa (grafik_sayfa.h); telefon ham kaydi /kayit/ham'dan indirip
//  kendisi cizer (devir, hiz, CLT ve istenirse diger kanallar, hiza gore renkli GPS izi). Internet gerekmez.
//  Listedeki ozet (sure, mesafe, en yuksek hiz / devir / CLT / boost, yakit) /kayit/kNNNNN.ozt'de: kayit
//  gorevi (cekirdek 0) her kapali kayit icin bir kez hesaplar. Kontak kapaninca kayit "kapanmadan" kesildigi
//  icin ozet sonraki acilista (15 sn sonra) cikar; normal kapanista hemen. Kayit silinince ozeti de silinir.
// ════════════════════════════════════════════════════════════════

#include "grafik_sayfa.h"

// KayitSatir ve KayitBaslik ana dosyada (fonksiyon parametresi; Arduino prototipleri en basa koyar)

static const esp_partition_t *kayitBolum = nullptr;
static volatile uint8_t kayitFs = 0;           // 0 hazirlaniyor, 1 hazir, 2 yok
static bool          kayitAcik = true;         // NVS "kayit"
static FILE         *kayitDosya = nullptr;
static uint32_t      kayitNo = 0;              // acik dosya
static KayitBaslik   kayitBas;                 // acik dosyanin basligi
static unsigned long kayitBasMs = 0, kayitSurusBasMs = 0, kayitSonCerceveMs = 0, kayitYazMs = 0;
static unsigned long kayitYerMs = 0, kayitHataMs = 0;
static uint32_t      kayitSatirSay = 0;
static bool          kayitZamanYazildi = false, kayitHata = false;
static uint8_t       kayitSonrakiParca = 0;    // 0 yeni surus, >0 ayni surusun devami
static uint8_t       kayitTampon[2048];
static size_t        kayitTamponBoy = 0;
static size_t        kayitToplam = 0, kayitKullanilan = 0;
static size_t        kayitYazilan = 0;         // son doluluk olcumunden beri yazilan bayt
static uint32_t      kayitEnYeni = 0;          // diskteki en buyuk kayit numarasi
static uint16_t      kayitAdet = 0;
static TaskHandle_t  kayitGorev = nullptr;   // dosya sistemi ve ozet gorevi (cekirdek 0)

static const size_t  KAYIT_ZAMAN_SINIR = 16384;   // GPS saati gec gelirse baslik bu boya kadar yeniden yazilir

static void kayitYolu(char *b, size_t n, uint32_t no) { snprintf(b, n, "/kayit/k%05lu.srk", (unsigned long)no); }

static void kayitOzetYolu(char *b, size_t n, uint32_t no) { snprintf(b, n, "/kayit/k%05lu.ozt", (unsigned long)no); }

// "kNNNNN<uz>" mi (sscanf "k%lu.srk" sondaki uzantiyi denetlemez)
static bool kayitAdiUz(const char *ad, unsigned long &no, const char *uz) {
  char son[8];
  return sscanf(ad, "k%lu%7s", &no, son) == 2 && strcmp(son, uz) == 0;
}
static bool kayitAdi(const char *ad, unsigned long &no) { return kayitAdiUz(ad, no, ".srk"); }

// Bir kaydin ozeti; grafik sayfasindaki ozetle ayni kurallar (grafik_sayfa.h). Okunamaz ya da eksik okunursa false.
static bool kayitOzetHesapla(uint32_t no, KayitOzet &z) {
  char yol[32];
  kayitYolu(yol, sizeof yol, no);
  FILE *f = fopen(yol, "rb");
  if (!f) return false;
  struct stat st;
  KayitBaslik b;
  if (fstat(fileno(f), &st) != 0 || fread(&b, sizeof b, 1, f) != 1 || memcmp(b.imza, "SRK1", 4) != 0 || b.satirBoy != sizeof(KayitSatir)) {
    fclose(f);
    return false;
  }
  uint32_t beklenen = st.st_size > (off_t)sizeof b ? (uint32_t)((st.st_size - sizeof b) / sizeof(KayitSatir)) : 0;
  memset(&z, 0, sizeof z);
  memcpy(z.imza, "OZT1", 4);
  static KayitSatir s[32];
  double km = 0, litre = 0;
  uint32_t onceMs = 0;
  size_t n;
  while ((n = fread(s, sizeof(KayitSatir), 32, f)) > 0) {
    for (size_t i = 0; i < n; i++) {
      const KayitSatir &r = s[i];
      if (z.satir) {                                      // satirlar arasi 0..2 sn: yol ve yakit
        uint32_t dt = r.ms - onceMs;
        if (dt > 0 && dt <= 2000) {
          if (r.hiz10 != 0xFFFF && r.hiz10 >= 20) km += r.hiz10 / 10.0 * dt / 3.6e6;
          if (r.yakit100 != 0xFFFF) litre += r.yakit100 / 100.0 * dt / 3.6e6;
        }
      }
      if (z.satir == 0 || r.clt > z.maxClt) z.maxClt = r.clt;
      z.satir++;
      onceMs = r.ms;
      if (r.rpm > z.maxRpm) z.maxRpm = r.rpm;
      if (r.hiz10 != 0xFFFF) { z.hizVar = 1; if (r.hiz10 > z.maxHiz10) z.maxHiz10 = r.hiz10; }
      if (r.map10 > z.maxMap10) z.maxMap10 = r.map10;
      if (r.hiz10 != 0xFFFF && (r.enlem || r.boylam)) z.gps = 1;
    }
    vTaskDelay(1);                                        // flash okurken diger gorevlere nefes
  }
  fclose(f);
  z.sureMs = onceMs;
  z.km = (float)km;
  z.litre = (float)litre;
  return z.satir >= beklenen;
}

// Ozeti olmayan kapali kayitlarin ozetini yaz, kaydi silinmis ozetleri sil (kayit gorevinden). Dizin dolasilirken
// dosya yazip silmemek icin once listelenir. Acik kayit (ya da tam o an acilan) atlanir: numarasi kayitNo'dan kucuk degil.
static void kayitOzetleriHazirla() {
  uint32_t eksik[16], sahipsiz[16];
  uint8_t ne = 0, ns = 0, yazilan = 0;
  char yol[32];
  struct stat st;
  DIR *d = opendir("/kayit");
  if (!d) return;
  struct dirent *e;
  unsigned long no;
  while ((e = readdir(d)) != nullptr) {
    if (kayitAdi(e->d_name, no)) {
      if (kayitDosya && no >= kayitNo) continue;
      kayitOzetYolu(yol, sizeof yol, no);
      if (stat(yol, &st) != 0 && ne < 16) eksik[ne++] = no;
    } else if (kayitAdiUz(e->d_name, no, ".ozt")) {
      kayitYolu(yol, sizeof yol, no);
      if (stat(yol, &st) != 0 && ns < 16) sahipsiz[ns++] = no;
    }
  }
  closedir(d);
  for (uint8_t i = 0; i < ns; i++) { kayitOzetYolu(yol, sizeof yol, sahipsiz[i]); unlink(yol); }
  for (uint8_t i = 0; i < ne; i++) {
    KayitOzet z;
    if ((kayitDosya && eksik[i] >= kayitNo) || !kayitOzetHesapla(eksik[i], z)) continue;
    kayitOzetYolu(yol, sizeof yol, eksik[i]);
    FILE *f = fopen(yol, "wb");
    if (!f) continue;
    if (fwrite(&z, sizeof z, 1, f) == 1) yazilan++;
    fclose(f);
  }
  if (yazilan) Serial.printf("[kayit] %u kaydin ozeti hazirlandi\n", yazilan);
  if (ne == 16) xTaskNotifyGive(xTaskGetCurrentTaskHandle());   // kalanlar icin hemen bir tur daha
}

static void kayitFsGorev(void *) {
  const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "ffat");
  if (!p) p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "spiffs");
  esp_err_t e = ESP_ERR_NOT_FOUND;
  if (p) {
    esp_vfs_littlefs_conf_t c = {};
    c.base_path = "/kayit";
    c.partition_label = nullptr;
    c.partition = p;
    c.format_if_mount_failed = true;
    e = esp_vfs_littlefs_register(&c);
  }
  if (e == ESP_OK) { kayitBolum = p; kayitFs = 1; }
  else kayitFs = 2;
  Serial.printf("[kayit] %s (%lu KB): %s\n", p ? p->label : "bolum yok", p ? (unsigned long)(p->size / 1024) : 0UL,
                e == ESP_OK ? "hazir" : esp_err_to_name(e));
  if (e != ESP_OK) { vTaskDelete(nullptr); return; }
  // Ozetler: acilis ve ECU baglanmasi rahat gecsin (flash okumasi kisa takilma yapabilir), sonra kayit kapaninca
  // hemen, yoksa 2 dk'da bir
  vTaskDelay(pdMS_TO_TICKS(15000));
  for (;;) {
    kayitOzetleriHazirla();
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(120000));
  }
}

void kayitBaslat() {
  kayitAcik = uiPrefs.getUChar("kayit", 1) == 1;
  xTaskCreatePinnedToCore(kayitFsGorev, "kayitfs", 8192, nullptr, 1, &kayitGorev, 0);
}

// Kayit dosyalari: silinebilecek en eski (acik dosya haric) ve en yeni numara, adet
static void kayitTara(uint32_t &enEski, uint32_t &enYeni, uint16_t &adet) {
  enEski = UINT32_MAX; enYeni = 0; adet = 0;
  DIR *d = opendir("/kayit");
  if (!d) return;
  struct dirent *e;
  unsigned long no;
  while ((e = readdir(d)) != nullptr) {
    if (!kayitAdi(e->d_name, no)) continue;
    adet++;
    if (no > enYeni) enYeni = no;
    if (no < enEski && !(kayitDosya && no == kayitNo)) enEski = no;
  }
  closedir(d);
}

// Doluluk %85'i gecerse en eskiyi sil, %70'e inene kadar (acik kayit haric)
static void kayitYerKontrol() {
  if (!kayitBolum) return;
  esp_littlefs_partition_info(kayitBolum, &kayitToplam, &kayitKullanilan);
  kayitYazilan = 0;
  uint32_t eski;
  kayitTara(eski, kayitEnYeni, kayitAdet);
  if (!kayitToplam || kayitKullanilan * 100 <= kayitToplam * 85) return;
  while (eski != UINT32_MAX && kayitKullanilan * 100 > kayitToplam * 70) {
    char yol[32];
    kayitYolu(yol, sizeof yol, eski);
    if (unlink(yol) != 0) { Serial.printf("[kayit] silinemedi: %s\n", yol); break; }
    Serial.printf("[kayit] yer acmak icin silindi: %s\n", yol);
    kayitOzetYolu(yol, sizeof yol, eski);
    unlink(yol);
    esp_littlefs_partition_info(kayitBolum, &kayitToplam, &kayitKullanilan);
    kayitTara(eski, kayitEnYeni, kayitAdet);
  }
}

// Tampondaki satirlari dosyaya yaz; kalici: flash'a da (fsync). Hata olursa kayitHata (kayitGuncelle kapatir).
static bool kayitBosalt(bool kalici) {
  if (!kayitDosya || kayitHata) return false;
  if (kayitTamponBoy) {
    size_t n = fwrite(kayitTampon, 1, kayitTamponBoy, kayitDosya);
    kayitYazilan += n;
    if (n != kayitTamponBoy) kayitHata = true;
    kayitTamponBoy = 0;
  }
  if (!kayitHata && kalici && (fflush(kayitDosya) != 0 || fsync(fileno(kayitDosya)) != 0)) kayitHata = true;
  return !kayitHata;
}

static void kayitKapat(const char *neden) {
  if (!kayitDosya) return;
  kayitBosalt(true);
  fclose(kayitDosya);
  kayitDosya = nullptr;
  if (kayitGorev) xTaskNotifyGive(kayitGorev);            // ozeti hemen hazirlansin
  Serial.printf("[kayit] %s: k%05lu, %lu satir (%lu sn)\n", neden, (unsigned long)kayitNo, (unsigned long)kayitSatirSay,
                (unsigned long)(kayitSatirSay / 10));
}

// Ayni surus yeni dosyada devam edecek (parca doldu, saat geldi, yazma hatasi)
static void kayitParcaKapat(const char *neden) {
  uint8_t p = kayitBas.parca;
  kayitKapat(neden);
  kayitSonrakiParca = p < 255 ? p + 1 : 255;
}

static void kayitZamanDoldur(const GpsOrnek &o, uint32_t ms) {
  kayitBas.zamanVar = 1;
  kayitBas.yil = o.yil; kayitBas.ay = o.ay; kayitBas.gun = o.gun;
  kayitBas.saat = o.saat; kayitBas.dakika = o.dakika; kayitBas.saniye = o.saniye;
  kayitBas.zamanMs = ms;
  kayitZamanYazildi = true;
}

// zaman: GPS saati biliniyorsa son ornek (basliga hemen yazilir)
static void kayitAc(unsigned long now, const GpsOrnek *zaman) {
  kayitYerKontrol();
  uint8_t parca = kayitSonrakiParca;
  kayitSonrakiParca = 0;
  uint32_t no = max<uint32_t>(uiPrefs.getULong("kayit_no", 0), kayitEnYeni) + 1;   // NVS silinse de eski dosyayi ezme
  char yol[32];
  kayitYolu(yol, sizeof yol, no);
  kayitDosya = fopen(yol, "wb");
  if (!kayitDosya) {
    Serial.printf("[kayit] acilamadi: %s\n", yol);
    kayitHataMs = now | 1;                    // her pakette denenmesin (30 sn)
    return;
  }
  setvbuf(kayitDosya, nullptr, _IONBF, 0);    // kendi tamponumuz var; hata hemen gorulsun
  uiPrefs.putULong("kayit_no", no);
  kayitNo = no;
  kayitHata = false;
  memset(&kayitBas, 0, sizeof kayitBas);
  memcpy(kayitBas.imza, "SRK1", 4);
  kayitBas.surum = 1;
  kayitBas.satirBoy = sizeof(KayitSatir);
  kayitBas.demo = demoMode ? 1 : 0;
  kayitBas.parca = parca;
  kayitZamanYazildi = false;
  if (zaman) kayitZamanDoldur(*zaman, 0);
  if (fwrite(&kayitBas, sizeof kayitBas, 1, kayitDosya) != 1) kayitHata = true;
  kayitYazilan += sizeof kayitBas;
  kayitBasMs = now;
  if (parca == 0) kayitSurusBasMs = now;
  kayitYazMs = now;
  kayitSatirSay = 0;
  kayitTamponBoy = 0;
  kayitAdet++;
  Serial.printf("[kayit] basladi: %s%s%s%s\n", yol, parca ? " (devam)" : "", demoMode ? " (demo)" : "",
                kayitZamanYazildi ? " (saat var)" : "");
}

// GPS saati dosya acildiktan sonra geldi: basligi yeniden yaz (yalniz kucuk dosyada, kayitCerceve bakar)
static void kayitZamanYaz(const GpsOrnek &o, uint32_t ms) {
  kayitZamanDoldur(o, ms);
  if (!kayitBosalt(false)) return;
  fseek(kayitDosya, 0, SEEK_SET);
  if (fwrite(&kayitBas, sizeof kayitBas, 1, kayitDosya) != 1) kayitHata = true;
  fseek(kayitDosya, 0, SEEK_END);
  Serial.println("[kayit] GPS saati basliga yazildi");
}

// Her yeni ECU paketinde (gercek ya da demo)
void kayitCerceve() {
  if (!kayitAcik || kayitFs != 1) return;
  unsigned long now = millis();
  kayitSonCerceveMs = now;
  GpsOrnek o;
  bool gps = gpsSonOrnek(o);
  bool zamanVar = gps && o.zamanGecerli && gpsAlive();
  if (kayitDosya) {
    size_t boy = sizeof(KayitBaslik) + (size_t)kayitSatirSay * sizeof(KayitSatir);
    if (kayitToplam && boy + sizeof(KayitSatir) > kayitToplam / 4) kayitParcaKapat("parca doldu");
    else if (zamanVar && !kayitZamanYazildi && boy > KAYIT_ZAMAN_SINIR) kayitParcaKapat("GPS saati geldi, yeni parca");
  }
  if (!kayitDosya) {
    if (kayitHataMs && (long)(now - kayitHataMs) < 30000) return;
    kayitHataMs = 0;
    kayitAc(now, zamanVar ? &o : nullptr);
    if (!kayitDosya) return;
  }
  KayitSatir s;
  s.ms       = now - kayitBasMs;
  s.rpm      = (uint16_t)constrain(getRPM(), 0, 65535);
  s.map10    = (uint16_t)constrain(lroundf(getMAP() * 10), 0L, 65535L);
  s.clt      = (int16_t)getCLT();
  s.iat      = (int8_t)constrain(getIAT(), -128, 127);
  s.tps      = (uint8_t)constrain(getTPS(), 0, 255);
  s.aku10    = (uint8_t)constrain(lroundf(getBattery() * 10), 0L, 255L);
  s.ve       = (uint8_t)constrain(getVE(), 0, 255);
  s.pw100    = (uint16_t)constrain(lroundf(getPulseWidth() * 100), 0L, 65535L);
  s.duty     = (uint8_t)constrain(lroundf(getInjectorDuty()), 0L, 255L);
  s.avans10  = (int16_t)constrain(lroundf(getAdvance() * 10), -32768L, 32767L);
  s.ego      = (uint8_t)constrain(lroundf(frameValue(11)), 0L, 255L);
  s.isinma   = (uint8_t)constrain(lroundf(frameValue(13)), 0L, 255L);
  s.dwell10  = (uint8_t)constrain(lroundf(getDwell() * 10), 0L, 255L);
  s.bitler   = frame[2] | (((frame[47] >> 2) & 1) << 8);
  float lph  = fuelConfigured() ? getFuelRateLph() : NAN;
  s.yakit100 = isnan(lph) ? 0xFFFF : (uint16_t)constrain(lroundf(lph * 100), 0L, 65534L);
  if (gps && o.fix && gpsHasFix()) {
    s.hiz10  = (uint16_t)constrain(lroundf(o.hizMs * 36.0f), 0L, 65534L);
    s.enlem  = (int32_t)llround(o.enlem * 1e7);
    s.boylam = (int32_t)llround(o.boylam * 1e7);
    s.rakim  = (int16_t)lroundf(o.rakimM);
    s.uydu   = o.numSV;
  } else {
    s.hiz10 = 0xFFFF; s.enlem = 0; s.boylam = 0; s.rakim = 0;
    s.uydu  = gpsSatellites();
  }
  if (!kayitZamanYazildi && zamanVar) kayitZamanYaz(o, s.ms);
  memcpy(kayitTampon + kayitTamponBoy, &s, sizeof s);
  kayitTamponBoy += sizeof s;
  kayitSatirSay++;
  if (kayitTamponBoy + sizeof s > sizeof kayitTampon) kayitBosalt(false);
}

void kayitGuncelle(unsigned long now) {
  if (kayitFs != 1) return;
  // Damgalar now'dan yeni olabilir: hep isaretli karsilastir
  if (kayitHata) {                                    // yazilamadi: kapat, yer ac, 30 sn sonra yeni parca
    kayitParcaKapat("yazilamadi");
    kayitHata = false;
    kayitHataMs = now | 1;
    kayitYerMs = 0;
  }
  if (kayitDosya && (long)(now - kayitSonCerceveMs) > 5000) kayitKapat("bitti");   // veri kesildi
  if (!kayitDosya && kayitSonrakiParca && (long)(now - kayitSonCerceveMs) > 5000) kayitSonrakiParca = 0;
  if (kayitDosya && (long)(now - kayitYazMs) >= 3000) { kayitYazMs = now; kayitBosalt(true); }
  // Doluluk dakikada bir; arada yazilanla %85'e yaklasinca hemen (en sik 2 sn'de bir)
  bool yaklasti = kayitToplam && (kayitKullanilan + kayitYazilan + 4096) * 100 > kayitToplam * 85;
  if (kayitYerMs == 0 || (long)(now - kayitYerMs) >= 60000 || (yaklasti && (long)(now - kayitYerMs) >= 2000)) {
    kayitYerMs = now | 1;
    kayitYerKontrol();
  }
}

void kayitAcKapa() {
  kayitAcik = !kayitAcik;
  uiPrefs.putUChar("kayit", kayitAcik ? 1 : 0);
  if (!kayitAcik) { kayitKapat("kapatildi"); kayitSonrakiParca = 0; }
  Serial.printf("[kayit] %s\n", kayitAcik ? "acik" : "kapali");
}

// USB seriden "kayit" (masada deneme)
void kayitDurumYaz() {
  Serial.printf("[kayit] %s, hafiza %u/%u KB (%%%u), %u dosya", kayitFs == 1 ? "hazir" : kayitFs ? "yok" : "hazirlaniyor",
                (unsigned)((kayitKullanilan + kayitYazilan) / 1024), (unsigned)(kayitToplam / 1024),
                kayitToplam ? (unsigned)((uint64_t)min(kayitKullanilan + kayitYazilan, kayitToplam) * 100 / kayitToplam) : 0u, kayitAdet);
  if (kayitDosya) Serial.printf(", acik k%05lu parca %u, %lu satir\n", (unsigned long)kayitNo, kayitBas.parca, (unsigned long)kayitSatirSay);
  else Serial.println(", acik dosya yok");
}

// AYARLAR > KAYIT ekrani
void kayitYaz() {
  yazD(VP_KAYIT_ANAHTAR, kayitAcik ? 1 : 0);
  uint8_t d = !kayitAcik ? 1 : kayitFs == 0 ? 4 : kayitFs == 2 ? 5 : kayitDosya ? 3 : 2;
  yazD(VP_KAYIT_DURUM, d);
  uint32_t sn = kayitDosya ? (millis() - kayitSurusBasMs) / 1000 : 0;      // surusun tamami (parcalar dahil)
  yazD(VP_KAYIT_DK, (uint16_t)min<uint32_t>(sn / 60, 999));
  yazD(VP_KAYIT_SN0, (sn % 60) / 10);
  yazD(VP_KAYIT_SN1, sn % 10);
  yazD(VP_KAYIT_ADET, kayitAdet);
  size_t dolu = min(kayitKullanilan + kayitYazilan, kayitToplam);
  yazD(VP_KAYIT_DOLULUK, kayitToplam ? (uint16_t)((uint64_t)dolu * 100 / kayitToplam) : 0);
  float bosSaat = kayitToplam ? (float)(kayitToplam - dolu) / (sizeof(KayitSatir) * 10.0f * 3600.0f) : 0.0f;
  yazD(VP_KAYIT_BOS_SAAT, (uint16_t)lroundf(min(bosSaat, 99.9f) * 10));
}


// ---------------- indirme (web, guncelleme modunda) ----------------

// v / 10^hane, sabit ondalik; ond: ondalik isareti
static void kayitSayi(String &o, long v, uint8_t hane, char ond) {
  if (v < 0) { o += '-'; v = -v; }
  if (hane == 0) { o += v; return; }
  long p = hane == 1 ? 10 : hane == 2 ? 100 : 10000000;
  o += v / p;
  o += ond;
  char b[12];
  snprintf(b, sizeof b, "%0*ld", hane, v % p);
  o += b;
}

static void kayitSatirYaz(String &o, const KayitSatir &s, const KayitBaslik &b, char ayr, char ond) {
  kayitSayi(o, (s.ms + 5) / 10, 2, ond); o += ayr;                            // zaman, sn (yuzde bir)
  if (b.zamanVar) {                                                           // yerel saat (UTC+3)
    long t = (long)b.saat * 3600 + b.dakika * 60 + b.saniye + ((long)s.ms - (long)b.zamanMs) / 1000 + 3 * 3600;
    t = ((t % 86400) + 86400) % 86400;
    char h[12];
    snprintf(h, sizeof h, "%02ld:%02ld:%02ld", t / 3600, t / 60 % 60, t % 60);
    o += h;
  }
  o += ayr; o += s.rpm;
  o += ayr; kayitSayi(o, s.map10, 1, ond);
  o += ayr; o += s.tps;
  o += ayr; o += s.clt;
  o += ayr; o += s.iat;
  o += ayr; kayitSayi(o, s.aku10, 1, ond);
  o += ayr; o += s.ve;
  o += ayr; kayitSayi(o, s.pw100, 2, ond);
  o += ayr; o += s.duty;
  o += ayr; kayitSayi(o, s.avans10, 1, ond);
  o += ayr; o += s.ego;
  o += ayr; o += s.isinma;
  o += ayr; kayitSayi(o, s.dwell10, 1, ond);
  o += ayr; if (s.yakit100 != 0xFFFF) kayitSayi(o, s.yakit100, 2, ond);
  o += ayr; if (s.hiz10 != 0xFFFF) kayitSayi(o, s.hiz10, 1, ond);
  o += ayr; if (s.hiz10 != 0xFFFF) kayitSayi(o, s.enlem, 7, ond);
  o += ayr; if (s.hiz10 != 0xFFFF) kayitSayi(o, s.boylam, 7, ond);
  o += ayr; if (s.hiz10 != 0xFFFF) o += s.rakim;
  o += ayr; o += s.uydu;
  o += ayr; o += s.bitler;
  o += '\n';
}

// 1970-01-01'den gun ve tersi (Howard Hinnant'in algoritmalari; GPS tarihi UTC)
static int32_t kayitGunNo(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400), doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  return era * 146097 + (int32_t)(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}
static void kayitGunTarih(int32_t z, int &y, unsigned &m, unsigned &d) {
  z += 719468;
  int era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y = (int)yoe + era * 400 + (m <= 2);
}
// Kaydin ilk satirinin (ms = 0) UTC zamani, ms
static int64_t kayitBasMsUtc(const KayitBaslik &b) {
  return ((int64_t)kayitGunNo(b.yil, b.ay, b.gun) * 86400 + b.saat * 3600L + b.dakika * 60L + b.saniye) * 1000 - b.zamanMs;
}

// GPX: saniyede bir nokta (konumlu satirlar), saat biliniyorsa zamanli
static void kayitGpx(FILE *f, const KayitBaslik &b, long no) {
  char ad[64];
  snprintf(ad, sizeof ad, "attachment; filename=trip_surus_%05ld.gpx", no);
  web.sendHeader("Content-Disposition", ad);
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, "application/gpx+xml", "");
  String o = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<gpx version=\"1.1\" creator=\"ESP32 Trip Computer\" "
             "xmlns=\"http://www.topografix.com/GPX/1/1\"><trk><name>Surus " + String(no) + "</name><trkseg>\n";
  int64_t e0 = b.zamanVar ? kayitBasMsUtc(b) : 0;
  static KayitSatir s[32];
  uint32_t sonMs = 0;
  bool ilk = true;
  size_t n;
  while ((n = fread(s, sizeof(KayitSatir), 32, f)) > 0) {
    bekciBesle();
    for (size_t i = 0; i < n; i++) {
      const KayitSatir &r = s[i];
      if (r.hiz10 == 0xFFFF || (!r.enlem && !r.boylam) || (!ilk && r.ms - sonMs < 1000)) continue;
      ilk = false;
      sonMs = r.ms;
      char p[192];
      int k = snprintf(p, sizeof p, "<trkpt lat=\"%.7f\" lon=\"%.7f\"><ele>%d</ele>", r.enlem / 1e7, r.boylam / 1e7, r.rakim);
      if (b.zamanVar) {
        int64_t t = (e0 + r.ms) / 1000;
        int y; unsigned m, d;
        kayitGunTarih((int32_t)(t / 86400), y, m, d);
        long sn = (long)(t % 86400);
        k += snprintf(p + k, sizeof p - k, "<time>%04d-%02u-%02uT%02ld:%02ld:%02ldZ</time>", y, m, d, sn / 3600, sn / 60 % 60, sn % 60);
      }
      snprintf(p + k, sizeof p - k, "</trkpt>\n");
      o += p;
    }
    if (o.length() > 3500) { web.sendContent(o); o = ""; }
  }
  o += "</trkseg></trk></gpx>\n";
  web.sendContent(o);
  web.sendContent("");
  fclose(f);
}

// Ham kayit (grafik sayfasi indirir): baslik + satirlar, oldugu gibi
static void kayitHam() {
  long no = web.arg("no").toInt();
  char yol[32];
  kayitYolu(yol, sizeof yol, (uint32_t)no);
  if (kayitDosya && (uint32_t)no == kayitNo) kayitBosalt(true);       // acik kaydin son verisi de gelsin
  FILE *f = fopen(yol, "rb");
  if (!f) { web.send(404, "text/plain", "kayit yok"); return; }
  struct stat st;
  size_t boy = fstat(fileno(f), &st) == 0 ? (size_t)st.st_size : 0;
  web.sendHeader("Cache-Control", "no-store");
  web.setContentLength(boy);
  web.send(200, "application/octet-stream", "");
  static uint8_t tampon[4096];
  size_t gonderilen = 0, n;
  while (gonderilen < boy && (n = fread(tampon, 1, min(sizeof tampon, boy - gonderilen), f)) > 0) {
    web.sendContent((const char *)tampon, n);
    gonderilen += n;
    bekciBesle();                                   // buyuk kayit saniyeler surer
  }
  fclose(f);
}

static void kayitGrafik() { web.send_P(200, "text/html; charset=utf-8", GRAFIK_HTML); }

static void kayitIndir() {
  long no = web.arg("no").toInt();
  bool msl = web.arg("bicim") == "msl";
  char yol[32];
  kayitYolu(yol, sizeof yol, (uint32_t)no);
  if (kayitDosya && (uint32_t)no == kayitNo) kayitBosalt(true);       // acik kaydin son verisi de gelsin
  FILE *f = fopen(yol, "rb");
  if (!f) { web.send(404, "text/plain", "kayit yok"); return; }
  KayitBaslik b;
  if (fread(&b, sizeof b, 1, f) != 1 || memcmp(b.imza, "SRK1", 4) != 0 || b.satirBoy != sizeof(KayitSatir)) {
    fclose(f);
    web.send(400, "text/plain", "taninmayan kayit");
    return;
  }
  if (web.arg("bicim") == "gpx") { kayitGpx(f, b, no); return; }
  char ad[64];
  snprintf(ad, sizeof ad, "attachment; filename=trip_surus_%05ld.%s", no, msl ? "msl" : "csv");
  web.sendHeader("Content-Disposition", ad);
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, msl ? "text/plain; charset=utf-8" : "text/csv; charset=utf-8", "");
  char ayr = msl ? '\t' : ';', ond = msl ? '.' : ',';
  String o;
  o.reserve(4500);
  if (msl) {
    o = "ESP32 Trip Computer surus kaydi\n";
    o += "Time\tClock\tRPM\tMAP\tTPS\tCLT\tMAT\tBatt V\tVE\tPW\tDutyCycle\tSparkAdv\tEGO cor\tWarmup\tDwell\tFuel Flow\tSpeed\tLatitude\tLongitude\tAltitude\tSats\tStatus\n";
    o += "s\t\trpm\tkPa\t%\tC\tC\tV\t%\tms\t%\tdeg\t%\t%\tms\tL/h\tkm/h\tdeg\tdeg\tm\t\t\n";
  } else {
    o = "zaman_sn;saat;rpm;map_kpa;tps_yuzde;clt_c;iat_c;aku_v;ve_yuzde;pw_ms;duty_yuzde;avans_derece;ego_yuzde;isinma_yuzde;"
        "dwell_ms;yakit_lsaat;hiz_kmh;enlem;boylam;rakim_m;uydu;motor_bitleri\n";
  }
  static KayitSatir s[32];
  size_t n;
  while ((n = fread(s, sizeof(KayitSatir), 32, f)) > 0) {
    bekciBesle();                                   // buyuk kayit indirmesi saniyeler surer
    for (size_t i = 0; i < n; i++) kayitSatirYaz(o, s[i], b, ayr, ond);
    if (o.length() > 3500) { web.sendContent(o); o = ""; }
  }
  if (o.length()) web.sendContent(o);
  web.sendContent("");
  fclose(f);
}

// Sayi: Turkce virgul (US'de nokta)
static String kayitOnd(float v, uint8_t hane) {
  char b[16];
  snprintf(b, sizeof b, "%.*f", hane, v);
  if (!birimUS) for (char *p = b; *p; p++) if (*p == '.') *p = ',';
  return String(b);
}

// "42:05" ya da "1:02:05"
static String kayitSure(uint32_t sn) {
  char b[16];
  if (sn >= 3600) snprintf(b, sizeof b, "%lu:%02lu:%02lu", (unsigned long)(sn / 3600), (unsigned long)(sn / 60 % 60), (unsigned long)(sn % 60));
  else            snprintf(b, sizeof b, "%lu:%02lu", (unsigned long)(sn / 60), (unsigned long)(sn % 60));
  return String(b);
}

static void kayitSayfa() {
  struct Ozet { uint32_t no; uint32_t boy; uint32_t satir; KayitBaslik b; KayitOzet z; bool zVar; };
  static Ozet liste[64];
  uint16_t n = 0;
  DIR *d = opendir("/kayit");
  if (d) {
    struct dirent *e;
    unsigned long no;
    while ((e = readdir(d)) != nullptr) {
      if (!kayitAdi(e->d_name, no)) continue;
      uint16_t yer = n;
      if (n == 64) {                                  // en yeni 64 kayit (dizin ada gore sirali gelir)
        yer = 0;
        for (uint16_t i = 1; i < 64; i++) if (liste[i].no < liste[yer].no) yer = i;
        if (no < liste[yer].no) continue;
      }
      char yol[32];
      kayitYolu(yol, sizeof yol, no);
      struct stat st;
      if (stat(yol, &st) != 0) continue;
      if (n < 64) n++;
      Ozet &z = liste[yer];
      z.no = no;
      z.boy = st.st_size;
      z.satir = z.boy > sizeof(KayitBaslik) ? (z.boy - sizeof(KayitBaslik)) / sizeof(KayitSatir) : 0;
      z.zVar = false;
      memset(&z.b, 0, sizeof z.b);
      if (kayitDosya && no == kayitNo) { z.b = kayitBas; z.satir = kayitSatirSay; }
      else {
        FILE *f = fopen(yol, "rb");
        if (f) { fread(&z.b, sizeof z.b, 1, f); fclose(f); }
        kayitOzetYolu(yol, sizeof yol, no);
        f = fopen(yol, "rb");
        if (f) { z.zVar = fread(&z.z, sizeof z.z, 1, f) == 1 && memcmp(z.z.imza, "OZT1", 4) == 0; fclose(f); }
      }
    }
    closedir(d);
  }
  for (uint16_t i = 1; i < n; i++) for (uint16_t j = i; j > 0 && liste[j - 1].no < liste[j].no; j--) { Ozet t = liste[j]; liste[j] = liste[j - 1]; liste[j - 1] = t; }
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, "text/html; charset=utf-8", "");
  String h = F("<!DOCTYPE html><html lang=tr><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
               "<title>Sürüş kayıtları</title><style>body{font-family:-apple-system,Segoe UI,sans-serif;background:#0b0d10;color:#eee;"
               "margin:0 auto;padding:12px 16px 30px;max-width:640px}a{color:#4a9eff}button{font-size:15px;padding:10px 14px;border:0;"
               "border-radius:8px;background:#e0262e;color:#fff}p{color:#8a929b;font-size:13px}.k{background:#15191d;border-radius:12px;"
               "padding:10px 12px;margin:10px 0;font-size:14px;line-height:1.45}.k .u{font-size:15px}.k i{font-style:normal;font-size:11px;"
               "color:#8a929b;border:1px solid #2a3038;border-radius:9px;padding:1px 7px;margin-left:5px}.k i.s{color:#3ddc97;"
               "border-color:#3ddc97}.a{color:#8a929b;font-size:13px}.l{margin-top:4px;font-size:13px}</style></head><body>"
               "<h2>Sürüş kayıtları</h2>");
  h += "<p>Hafıza: %" + String(kayitToplam ? (unsigned long)((uint64_t)kayitKullanilan * 100 / kayitToplam) : 0UL) + " dolu, " + String(n) +
       F(" kayıt. Grafik telefonda çizilir, internet gerekmez. Excel: Türkçe Excel'de çift tıkla açılır. MSL: MegaLogViewer. "
         "GPX: GPS izi, harita uygulamaları için.</p>");
  web.sendContent(h);
  const char *us = birimUS ? "&us=1" : "";
  for (uint16_t i = 0; i < n; i++) {
    const Ozet &z = liste[i];
    bool acik = kayitDosya && z.no == kayitNo;
    char bas[24] = "saat yok";
    if (z.b.zamanVar) {                                   // yerel saat (UTC+3), gun donumu dahil
      int64_t t = kayitBasMsUtc(z.b) / 1000 + 3 * 3600;
      int y; unsigned m, g;
      kayitGunTarih((int32_t)(t / 86400), y, m, g);
      long sn = (long)(t % 86400);
      snprintf(bas, sizeof bas, "%02u.%02u.%04d %02ld:%02ld", g, m, y, sn / 3600, sn / 60 % 60);
    }
    char no5[8];
    snprintf(no5, sizeof no5, "%05lu", (unsigned long)z.no);
    String c = "<div class=k><div class=u><b>" + String(no5) + "</b> &nbsp;" + bas;
    if (z.b.parca) c += "<i>devam</i>";
    if (z.b.demo) c += "<i>demo</i>";
    if (acik) c += "<i class=s>sürüyor</i>";
    c += "</div><div>" + kayitSure(z.zVar ? z.z.sureMs / 1000 : z.satir / 10);
    if (z.zVar) {
      const KayitOzet &o = z.z;
      if (o.hizVar) c += " · " + kayitOnd(o.km * (birimUS ? KM_MI : 1.0f), 1) + (birimUS ? " mi" : " km");
      if (o.litre > 0) {
        c += " · " + kayitOnd(o.litre * (birimUS ? L_GAL : 1.0f), o.litre < 10 ? 2 : 1) + (birimUS ? " gal" : " L");
        if (o.km >= 1) c += birimUS ? " (" + kayitOnd(o.km * KM_MI / (o.litre * L_GAL), 1) + " MPG)" : " (" + kayitOnd(o.litre / o.km * 100, 1) + " L/100)";
      }
      c += "</div><div class=a>En yüksek: ";
      if (o.hizVar) c += kayitOnd(o.maxHiz10 / 10.0f * (birimUS ? KM_MI : 1.0f), 0) + (birimUS ? " mph · " : " km/h · ");
      c += String(o.maxRpm) + " rpm · CLT " + kayitOnd(birimUS ? o.maxClt * 1.8f + 32 : o.maxClt, 0) + (birimUS ? " °F" : " °C");
      if (o.maxMap10 > 1060) c += " · boost " + (birimUS ? kayitOnd((o.maxMap10 / 10.0f - 101.3f) * KPA_PSI, 1) + " psi"
                                                         : kayitOnd((o.maxMap10 / 10.0f - 101.3f) / 100.0f, 2) + " bar");
    } else if (!acik) c += " <span class=a>· özet hazırlanıyor</span>";
    char l[240];
    snprintf(l, sizeof l, "</div><div class=l><a href='/kayit/grafik?no=%lu%s'>Grafik</a> · <a href='/kayit/indir?no=%lu&bicim=csv'>Excel</a> · "
             "<a href='/kayit/indir?no=%lu&bicim=msl'>MSL</a>", (unsigned long)z.no, us, (unsigned long)z.no, (unsigned long)z.no);
    c += l;
    if (z.zVar && z.z.gps) c += " · <a href='/kayit/indir?no=" + String(z.no) + "&bicim=gpx'>GPX</a>";
    c += " · <span class=a>" + (z.boy >= 1048576 ? kayitOnd(z.boy / 1048576.0f, 1) + " MB" : String(z.boy / 1024) + " KB") + "</span></div></div>";
    web.sendContent(c);
  }
  web.sendContent(F("<form method=post action=/kayit/sil style='margin-top:24px'><label><input type=checkbox name=eminim value=1> Eminim</label> "
                    "<button>Bütün kayıtları sil</button></form><p><a href='/'>Ana sayfa</a></p></body></html>"));
  web.sendContent("");
}

// Butun kayitlar (acik olan haric); "Eminim" isaretli olmali
static void kayitSil() {
  if (web.arg("eminim") != "1") { web.send(400, "text/plain", "Eminim kutusunu isaretle"); return; }
  uint16_t silinen = 0;
  DIR *d = opendir("/kayit");
  if (d) {
    struct dirent *e;
    char yol[32];
    while ((e = readdir(d)) != nullptr) {
      unsigned long no;
      if (!kayitAdi(e->d_name, no) || (kayitDosya && no == kayitNo)) continue;
      kayitYolu(yol, sizeof yol, no);
      if (unlink(yol) == 0) silinen++;
      kayitOzetYolu(yol, sizeof yol, no);
      unlink(yol);
    }
    closedir(d);
  }
  kayitYerMs = 0;
  Serial.printf("[kayit] web'den %u kayit silindi\n", silinen);
  web.sendHeader("Location", "/kayit");
  web.send(303);
}

// guncellemeModu acilinca (baglanti.ino)
void kayitWebKaydet() {
  web.on("/kayit", HTTP_GET, kayitSayfa);
  web.on("/kayit/indir", HTTP_GET, kayitIndir);
  web.on("/kayit/sil", HTTP_POST, kayitSil);
  web.on("/kayit/grafik", HTTP_GET, kayitGrafik);
  web.on("/kayit/ham", HTTP_GET, kayitHam);
}
