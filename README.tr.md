# ESP32 Trip Computer

![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue) ![ESP32-S3](https://img.shields.io/badge/ESP32--S3-Arduino-e7352c) ![Display: DWIN 4.3"](https://img.shields.io/badge/display-DWIN%204.3%22-orange)

Spark Core-8 (VEMS) motor beyni olan araçlar için yol bilgisayarı. Motor verisini USB'den canlı okur; GPS, performans
ölçer ve sürüş kaydıyla birlikte 4,3 inç DWIN dokunmatik ekranda gösterir. Kendi taşıyıcı kartındaki ESP32-S3 üzerinde
çalışır; yazılım da ekran tasarımı da kart da bu depoda. Yazarın Ford Sierra'sı için geliştirildi, açılış animasyonunda
o araba var.

**English:** [README.md](README.md)

| | |
|---|---|
| ![MOTOR sayfası](docs/screenshots/motor.png) | ![YAKIT sayfası](docs/screenshots/yakit.png) |
| ![YOLCULUK sayfası](docs/screenshots/yolculuk.png) | ![PERFORMANS sayfası](docs/screenshots/performans.png) |

*Görüntüler ekrana yüklenen dosyalardan Mac'te çizilen önizlemelerdir; değerler örnektir.*

## Özellikler

- **Altı sayfa:** MOTOR (devir, boost/vakum, su ve emme havası sıcaklığı), HARİTA (avans, VE, enjektör), YAKIT (anlık ve
  ortalama tüketim), YOLCULUK (pusula, rakım, eve uzaklık, gün doğumu/batımı, hava durumu), PERFORMANS, DURUM (ECU teşhisi).
- **Yakıt kalibrasyonu:** tüketim enjektör süresinden hesaplanır. Yakıt alınca pompadaki litre ekrandan girilir, cihaz kendi
  tahminini düzeltir; kısmi dolumlar da sayılır. YAKIT sayfası depodaki yakıtla kalan menzili ve bu deponun şimdiye kadarki
  tutarını gösterir.
- **Alarmlar:** sınıra yaklaşınca sarı, aşınca kırmızı yanıp söner. Ses ekranın kendi buzzer'ından gelir, isteğe bağlı
  kırmızı uyarı LED'i de yanar. Kırmızı alarm değer normale dönene kadar sürer, susturulmaz. Devir sınırında vites ışığı.
  Sınırlar ekrandan ayarlanır.
- **Bakım hatırlatıcı:** aracın kilometresi bir kez girilir, GPS saymaya devam eder; sonraki bakım km'si ve ayı ayarlanır.
  Göstergelerde yer kaplamaz: bakım yaklaşınca ya da gelince açılışta birkaç saniyelik uyarı çıkar, DURUM > SİSTEM'de
  bir satırda durur.
- **Performans ölçer (GPS, 10 Hz):** 0-100 ve 100-200 km/h, 201 m ve 402 m, fren mesafesi, tur zamanlayıcı, G-metre.
- **Sürüş kaydı:** her ECU paketinde bir satır (10 Hz), kartta yaklaşık 7 saat. Hafıza dolunca en eski kayıt silinir.
  Excel, MegaLogViewer ve GPX biçiminde tarayıcıdan indirilir.
- **Telefonda sürüş grafiği:** her kaydın özeti (süre, mesafe, en yüksek hız, devir, su sıcaklığı ve boost, harcanan yakıt)
  ve devir, hız, su sıcaklığı grafikleri (istenirse diğer kanallar), hıza göre renkli GPS izi. İmleç her anın değerlerini
  gösterir. İnternet gerekmez: cihazın kendi WiFi'si üzerinden çalışır.
- **Kablosuz güncelleme:** ESP32 yazılımı (OTA) ve ekran dosyaları WiFi'den yüklenir; ekran için SD karta gerek yok.
  Yalnızca değişen 32 KB'lık parçalar yazılır ve her parça geri okunup doğrulanır.
- **Kendini kurtarma:** yazılım takılırsa bekçi cihazı yeniden başlatır; WiFi'den gelen yeni sürüm ilk 60 saniyede
  yeniden başlarsa cihaz kendiliğinden önceki sürüme döner.
- **Sistem kontrolü:** DURUM > SİSTEM sayfası yazılımın, ECU bağlantısının, GPS'in, WiFi'nin, kayıt hafızasının, dış sensörün ve
  sensör girişlerinin çalışıp çalışmadığını tek bakışta gösterir; uyarı LED'ini ve buzzer'ı denemek için düğmeleri var. Ayarlar web
  sayfasından indirilip başka bir karta yüklenebilir.
- **Gece modu:** GPS'in konum ve saatinden güneşin yüksekliğini hesaplar, hava kararınca ekranı kısar.
- **Hava durumu** WiFi üzerinden (Open-Meteo); isteğe bağlı BME280 ile dış sıcaklık ve basınç. En çok üç ağ
  kaydedilir, örneğin ev WiFi'si ve telefonun hotspot'u; listede üstte olan ve görünen ağa bağlanır. Böylece evden
  güncelleme sürerken yolda telefonun hotspot'u kullanılır.
- **Birimler:** metrik ya da ABD birimleri; yedi renkli palet.
- **DGUS gerektirmeyen ekran tasarımı:** DWIN'in Windows'a özel DGUS aracı kullanılmıyor. Bütün ekran dosyaları
  (arka planlar, ikonlar, dokunma ve gösterim tabloları, açılış animasyonu) Mac'te Swift ve Python ile koddan üretilir.

## Donanım

| Parça | Not |
|---|---|
| ESP32-S3 N16R8 geliştirme kartı (44 pin, çift Type-C) | 16 MB flash: iki yazılım yeri (OTA) + 9,9 MB kayıt alanı |
| DWIN DMG80480C043_01WTC | 4,3 inç, 800×480, kapasitif dokunmatik, T5L işlemci. Datasheet DWIN'in sitesinde |
| u-blox NEO-M8N GPS (GY-GPS6MV2 kartı) | UBX NAV-PVT, 5 Hz (performans ölçerken 10 Hz) |
| Spark Core-8 R2 ECU (VEMS 1.2.11) | FT232R USB kablosu, ESP32-S3'ün USB host'una takılır |
| Taşıyıcı kart v2-S3 R2 | 2 katman, 94,6 × 99,2 mm, bütün parçalar delikli. Ayrıntılar [hardware/](hardware/) |
| Kutu ve ekran çerçevesi | 3B baskı, taslak. [enclosure/](enclosure/) |

## Klasörler

| Klasör | İçerik |
|---|---|
| [`firmware/trip_computer`](firmware/trip_computer) | Asıl yazılım |
| [`firmware/libraries/SparkEcu`](firmware/libraries/SparkEcu) | Ortak kütüphane: ECU, GPS, performans ölçer, güneş/mesafe/barometre hesapları; Mac'te çalışan testleriyle |
| [`firmware/legacy`](firmware/legacy) | Eski sürümler: ESP32 + 2,8 inç TFT, OLED ve ilk denemeler |
| [`display`](display) | DWIN ekran dosyası üreticisi (`uretici/`), tasarım taslakları, ilk DGUS denemesi |
| [`hardware`](hardware) | Kart: Gerber, EasyEDA Pro dosyası, dizgi rehberi, parça ve alışveriş listesi |
| [`enclosure`](enclosure) | Kart kutusu ve ekran çerçevesi (STL) |

## Derleme ve yükleme

Gereken: [arduino-cli](https://arduino.github.io/arduino-cli/) ve Espressif'in ESP32 Arduino çekirdeği (3.3.x).

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB" --libraries firmware/libraries --build-path build/pcb firmware/trip_computer
```

- İlk yükleme USB'den, ESP32'nin "COM" Type-C girişinden yapılır. Sonrası WiFi'den:
  ekranda AYARLAR > BAĞLANTI > KABLOSUZ GÜNCELLEME açılır, `display/uretici/ota_yukle.sh build/pcb trip.local --onay` çalıştırılır; betik yeni sürümün kendini onaylamasını bekler.
- Masada ECU'suz deneme (ESP32-S3 Super Mini, ekran GPIO4/5'te): FQBN
  `esp32:esp32:esp32s3:CDCOnBoot=cdc,PartitionScheme=min_spiffs`, ek olarak
  `--build-property "compiler.cpp.extra_flags=-DSUPER_MINI"`. Demo AYARLAR > GÖSTERGE'den açılır.
- Arduino IDE kullanacaksan `firmware/libraries/SparkEcu` klasörünü IDE'nin `libraries` klasörüne kopyala.

### Ekran dosyaları

macOS, Xcode komut satırı araçları (Swift) ve Python 3 + Pillow gerekir.

```bash
cd display/uretici
./uret.sh /tmp/dwin                       # bütün ekran dosyalarını /tmp/dwin/DWIN_SET'e üretir
./kart_yaz.sh "/Volumes/NO NAME" /tmp/dwin   # SD karta yazar
python3 wifi_yaz.py /tmp/dwin trip.local   # ya da SD'siz, WiFi'den (güncelleme modunda)
```

`uret.sh`, ESP32 yazılımının kullandığı adres tablosunu (`firmware/trip_computer/dwin_arayuz.h`) da yeniden yazar.

### Testler

```bash
firmware/libraries/SparkEcu/test/perf_test.sh
firmware/libraries/SparkEcu/test/hesap_test.sh
```

## Durum

Proje geliştirme aşamasında. Yazılım ve ekran masada (ESP32-S3 Super Mini ve DWIN ekranla) çalışıyor. Taşıyıcı kart üretildi ama
henüz dizilip denenmedi. Araçta ve gerçek GPS'le henüz denenmedi. Kendini kurtarma kartta henüz denenmedi. Kartın sensör girişleri (yağ basıncı ve sıcaklığı gibi)
yazılımda henüz okunmuyor.

## Uyarı

Bu cihaz aracın elektriğine bağlanır. Yanlış bağlantı aracın ya da cihazın elektroniğine zarar verebilir. Kullanım tamamen
kendi sorumluluğunuzdadır; lisansta da yazdığı gibi hiçbir garanti verilmez.

## Lisans

Bu depodaki her şey (yazılım, ekran üreticisi, kart ve kutu tasarımı, belgeler) [GNU GPL v3](LICENSE) (ya da sonraki sürümü) ile lisanslıdır.
Kullanabilir, değiştirebilir ve dağıtabilirsiniz. Değiştirilmiş hali dağıtırsanız kaynağını da aynı lisansla açmanız ve bu
projenin adını korumanız gerekir.

© 2026 Arda

