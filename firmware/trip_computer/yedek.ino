// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  AYAR YEDEGI (web, guncelleme modunda): ayarlari indir, baska karta yukle
//
//  Masadaki karttan yeni karta gecerken ya da yedek icin. Dosya duz metin, satir basina bir anahtar:
//  ad alani <TAB> anahtar <TAB> tip <TAB> deger (sayilar ondalik, metin ve bloklar onaltilik).
//  Ad alanlari: "sierraui" (ekran ve ayarlar, trip_computer.ino) ve "sparkfuel" (yakit / yol sayaclari, SparkEcu).
//  - Hic tasinmayanlar (karta ozel): cihazin kendi ag adi ve sifresi, kayit sayaci, guncelleme durumu.
//  - Yalniz istenirse yuklenenler (olcum verisi, masada demo ile birikir): yolculuk, yakit sayaclari,
//    performans dereceleri, tur cizgisi, barometre gecmisi, son konum. Yakit kalibrasyonu (katsayi) ayar sayilir.
//  - WiFi sifreleri (wifi_sifre, wifi_sifre2...) dosyaya yalniz istenirse girer (dosya duz metin).
//  Yukleme bitince cihaz yeniden baslar: ayarlar acilista okunuyor.
// ════════════════════════════════════════════════════════════════

// nvs.h ana dosyada (trip_computer.ino): Arduino'nun prototipleri bu dosyanin basindan once geliyor

static const char *const YEDEK_AD[] = { "sierraui", "sparkfuel" };
static const char *const YEDEK_HIC[] = { "ap_no", "ap_sifre", "kayit_no", "dene_surum", "geri_alinan", "gunc_acik", "gunc_sonra" };
static const char *const YEDEK_VERI[] = { "yol", "perf_eniyi", "tur_cizgi", "baro", "konum" };
static const size_t YEDEK_MAX = 16384;
static char  *yedekTampon = nullptr;
static size_t yedekBoy = 0;
static bool   yedekTasma = false;

static bool yedekListede(const char *k, const char *const *liste, size_t n) {
  for (size_t i = 0; i < n; i++) if (strcmp(k, liste[i]) == 0) return true;
  return false;
}

// Olcum verisi mi (yalniz istenirse yuklenir). sparkfuel'de sayaclar veri; kalibrasyon (cal*, son100) ayar: ayni araba
static bool yedekVeriMi(const char *ad, const char *k) {
  static const char *const YAKIT_VERI[] = { "L", "h", "km", "ref" };
  if (strcmp(ad, "sparkfuel") == 0) return yedekListede(k, YAKIT_VERI, sizeof YAKIT_VERI / sizeof *YAKIT_VERI);
  return yedekListede(k, YEDEK_VERI, sizeof YEDEK_VERI / sizeof *YEDEK_VERI);
}

static const char *yedekTipAdi(nvs_type_t t) {
  switch (t) {
    case NVS_TYPE_U8:  return "u8";  case NVS_TYPE_I8:  return "i8";
    case NVS_TYPE_U16: return "u16"; case NVS_TYPE_I16: return "i16";
    case NVS_TYPE_U32: return "u32"; case NVS_TYPE_I32: return "i32";
    case NVS_TYPE_U64: return "u64"; case NVS_TYPE_I64: return "i64";
    case NVS_TYPE_STR: return "str"; case NVS_TYPE_BLOB: return "blob";
    default:           return nullptr;
  }
}

static void yedekHex(String &o, const uint8_t *b, size_t n) {
  static const char H[] = "0123456789abcdef";
  for (size_t i = 0; i < n; i++) { o += H[b[i] >> 4]; o += H[b[i] & 15]; }
}

// Bir anahtarin degerini satir sonuna ekler; okunamazsa false
static bool yedekDeger(String &o, nvs_handle_t h, const char *k, nvs_type_t t) {
  char s[24];
  switch (t) {
    case NVS_TYPE_U8:  { uint8_t v;  if (nvs_get_u8(h, k, &v))  return false; snprintf(s, sizeof s, "%u", v); break; }
    case NVS_TYPE_I8:  { int8_t v;   if (nvs_get_i8(h, k, &v))  return false; snprintf(s, sizeof s, "%d", v); break; }
    case NVS_TYPE_U16: { uint16_t v; if (nvs_get_u16(h, k, &v)) return false; snprintf(s, sizeof s, "%u", v); break; }
    case NVS_TYPE_I16: { int16_t v;  if (nvs_get_i16(h, k, &v)) return false; snprintf(s, sizeof s, "%d", v); break; }
    case NVS_TYPE_U32: { uint32_t v; if (nvs_get_u32(h, k, &v)) return false; snprintf(s, sizeof s, "%lu", (unsigned long)v); break; }
    case NVS_TYPE_I32: { int32_t v;  if (nvs_get_i32(h, k, &v)) return false; snprintf(s, sizeof s, "%ld", (long)v); break; }
    case NVS_TYPE_U64: { uint64_t v; if (nvs_get_u64(h, k, &v)) return false; snprintf(s, sizeof s, "%llu", (unsigned long long)v); break; }
    case NVS_TYPE_I64: { int64_t v;  if (nvs_get_i64(h, k, &v)) return false; snprintf(s, sizeof s, "%lld", (long long)v); break; }
    case NVS_TYPE_STR:
    case NVS_TYPE_BLOB: {
      size_t n = 0;
      if ((t == NVS_TYPE_STR ? nvs_get_str(h, k, nullptr, &n) : nvs_get_blob(h, k, nullptr, &n)) != ESP_OK || n > 4000) return false;
      uint8_t *b = (uint8_t *)malloc(n ? n : 1);
      if (!b) return false;
      esp_err_t e = t == NVS_TYPE_STR ? nvs_get_str(h, k, (char *)b, &n) : nvs_get_blob(h, k, b, &n);
      if (e == ESP_OK) yedekHex(o, b, t == NVS_TYPE_STR && n ? n - 1 : n);   // metnin sondaki 0'i yazilmaz
      free(b);
      return e == ESP_OK;
    }
    default: return false;
  }
  o += s;
  return true;
}

// GET /ayarlar.txt (?sifre=1: WiFi sifreleri de)
static void yedekIndir() {
  bool sifre = web.arg("sifre") == "1";
  String o = "# ESP32 Trip Computer ayar yedegi\n# surum " + surumYazi() + "\n# ad_alani\tanahtar\ttip\tdeger\n";
  uint16_t adet = 0;
  for (const char *ad : YEDEK_AD) {
    nvs_handle_t h;
    if (nvs_open(ad, NVS_READONLY, &h) != ESP_OK) continue;
    nvs_iterator_t it = nullptr;
    esp_err_t e = nvs_entry_find(NVS_DEFAULT_PART_NAME, ad, NVS_TYPE_ANY, &it);
    while (e == ESP_OK) {
      nvs_entry_info_t bilgi;
      nvs_entry_info(it, &bilgi);
      const char *tip = yedekTipAdi(bilgi.type);
      if (tip && !yedekListede(bilgi.key, YEDEK_HIC, sizeof YEDEK_HIC / sizeof *YEDEK_HIC) &&
          (sifre || strncmp(bilgi.key, "wifi_sifre", 10) != 0)) {
        String satir = String(ad) + "\t" + bilgi.key + "\t" + tip + "\t";
        if (yedekDeger(satir, h, bilgi.key, bilgi.type)) { o += satir; o += '\n'; adet++; }
      }
      e = nvs_entry_next(&it);
    }
    nvs_release_iterator(it);
    nvs_close(h);
  }
  Serial.printf("[yedek] %u anahtar indirildi%s\n", adet, sifre ? " (WiFi sifreleriyle)" : "");
  web.sendHeader("Content-Disposition", "attachment; filename=trip_ayarlar.txt");
  web.send(200, "text/plain; charset=utf-8", o);
}

// POST /ayarlar/yukle: dosya parca parca gelir
static void yedekYukleParca() {
  bekciBesle();
  HTTPUpload &u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    free(yedekTampon);
    yedekTampon = (char *)malloc(YEDEK_MAX + 1);
    yedekBoy = 0;
    yedekTasma = yedekTampon == nullptr;
  } else if (u.status == UPLOAD_FILE_WRITE && !yedekTasma) {
    if (yedekBoy + u.currentSize > YEDEK_MAX) yedekTasma = true;
    else { memcpy(yedekTampon + yedekBoy, u.buf, u.currentSize); yedekBoy += u.currentSize; }
  }
}

static int yedekHexDeger(char c) {
  return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

// Tek satiri yazar; 1 yazildi, 0 bilerek atlandi, -1 hatali
static int yedekSatirYaz(char *satir, bool veri) {
  char *ad = strtok(satir, "\t"), *k = strtok(nullptr, "\t"), *tip = strtok(nullptr, "\t"), *v = strtok(nullptr, "\t\r");
  if (!ad || !k || !tip || !v || strlen(k) > 15) return -1;
  bool adOk = false;
  for (const char *a : YEDEK_AD) if (strcmp(ad, a) == 0) adOk = true;
  if (!adOk) return -1;
  if (yedekListede(k, YEDEK_HIC, sizeof YEDEK_HIC / sizeof *YEDEK_HIC)) return 0;
  if (!veri && yedekVeriMi(ad, k)) return 0;
  nvs_handle_t h;
  if (nvs_open(ad, NVS_READWRITE, &h) != ESP_OK) return -1;
  esp_err_t e = ESP_FAIL;
  char *son;
  if      (!strcmp(tip, "u8"))  e = nvs_set_u8(h, k, (uint8_t)strtoul(v, &son, 10));
  else if (!strcmp(tip, "i8"))  e = nvs_set_i8(h, k, (int8_t)strtol(v, &son, 10));
  else if (!strcmp(tip, "u16")) e = nvs_set_u16(h, k, (uint16_t)strtoul(v, &son, 10));
  else if (!strcmp(tip, "i16")) e = nvs_set_i16(h, k, (int16_t)strtol(v, &son, 10));
  else if (!strcmp(tip, "u32")) e = nvs_set_u32(h, k, (uint32_t)strtoul(v, &son, 10));
  else if (!strcmp(tip, "i32")) e = nvs_set_i32(h, k, (int32_t)strtol(v, &son, 10));
  else if (!strcmp(tip, "u64")) e = nvs_set_u64(h, k, strtoull(v, &son, 10));
  else if (!strcmp(tip, "i64")) e = nvs_set_i64(h, k, strtoll(v, &son, 10));
  else if (!strcmp(tip, "str") || !strcmp(tip, "blob")) {
    size_t n = strlen(v);
    if (n % 2 == 0 && n / 2 <= 4000) {
      uint8_t *b = (uint8_t *)malloc(n / 2 + 1);
      bool ok = b != nullptr;
      for (size_t i = 0; ok && i < n / 2; i++) {
        int a = yedekHexDeger(v[2 * i]), c = yedekHexDeger(v[2 * i + 1]);
        if (a < 0 || c < 0) ok = false; else b[i] = (uint8_t)(a * 16 + c);
      }
      if (ok) {
        if (tip[0] == 's') { b[n / 2] = 0; e = nvs_set_str(h, k, (char *)b); }
        else e = nvs_set_blob(h, k, b, n / 2);
      }
      free(b);
    }
  }
  if (e == ESP_OK) e = nvs_commit(h);
  nvs_close(h);
  return e == ESP_OK ? 1 : -1;
}

static void yedekYukleBitti() {
  bool veri = web.arg("veri") == "1";
  if (!yedekTampon || yedekTasma || yedekBoy == 0) {
    free(yedekTampon); yedekTampon = nullptr;
    web.send(400, "text/plain; charset=utf-8", "Dosya okunamadi (bos ya da 16 KB'tan buyuk).");
    return;
  }
  yedekTampon[yedekBoy] = 0;
  if (strncmp(yedekTampon, "# ESP32 Trip Computer ayar yedegi", 33) != 0 &&
      strncmp(yedekTampon, "# Sierra Trip Computer ayar yedegi", 34) != 0) {      // eski ad
    free(yedekTampon); yedekTampon = nullptr;
    web.send(400, "text/plain; charset=utf-8", "Bu bir ayar yedegi degil.");
    return;
  }
  uint16_t yazilan = 0, atlanan = 0, hatali = 0;
  char *p = yedekTampon;
  while (p && *p) {
    char *nl = strchr(p, '\n');
    if (nl) *nl = 0;
    if (*p && *p != '#') {
      int r = yedekSatirYaz(p, veri);
      if (r > 0) yazilan++; else if (r == 0) atlanan++; else hatali++;
    }
    p = nl ? nl + 1 : nullptr;
  }
  free(yedekTampon); yedekTampon = nullptr;
  Serial.printf("[yedek] yuklendi: %u yazildi, %u atlandi, %u hatali; yeniden basliyor\n", yazilan, atlanan, hatali);
  String h = "<!DOCTYPE html><html lang=tr><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
             "<style>body{font-family:-apple-system,Segoe UI,sans-serif;background:#0b0d10;color:#eee;margin:20px}</style></head><body>"
             "<h2>Ayarlar yuklendi</h2><p>" + String(yazilan) + " ayar yazildi, " + String(atlanan) + " atlandi, " + String(hatali) +
             " hatali satir. Cihaz yeniden basliyor; bu sayfayi kapatabilirsin.</p></body></html>";
  web.send(200, "text/html; charset=utf-8", h);
  delay(600);                                  // cevap gitsin
  ESP.restart();
}

// guncellemeModu acilinca (baglanti.ino)
void yedekWebKaydet() {
  web.on("/ayarlar.txt", HTTP_GET, yedekIndir);
  web.on("/ayarlar/yukle", HTTP_POST, yedekYukleBitti, yedekYukleParca);
}
