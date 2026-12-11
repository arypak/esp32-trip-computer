// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ════════════════════════════════════════════════════════════════
//  BAGLANTI (AYARLAR > BAGLANTI, ekran resmi 15)
//
//  KABLOSUZ GUNCELLEME: ESP32 kendi agini acar (TRIP-nnnn, WPA2). Ag no
//  ve 8 haneli sifre ilk acilista rastgele uretilir, NVS'te kalir, ekranda
//  yazar. Acikken:
//    - ArduinoOTA: Mac bu aga baglanip 192.168.4.1'e yazilim yukler
//      (ekranda YAZILIM GUNCELLENIYOR ve yuzde; bitince yeniden baslar).
//    - Web sayfasi http://192.168.4.1: WiFi aglari (ev WiFi'si, telefon hotspot'u; en cok 3) ve
//      internetten hava durumu secimi.
//    - Ekran dosyalari (SD kartsiz): Mac'teki uretici/wifi_yaz.py 32 KB bloklari /blok'a yollar; ESP32
//      her blogu ekranin RAM'ine (0x8000, 137 x 240 bayt) yazar, sonra T5L 0x00AA ile flash'a
//      (kilavuz "0xAA 02 mode serial port update 32.ICL"). /ekran_bitti ekrani yeniden baslatir.
//      0..103. bloklar (yazi tipi, sistem) yazilmaz; yanlis yazilirsa SD kartla geri donulur.
//    Kayitli bir WiFi agi gorunuyorsa ayni anda ona da baglanir (AP + STA; staGuncelle): Mac internetten
//    kopmadan trip.local'a yukler. Islem olmazsa 20 dk sonra kendiliginden kapanir. WiFi'den yazilim yuklenince
//    ESP32 yeniden baslar ve mod 5 dk acik kalir (NVS "gunc_sonra"); ekran dosyasi yazilinca da 5 dk.
//    Arka arkaya yuklemede ayarlardan tekrar acmak gerekmez. Mod acikken ESP32 beklenmedik sekilde
//    yeniden baslarsa (guc dususu, cokme) mod yine 5 dk acik doner (NVS "gunc_acik").
//    Masada USB seri hattan "gunc" yazmak da modu acar (seriKomut, ana dosya).
//  WiFi AGLARI (1.5.1): en cok 3, oncelik sirasiyla. Taranir, gorunenlerden listede en ustteki secilir
//  (en guclu degil: evde telefonun hotspot'u da aciksa Mac'in agina baglansin, trip.local kopmasin).
//  NVS: 1. ag "wifi_ssid" / "wifi_sifre" (eski tek ag ayari), 2. ve 3. "wifi_ssid2" / "wifi_sifre2" ...
//  HAVA DURUMU: ayarliysa 30 dk'da bir (basarisizsa 5 dk) gorunen kayitli
//  aga baglanir, Open-Meteo'dan (hesap gerekmez) son konumun
//  havasini ceker, baglantiyi keser. Konum 2 ondalikla (~1 km) gider.
//  Cekim ayri gorevde (cekirdek 0): gosterge takilmaz. Guncelleme modu
//  acikken cekilmez.
//  DIS SENSOR: BME280 / BMP280, PCB'deki OLED soketinde (I2C: SDA 8,
//  SCL 9; adres 0x76 ya da 0x77). Aciliste aranir, 2 sn'de bir okunur.
// ════════════════════════════════════════════════════════════════

static WebServer     web(80);
static bool          guncAcik     = false;
static unsigned long guncAcilisMs = 0;
static volatile uint8_t otaYuzde  = 0;
static volatile bool otaSuruyor   = false;
static unsigned long guncSureMs   = 20UL * 60000;   // islem olmazsa kapanma suresi
static uint16_t      apNo         = 0;
static uint32_t      apSifre      = 0;
static char          apAd[16];

static bool          havaAcik     = false;
static const uint8_t WIFI_N       = 3;
struct WifiAg { char ssid[33]; char sifre[65]; };
static WifiAg        wifiAg[WIFI_N];
static TaskHandle_t  havaGorevi   = nullptr;
static volatile bool havaIstek    = false, havaMesgul = false, havaHazir = false;
static volatile bool wifiDeneIstek = false;  // seri "wifidene": gorev baglanip ayrilir, hava cekmez
static volatile int8_t hotYuva    = -1;      // gorevin son baglandigi ag (-1: yok)
static volatile int8_t wifiDeneSonuc = -3;   // -3 yok, -2 bulunamadi / baglanamadi, 0.. baglanilan ag
static volatile uint8_t hotSon    = 0;       // son deneme: 0 yok, 3 baglaniyor, 4 basarili, 5 bulunamadi
static HavaDurumu    havaGelen;
static double        havaLat = 0, havaLon = 0;
static unsigned long havaSonDenemeMs = 0;

// NVS anahtarlari: 1. ag eski tek ag ayariyla ayni ("wifi_ssid"), sonrakiler "wifi_ssid2", "wifi_ssid3"
static void wifiAnahtar(uint8_t i, char *ssidK, char *sifreK) {
  if (i == 0) { strcpy(ssidK, "wifi_ssid"); strcpy(sifreK, "wifi_sifre"); return; }
  sprintf(ssidK, "wifi_ssid%u", i + 1);
  sprintf(sifreK, "wifi_sifre%u", i + 1);
}

static bool wifiAyarli() {
  for (uint8_t i = 0; i < WIFI_N; i++) if (wifiAg[i].ssid[0]) return true;
  return false;
}

// Taramada gorunen, listede en ustteki kayitli ag; yoksa -1
static int8_t wifiSec(int n) {
  for (uint8_t i = 0; i < WIFI_N; i++) {
    if (!wifiAg[i].ssid[0]) continue;
    for (int k = 0; k < n; k++) if (WiFi.SSID(k) == wifiAg[i].ssid) return (int8_t)i;
  }
  return -1;
}

static uint8_t       bmeAdr = 0;
static bool          bmeNem = false;
static Bme280Kalib   bmeK;
static unsigned long bmeSonMs = 0;


// "1.0.0" (surum.h)
String surumYazi() { return String(SURUM_ANA) + "." + SURUM_ALT + "." + SURUM_YAMA; }


// ---------------- OTA ekrani (durum sayfasi, mesaj 5 + cubuk) ----------------

// mesaj 5 YAZILIM GUNCELLENIYOR, 6 EKRAN GUNCELLENIYOR
static void guncEkran(uint8_t mesaj, uint8_t y, bool ilk) {
  if (ilk) {
    sayfaYap(PAGE_STATUS);
    uint16_t sahne[2] = { ACILIS_SOL_SON, ACILIS_SAG_SON };
    yazBlokD(VP_ACILIS_SOL, sahne, 2);
    yazD(VP_ACILIS_ROZET, ACILIS_ROZET_SON);
    yazD(VP_DURUM_MESAJ, mesaj);
    yazD(VP_DEMO_IPUCU, 0);
  }
  yazD(VP_ACILIS_CUBUK, y);
  yazD(VP_ACILIS_YUZDE, y);
}
static void otaEkran(uint8_t y) { guncEkran(5, y, y == 0); }

static void otaBasladi() { korumaYuklemeBasladi(); bekciBesle(); otaSuruyor = true; otaYuzde = 0; guncAcilisMs = millis(); otaEkran(0); Serial.println("[ota] basladi"); }
static void otaIlerledi(unsigned int a, unsigned int b) {
  bekciBesle();                                   // yukleme loop'u 20-30 sn tutar
  uint8_t y = b ? (uint8_t)((uint64_t)a * 100 / b) : 0;
  if (y != otaYuzde) { otaYuzde = y; otaEkran(y); }
}
static void otaBitti() {
  otaEkran(100);
  uiPrefs.putUChar("gunc_sonra", 1);       // yeniden baslayinca guncelleme modu 5 dk acik
  Serial.println("[ota] bitti, yeniden basliyor");
}
static void otaHata(ota_error_t e) {
  otaSuruyor = false;
  Serial.printf("[ota] hata %u\n", (unsigned)e);
  ekranSayfasi = -1;                              // sayfa bekcisi dogru sayfaya dondurur
}


// ---------------- web sayfasi ----------------

static String htmlKacis(const char *s) {
  String r;
  for (; *s; s++) {
    switch (*s) {
      case '<': r += "&lt;"; break;
      case '>': r += "&gt;"; break;
      case '&': r += "&amp;"; break;
      case '"': r += "&quot;"; break;
      case '\'': r += "&#39;"; break;
      default: r += *s;
    }
  }
  return r;
}

static void webAna() {
  String h = F("<!DOCTYPE html><html lang=tr><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
               "<title>ESP32 Trip Computer</title><style>body{font-family:-apple-system,Segoe UI,sans-serif;background:#0b0d10;color:#eee;margin:20px;"
               "max-width:480px}h2{font-size:20px}.k{background:#15191d;padding:14px;border-radius:12px;margin:14px 0}label{color:#9aa1aa;"
               "font-size:14px;display:block;margin-top:10px}input[type=text],input[type=password]{font-size:17px;padding:10px;width:100%;"
               "box-sizing:border-box;border-radius:8px;border:1px solid #333;background:#0b0d10;color:#eee}button{font-size:17px;"
               "padding:12px;width:100%;margin-top:14px;border:0;border-radius:8px;background:#e0262e;color:#fff;font-weight:600}"
               "p{color:#777;font-size:13px}</style></head><body><h2>ESP32 Trip Computer</h2><div class=k>");
  h += "Yazilim surumu: " + surumYazi();
  if (korumaDeneniyor()) h += F(" (yeni: 60 sn sorunsuz calisinca kalici olur)");
  if (korumaGeriAlinan()[0]) h += "<br><b style='color:#e0262e'>Geri alinan guncelleme: " + String(korumaGeriAlinan()) +
                                "</b> (acildiktan sonra 60 sn dolmadan yeniden basladi, onceki surume donuldu)";
  if (esp_reset_reason() == ESP_RST_PANIC || esp_reset_reason() == ESP_RST_TASK_WDT || esp_reset_reason() == ESP_RST_INT_WDT ||
      esp_reset_reason() == ESP_RST_WDT || esp_reset_reason() == ESP_RST_BROWNOUT)
    h += "<br>Son yeniden baslama: " + String(resetSebebi());
  String aglar;
  for (uint8_t i = 0; i < WIFI_N; i++) if (wifiAg[i].ssid[0]) aglar += (aglar.length() ? ", " : "") + htmlKacis(wifiAg[i].ssid);
  h += "<br>WiFi aglari: " + (aglar.length() ? aglar : String("ayarlanmadi"));
  h += String("<br>Hava durumu: ") + (havaAcik ? "acik" : "kapali");
  if (havaNet.gecerli && havaNetMs) h += "<br>Son hava: " + String(havaNet.sicaklikC, 1) + " C, " + String((millis() - havaNetMs) / 60000) + " dk once";
  if (WiFi.status() == WL_CONNECTED) h += "<br>Bagli: " + htmlKacis(WiFi.SSID().c_str()) + ", " + WiFi.localIP().toString() + " (trip.local)";
  h += F("</div><form method=post action=/kaydet class=k><b>WiFi aglari</b><p>Ev WiFi'si, telefon hotspot'u... Gorunenlerden "
         "listede en ustteki secilir: guncellemeyi evden yapiyorsan ev agi 1. sirada olsun. Adi silinen ag kaldirilir.</p>");
  for (uint8_t i = 0; i < WIFI_N; i++) {
    h += "<label>" + String(i + 1) + ". ag adi</label><input type=text name=ssid" + String(i) + " maxlength=32 value='" +
         htmlKacis(wifiAg[i].ssid) + "'><label>" + String(i + 1) + ". ag sifresi (degistirmeyeceksen bos birak)</label>"
         "<input type=password name=sifre" + String(i) + " maxlength=64>";
  }
  h += F("<label><input type=checkbox name=hava value=1 ");
  if (havaAcik) h += "checked";
  h += F("> Internetten hava durumu (yaklasik konum Open-Meteo'ya gider)</label><button>Kaydet</button></form>"
         "<p><a href='/kayit' style='color:#4a9eff'>Surus kayitlari</a></p>"
         "<div class=k><b>Ayar yedegi</b><p>Alarm sinirlari, renkler, isik, birimler, WiFi aglari, bakim ve ev konumu. Yeni karta "
         "gecerken: buradan indir, yeni kartin bu sayfasindan yukle.</p><a href='/ayarlar.txt' style='color:#4a9eff'>Ayarlari indir</a> "
         "&middot; <a href='/ayarlar.txt?sifre=1' style='color:#4a9eff'>WiFi sifreleriyle</a> (dosya duz metin, paylasma)"
         "<form method=post action=/ayarlar/yukle enctype=multipart/form-data><label>Yedek dosyasi</label>"
         "<input type=file name=dosya accept='.txt'><label><input type=checkbox name=veri value=1> Yolculuk ve yakit sayaclari, "
         "performans dereceleri de (masadaki demo verisini tasimak istemiyorsan bos birak)</label>"
         "<button>Yukle ve yeniden baslat</button></form></div>"
         "<p>Yazilim guncellemesi: Mac bu aga bagliyken 192.168.4.1 adresine yuklenir.</p>"
         "<p>ESP32 Trip Computer &copy; 2026 Arda. GNU GPL v3 (ya da sonraki surumu) ile lisanslidir: kopyalayabilir, "
         "degistirebilir ve dagitabilirsin; hicbir garanti verilmez. Kaynak kod ve lisans metni: "
         "<a href='https://github.com/arypak/esp32-trip-computer' style='color:#4a9eff'>github.com/arypak/esp32-trip-computer</a></p></body></html>");
  web.send(200, "text/html; charset=utf-8", h);
}

// Betikler icin duz metin (ota_yukle.sh yeni surumun tuttugunu buradan kontrol eder)
static void webDurum() {
  String s = "surum=" + surumYazi() + "\ndeneniyor=" + (korumaDeneniyor() ? "1" : "0") + "\ngeri_alinan=" + korumaGeriAlinan() +
             "\nreset=" + resetSebebi() + "\ncalisma_sn=" + String(millis() / 1000) + "\n";
  web.send(200, "text/plain; charset=utf-8", s);
}

// Guncelleme modunda kayitli aga baglanma (AP + STA): tara, gorunen en ustteki kayitli aga baglan; kopar ya da
// bulunamazsa 30 sn sonra yeniden. Bekletmez (tarama arka planda): loop takilmaz, bekci tetiklenmez.
static uint8_t       staAdim = 0;        // 0 tara, 1 taraniyor, 2 baglaniyor, 3 bagli, 4 bekle
static unsigned long staAdimMs = 0;
static int8_t        staYuva = -1;

static void staGuncelle(unsigned long now) {
  if (!wifiAyarli()) return;
  switch (staAdim) {
    case 0:
      if (WiFi.status() != WL_CONNECTED) WiFi.disconnect();     // yarim kalan baglanma taramayi engellemesin
      WiFi.scanNetworks(true);
      staAdim = 1; staAdimMs = now;
      break;
    case 1: {
      int n = WiFi.scanComplete();
      if (n == WIFI_SCAN_RUNNING && now - staAdimMs < 10000) break;
      staYuva = n > 0 ? wifiSec(n) : -1;
      WiFi.scanDelete();
      if (staYuva >= 0) { WiFi.begin(wifiAg[staYuva].ssid, wifiAg[staYuva].sifre); staAdim = 2; }
      else              { staAdim = 4; Serial.printf("[wifi] kayitli ag gorunmuyor (%d ag tarandi)\n", n); }
      staAdimMs = now;
      break;
    }
    case 2:
      if (WiFi.status() == WL_CONNECTED) {
        staAdim = 3;
        Serial.printf("[wifi] %u. ag (%s) baglandi: %s (trip.local)\n", staYuva + 1, wifiAg[staYuva].ssid, WiFi.localIP().toString().c_str());
      } else if (now - staAdimMs > 15000) {
        staAdim = 4; staAdimMs = now;
        Serial.printf("[wifi] %u. aga baglanilamadi (sifre?)\n", staYuva + 1);
      }
      break;
    case 3:
      if (WiFi.status() != WL_CONNECTED) { staAdim = 4; staAdimMs = now; Serial.println("[wifi] ag baglantisi koptu"); }
      break;
    default:
      if (now - staAdimMs >= 30000) staAdim = 0;
      break;
  }
}

static void webKaydet() {
  uint8_t adet = 0;
  for (uint8_t i = 0; i < WIFI_N; i++) {
    char a[8], b[8], ks[12], kp[12];
    snprintf(a, sizeof a, "ssid%u", i);
    snprintf(b, sizeof b, "sifre%u", i);
    String s = web.arg(a), p = web.arg(b);
    s.trim();
    bool ayni = s == wifiAg[i].ssid;
    strlcpy(wifiAg[i].ssid, s.c_str(), sizeof wifiAg[i].ssid);
    if (p.length())                        strlcpy(wifiAg[i].sifre, p.c_str(), sizeof wifiAg[i].sifre);
    else if (!ayni || !wifiAg[i].ssid[0])  wifiAg[i].sifre[0] = 0;   // yeni ag sifresiz (acik ag) ya da silindi
    wifiAnahtar(i, ks, kp);
    uiPrefs.putString(ks, wifiAg[i].ssid);
    uiPrefs.putString(kp, wifiAg[i].sifre);
    if (wifiAg[i].ssid[0]) adet++;
  }
  havaAcik = web.hasArg("hava");
  uiPrefs.putUChar("hava", havaAcik ? 1 : 0);
  havaSonDenemeMs = 0;
  hotSon = 0;
  guncAcilisMs = millis();
  web.sendHeader("Location", "/");
  web.send(303);
  // Bagli olunan ag listede kaldiysa yeniden baglanilmaz (kaydettikten sonra acilan sayfa kopmasin); yoksa hemen taranir
  if (guncAcik && wifiAyarli()) {
    WiFi.mode(WIFI_AP_STA);
    bool listede = false;
    if (WiFi.status() == WL_CONNECTED)
      for (uint8_t i = 0; i < WIFI_N; i++) if (wifiAg[i].ssid[0] && WiFi.SSID() == wifiAg[i].ssid) { listede = true; staYuva = i; }
    if (!listede) staAdim = 0;
  } else if (guncAcik) {
    WiFi.disconnect();                                    // hepsi silindi: yalniz kendi agi
    WiFi.mode(WIFI_AP);
  }
  Serial.printf("[wifi] %u ag kaydedildi, hava %s\n", adet, havaAcik ? "acik" : "kapali");
}


// ---------------- ekran dosyasi yazma (SD kartsiz, T5L 0x00AA) ----------------

static uint8_t      *blokTampon = nullptr;    // 32 KB, ilk blokta ayrilir
static size_t        blokBoy = 0;
static bool          blokTasma = false;
static bool          ekranGunc = false;      // ekran dosyasi yaziliyor: sayfa bekcisi ve cizim dursun
static unsigned long ekranGuncMs = 0;
static unsigned long blokAlBasMs = 0;        // olcum: blogun WiFi'den gelmeye basladigi an

// Seri hiz: gosterge 115200'de calisir; ekran dosyasi yazilirken 460800 (ekranin tam bolunen hizi,
// 3225600 / 7). T5L 0x000C ile calisirken degisir (kilavuz s.50); ekranin ayar dosyasina dokunulmaz,
// ekran yeniden baslayinca 115200'e doner (bitiste denetlenir, donmediyse geri cevrilir).
static const uint32_t DWIN_NORMAL = 115200, DWIN_HIZLI = 460800;
static uint32_t       dwinHiz = DWIN_NORMAL;

bool ekranGuncellemede() { return ekranGunc; }

static void blokAl() {
  bekciBesle();
  HTTPUpload &u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    blokAlBasMs = millis();
    blokBoy = 0;
    blokTasma = false;
    if (!blokTampon) blokTampon = (uint8_t *)malloc(32768);
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (!blokTampon || blokBoy + u.currentSize > 32768) { blokTasma = true; return; }
    memcpy(blokTampon + blokBoy, u.buf, u.currentSize);
    blokBoy += u.currentSize;
  }
}

// Ekrandan n kelime oku (0x83). Araya giren "OK" (5A A5 03 82 4F 4B) cevaplari atlanir.
static bool dwinOku(uint16_t vp, uint8_t n, uint8_t *veri, uint16_t zamanAsimiMs) {
  while (Dwin.available()) Dwin.read();
  const uint8_t q[] = { 0x5A, 0xA5, 0x04, 0x83, (uint8_t)(vp >> 8), (uint8_t)(vp & 0xFF), n };
  Dwin.write(q, sizeof q);
  uint8_t bas[7];
  size_t k = 0;
  unsigned long t0 = millis();
  while (k < 7 && millis() - t0 < zamanAsimiMs) {
    if (!Dwin.available()) continue;
    uint8_t c = Dwin.read();
    if (k == 0 && c != 0x5A) continue;
    if (k == 1 && c != 0xA5) { k = 0; continue; }
    bas[k++] = c;
    if (k == 4 && bas[3] != 0x83) k = 0;
  }
  if (k < 7 || bas[4] != (vp >> 8) || bas[5] != (vp & 0xFF) || bas[6] != n) return false;
  size_t i = 0;
  while (i < (size_t)n * 2 && millis() - t0 < zamanAsimiMs) if (Dwin.available()) veri[i++] = Dwin.read();
  return i == (size_t)n * 2;
}

// Hat calisiyor mu: ekranin surum adresini (0x000F) sor
static bool dwinCevapVerdi() {
  uint8_t v[2];
  for (int i = 0; i < 3; i++) if (dwinOku(0x000F, 1, v, 80)) return true;
  return false;
}

// Seri hizi degistir. Ekran yeni hizda cevap vermezse ikisi de 115200'e doner (false).
static bool dwinHizAyarla(uint32_t hiz) {
  if (hiz == dwinHiz) return true;
  const uint16_t w[2] = { 0x5A00, (uint16_t)(3225600UL / hiz) };      // D3=5A bir kez ayarla, CRC kapali; bolen
  dwYaz(0x000C, w, 2);
  Dwin.flush();
  delay(30);
  Dwin.updateBaudRate(hiz);
  dwinHiz = hiz;
  delay(30);
  if (dwinCevapVerdi()) { Serial.printf("[ekran] seri hiz %lu\n", (unsigned long)hiz); return true; }
  // Geri: ekran yeni hizda da olabilir, hic degismemis de; iki hizda da 115200 iste
  const uint16_t g[2] = { 0x5A00, (uint16_t)(3225600UL / DWIN_NORMAL) };
  dwYaz(0x000C, g, 2); Dwin.flush(); delay(30);
  Dwin.updateBaudRate(DWIN_NORMAL);
  dwinHiz = DWIN_NORMAL;
  delay(30);
  dwYaz(0x000C, g, 2); Dwin.flush(); delay(30);
  Serial.printf("[ekran] %lu'de cevap yok, 115200'de devam (%s)\n", (unsigned long)hiz,
                dwinCevapVerdi() ? "ekran cevap veriyor" : "EKRAN CEVAP VERMIYOR");
  return false;
}

static uint8_t blokBayt(const uint8_t *d, size_t n, size_t i) { return i < n ? d[i] : 0xFF; }

// 32 KB'yi ekranin RAM'ine (0x8000..0xBFFF), 240 baytlik paketlerle (kilavuz ornegi)
static void ramYaz(const uint8_t *d, size_t n) {
  uint8_t f[6 + 240];
  bekciBesle();
  for (size_t ofs = 0; ofs < 32768; ofs += 240) {
    size_t k = min((size_t)240, (size_t)32768 - ofs);
    uint16_t vp = 0x8000 + ofs / 2;
    f[0] = 0x5A; f[1] = 0xA5; f[2] = (uint8_t)(3 + k); f[3] = 0x82; f[4] = vp >> 8; f[5] = vp & 0xFF;
    for (size_t i = 0; i < k; i++) f[6 + i] = blokBayt(d, n, ofs + i);
    Dwin.write(f, 6 + k);
    while (Dwin.available()) Dwin.read();     // "OK" cevaplari
  }
  Dwin.flush();
  delay(5);
  while (Dwin.available()) Dwin.read();
}

// RAM'den geri oku, gonderilenle karsilastir: hatta bozulan bayt flash'a gitmesin
static bool ramDogrula(const uint8_t *d, size_t n) {
  uint8_t g[240];
  bekciBesle();
  for (size_t ofs = 0; ofs < 32768; ofs += 240) {
    size_t k = min((size_t)240, (size_t)32768 - ofs);
    if (!dwinOku(0x8000 + ofs / 2, (uint8_t)(k / 2), g, 200)) return false;
    for (size_t i = 0; i < k; i++) if (g[i] != blokBayt(d, n, ofs + i)) return false;
  }
  return true;
}

// RAM'deki 32 KB'yi flash bloguna yaz (0x00AA, mod 02), bitene kadar bekle (D11 5A -> 0)
static bool flashYaz(uint16_t no) {
  const uint16_t w[6] = { 0x5A02, no, 0x8000, 0x0014, 0, 0 };
  dwYaz(0x00AA, w, 6);
  unsigned long t0 = millis();
  uint8_t v[2];
  while (millis() - t0 < 4000) {
    bekciBesle();
    delay(15);
    if (dwinOku(0x00AA, 1, v, 80) && v[0] != 0x5A) return true;
  }
  return false;
}

static void blokBitti() {
  unsigned long t0 = millis();
  long no = web.arg("no").toInt();
  long yuzde = constrain(web.arg("yuzde").toInt(), 0L, 100L);
  if (blokTasma || blokBoy == 0 || no < 104 || no > 511) { web.send(400, "text/plain", "gecersiz"); return; }
  if (!ekranGunc) {
    ekranGunc = true;
    guncEkran(6, 0, true);
    Serial.println("[ekran] dosya yazimi basladi");
    dwinHizAyarla(DWIN_HIZLI);
  }
  ekranGuncMs = millis();
  guncAcilisMs = ekranGuncMs;
  bool ok = false;
  unsigned long tRam = 0, tDog = 0, tFl = 0;
  for (int deneme = 0; deneme < 3 && !ok; deneme++) {
    bekciBesle();                                 // her deneme ~2 sn, uc deneme bekciyi asar
    if (deneme == 2 && dwinHiz != DWIN_NORMAL) dwinHizAyarla(DWIN_NORMAL);   // iki kez tutmadi: normal hizda
    unsigned long a = millis();
    ramYaz(blokTampon, blokBoy);
    tRam = millis() - a;
    a = millis();
    bool d = ramDogrula(blokTampon, blokBoy);
    tDog = millis() - a;
    if (!d) { Serial.printf("[ekran] blok %ld dogrulanamadi (%lu baud), tekrar\n", no, (unsigned long)dwinHiz); continue; }
    a = millis();
    ok = flashYaz((uint16_t)no);
    tFl = millis() - a;
  }
  guncEkran(6, (uint8_t)yuzde, false);
  Serial.printf("[ekran] blok %ld %s: alma %lu, RAM %lu, dogrulama %lu, flash %lu, toplam %lu ms (%lu baud)\n", no,
                ok ? "tamam" : "YAZILAMADI", t0 - blokAlBasMs, tRam, tDog, tFl, millis() - blokAlBasMs, (unsigned long)dwinHiz);
  web.send(ok ? 200 : 500, "text/plain", ok ? "ok" : "yazilamadi");
}

// Bitti (ya da 60 sn blok gelmedi): ekran yeniden baslar (hizi 115200'e doner), sayfa bekcisi dogru sayfayi yazar
static void ekranGuncBitir() {
  const uint16_t w[2] = { 0x55AA, 0x5AA5 };
  dwYaz(0x0004, w, 2);
  Dwin.flush();
  ekranGunc = false;
  free(blokTampon);
  blokTampon = nullptr;
  bekciBesle();
  delay(1500);
  bekciBesle();
  bool hizliydi = dwinHiz != DWIN_NORMAL;
  if (hizliydi) { Dwin.updateBaudRate(DWIN_NORMAL); dwinHiz = DWIN_NORMAL; }
  ekranHazirBekle();
  if (hizliydi) {
    if (dwinCevapVerdi()) Serial.println("[ekran] yeniden baslayinca 115200'e dondu");
    else {
      Dwin.updateBaudRate(DWIN_HIZLI);
      const uint16_t g[2] = { 0x5A00, (uint16_t)(3225600UL / DWIN_NORMAL) };
      dwYaz(0x000C, g, 2); Dwin.flush(); delay(30);
      Dwin.updateBaudRate(DWIN_NORMAL);
      Serial.println(dwinCevapVerdi() ? "[ekran] hizli hizda kalmisti, 115200'e donduruldu" : "[ekran] CEVAP YOK: ekranin enerjisini kesip ver");
    }
  }
  backlightApply();
  ekranSayfasi = -1;
  sonSayfaSorMs = 0;
  Serial.println("[ekran] dosyalar yazildi, ekran yeniden basladi");
}

static void ekranBitti() {
  web.send(200, "text/plain", "ok");
  ekranGuncBitir();
  guncAcilisMs = millis();
  guncSureMs = 5UL * 60000;               // ardindan yazilim da yuklenebilsin
}


// ---------------- guncelleme modu ----------------

bool guncAcikMi() { return guncAcik; }

void guncellemeModu(bool ac) {
  if (ac == guncAcik) return;
  if (ac && havaMesgul) { bipCal(1, 400, 0); return; }   // hava cekiliyor: birkac sn sonra tekrar basilsin
  guncAcik = ac;
  guncSureMs = 20UL * 60000;
  uiPrefs.putUChar("gunc_acik", ac ? 1 : 0);
  if (ac) {
    char sifre[12];
    snprintf(sifre, sizeof sifre, "%08lu", (unsigned long)apSifre);
    WiFi.mode(wifiAyarli() ? WIFI_AP_STA : WIFI_AP);
    WiFi.softAP(apAd, sifre);
    staAdim = 0; staYuva = -1;                             // ayni anda kayitli aga (Mac internetten kopmasin; staGuncelle)
    ArduinoOTA.setHostname("trip");
    ArduinoOTA.onStart(otaBasladi);
    ArduinoOTA.onProgress(otaIlerledi);
    ArduinoOTA.onEnd(otaBitti);
    ArduinoOTA.onError(otaHata);
    ArduinoOTA.begin();
    static bool rotalar = false;          // web adresleri bir kez (mod acilip kapandikca birikmesin)
    if (!rotalar) {
      rotalar = true;
      web.on("/", HTTP_GET, webAna);
      web.on("/kaydet", HTTP_POST, webKaydet);
      web.on("/blok", HTTP_POST, blokBitti, blokAl);
      web.on("/ekran_bitti", HTTP_POST, ekranBitti);
      web.on("/durum", HTTP_GET, webDurum);
      kayitWebKaydet();                   // /kayit (kayit.ino)
      yedekWebKaydet();                   // /ayarlar.txt, /ayarlar/yukle (yedek.ino)
    }
    web.begin();
    guncAcilisMs = millis();
    Serial.printf("[wifi] guncelleme modu acik: %s, 192.168.4.1\n", apAd);
  } else {
    if (ekranGunc) ekranGuncBitir();
    web.stop();
    ArduinoOTA.end();
    WiFi.disconnect(true);
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    Serial.println("[wifi] guncelleme modu kapandi");
  }
}

// HAVA kartina uzun basis: siradaki dongude cek
void havaYenile() { havaSonDenemeMs = 0; }

void havaAcKapa() {
  havaAcik = !havaAcik;
  uiPrefs.putUChar("hava", havaAcik ? 1 : 0);
  havaSonDenemeMs = 0;
}


// ---------------- hava durumu gorevi (cekirdek 0) ----------------

// Gorunen en ustteki kayitli aga baglan, bekleyerek (yalniz bu gorevden: tarama 2-3 sn, baglanma en cok sureMs)
static int8_t wifiBaglanBekle(uint32_t sureMs) {
  WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();
  int8_t i = n > 0 ? wifiSec(n) : -1;
  WiFi.scanDelete();
  if (i < 0) return -1;
  WiFi.begin(wifiAg[i].ssid, wifiAg[i].sifre);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < sureMs) vTaskDelay(pdMS_TO_TICKS(250));
  return WiFi.status() == WL_CONNECTED ? i : -1;
}

static void havaGorevFn(void *) {
  for (;;) {
    if (!havaIstek && !wifiDeneIstek) { vTaskDelay(pdMS_TO_TICKS(300)); continue; }
    bool sadeceDene = wifiDeneIstek && !havaIstek;
    havaIstek = false;
    wifiDeneIstek = false;
    hotSon = 3;
    int8_t yuva = wifiBaglanBekle(15000);
    hotYuva = yuva;
    if (sadeceDene) wifiDeneSonuc = yuva >= 0 ? yuva : -2;
    if (yuva >= 0 && !sadeceDene) {
      hotSon = 4;
      char url[256];
      if (openMeteoUrl(url, sizeof url, havaLat, havaLon)) {
        WiFiClientSecure istemci;
        istemci.setInsecure();                    // hava verisi gizli degil; sertifika saklamiyoruz
        HTTPClient http;
        http.setTimeout(8000);
        if (http.begin(istemci, url)) {
          int kod = http.GET();
          if (kod == 200) {
            String g = http.getString();
            HavaDurumu h;
            if (openMeteoCoz(g.c_str(), h)) { havaGelen = h; havaHazir = true; }
          }
          http.end();
        }
      }
    } else {
      hotSon = yuva >= 0 ? 4 : 5;
    }
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    havaMesgul = false;
  }
}


// ---------------- BME280 ----------------

static bool bmeOkuReg(uint8_t reg, uint8_t *b, uint8_t n) {
  Wire.beginTransmission(bmeAdr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(bmeAdr, n) != n) return false;
  for (uint8_t i = 0; i < n; i++) b[i] = Wire.read();
  return true;
}

static void bmeYazReg(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(bmeAdr);
  Wire.write(reg);
  Wire.write(v);
  Wire.endTransmission();
}

static void bmeBaslat() {
  Wire.begin(8, 9);
  Wire.setTimeOut(20);
  static const uint8_t ADR[2] = { 0x76, 0x77 };
  for (uint8_t a : ADR) {
    bmeAdr = a;
    uint8_t id = 0;
    if (bmeOkuReg(0xD0, &id, 1) && (id == 0x60 || id == 0x58)) { bmeNem = (id == 0x60); break; }
    bmeAdr = 0;
  }
  if (!bmeAdr) { Serial.println("[bme] dis sensor yok"); return; }
  uint8_t b88[26], be1[7];
  if (!bmeOkuReg(0x88, b88, 26) || (bmeNem && !bmeOkuReg(0xE1, be1, 7))) { bmeAdr = 0; return; }
  bme280KalibCoz(b88, bmeNem ? be1 : nullptr, bmeK);
  if (bmeNem) bmeYazReg(0xF2, 0x01);              // nem x1 (ctrl_meas'tan once)
  bmeYazReg(0xF5, 0xA0);                          // 1000 ms bekleme, filtre yok
  bmeYazReg(0xF4, 0x27);                          // sicaklik x1, basinc x1, normal mod
  bmeVar = true;
  Serial.printf("[bme] %s bulundu (0x%02X)\n", bmeNem ? "BME280" : "BMP280", bmeAdr);
}

static void bmeOku(unsigned long now) {
  if (!bmeVar || now - bmeSonMs < 2000) return;
  bmeSonMs = now;
  uint8_t b[8];
  if (!bmeOkuReg(0xF7, b, bmeNem ? 8 : 6)) { disSicaklik = disBasincHpa = disNem = NAN; return; }
  int32_t adcP = ((int32_t)b[0] << 12) | ((int32_t)b[1] << 4) | (b[2] >> 4);
  int32_t adcT = ((int32_t)b[3] << 12) | ((int32_t)b[4] << 4) | (b[5] >> 4);
  int32_t adcH = bmeNem ? (((int32_t)b[6] << 8) | b[7]) : 0;
  float t, p, h;
  bme280Hesapla(bmeK, adcT, adcP, adcH, t, p, h);
  disSicaklik = t;
  disBasincHpa = p;
  disNem = h;
}


// ---------------- baslat / dongu / ekran ----------------

void baglantiBaslat() {
  apNo = uiPrefs.getUShort("ap_no", 0);
  apSifre = uiPrefs.getULong("ap_sifre", 0);
  if (apNo < 1000 || apNo > 9999 || apSifre < 10000000UL || apSifre > 99999999UL) {
    apNo = 1000 + esp_random() % 9000;
    apSifre = 10000000UL + esp_random() % 90000000UL;
    uiPrefs.putUShort("ap_no", apNo);
    uiPrefs.putULong("ap_sifre", apSifre);
  }
  snprintf(apAd, sizeof apAd, "TRIP-%u", apNo);
  havaAcik = uiPrefs.getUChar("hava", 0) == 1;
  uint8_t adet = 0;
  for (uint8_t i = 0; i < WIFI_N; i++) {
    char ks[12], kp[12];
    wifiAnahtar(i, ks, kp);
    wifiAg[i].ssid[0] = wifiAg[i].sifre[0] = 0;
    if (uiPrefs.isKey(ks)) uiPrefs.getString(ks, wifiAg[i].ssid, sizeof wifiAg[i].ssid);
    if (uiPrefs.isKey(kp)) uiPrefs.getString(kp, wifiAg[i].sifre, sizeof wifiAg[i].sifre);
    if (wifiAg[i].ssid[0]) adet++;
  }
  WiFi.mode(WIFI_OFF);
  xTaskCreatePinnedToCore(havaGorevFn, "hava", 12288, nullptr, 1, &havaGorevi, 0);
  bmeBaslat();
  Serial.printf("[wifi] %u ag kayitli, hava %s, surum %s\n", adet, havaAcik ? "acik" : "kapali", surumYazi().c_str());
  // WiFi'den yazilim yuklendiyse ya da mod acikken yeniden basladiysa: guncelleme modu 5 dk acik
  bool sonra = uiPrefs.getUChar("gunc_sonra", 0) == 1, acikti = uiPrefs.getUChar("gunc_acik", 0) == 1;
  if (sonra || acikti) {
    uiPrefs.putUChar("gunc_sonra", 0);
    guncellemeModu(true);
    guncSureMs = 5UL * 60000;
    Serial.printf("[wifi] %s: guncelleme modu 5 dk acik\n", sonra ? "yazilim yuklendi" : "mod acikken yeniden basladi");
  }
}

void baglantiGuncelle(unsigned long now) {
  if (guncAcik) {
    ArduinoOTA.handle();
    web.handleClient();
    now = millis();      // isleyiciler damgalari millis() ile atti; eski 'now' ile fark eksiye sarardi
    if (ekranGunc && now - ekranGuncMs > 60000) ekranGuncBitir();     // Mac yarida kaldi
    if (!otaSuruyor && !ekranGunc && WiFi.softAPgetStationNum() == 0 && now - guncAcilisMs > guncSureMs) guncellemeModu(false);
    if (WiFi.softAPgetStationNum() > 0) guncAcilisMs = now;
    if (guncAcik) staGuncelle(now);
  }

  if (wifiDeneSonuc != -3) {
    int8_t r = wifiDeneSonuc;
    wifiDeneSonuc = -3;
    if (r >= 0) Serial.printf("[wifi] dene: %d. ag (%s) baglandi, ayrildi\n", r + 1, wifiAg[r].ssid);
    else        Serial.println("[wifi] dene: kayitli ag gorunmuyor ya da baglanilamadi");
  }

  if (havaHazir) {
    havaHazir = false;
    havaNet = havaGelen;
    havaNetMs = now;
    Serial.printf("[hava] %.1f C, kod %u, yagis %%%u\n", havaNet.sicaklikC, havaNet.kod, havaNet.yagisIhtimali);
  }

  if (havaAcik && wifiAyarli() && !guncAcik && !havaMesgul) {
    unsigned long aralik = (hotSon == 5) ? 5UL * 60000 : 30UL * 60000;
    double lat, lon;
    bool zaman = (havaSonDenemeMs == 0) ? now > 20000 : now - havaSonDenemeMs >= aralik;   // acilistan 20 sn sonra ilki
    if (zaman && konumBilinen(lat, lon)) {
      havaLat = lat; havaLon = lon;
      havaSonDenemeMs = now;
      havaMesgul = true;
      havaIstek = true;
    }
  }

  bmeOku(now);
}

// AYARLAR > BAGLANTI ekrani
void baglantiYaz() {
  yazD(VP_BAG_GUNC, guncAcik ? 1 : 0);
  yazD(VP_BAG_KAPAK, guncAcik ? 0 : 1);
  yazD(VP_BAG_AG_NO, apNo);
  yaz32D(VP_BAG_SIFRE, apSifre);
  yazD(VP_BAG_DURUM, !guncAcik ? 1 : otaSuruyor ? 3 : 2);
  yazD(VP_BAG_YUZDE_KAPAK, otaSuruyor ? 0 : 1);
  yazD(VP_BAG_YUZDE, otaYuzde);
  uint8_t hd = !wifiAyarli() ? 1 : (guncAcik && WiFi.status() == WL_CONNECTED) ? 4 : !havaAcik ? 2 : hotSon == 4 ? 4 : hotSon == 5 ? 5 : 3;
  yazD(VP_BAG_HOTSPOT, hd);
  yazD(VP_BAG_HAVA, havaAcik ? 1 : 0);
  bool var = havaNet.gecerli && havaNetMs != 0;
  yazD(VP_BAG_HAVA_KAPAK, var ? 0 : 1);
  yazD(VP_BAG_HAVA_DK, var ? (uint16_t)min<unsigned long>((millis() - havaNetMs) / 60000, 999) : 0);
  yazD(VP_BAG_SENSOR, bmeVar ? 2 : 1);

  // Surum a.b.c: sayilar ve noktalar yan yana (SP+1 = x), hane sayisina gore
  static const uint16_t S[3] = { SURUM_ANA, SURUM_ALT, SURUM_YAMA };
  static const uint16_t SP_SAYI[3] = { SP_SURUM_ANA_P15, SP_SURUM_ALT_P15, SP_SURUM_YAMA_P15 };
  static const uint16_t SP_NOKTA[2] = { SP_SURUM_NOKTA1_P15, SP_SURUM_NOKTA2_P15 };
  int x = 520;
  for (uint8_t k = 0; k < 3; k++) {
    yazD(SP_SAYI[k] + 1, x);
    yazD(VP_SURUM_ANA + k, S[k]);
    x += (S[k] >= 100 ? 3 : S[k] >= 10 ? 2 : 1) * DIG_TBL_WHITE.w[0];
    if (k < 2) { yazD(SP_NOKTA[k] + 1, x); x += DIG_TBL_WHITE.w[11]; }
  }
  yazD(VP_SURUM_NOKTA1, 1);
}


// Seri "wifidene": hava gorevinin yoluyla tara, kayitli aga baglan, ayril (internete istek gitmez). Guncelleme
// modunda olmaz: gorev WiFi'yi yalniz istasyon yapar.
void wifiDene() {
  if (guncAcik)       { Serial.println("[wifi] dene: guncelleme modu acik, once kapanmali"); return; }
  if (havaMesgul)     { Serial.println("[wifi] dene: hava cekiliyor, birazdan tekrar"); return; }
  if (!wifiAyarli())  { Serial.println("[wifi] dene: kayitli ag yok"); return; }
  havaMesgul = true;
  wifiDeneIstek = true;
  Serial.println("[wifi] dene: taraniyor");
}
