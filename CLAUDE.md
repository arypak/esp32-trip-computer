# Sierra Trip Computer

Ford Sierra (Spark Core-8 / VEMS ECU) için yol bilgisayarı: ESP32-S3 + DWIN 4.3" dokunmatik ekran, kendi taşıyıcı kartı.
Açık kaynak (GPL-3.0, `LICENSE`); GitHub'a kullanıcı kendisi Fork uygulamasıyla gönderiyor. Kullanıcıyla Türkçe konuş.

## Depo düzeni (10 Aralık 2026)

| Klasör | İçerik |
|---|---|
| `firmware/sierra_dwin` | Asıl yazılım (DWIN sürümü) |
| `firmware/libraries/SparkEcu` | Ortak kütüphane: ECU, GPS, performans, hesaplar; Mac testleri `test/` |
| `firmware/legacy` | Eski sürümler: `car_gauge_demo` (ilk sürüm: ESP32-WROOM + 2.8" ILI9341 320×240, rot=3, XPT2046), `sierra_tft`, `sierra_oled`, `sketch_mar13a` |
| `display` | DWIN ekran dosyası üreticisi (`uretici/`, DGUS'suz, Mac), tasarım taslakları, ilk DGUS denemesi, `motor_demo` |
| `hardware` | Kart v2-S3 R2: Gerber, EasyEDA dosyası, dizgi rehberi, parça ve alışveriş listesi. Bu belgelerin asıl yeri burası; kartın çalışma klasörü `~/Desktop/sierratripcomputer` (EasyEDA betikleri, ara yedekler, kendi CLAUDE.md'si) ayrı ve özel, kendi git'i var |
| `enclosure` | Kart kutusu ve ekran çerçevesi (STL, taslak; üreten betikler kart klasöründe) |

Eski adlar: `firmware/sierra_dwin` → `firmware/sierra_dwin`, `firmware/legacy/sierra_tft` / `_demo` → `firmware/legacy/sierra_tft` / `sierra_oled`,
`dwin_arayuz` → `display`, `libraries` → `firmware/libraries`. Git geçmişi taşımaları izler (`git log --follow`); eski notlarda eski adlar geçebilir.
`~/Documents/Arduino/libraries/SparkEcu` bağlantısı yeni yere çevrildi. DWIN'in datasheet'i telif nedeniyle depoda değil (kart klasöründe).

## Derleme ve yükleme

- Proje kökünden: `/opt/homebrew/bin/arduino-cli compile --fqbn esp32:esp32:esp32 --libraries "$HOME/Documents/Arduino/libraries" firmware/legacy/car_gauge_demo` — önbellek doluyken ~18 sn.
- Stop hook (`.claude/hooks/derle.sh`) tur sonunda, `car_gauge_demo` değiştiyse derler; başarılıysa sadece o klasörü commit'ler. Hook hata döndürürse düzelt.
- Karta yükleme sadece kullanıcı `/yukle` derse. Kendiliğinden yükleme yapma.
- Hook ve script'lerde araçları tam yoluyla çağır (`/opt/homebrew/bin/...`); PATH'te olmayabilirler.

## Spark ECU sketch'leri (ESP32-S3)

- `firmware/legacy/sierra_oled` (SH1106 OLED) ve `firmware/legacy/sierra_tft` (2.8" ILI9341): ESP32-S3 N16R8, USB host → FT232R → Spark Core-8 (VEMS 1.2.11). `--fqbn esp32:esp32:esp32s3`. Kullanıcı bunları Arduino IDE'den yüklüyor; `/yukle` ve Stop hook sadece `car_gauge_demo` için.
- Donanım artık kendi taşıyıcı PCB'sinde (v2-S3, R2): ayrı proje `~/Desktop/sierratripcomputer`, ayrıntılar oradaki `CLAUDE.md`'de (net tablosu, güç, HMI/DWIN, GPS, buzzer GPIO40, sensör girişleri GPIO4–7, EXT başlığı). Pin, besleme ya da ekran sorusunda önce onu oku. DWIN ilk test programı da orada: `v2-s3/test/dwin_ilk_test/`.
- ECU kodu (USB, 'A' paketi, byte tablosu, LED, seri teşhis) ortak `firmware/libraries/SparkEcu` kütüphanesinde; sketch'lere kopyalama. IDE bulsun diye `~/Documents/Arduino/libraries/SparkEcu` bu klasöre symlink; yoksa derleme "SparkEcu.h: No such file" der.
- TFT sürümünün pinleri sketch klasöründeki `tft_setup.h`'da; TFT_eSPI onu kütüphanedeki `User_Setup.h` yerine okur. İçindeki `USE_FSPI_PORT` silinmez: core 3.x + S3'te onsuz ilk çizimde çöker.
- GPS NEO-M8N (TFT sürümü): modül TX → GPIO18, RX → GPIO17 (UART1), VCC → 3.3V. Açılışta koddan ayarlanır (115200, 5 Hz, automotive, sadece UBX NAV-PVT); kod `SparkEcu/src/SparkGps*`, UBX çözücü `SparkGpsUbx.h` Arduino'suz (bilgisayarda test edilebilir). Yol yakıt sayacıyla birlikte NVS'de. TFT LED → GPIO47 PWM; üst bara dokununca parlaklık.
- AYARLAR (TFT, `ayarlar.ino`): üst bara uzun bas. Alarmlar NVS 'sierraui'/'alarms' (`AlarmCfg` ya da liste değişirse `ALARM_STORE_VER` artır; şu an 2, surum 1'den taşıma `alarmsBegin`'de). DEVİR üst sınırı = vites ışığı: son 2000 rpm'de üst bar 10 noktalı şerit. Diğer alarmlar kendi kutusunda yanıp söner: sınıra `ALARMS[].warn` kala sarı, aşınca kırmızı; kutu başka sayfadaysa o sayfanın alt sekmesi yanıp söner, akü üst barda. Üst bara kısa dokunuş: yanıp sönen alarm varsa susturur (renkli kalır), yoksa parlaklık. `AL_*`/`BOX_*` sabitleri ana dosyada: `ayarlar.ino` ana dosyadan sonra birleştirilir, ana dosya oradaki değişkenlere değil fonksiyonlara erişmeli.
- DWIN 4.3" sürümü (`firmware/sierra_dwin`): ekran dosyaları Mac'te `display/uretici/uret.sh <klasör>` ile üretilir (DGUS gerekmez), SD'ye `kart_yaz.sh "/Volumes/NO NAME" <klasör>`. Üretimi scratchpad'e yap: `uret.sh` hedef klasörü silip yeniden yazar. Super Mini'de deneme: `--fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,PartitionScheme=min_spiffs --build-property "compiler.cpp.extra_flags=-DSUPER_MINI"` (pin 4/5, ECU yok); PCB: `esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB`. WiFi/OTA ile program ~1,3 MB: varsayilan 1,25 MB bolume sigmaz (NVS ayni adreste, ayarlar kalir; bolum degisince ilk yukleme USB'den). PCB derlemesi Super Mini'ye yüklenirse USB host'a geçip Mac'ten kaybolur.
- DWIN flash yerleşimi (256 KB blok): 16.ICL devir skalaları (16–21), 23.ICL açılış sahnesi sol yarı (23–31, sınır), 32.ICL arka planlar (32–35, 16 sayfayla 32–34), 36.ICL sahne sağ yarı (36–39), 40.ICL ikonlar (40–63, 2026-12-09'da 40–58 dolu). 22 sabit ayar dosyası; ICL numarası 16–63 olabilir. SD karttaki eski bir N.ICL yeni yerleşimde başka dosyanın bloğuna düşerse onu ezer: yerleşim değişince karttaki artık dosyaları DWIN_SET dışına taşı.
- Arayüz v2 (`uretici/arayuz.swift`): tema MODERN; renkler 7 renklik `PALET`ten (8 hazır kombinasyon + ÖZEL: gösterge, çubuk, vurgu ayrı). Ekran rengi çalışırken boyayamaz: her renk ayrı ikon, renk başına ~0,4 MB. Palet 2026-12-09'da 10'dan 7'ye indi (yer için); sırası değişirse ESP32'deki NVS taşıma tablosu (`backlightBegin`, "pal") da değişmeli. Kart kontrollerinde birim ikonu değerden önce çizilir: opak ikonun boş kenarı son rakamı kesmesin. Yay 64 px karolara bölünmüş (renk başına ~0,2 MB; tam kare 0,8 MB tutuyordu), ESP32 `KARO_TABLO`dan değer yazar. Ayarlar sayfaları 5–11 (`ayarlar.ino`). Devir skalası yayın üstünde şeffaf ikon (mod 0, filtre 0x08; donanımda henüz doğrulanmadı). Yay ikonu opak: arkasındaki yazı görünmez, gösterge içindeki sabit yazılar `gaugeLabel` ikonu. Önizleme: `onizle2.py <üretim> <çıkış>`. Açılış animasyonu `uretici/acilis.swift`: blueprint'ten vektör Sapphire, kareler + 10 ms adımlı tablolar `dwin_arayuz.h`'ye; önizleme videosu `onizle_acilis.py`. 23.ICL dolarsa `paketle.py` durur: kare sayısını ya da `ANIM_KALITE`'yi düşür.
- Birimler (DWIN, AYARLAR > EKRAN): içeride hep metrik (ECU, alarm sınırları, NVS); `birimUS` (NVS "birim") sadece ekrana yazarken çevirir. MAP kartı BOOST/VAKUM, sıfırı `atmKpa` (motor dururken ölçülen MAP, yoksa 101.3). Sağ kartların MAX'ı kontaktan beri, ham ECU değeriyle; karta uzun basınca sıfırlanır. Alarm düzenleme ekran biriminde adımlar (`alarmAdim`), sonuç metriğe çevrilip saklanır. Yeni VP'ler: 0x5180 kart birimi, 0x5190 kart etiketi, 0x51A0 MAX, 0x51B0 liste birimi.
- DWIN sayfaları (2026-12-09): alt sekmeler MOTOR, HARİTA, YAKIT, YOLCULUK, PERFORMANS, DURUM = ekran resmi 0, 1, 2, 12, 13 (TUR modunda 14), 3 (`SAYFA_RESIM`). Ayarlar 5–11 + BAĞLANTI 15. Flash: 32.ICL 32–34, 40.ICL 40–58. Kart VP'leri (birim 0x5180, etiket 0x5190, MAX 0x51A0) sayfa sırasıyla: 12 -> 3. Sekme alarmı 0x51C0+sekme.
- Yeni modüller `firmware/libraries/SparkEcu`: `SparkPerf` (drag 0-100/100-200/201/402 m/fren, tur zamanlayıcı, G-metre) ve `SparkHesap` (güneş, mesafe/yön, barometre, Open-Meteo çözücü, BME280); Arduino'suz, testleri `firmware/libraries/SparkEcu/test/*.sh` (Mac'te clang). GPS: `gpsOrnekBagla` her NAV-PVT'yi verir; `gpsHizliMod` yalnız GPS 10 Hz (CFG-GNSS, modül GNSS'i yeniden başlatır), PERFORMANS'ta 2 sn kalınca açılır, çıkınca 5 dk sonra kapanır.
- Ses: DWIN buzzer'ı `0x00A0`'a 8 ms birimli süre (kılavuz). Gece modu güneş yüksekliğiyle (−3°/−2° histerezis). SD'siz ekran güncellemesi: `0x00AA` ile 32 KB blok yazma (kılavuz s.56-62), aşağıda.
- Kablosuz güncelleme: AYARLAR > BAĞLANTI > KABLOSUZ GÜNCELLEME açınca ESP `SIERRA-nnnn` ağı açar (şifre rastgele, NVS'te, ekranda yazar); Mac o ağa bağlanınca espota ile `192.168.4.1:3232`'ye yüklenir. Aynı ağda `http://192.168.4.1`: telefon hotspot adı/şifresi ve internetten hava durumu. Hava durumu ayrı FreeRTOS görevinde (çekirdek 0), 30 dk'da bir. Güncelleme modu ayarlı WiFi'ye de bağlanır (AP + STA): Mac ev WiFi'sinde kalıp `sierra.local`'a yükler (Mac'i ESP'nin ağına bağlamak interneti, dolayısıyla Claude'u keser).
- WiFi ile yükleme: ESP yazılımı `display/uretici/ota_yukle.sh <derleme_klasörü> [sierra.local]`; ekran dosyaları SD'siz `display/uretici/wifi_yaz.py <üretim> [sierra.local]` (sadece değişen 32 KB bloklar, ~1,9 sn/blok: seri hat yazarken 460800'e çıkar (`0x000C`, geçici; ekran yeniden başlayınca 115200'e döndüğü doğrulandı), her blok RAM'den geri okunup karşılaştırılır; ekranda ne olduğunu `display/.yuklenen` tutar, `kart_yaz.sh` de günceller). ESP blokları ekran RAM'ine (0x8000) sonra `0x00AA` ile flash'a yazar, sonunda `0x0004 = 55AA 5AA5` ile ekranı yeniden başlatır.
- BME280 (isteğe bağlı): PCB'deki OLED soketi (SDA 8, SCL 9), 0x76/0x77; yoksa sıcaklık internetten. Soketin sırası GND, VCC, SCL, SDA; BME280 kartları VCC, GND ile başlar: doğrudan takılmaz, kabloyla (kartın rehberinde yazıyor). Dış sıcaklık için aracın dışında durmalı.
- Uyarı LED'i (`ses_gece.ino`, 1.2.0): kartın EXT pin 3'ü (GPIO2) → 150 Ω → kart dışı kırmızı LED (isteğe bağlı). Susturulmamış kırmızı alarmda yanıp söner (250 ms, ekrandaki kutuyla aynı saat), susturulunca alarm bitene kadar sabit, sarıda sönük; parlaklık ekran ışığını izler; açılış ekranı boyunca lamba testi. Kartın buzzer devresi (GPIO40) takılmıyor (9 Aralık 2026): ses ekranın buzzer'ından.
- Sürüş kaydı (`kayit.ino`, AYARLAR > KAYIT = ekran resmi 16): her ECU paketinde 39 baytlık satır (10 Hz), sürüş başına `/kayit/kNNNNN.srk`. LittleFS, bölüm etiketle değil `esp_partition_find_first(..., "ffat"/"spiffs")` ile doğrudan verilir (PCB 9,9 MB ~7 saat, Super Mini 128 KB ~5 dk). 3 sn'de bir fsync; %85 dolunca en eski silinir (doluluk dakikada bir ölçülür, arada yazılan bayt sayılır, %85'e yaklaşınca hemen). Uzun sürüş parçalara bölünür (dosya bölümün 1/4'ü: PCB ~1 sa 45 dk, Super Mini ~80 sn; başlıkta `parca`, listede "devam"): tek sürüş hafızayı dolduramaz (1.1.1'de 128 KB dolunca yarım satır yazılıp sonraki satırlar kaydı, 1.2.1'de düzeldi). Yazma hatasında dosya kapanır, 30 sn sonra yeni parça. Başlık bellekte (`kayitBas`): dosya "wb" açık, geri okunamaz; GPS saati sonradan gelirse başlık yalnız dosya 16 KB'tan küçükken yeniden yazılır, büyükse yeni parça açılır. İndirme güncelleme modunda `http://sierra.local/kayit` (Excel `;`/virgül, MegaLogViewer sekme/nokta). Satır ve başlık yapıları ana dosyada (parametre tipi). USB seriden `demo` demoyu açar/kapar.
- ICL ofset tablosuna sabit yer (`paketle.py` `ICL_TABLO`, 40.ICL 4096 giriş): yeni ikon sona eklenince WiFi yazımında sadece baş ve son bloklar değişir. Bu düzen ekrana henüz yazılmadı: bir sonraki ekran güncellemesi bir kez tam (~5 dk) gider.
- Yazılım sürümü `firmware/sierra_dwin/surum.h` (AYARLAR > BAĞLANTI ve web sayfası): her yüklemede `SURUM_YAMA`'yı artır. WiFi'den yüklenince ESP yeniden başlar, güncelleme modu 5 dk açık gelir; mod açıkken beklenmedik reset olursa da. Masada USB seriden `gunc` (modu aç), `surum`, `demo`, `kayit` (hafıza ve açık dosya), `sustur` (üst bara kısa dokunuş gibi), `alarmdene` (60 sn SU SICAKLIĞI sınırı aşılmış sayılır: kutu, ses ve LED birlikte denenir; demo hiçbir alarmı tetiklemez); seriye ham modda yaz (python termios), açılışta `[boot] reset sebebi` basar.
- Bu ECU'ya geniş bant lambda sondası bağlanamıyor (kullanıcı teyit etti): ECU'nun lambda değeri sabit, anlamsız. HARİTA sayfası (eski adı KARIŞIM) canlı avans (ADV) gösteriyor, lambda alarmı yok. Kart adları TunerStudio/VEMS/OBD kısaltmaları: CLT, IAT, MAP, VE, INJ PW, INJ DUTY.

## Bu projede yaşanmış tuzaklar

- Klasör adı `Tools-Demos`; `Tools:Demos` terminalde yok. Proje yolunda boşluk var, tırnakla.
- TFT_eSPI pinleri kütüphanedeki `User_Setup.h`'dan okur. Asıl kopya `firmware/legacy/car_gauge_demo/User_Setup.h`. Kütüphane güncellemesi onu ezer: kod derlenir ama ekran kararır. Hook bunu kontrol ediyor.
- `LOAD_GFXFF` FreeFont'ları zaten dahil ediyor; ayrıca `#include <Fonts/GFXFF/...>` yazılırsa çift tanım hatası çıkar.
- `drawSmoothArc` açıları (TFT_eSPI.cpp: `sx=-sin(a)`, `sy=+cos(a)`): 0°=alt, 90°=sol, 180°=üst, 270°=sağ, artan açı saat yönü. Göstergeler 60°→300°.
- `TFT_eSprite` üzerine `drawSmoothArc` çizmek güvenli: kullandığı `drawPixel`/`setWindow`/`pushColor` virtual ve sprite'ta override edilmiş.
- Arc'ı ekrana doğrudan track + dolgu olarak çizmek pırıltı yapar → `arcSpr`'ye çizip `pushSprite(x, y, C_BG)`. Sprite'ı her frame yaratıp silme (heap parçalanır).
- Sadece değişen dilimi çizen delta arc, AA kenarlarını biriktirip halkayı şişiriyordu; her güncellemede tam çiz.
- Yeni çizim eskisinden dar bir alanı temizlerse kalıntı kalır ("NSOR YOK"). Sensör durumu değişince sayfa baştan çiziliyor.
- ESP32-S3 yerel USB seri (`CDCOnBoot=cdc`, Super Mini gibi CH343'süz kartlar): Mac portu okumazken `Serial.printf` tampon dolunca bekler ve döngü saniyelerce donar (ölçüldü: 16 sn; DWIN demosunda "donup zıplama"). `setup()`'ta `Serial.setTxTimeoutMs(0)` şart. Port açıkken ölçüm yapmak bunu gizler.
- DWIN sketch'inde döngü başında `now = millis()` alınır; aynı turda GPS geri çağrısı, web işleyicisi ya da alarm `millis()` ile damga atarsa damga `now`'dan büyük olur ve `now - damga` işaretsiz sarıp "süre doldu" der (2026-12-09: güncelleme modu açılır açılmaz kapanıyordu, performans ölçere her örnekten sonra sahte "GPS sustu" gidiyordu). Böyle damgalarla `(long)(now - damga)` karşılaştır ya da işleyiciden sonra `millis()` al.
- LittleFS'te dosyanın başını değiştirmek (seek 0 + write) dosyanın geri kalanını da kopyalar: büyük dosyada saniyelerce sürer ve iki kat yer ister. Kayıt dosyası "wb" açık; ondan `fread` sessizce başarısız olur (1.1.1'de başlığı sıfırlıyordu).
- `.ino`'da parametresi struct/enum olan fonksiyonun tipi ilk fonksiyondan önce tanımlanmalı; Arduino otomatik prototipleri oraya ekler, yoksa "does not name a type".

## Donanım ve araç durumu (eski `car_gauge_demo`, ESP32-WROOM)

- RPM girişi (GPIO26) bobine doğrudan bağlanırsa ESP32 yanar; bobin eksisinde yüzlerce volt oluşur. Optokuplörlü koşullandırma şart.
- GPIO34/35/36'da dahili pull direnci yok; sensör takılı değilken rastgele okur.
- Sensör kodu gerçek araçta hiç denenmedi. Bilinen eksikler: açılışta demo modu; RPM kesmesinde debounce yok; sensör durumu değişiminde histerezis yok (gevşek konnektör sayfayı yanıp söndürür); akü ölçümü ham `analogRead` (→ `analogReadMilliVolts`); yağ basıncı 0 bar'da "SENSOR YOK"; yakıt tüketimi formülü ölçüm değil; trip kaydedilmiyor; parlaklık kontrolü yok.
- Seri log (115200): `[boot]` reset sebebi, `[heap]`, `[sprite]` tahsis, `[page]`, `[sensor]` durum değişimi ve gerçek modda 2 sn'de bir ham ADC.

## Ekran fotoğrafı ve videosu

Kullanıcı ekranın HEIC/MOV dosyasını paylaşınca `ekran-analiz` skill'ini kullan. Telefon genelde dikey çeker, ekran yatay çalışır.
