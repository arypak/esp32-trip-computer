// ════════════════════════════════════════════════════════════════
//  SURUS KAYDI (AYARLAR > KAYIT, ekran resmi 16)
//
//  ECU'dan her yeni pakette (10 Hz) bir satir: devir, MAP, TPS, CLT, IAT, aku, VE, enjektor suresi
//  ve dolulugu, avans, EGO ve isinma duzeltmesi, ates suresi (dwell), anlik yakit, motor bitleri;
//  GPS'ten hiz, konum, rakim, uydu. Satir 39 bayt (ikili), saatte ~1,4 MB.
//  Her surus ayri dosya /kayit/kNNNNN.srk (NNNNN: NVS "kayit_no"): ECU verisi gelince baslar, 5 sn
//  kesilince kapanir. Demo modunda da kaydeder (baslikta isaretli; masada denemek icin).
//
//  Dosya sistemi LittleFS (ani guc kesilmesine dayanikli), ESP32 flash'inin veri bolumunde: PCB'de
//  "ffat" (9,9 MB, ~7 saat), Super Mini'de "spiffs" (128 KB, ~5 dk). Bolum etiketle degil dogrudan
//  verilir (alt tipi fat olsa da). Baglama / ilk bicimlendirme ayri gorevde: acilis beklemez.
//  Tampon 3 sn'de bir kalici yazilir (fsync): kontak kapaninca en fazla son 3 sn gider.
//  Doluluk %85'i gecince en eski kayitlar silinir (%70'e inene kadar; acik kayit silinmez).
//
//  Indirme (guncelleme modunda, baglanti.ino'daki web sunucusu): http://sierra.local/kayit
//    bicim=csv  Excel (Turkce): ; ayirici, virgul ondalik
//    bicim=msl  MegaLogViewer: sekme ayirici, nokta ondalik, ad ve birim satiri
// ════════════════════════════════════════════════════════════════

// KayitSatir ve KayitBaslik ana dosyada (fonksiyon parametresi; Arduino prototipleri en basa koyar)

static const esp_partition_t *kayitBolum = nullptr;
static volatile uint8_t kayitFs = 0;           // 0 hazirlaniyor, 1 hazir, 2 yok
static bool          kayitAcik = true;         // NVS "kayit"
static FILE         *kayitDosya = nullptr;
static uint32_t      kayitNo = 0;              // acik dosya
static unsigned long kayitBasMs = 0, kayitSonCerceveMs = 0, kayitYazMs = 0, kayitYerMs = 0;
static uint32_t      kayitSatirSay = 0;
static bool          kayitZamanYazildi = false;
static uint8_t       kayitTampon[2048];
static size_t        kayitTamponBoy = 0;
static size_t        kayitToplam = 0, kayitKullanilan = 0;
static uint16_t      kayitAdet = 0;

static void kayitYolu(char *b, size_t n, uint32_t no) { snprintf(b, n, "/kayit/k%05lu.srk", (unsigned long)no); }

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
  vTaskDelete(nullptr);
}

void kayitBaslat() {
  kayitAcik = uiPrefs.getUChar("kayit", 1) == 1;
  xTaskCreatePinnedToCore(kayitFsGorev, "kayitfs", 8192, nullptr, 1, nullptr, 0);
}

// Kayit dosyalari: en eski ve en yeni numara, adet
static void kayitTara(uint32_t &enEski, uint32_t &enYeni, uint16_t &adet) {
  enEski = UINT32_MAX; enYeni = 0; adet = 0;
  DIR *d = opendir("/kayit");
  if (!d) return;
  struct dirent *e;
  while ((e = readdir(d)) != nullptr) {
    unsigned long no;
    if (sscanf(e->d_name, "k%lu.srk", &no) == 1) {
      adet++;
      if (no < enEski) enEski = no;
      if (no > enYeni) enYeni = no;
    }
  }
  closedir(d);
}

// Doluluk %85'i gecerse en eskiyi sil, %70'e inene kadar (acik kayit haric)
static void kayitYerKontrol() {
  if (!kayitBolum) return;
  esp_littlefs_partition_info(kayitBolum, &kayitToplam, &kayitKullanilan);
  uint32_t eski, yeni;
  kayitTara(eski, yeni, kayitAdet);
  if (!kayitToplam || kayitKullanilan * 100 <= kayitToplam * 85) return;
  while (kayitAdet > 0 && kayitKullanilan * 100 > kayitToplam * 70) {
    if (kayitDosya && eski == kayitNo) break;
    char yol[32];
    kayitYolu(yol, sizeof yol, eski);
    unlink(yol);
    Serial.printf("[kayit] yer acmak icin silindi: %s\n", yol);
    esp_littlefs_partition_info(kayitBolum, &kayitToplam, &kayitKullanilan);
    kayitTara(eski, yeni, kayitAdet);
  }
}

static void kayitBosalt(bool kalici) {
  if (!kayitDosya) return;
  if (kayitTamponBoy) { fwrite(kayitTampon, 1, kayitTamponBoy, kayitDosya); kayitTamponBoy = 0; }
  if (kalici) { fflush(kayitDosya); fsync(fileno(kayitDosya)); }
}

static void kayitKapat() {
  if (!kayitDosya) return;
  kayitBosalt(true);
  fclose(kayitDosya);
  kayitDosya = nullptr;
  Serial.printf("[kayit] bitti: k%05lu, %lu satir (%lu sn)\n", (unsigned long)kayitNo, (unsigned long)kayitSatirSay,
                (unsigned long)(kayitSatirSay / 10));
}

static void kayitAc() {
  kayitYerKontrol();
  kayitNo = uiPrefs.getULong("kayit_no", 0) + 1;
  uiPrefs.putULong("kayit_no", kayitNo);
  char yol[32];
  kayitYolu(yol, sizeof yol, kayitNo);
  kayitDosya = fopen(yol, "wb");
  if (!kayitDosya) { Serial.printf("[kayit] acilamadi: %s\n", yol); return; }
  KayitBaslik b = {};
  memcpy(b.imza, "SRK1", 4);
  b.surum = 1;
  b.satirBoy = sizeof(KayitSatir);
  b.demo = demoMode ? 1 : 0;
  fwrite(&b, sizeof b, 1, kayitDosya);
  kayitBasMs = millis();
  kayitYazMs = kayitBasMs;
  kayitSatirSay = 0;
  kayitZamanYazildi = false;
  kayitTamponBoy = 0;
  kayitAdet++;
  Serial.printf("[kayit] basladi: %s%s\n", yol, demoMode ? " (demo)" : "");
}

// Ilk gecerli GPS saatini basliga yaz (dosya acik, tampon once yazilir)
static void kayitZamanYaz(const GpsOrnek &o, uint32_t ms) {
  kayitBosalt(false);
  KayitBaslik b;
  fflush(kayitDosya);
  fseek(kayitDosya, 0, SEEK_SET);
  if (fread(&b, sizeof b, 1, kayitDosya) != 1) memset(&b, 0, sizeof b);
  b.zamanVar = 1;
  b.yil = o.yil; b.ay = o.ay; b.gun = o.gun; b.saat = o.saat; b.dakika = o.dakika; b.saniye = o.saniye;
  b.zamanMs = ms;
  fseek(kayitDosya, 0, SEEK_SET);
  fwrite(&b, sizeof b, 1, kayitDosya);
  fseek(kayitDosya, 0, SEEK_END);
  kayitZamanYazildi = true;
}

// Her yeni ECU paketinde (gercek ya da demo)
void kayitCerceve() {
  if (!kayitAcik || kayitFs != 1) return;
  if (!kayitDosya) kayitAc();
  if (!kayitDosya) return;
  unsigned long now = millis();
  kayitSonCerceveMs = now;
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
  GpsOrnek o;
  bool gps = gpsSonOrnek(o);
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
  if (!kayitZamanYazildi && gps && o.zamanGecerli && gpsAlive()) kayitZamanYaz(o, s.ms);
  memcpy(kayitTampon + kayitTamponBoy, &s, sizeof s);
  kayitTamponBoy += sizeof s;
  kayitSatirSay++;
  if (kayitTamponBoy + sizeof s > sizeof kayitTampon) kayitBosalt(false);
}

void kayitGuncelle(unsigned long now) {
  if (kayitFs != 1) return;
  if (kayitDosya && (long)(now - kayitSonCerceveMs) > 5000) kayitKapat();          // veri kesildi (damga now'dan yeni olabilir)
  if (kayitDosya && (long)(now - kayitYazMs) >= 3000) { kayitYazMs = now; kayitBosalt(true); }
  if (kayitYerMs == 0 || now - kayitYerMs >= 60000) { kayitYerMs = now | 1; kayitYerKontrol(); }
}

void kayitAcKapa() {
  kayitAcik = !kayitAcik;
  uiPrefs.putUChar("kayit", kayitAcik ? 1 : 0);
  if (!kayitAcik) kayitKapat();
  Serial.printf("[kayit] %s\n", kayitAcik ? "acik" : "kapali");
}

// AYARLAR > KAYIT ekrani
void kayitYaz() {
  yazD(VP_KAYIT_ANAHTAR, kayitAcik ? 1 : 0);
  uint8_t d = !kayitAcik ? 1 : kayitFs == 0 ? 4 : kayitFs == 2 ? 5 : kayitDosya ? 3 : 2;
  yazD(VP_KAYIT_DURUM, d);
  uint32_t sn = kayitDosya ? (millis() - kayitBasMs) / 1000 : 0;
  yazD(VP_KAYIT_DK, (uint16_t)min<uint32_t>(sn / 60, 999));
  yazD(VP_KAYIT_SN0, (sn % 60) / 10);
  yazD(VP_KAYIT_SN1, sn % 10);
  yazD(VP_KAYIT_ADET, kayitAdet);
  yazD(VP_KAYIT_DOLULUK, kayitToplam ? (uint16_t)((uint64_t)kayitKullanilan * 100 / kayitToplam) : 0);
  float bosSaat = kayitToplam ? (float)(kayitToplam - kayitKullanilan) / (sizeof(KayitSatir) * 10.0f * 3600.0f) : 0.0f;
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
  char ad[64];
  snprintf(ad, sizeof ad, "attachment; filename=sierra_surus_%05ld.%s", no, msl ? "msl" : "csv");
  web.sendHeader("Content-Disposition", ad);
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, msl ? "text/plain; charset=utf-8" : "text/csv; charset=utf-8", "");
  char ayr = msl ? '\t' : ';', ond = msl ? '.' : ',';
  String o;
  o.reserve(4500);
  if (msl) {
    o = "Sierra yol bilgisayari surus kaydi\n";
    o += "Time\tClock\tRPM\tMAP\tTPS\tCLT\tMAT\tBatt V\tVE\tPW\tDutyCycle\tSparkAdv\tEGO cor\tWarmup\tDwell\tFuel Flow\tSpeed\tLatitude\tLongitude\tAltitude\tSats\tStatus\n";
    o += "s\t\trpm\tkPa\t%\tC\tC\tV\t%\tms\t%\tdeg\t%\t%\tms\tL/h\tkm/h\tdeg\tdeg\tm\t\t\n";
  } else {
    o = "zaman_sn;saat;rpm;map_kpa;tps_yuzde;clt_c;iat_c;aku_v;ve_yuzde;pw_ms;duty_yuzde;avans_derece;ego_yuzde;isinma_yuzde;"
        "dwell_ms;yakit_lsaat;hiz_kmh;enlem;boylam;rakim_m;uydu;motor_bitleri\n";
  }
  static KayitSatir s[32];
  size_t n;
  while ((n = fread(s, sizeof(KayitSatir), 32, f)) > 0) {
    for (size_t i = 0; i < n; i++) kayitSatirYaz(o, s[i], b, ayr, ond);
    if (o.length() > 3500) { web.sendContent(o); o = ""; }
  }
  if (o.length()) web.sendContent(o);
  web.sendContent("");
  fclose(f);
}

static void kayitSayfa() {
  struct Ozet { uint32_t no; uint32_t boy; KayitBaslik b; };
  static Ozet liste[64];
  uint16_t n = 0;
  DIR *d = opendir("/kayit");
  if (d) {
    struct dirent *e;
    while ((e = readdir(d)) != nullptr && n < 64) {
      unsigned long no;
      if (sscanf(e->d_name, "k%lu.srk", &no) != 1) continue;
      char yol[32];
      kayitYolu(yol, sizeof yol, no);
      struct stat st;
      if (stat(yol, &st) != 0) continue;
      Ozet &z = liste[n++];
      z.no = no;
      z.boy = st.st_size;
      memset(&z.b, 0, sizeof z.b);
      FILE *f = fopen(yol, "rb");
      if (f) { fread(&z.b, sizeof z.b, 1, f); fclose(f); }
    }
    closedir(d);
  }
  for (uint16_t i = 1; i < n; i++) for (uint16_t j = i; j > 0 && liste[j - 1].no < liste[j].no; j--) { Ozet t = liste[j]; liste[j] = liste[j - 1]; liste[j - 1] = t; }
  String h = F("<!DOCTYPE html><html lang=tr><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
               "<title>Sierra surus kayitlari</title><style>body{font-family:-apple-system,Segoe UI,sans-serif;background:#0b0d10;color:#eee;"
               "margin:20px;max-width:640px}table{border-collapse:collapse;width:100%}td,th{padding:8px 6px;border-bottom:1px solid #222;"
               "text-align:left;font-size:14px}a{color:#4a9eff}button{font-size:15px;padding:10px 14px;border:0;border-radius:8px;"
               "background:#e0262e;color:#fff}p{color:#888;font-size:13px}</style></head><body><h2>Surus kayitlari</h2>");
  h += "<p>Hafiza: %" + String(kayitToplam ? (unsigned long)((uint64_t)kayitKullanilan * 100 / kayitToplam) : 0UL) + " dolu, " + String(n) +
       " kayit. Excel: Turkce Excel'de cift tikla acilir. MSL: MegaLogViewer.</p><table><tr><th>No</th><th>Baslangic</th><th>Sure</th><th>Boyut</th><th>Indir</th></tr>";
  for (uint16_t i = 0; i < n; i++) {
    const Ozet &z = liste[i];
    uint32_t satir = z.boy > sizeof(KayitBaslik) ? (z.boy - sizeof(KayitBaslik)) / sizeof(KayitSatir) : 0;
    char bas[40] = "saat yok";
    if (z.b.zamanVar) {
      long t = (long)z.b.saat * 3600 + z.b.dakika * 60 + z.b.saniye - (long)z.b.zamanMs / 1000 + 3 * 3600;
      t = ((t % 86400) + 86400) % 86400;
      snprintf(bas, sizeof bas, "%02u.%02u.%04u %02ld:%02ld", z.b.gun, z.b.ay, z.b.yil, t / 3600, t / 60 % 60);
    }
    char sat[200];
    snprintf(sat, sizeof sat, "<tr><td>%lu%s%s</td><td>%s</td><td>%lu dk %02lu sn</td><td>%lu KB</td><td><a href='/kayit/indir?no=%lu&bicim=csv'>Excel</a> &middot; "
             "<a href='/kayit/indir?no=%lu&bicim=msl'>MSL</a></td></tr>", (unsigned long)z.no, z.b.demo ? " (demo)" : "",
             (kayitDosya && z.no == kayitNo) ? " (suruyor)" : "", bas, (unsigned long)(satir / 600), (unsigned long)(satir / 10 % 60),
             (unsigned long)(z.boy / 1024), (unsigned long)z.no, (unsigned long)z.no);
    h += sat;
  }
  h += F("</table><form method=post action=/kayit/sil style='margin-top:24px'><label><input type=checkbox name=eminim value=1> Eminim</label> "
         "<button>Butun kayitlari sil</button></form><p><a href='/'>Ana sayfa</a></p></body></html>");
  web.send(200, "text/html; charset=utf-8", h);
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
      if (sscanf(e->d_name, "k%lu.srk", &no) != 1 || (kayitDosya && no == kayitNo)) continue;
      kayitYolu(yol, sizeof yol, no);
      if (unlink(yol) == 0) silinen++;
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
}
