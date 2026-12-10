# Alışveriş listesi

Linkler ve stoklar **14 Kasım 2026 akşamı** ürün sayfaları tek tek açılarak kontrol edildi; hepsi o an stokta
görünüyordu. **15 Kasım 2026'da kart sürüm R2'ye geçti** (sabit 5 V modül, USB soketi, buzzer, genişleme başlığı):
"R2" işaretli satırlar o gün eklendi ve stokları o gün kontrol edildi. Fiyatlar KDV dahil ve değişebilir.
Sepete ekleme ve ödeme sende; ben hiçbir şey sipariş etmedim.

## 1. Motorobit (asıl sipariş, yaklaşık 376 TL + kargo)

| Parça | Karttaki yeri | Adet | Birim | Tutar | Not |
|---|---|---|---|---|---|
| [BAT85 küçük Schottky diyot](https://www.motorobit.com/bat85-30v-200ma-schottky-diyot) | D2–D9, D12 | 10 | 6,18 TL | 61,80 TL | 9 gerekli, 1 yedek |
| [1N5819 Schottky diyot](https://www.motorobit.com/1n5819-1a-40v-diyot) | D10 | 2 | 1,24 TL | 2,48 TL | 1 gerekli, 1 yedek |
| [P6KE18A aşırı gerilim diyotu](https://www.motorobit.com/p6ke18a-transil-diyot) | D11 | 2 | 16,69 TL | 33,38 TL | **R2.** Aşağıdaki nota bak. 1 gerekli, 1 yedek |
| [Sabit 5 V voltaj düşürücü modül, 17,5 × 12,2 mm](https://www.motorobit.com/dc-5-30v-to-5v-3a-voltaj-dusurucu-modulu) | 5V MODUL | 2 | 61,80 TL | 123,60 TL | **R2.** 1 gerekli, 1 yedek. LM2596'nın yerine |
| [100 µF 35 V elektrolitik kondansatör, 6,3×12 mm](https://www.motorobit.com/100uf-35v-elektrolitik-kondansator-63x12mm) | C8 | 2 | 1,55 TL | 3,10 TL | **R2.** 1 gerekli, 1 yedek. Sayfanın başlığında 35 V, özellik tablosunda 25 V yazıyor. 35 V gelirse en iyisi; 25 V gelirse de kullan, sorun olmaz (16 V olmaz) |
| [BC547 transistör](https://www.motorobit.com/bc547-to92-npn-transistor) | Q1 | 2 | 1,85 TL | 3,70 TL | **R2.** 1 gerekli, 1 yedek |
| [Direnç 1 kΩ 1/4 W, 10'lu paket](https://www.motorobit.com/1k-14w-direnc-10-adet) | R4–R7, R15, R17 | 1 | 3,09 TL | 3,09 TL | 6 gerekli |
| [Direnç 10 kΩ 1/4 W, 10'lu paket](https://www.motorobit.com/10k-14w-direnc-10-adet) | R3, R8, R9, R10, R18 | 1 | 3,09 TL | 3,09 TL | 5 gerekli; sensör tipine göre değişebilir |
| [100 nF seramik kondansatör, 5 mm bacak](https://www.motorobit.com/100nf-50v-5mm-multilayer-kondansator) | C4–C7 | 5 | 1,24 TL | 6,20 TL | 4 gerekli, 1 yedek |
| [100 nF seramik kondansatör, 2,5 mm bacak](https://www.motorobit.com/100nf-63v-25mm-multilayer-kondansator) | C1 | 2 | 1,24 TL | 2,48 TL | 1 gerekli, 1 yedek |
| [10 µF 25 V elektrolitik kondansatör, 5×11 mm](https://www.motorobit.com/10uf-25v-elektrolitik-kondansator-5x11mm) | C2 | 2 | 1,24 TL | 2,48 TL | 1 gerekli, 1 yedek. Bacakları deliklere girerken hafifçe dışa açılır (2 → 2,5 mm) |
| [100 µF 25 V elektrolitik kondansatör, 6,3×12 mm](https://www.motorobit.com/100uf-25v-elektrolitik-kondansator-63x12mm) | C3 | 2 | 1,24 TL | 2,48 TL | 1 gerekli, 1 yedek |
| [Dişi pin dizisi 1x16](https://www.motorobit.com/1x40-disi-header-16-pin-180-derece) | ESP_L, ESP_R | 2 | 5,56 TL | 11,12 TL | Her ESP32 sırası = 16'lı + 6'lı yan yana (22 pin) |
| [Dişi pin dizisi 6'lı](https://www.motorobit.com/6-pin-disi-header) | ESP_L, ESP_R | 2 | 2,47 TL | 4,94 TL | Yukarıdakinin devamı |
| [Dişi pin dizisi 4'lü](https://www.motorobit.com/4-pin-disi-header) | GPS | 2 | 1,85 TL | 3,70 TL | 1 gerekli, 1 yedek |
| [Erkek pin dizisi 1x40, 11 mm](https://www.motorobit.com/1x40-erkek-header-40-pin-254mm-180-derece) | J1, JP1, OLED, EXT, GPS modülü | 2 | 3,71 TL | 7,42 TL | 33 pin gerekli; elle kırılarak bölünür. HMI'ye düz pin yerine yatık 4 pin JST-XH takılır (soket ve kablolu fiş elde var) |
| [Kısa devre başlığı (jumper)](https://www.motorobit.com/kisa-devre-jumper-254mm-siyah-2-pin) | JP1 | 2 | 1,24 TL | 2,48 TL | 1 gerekli |
| [M3 ara parça 12 mm, dişi-dişi, metal](https://www.motorobit.com/m3-12mm-metal-disi-disi-aralayici-standoff) | GPS_M1–M4 ve MH1–MH4 | 8 | 4,33 TL | 34,64 TL | 4'ü GPS modülü, 4'ü kartın ayakları için |
| [Dişi-dişi jumper kablo, 40'lı, 20 cm](https://www.motorobit.com/40pin-20cm-disi-disi-jumper-kablo) | Ekran ↔ J1 | 1 | 43,26 TL | 43,26 TL | 14 tel gerekli |
| [Kablolu sigorta yuvası 5×20 mm](https://www.motorobit.com/5x20-kablolu-sigorta-yuvasi-siyah) | F1 yerine, +12 V kablosuna | 1 | 9,27 TL | 9,27 TL | Aşağıdaki sigorta notuna bak |
| [Cam sigorta 1 A gecikmeli, 5×20 mm](https://www.motorobit.com/1a-5x20mm-gecikmeli-cam-sigorta) | Sigorta yuvasına | 3 | 3,71 TL | 11,13 TL | 1 gerekli, 2 yedek |

## 2. direnc.net (vidalar, USB soketi, buzzer, uyarı LED'i; yaklaşık 56 TL + kargo)

| Parça | Karttaki yeri | Adet | Birim | Tutar | Not |
|---|---|---|---|---|---|
| [M3 vida 6 mm, 20'li paket](https://www.direnc.net/m3-6mm-ysb-20-adet-12495) | Ara parçalar için | 1 | 24,20 TL | 24,20 TL | 16 gerekli |
| [USB-A dişi soket, 90° (yatık), karta lehimlenen](https://www.direnc.net/usb-a-tip-disi-konnektor-90c) | USB1 | 2 | 1,95 TL | 3,90 TL | **R2.** 1 gerekli, 1 yedek. Motorobit'te tekli olanı yok |
| [12 mm aktif buzzer, 5–12 V](https://www.direnc.net/12mm-aktif-buzzer-5v-12v-devreli) | BZ1 | 2 | 7,65 TL | 15,30 TL | **R2.** 1 gerekli, 1 yedek. "Aktif" (devreli) olmalı; pasif olan bu devrede ötmez |
| [5 mm kırmızı LED, difüz, 600–800 mcd](https://www.direnc.net/5mm-led-kirmizi) | Uyarı LED'i; kartta değil, kılıfta durur ve `EXT` başlığına bağlanır | 5 | 0,76 TL | 3,80 TL | **18 Kasım eki, isteğe bağlı.** 1 gerekli, 4 yedek. Kart baskıya gittikten sonra eklendi, kartta değişiklik gerektirmez. Önündeki direnç eldeki 150 Ω paketinden. Bağlantısı rehberde "Uyarı LED'i" başlığında |
| [5 mm LED yuvası, metal](https://www.direnc.net/led-yuvasi-metal-5mm) | LED'i kılıfın duvarına takmak için | 2 | 4,54 TL | 9,08 TL | **18 Kasım eki, isteğe bağlı.** 1 gerekli, 1 yedek. Ucuzu: [tek parça plastik yuva](https://www.direnc.net/5mm-tek-parca-led-yuvasi), 1,46 TL. Kılıftaki deliğin çapını yuva gelince ölç |

Vidalar her hırdavatçıda da bulunur. Eski listedeki M3 × 10 vida ve M3 somun artık gerekmiyor (LM2596 modülü çıktı).

## Listeyle ilgili dört not

**D11 (aşırı gerilim diyotu): P6KE18A.** Bu diyot, araçtan gelen voltaj sıçramalarını kırpar. Sabit 5 V modülünün
giriş sınırı yaklaşık 30 V (satıcının beyanı; modülün veri sayfası yok). P6KE18A aracın şarj voltajında (en çok
15 V civarı) devreye girmez, sıçramada voltajı en çok yaklaşık 25 V'ta tutar; böylece modüle pay kalır. Aynı
gövdede olduğu için karta aynen oturur. Araca 24 V'luk takviye yapılırsa devreye girip sigortayı attırır.
**P6KE22A (31 V'a kadar bırakır), P6KE27A ya da P6KE33A alma;** önceki listede P6KE22A vardı, onu aldıysan bu kartta kullanma.

**5 V modülü: ayarlı LM2596 yerine sabit 5 V.** Ayar vidası yok, yanlış ayarlanıp ESP32'yi yakma riski yok ve
çok daha küçük. İsimsiz bir üretim: veri sayfası yok, satıcılar yalnızca dış ölçüyü (17,5 × 12,2 mm) veriyor ve
partiden partiye birkaç onda bir milimetre değişebiliyor. Bu yüzden karttaki dört deliği ürün fotoğrafından çıkardım
ve modülün tel bacakla (eğilebilen) lehimlenmesini öngördüm. Çıkışını ölçmeden ESP32'yi takma (rehberde "İlk enerji").

**F1 (sigorta): kart üstündeki yerine kablo üstü sigorta.** Tasarımdaki kendini sıfırlayan 0,75 A'lık delikli
sigortayı (RXEF075 ve eşdeğerleri) Türkiye'de stokta bulamadım. Çözüm: karttaki `F1` yerine düz bir tel parçası
lehimle (kesilmiş bir direnç bacağı olur), +12 V kablosuna da listedeki sigorta yuvasını 1 A'lık cam sigortayla
bağla. Araçta sigortanın akü tarafına yakın olması zaten daha doğrudur. Farkı: kendini sıfırlamaz, atarsa
yenisini takarsın (yedekler listede). Beslemeyi ters bağlarsan da sigorta atar, kart zarar görmez.
İstersen RXEF075'i (LCSC kodu C469015) ileride yurt dışından alıp `F1`'e takabilirsin; kart buna hazır.

**ESP32 soketleri: 1x40 yerine 16'lı + 6'lı.** Kesilebilen 1x40 dişi pin dizisi iki mağazada da stokta yok.
Her ESP32 sırası için bir 16'lı ve bir 6'lı dişi diziyi yan yana koyacaksın (16 + 6 = 22 pin). İkisini ESP32'nin
pinlerine takıp öyle lehimlersen kendiliğinden hizalanır. Uç uca sıkışırlarsa birinin ucunu hafifçe zımparala.

## Elinde olanlar (almana gerek yok)

ESP32-S3 kartı, NEO-M8N GPS modülü, 2,8 inç ekran, JST-XH konnektörler (yatık, L tipi). LM2596 buck modülün R2 kartında kullanılmıyor (yedek kalır).

## İsteğe bağlı

| Parça | Ne zaman gerekir | Link |
|---|---|---|
| JST-XH 2'li karta lehimlenen erkek, 90° (L tipi) | Elindeki 5 adet yetmezse | https://www.motorobit.com/2-pin-jst-xh-254-tunik-konnektor-erkek-90 |
| JST-XH 2'li kablolu fiş seti | Sensör ve besleme için hazır fişli kablon yoksa (5 adet) | https://www.motorobit.com/jst-xh-254-2-pin-konnektor-seti |
| DWIN DMG80480C043_01WTC seri ekran | Seri ekrana geçersen | https://www.ozdisan.com/p/hmi-ve-hdmi-moduller-378/beijing-dwin-dmg80480c043-01wtc-652760 |
| Kendini sıfırlayan sigorta RXEF075 (LCSC kodu C469015) | `F1`'e tel köprü yerine asıl sigortayı takmak istersen | https://www.elektromall.com.tr/lcsc-komponent-ara (kodu yazıp ara) |
| Tek parça 1×22 dişi soket HC-PM254-8.5H-1x22PZ (LCSC kodu C41376161), 2 adet | ESP32 soketlerini 16'lı + 6'lı yerine tek parça yapmak istersen | https://www.elektromall.com.tr/lcsc-komponent-ara (kodu yazıp ara) |

Elektromall, kendi stoğunda olmayan parçaları LCSC'den sipariş üzerine getiriyor: sayfasına göre fiyat gümrük ve KDV
dahil TL, teslim tahmini 10–20 iş günü. Bu arama otomatik erişimi kabul etmediği için fiyat ve stokları ben göremedim
(16 Kasım 2026); kodu yazıp kendin bakman gerekir. Yukarıdaki iki parça zorunlu değil, listedeki çözümler çalışır.

## Stokta bulunmayanlar (bilgi için)

| Parça | Baktığım yerler |
|---|---|
| P6KE27A | Özdisan (stok 0), direnc.net, Motorobit, Robotistan, Komponentci, F1 Depo, Robolink |
| RXEF075 / MF-R075 / FRX075-60F (0,75 A sigorta) | Özdisan (üçü de stok 0), direnc.net, Motorobit, Robotistan |
| 1x40 dişi pin dizisi, düz | direnc.net ve Motorobit (ikisi de tükenmiş) |
| BAT85 | direnc.net'te tükenmiş, Motorobit'te var |
| M3 vida | Motorobit'te tükenmiş, direnc.net'te var |
| Tekli USB-A dişi soket (karta lehimlenen) | Motorobit'te yok (yalnızca ikili), direnc.net'te var |
| Sabit 5 V, 36 V üstü girişli küçük modül (K7805 türü) | Motorobit, direnc.net, Özdisan'da yok; direnc.net'te yalnızca 0,5 A'lık Recom var (283,71 TL, akımı yetmez) |
