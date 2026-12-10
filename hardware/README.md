# Taşıyıcı kart v2-S3 (R2)

ESP32-S3 geliştirme kartını, DWIN ekranı, GPS'i ve ECU'nun USB kablosunu bir araya getiren kart. İki katman,
94,61 × 99,19 mm, bütün parçalar delikli (elle dizilir). Köşelerde M3 delikler, merkezler arası 87,6 × 92,2 mm.

![Kart](gorseller/s3-kart.png)

## Dosyalar

| Dosya | İçerik |
|---|---|
| [`gerber/sierratripcomputer_v2_s3_r2_gerber.zip`](gerber) | Üretim dosyası. PCB sitesine olduğu gibi yüklenir: 2 katman, 1,6 mm, 1 oz bakır, HASL |
| [`easyeda/sierratripcomputer_v2_s3_r2.epro`](easyeda) | EasyEDA Pro proje dosyası (şema ve kart) |
| [`dizgi-rehberi.md`](dizgi-rehberi.md) | Sipariş, lehim sırası, ilk enerji, bütün bağlantılar |
| [`parca-listesi.csv`](parca-listesi.csv) | Parça listesi (Excel'de açılır) |
| [`alisveris-listesi.md`](alisveris-listesi.md) | Türkiye'de nereden alınacağı (Kasım 2026 fiyatları) |
| [`kagit-deneme-1e1.pdf`](kagit-deneme-1e1.pdf) | Parçaları kâğıt üstünde denemek için 1:1 ped sayfası |
| [`gorseller/`](gorseller) | Kart görüntüsü, ekran soketinin çizimi |

## Bağlantılar

| Soket | Ne bağlanır | ESP32 pini |
|---|---|---|
| POWER (JST-XH 2 pin) | +12 V kontak beslemesi; kablo üstünde 1 A gecikmeli sigorta | 1N5819 ve P6KE18A korumasından sonra sabit 5 V modül (3 A) |
| USB1 (USB-A) | ECU'nun FT232R USB kablosu | GPIO19/20 (USB host) |
| HMI (JST-XH 4 pin, yatık) | DWIN ekran: 5V, GND, RX, TX | 41 → ekranın RX'i, 42 ← ekranın TX'i (R15 = 1 kΩ) |
| GPS (1×4 dişi) | NEO-M8N modülü; besleme JP1 ile 3,3 V ya da 5 V | 18 ← modülün TX'i, 17 → modülün RX'i |
| OLED (1×4) | I2C: GND, VCC (3,3 V), SCL, SDA. BME280 gibi sensörler | 9 (SCL), 8 (SDA) |
| TEMP1, TEMP2, PRESS1, PRESS2 (JST-XH 2 pin) | Sensörler; her kanalda koruma diyotları ve filtre | 4, 5, 6, 7 |
| EXT (1×8) | 5V, GND, 2, 1, 38, 39, 40, 3V3. Uyarı LED'i pin 2'ye | |
| J1 (1×14) | Eski 2,8 inç SPI TFT; DWIN ekranla gerekmez | 10–15, 21, 47 |

Dikkat:

- **OLED soketinin sırası GND, VCC ile başlar.** Sensör modüllerinin çoğu VCC, GND ile başlar. Modülü sokete doğrudan takma,
  telleri yazılara göre bağla ya da deliklere lehimle (rehberde anlatılıyor).
- Sensör girişlerindeki dirençlerin değeri sensörün türüne göre seçilir; seçenekler rehberde.
- Buzzer devresi (BZ1, Q1, R17, R18, D12) takılmıyor: ses ekranın kendi buzzer'ından geliyor.
- Ekranın seri hattı 3,3 V seviyeli: R15 = 1 kΩ, R16 boş.

## Durum

R2 üretildi, henüz dizilip denenmedi. Tasarım kurallarına göre (DRC) hata yok; kartın bağlantıları şemayla birebir aynı
(56 parça, 39 bağlantı hattı).
