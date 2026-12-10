# ESP32 Trip Computer: v2-S3 kartı dizgi rehberi

Kart: 94,6 × 99,2 mm, iki katman, bütün parçalar delikli. Parça adları kartın üstünde yazıyor.
Parça listesi: `parca-listesi.csv` (Excel'de açılır). Nereden alınacağı: `alisveris-listesi.md`.

## Kartı sipariş etme

Üretim dosyası: `gerber/esp32-trip-computer_v2_s3_r2_gerber.zip` (sürüm R2; 15 Kasım 2026'da üretildi; kartla
karşılaştırıldı: 186 delik + 8 geçiş deliği, çerçeve 94,61 × 99,19 mm). Zip dosyasını olduğu gibi yükle.
Kartın EasyEDA Pro kaynağı `easyeda/esp32-trip-computer_v2_s3_r2.epro`. Seçenekler: 2 katman, kalınlık 1,6 mm,
bakır 1 oz, yüzey kaplaması HASL; renk ve adet sana kalmış. Kart 100 × 100 mm'nin altında olduğu için en ucuz dilime
girer. Yükledikten sonra sitenin gösterdiği önizlemede kartın iki yüzüne bak; bir uyarı çıkarsa sipariş vermeden önce
sor. Karta sonradan bir değişiklik yapılırsa bu dosya yeniden üretilmelidir.

Nereden: 6 Şubat 2026'dan beri yurt dışından gelen her sipariş gümrük beyannamesine tabi olduğu için JLCPCB'den
doğrudan getirmek pratik değil. Türkiye'den sipariş alan, gümrüğü kendisi halleden siteler (15 Kasım 2026'da
bakıldı, 5 adet 10 × 10 cm 2 katman için): Elektromall (elektromall.com.tr, yaklaşık 604 TL, 10–20 gün),
SpiFab (spifab.com, 15 USD + KDV + 250 TL kargo, 2–3 hafta), pcb.express (775 TL + KDV, 10–14 gün; hızlı seçenek var),
PCBWay Türkiye (pcbwaytr.com, 10 adet 35 USD). Fiyatlar değişir; sipariş anında yeniden bak.

## Lehime başlamadan önce

1. **Kâğıt denemesi.** `kagit-deneme-1e1.pdf` dosyasını **%100 ölçekte** ("sayfaya sığdır" kapalı) yazdır.
   Kâğıttaki 50 mm'lik cetveli gerçek cetvelle ölç; tutuyorsa ESP32'yi, 5 V modülünü, USB soketini, ekran pinlerini ve
   konnektörleri deliklerin üstüne koy. Oturmayan bir şey varsa kartı sipariş etme, haber ver.
2. **5 V modülünün çıkışını ölçmeden ESP32'yi takma.** Modül sabit 5 V verir, ayar vidası yoktur; yine de
   bozuk ya da ters takılmış bir modül ESP32'yi yakar. Ölçüm aşağıda "İlk enerji" bölümünde.

## Lehim sırası (alçak parçadan yükseğe)

| Sıra | Parçalar | Dikkat |
|---|---|---|
| 1 | R4, R5, R6, R7 (1 kΩ) | Yönü yok. **R17'yi takma** (buzzer devresi, aşağıdaki nota bak) |
| 2 | R10, R9, R8, R3 (10 kΩ) | Yönü yok. Kullanmayacağın sensör kanalınınkini takma; sensör tipi belli değilse şimdilik hiçbirini takma (değeri sensöre göre değişir, aşağıda "Sensör girişleri"). **R18'i takma** (buzzer devresi) |
| 3 | R15 (seri ekran kullanacaksan) | Yönü yok. Değeri "Ekran girişleri" bölümünde |
| 4 | D2 – D9 (BAT85, küçük cam diyot) | **Yönlü.** Camdaki siyah çizgi, karttaki dolu çizgiyle aynı uçta olacak. D2–D9 iki ESP32 soketinin ARASINDA; soketlerden önce lehimle. **D12'yi takma** (buzzer devresi; takarsan çizgi **sol** uçta) |
| 5 | D10 (1N5819), D11 (P6KE18A) | **Yönlü.** Gövdedeki çizgi karttaki çizgiyle aynı uçta |
| 6 | C4, C5, C6, C7 (soketlerin arasında), C1 (100 nF) | Yönü yok |
| 7 | F1 | Sigorta yerine düz bir tel parçası lehimle (kesilmiş direnç bacağı olur). Asıl sigorta +12 V kablosunda; aşağıdaki "Sigorta" notuna bak |
| 8 | Q1 (BC547, üç bacaklı küçük siyah parça) | **Takma** (buzzer devresi). Takarsan yönlü: düz yüzü karttaki düz çizgiye (sola) bakar |
| 9 | JP1 (3'lü pin), EXT (8'li pin); J1 (14'lü pin) yalnızca 2,8" TFT ekran kullanacaksan (DWIN ekranla gerekmez); OLED (4'lü pin) yalnızca OLED ekran takacaksan; BME280 gibi sensörlerin kablosu pinsiz, deliklere doğrudan lehimlenir ("Ekran girişleri"ndeki BME280 notu) | Dik dursunlar; önce tek pini lehimle, düzelt, sonra kalanları |
| 10 | ESP_L, ESP_R (22'li dişi soketler; her biri 16'lı + 6'lı yan yana), GPS (4'lü dişi soket) | Aşağıdaki "Soketleri düz lehimleme" notuna bak |
| 11 | POWER, TEMP2, TEMP1, PRESS1, PRESS2 (JST-XH, yatık L tipi); seri ekran kullanacaksan HMI (4 pinli yatık JST-XH) | Beşi alt kenarda yan yana durur. Gövde karta yatar, kablo ağzı kartın dışına (aşağı) bakar; karttaki çerçeveye oturt. **HMI** sol üstte: ağzı kartın **üst kenarına** (dışarı) bakar ve kenarı 3,5 mm aşar; ters takılırsa R15'in üstüne biner. Karttaki çerçeve 4'lü düz pin içindir, soket ondan büyüktür |
| 12 | USB1 (USB-A soket) | Üst kenarda, ESP32'nin solunda; ağzı kartın dışına bakar ve kenarı 1 mm aşar. Önce iki kalın gövde ayağını lehimle, sonra dört ince pini. Aşağıdaki "USB soketi" notuna bak |
| 13 | BZ1 (buzzer) | **Takma**: sesli uyarıyı DWIN ekranın kendi buzzer'ı veriyor. Takarsan yönlü: uzun bacak (+) kartta **+** yazan sol deliğe |
| 14 | C2 (10 µF), C3 (100 µF), C8 (100 µF 35 V) | **Yönlü.** Uzun bacak (+) kartta **+** yazan deliğe; gövdedeki şerit (−) öbür tarafa. C8, 5 V modülünün sağında; ona 35 V'luk olanı tak (25 V'luk gelirse o da olur, aşağıdaki nota bak) |
| 15 | 5 V modülü | Kartta çerçevesi ve IN− / IN+ / OUT− / OUT+ yazıları var. Aşağıdaki "5 V modülünü lehimleme" bölümüne bak |

**Boş kalacaklar:** R11, R12, R13, R14 (yalnızca 0,5–4,5 V çıkışlı sensör bağlanırsa takılır) ve R16 (yalnızca 5 V seviyeli seri ekranda takılır).
**Buzzer devresi de boş kalır (9 Aralık 2026 kararı):** BZ1, Q1, R17, R18, D12. Sesli uyarıyı DWIN ekranın kendi buzzer'ı veriyor
(kartın çalışmasını etkilemez); 40 numaralı pin de böylece EXT başlığında serbest kalır.

**ESP32'nin altındaki parçalar:** dört sensör girişinin koruma parçaları (D2–D9, C4–C7, R11–R14) iki soketin arasında,
her kanal için iki satır halinde dizili: üst satırda iki diyot, alt satırda direnç yeri ve kondansatör. Her bloğun
yanında kanal adı yazıyor (yukarıdan aşağı PRESS2, PRESS1, TEMP2, TEMP1). Parçalar arasında en az 2,4 mm boşluk var.
**Sekiz diyotun hepsinde siyah çizgi sağ tarafa (J1'e doğru) bakar.** ESP32 kartın 11 mm üstünde durduğu için bu
parçalar altında kalır; bacaklarını kısa kes, kondansatörleri dik ve alçak tak.

**Diğer yerler:** D11 kartın sol kenarında dik durur. F1 ve D10 sol altta, POWER konnektörünün hemen üstünde alt
alta dizilidir. Seri ekran girişi (HMI) sol üstte; R15 hemen altında yatık, R16 (boş kalacak) onun solunda dik durur.
USB soketi üst kenarda HMI ile ESP32 arasındadır. Buzzer devresi (D12, BZ1, R18, Q1, R17; boş kalır) kartın sol ortasında,
EXT başlığı ESP_L soketinin hemen solunda dik durur. 5 V modülü ve C8 sol altta, D10'un üstündedir.

**Konnektörler ve sensör dirençleri:** beş konnektör alt kenarda, soldan sağa POWER, TEMP2, TEMP1, PRESS1, PRESS2.
Hemen üstlerinde sekiz direnç tek sıra halinde durur; sıranın üstünde hangi kanala ait oldukları yazar. Soldan
sağa: R9, R5 (TEMP2), R10, R4 (TEMP1), R8, R6 (PRESS1), R3, R7 (PRESS2). Her çiftte soldaki 10 kΩ (yukarı çeken),
sağdaki 1 kΩ (seri) dirençtir. Konnektörlerin üstündeki **S** sinyal, **G** şase pinidir; POWER'da **+12V** ve **GND** yazar.

**Soketleri düz lehimleme:** soketleri ESP32'nin pinlerine tak (her sıraya bir 16'lı ve bir 6'lı, yan yana),
ESP32 ile birlikte karta oturt, kartı çevir ve soketleri bu halde lehimle. Böylece iki sıra tam ESP32'nin
aralığında ve dik durur. Lehimden sonra ESP32'yi çıkar. 16'lı ile 6'lı uç uca sıkışırsa birinin ucunu hafifçe zımparala.

**Sigorta:** kartta `F1` için düşünülen kendini sıfırlayan sigorta Türkiye'de bulunamadı. `F1`'e tel parçası
lehimlenir; +12 V kablosuna, aracın besleme aldığın noktasına yakın bir yere, kablolu sigorta yuvası ve **1 A
gecikmeli cam sigorta** takılır. Sigortasız çalıştırma. D11 için P6KE18A kullanılıyor (alışveriş listesindeki nota bak).

**C8'in voltajı:** C8, 12 V girişinde durur. Araçta bu hat normalde en çok 15 V civarıdır; sıçramaları D11 en çok
25 V'ta keser. Bu yüzden 25 V'luk kondansatör de çalışır; 35 V'luk olan yalnızca daha paylıdır ve sıcakta daha uzun
ömürlüdür. 16 V'luk takma.

**USB soketi (USB1):** dört ince pinin ortadaki ikisi (veri uçları) birbirine yalnızca 2 mm uzaktadır; pedler arası
0,4 mm kalır. Bu, karttaki en ince lehimdir: ince uç ve az lehim kullan, bitince iki orta pinin birbirine değmediğine
bak (multimetrenin süreklilik kademesiyle ötmemeli). Soketin ağzındaki kıvrık dudak kart kenarının dışında kalır.

## İlk enerji (ESP32, ekran, GPS ve ECU kablosu **takılı değilken**)

1. JP1'deki kısa devre başlığını **3V3** tarafına tak (ya da hiç takma).
2. POWER konnektörüne 12 V ver. Kartta **+12V** ve **GND** yazıyor. Ters bağlarsan sigorta atar, kart zarar görmez; sigortayı değiştirip doğru bağla.
3. Multimetreyle ESP_R soketinde **5Vin** yazan delik ile **GND** yazan delik arasını ölç.
4. **4,9 – 5,2 V** görmelisin (modül sabit, ayar yok). Başka bir değer ya da 0 V görürsen enerjiyi kes, hiçbir şey
   takma: modülün yönünü ve lehimlerini kontrol et, haber ver.
5. Enerjiyi kes. ESP32'yi tak: **Type-C uçları kartta "USB" yazan kenara**, modülün metal kutusu "ANTEN" yazan tarafa.
   Soketin yanındaki pin adları ESP32'nin üstündeki yazılarla aynı olmalı (5Vin ↔ 5Vin, 3V3 ↔ 3V3).
6. Enerji ver, JP1'in **3V3** yazan pini ile GND arasını ölç: yaklaşık 3,3 V olmalı.
7. Enerjiyi kes, ekranı ve GPS'i bağla, tekrar enerji ver.

## Ekran kablosu (J1)

J1'in yanında her pinin adı yazıyor. Ekrandaki aynı adlı pine bağla.

| J1 pini | Ekrandaki pin | ESP32 pini |
|---|---|---|
| 1 | T_IRQ | bağlı değil (boş bırakabilirsin) |
| 2 | T_DO | 13 |
| 3 | T_DIN | 11 |
| 4 | T_CS | 15 |
| 5 | T_CLK | 12 |
| 6 | SDO (MISO) | 13 |
| 7 | LED | 47 |
| 8 | SCK | 12 |
| 9 | SDI (MOSI) | 11 |
| 10 | DC | 14 |
| 11 | RESET | 21 |
| 12 | CS | 10 |
| 13 | GND | GND |
| 14 | VCC | 3V3 |

## GPS modülü (sök-tak)

GPS modülü (NEO-M8N, GY-GPS6MV2 kartı) kartın sağ alt bölümünde, dört ara parçanın üstünde durur.

1. Modülün VCC / RX / TX / GND deliklerine 4'lü **erkek pini, pinler aşağı bakacak şekilde** lehimle.
2. Karttaki `GPS` yerine 4'lü **dişi soketi** lehimle. Soketin yanında GND / TX / RX / VCC yazıyor;
   bunlar modülün pin adları, modülü taktığında yazılar eşleşmeli.
3. `GPS_M1`–`GPS_M4` deliklerine **12 mm** M3 ara parçaları tak: her birini kartın altından bir M3 × 6 vidayla tuttur
   ama henüz sıkma. Modülü sokete oturt, üstten dört vidayı tak, sonra alttaki vidaları sık. Karttaki delikler ayar payı
   için 3,8 mm açıldı; ara parçalar modülün deliklerine göre kendiliğinden hizalanır.
   Modüldeki delikler 3 mm; M3 vida sıkı geçer, geçmezse deliği 3 mm matkap ucuyla hafifçe genişlet.
   Karttaki `GPS MODULU` çerçevesi modülün kaplayacağı yeri gösterir (yaklaşık).
4. Anten kablosu modülün sağ kenarından çıkar; anteni gökyüzünü gören bir yere koy.

JP1 başlığı **3V3**'te iken GPS 3,3 V alır (şu anki kullanımın). JP1, GPS soketinin sol üstünde.

## Ekran girişleri

Kartta üç ayrı ekran girişi var; hangisini kullanacaksan yalnızca onun pinini lehimle.

| Giriş | Yeri | Pinler (karttaki yazı sırasıyla) | ESP32 pinleri |
|---|---|---|---|
| `J1` (SPI, 14 pin) | Sağ üst | Aşağıdaki "Ekran kablosu" tablosu | 10–15, 21, 47 |
| `HMI` (seri ekran, 4 pinli yatık JST-XH) | Sol üst, "SERI EKRAN" yazısının altı | 5V, GND, RX, TX | 41 (ekranın RX'ine), 42 (ekranın TX'inden) |
| `OLED` (I2C, 4 pin) | Sağ kenar, J1'in altı | GND, VCC (3,3 V), SCL, SDA | 9 (SCL), 8 (SDA) |

- **Seri ekranda RX ve TX ekranın kendi pin adlarıdır:** ekranın RX'ini RX'e, TX'ini TX'e bağla.
- **R15 ve R16** seri ekranın TX hattındadır. DWIN DMG80480C043_01WTC için **R15 = 1 kΩ, R16 boş**
  (datasheet: seri hat 3,3 V seviyeli). Veri hattı 5 V seviyeli başka bir ekran takarsan R15 = 10 kΩ, R16 = 20 kΩ yap.
- **Seri ekranın 5 V'u** doğrudan 5 V modülünden gelir; "İlk enerji"de 5 V'u ölçmeden ekranı takma.
  DWIN ekran 4,6–5,5 V ister ve arka ışık açıkken yaklaşık 180 mA çeker.

### DWIN DMG80480C043_01WTC bağlantısı

Ekranın arkasında 10 pinli, 1,0 mm aralıklı yassı kablo (FFC) soketi ve onun yanında 2,54 mm aralıklı altı
lehim deliği var. Yassı kablo için DWIN'in adaptör kartı gerekir; altı deliğe doğrudan kablo ya da pin de lehimlenebilir.

**Bu projede kablo böyle:** kartın `HMI` girişine 4 pinli yatık JST-XH soket lehimlenir (ağzı kartın üst kenarına bakar),
kablolu XH fişin açık uçları ekranın altı deliğinden dördüne doğrudan lehimlenir. Soket kutunun duvarındaki delikten
dışarı bakar; kablo kutunun dışından takılır ve titreşimle kendiliğinden çıkmaz. Fişin tel renkleri satıcıya göre değişir:
ekrana lehimlemeden önce fişi karttaki sokete tak, hangi telin 5V, GND, RX, TX'e geldiğine bak ve aşağıdaki tabloya göre lehimle.
(JST-XH'nin pin aralığı 2,50 mm, karttaki delikler 2,54 mm; dört pinde fark 0,12 mm, soket rahat oturur.)

| Karttaki `HMI` pini | Ekranda bağlanacağı yer | Yassı kablo pin numarası |
|---|---|---|
| 5V | +5V | 1, 2, 3 |
| GND | GND | 8, 9, 10 |
| RX | RX2 (ekranın veri girişi) | 5 |
| TX | TX2 (ekranın veri çıkışı) | 6 |

RX4 (pin 4) ve TX4 (pin 7) boş kalır. Altı lehim deliğinin hangisinin hangi sinyal olduğu ekranın üstünde yazar;
bağlamadan önce oradaki yazıları oku. Seri hız varsayılan 115200.
Ekranın kendi montaj delikleri 114,8 × 66 mm aralıklı, 3,3 mm çaplıdır (ekran bu karta değil, panele vidalanır).
- **OLED modüllerinde pin sırası değişir** (bazıları VCC-GND, bazıları GND-VCC ile başlar). Doğrudan takma,
  karttaki yazılara bakarak kabloyla bağla.
- **BME280 (dış sıcaklık ve hava basıncı sensörü, isteğe bağlı) de OLED soketine bağlanır; yazılım hazır.**
  Satılan BME280 kartlarının neredeyse hepsinde sıra **VCC, GND**, SCL, SDA; karttaki soket **GND, VCC**, SCL, SDA.
  **Modülü sokete doğrudan takma:** VCC ile GND yer değiştirir, modül yanar. Dört teli yazılara göre bağla
  (VCC ↔ VCC, GND ↔ GND, SCL ↔ SCL, SDA ↔ SDA). **En sağlamı:** sokete pin dizisi takmadan kablonun dört telini
  karttaki deliklere yazılara göre doğrudan lehimlemek: yanlış takılacak bir şey kalmaz, araçta titreşimle gevşemez. Kartı
  sökebilmek istersen kablonun ortasına kilitli (ters takılamayan) bir JST-XH fiş koy. İleride ivmeölçer (MPU-6050) de aynı
  dört tele paralel bağlanır; onda da sıra VCC, GND ile başlar. Dış sıcaklığı doğru ölçmesi için kutunun içinde değil aracın dışında,
  güneş ve motor ısısı almayan bir yerde (ön tamponun arkası gibi) durmalı; basıncı her yerde doğru ölçer.
  Kablo 2 m'den uzun olursa ölçüm kesilebilir; olursa yazılımda hattı yavaşlatırız.

## Sensör girişleri

Yazılım bu dört girişi **henüz okumuyor**; pinler ayrıldı, kod eklenmesi gerekiyor.

| Giriş | ESP32 pini | Yukarı çeken direnç | Seri direnç | Aşağı çeken (boş) | Kondansatör | Koruma diyotları |
|---|---|---|---|---|---|---|
| TEMP1 | 4 | R10 | R4 | R11 | C4 | D2, D3 |
| TEMP2 | 5 | R9 | R5 | R12 | C5 | D4, D5 |
| PRESS1 | 6 | R8 | R6 | R13 | C6 | D6, D7 |
| PRESS2 | 7 | R3 | R7 | R14 | C7 | D8, D9 |

Konnektörlerde **S** sensörün sinyal ucu, **G** şase ucudur.

Sensör tipine göre:
- **İki uçlu sıcaklık sensörü (NTC, direnci ısıyla değişen):** yukarı çeken direnci tak. Değerini sensörün
  çalışma sıcaklığındaki direncine yakın seç (çoğu sensör için 2,2 kΩ – 10 kΩ). Aşağı çeken boş kalır.
- **Dirençli basınç müşiri (10–180 Ω):** yukarı çeken direnci 100–220 Ω yap. 10 kΩ ile ESP32 bu sensörü okuyamaz.
- **0,5–4,5 V çıkış veren sensör:** yukarı çeken direnci **takma**. Seri direnci 10 kΩ, aşağı çekeni 22 kΩ yap;
  böylece 4,5 V, ESP32'nin dayanabileceği 3,1 V'a iner.

Sensör tipini öğrenince değerleri birlikte kesinleştiririz.

## 5 V modülünü lehimleme

Modül küçük (17,5 × 12,2 mm), sabit 5 V çıkışlı bir voltaj düşürücüdür; dört köşesinde birer lehim deliği vardır.
Modülün **alt yüzünde** IN+, IN−, OUT+, OUT− yazar ve giriş → çıkış yönünü gösteren bir ok bulunur.

1. Kartta `5V MODUL` çerçevesinin dört köşesinde dört delik var: altta **IN−** (solda) ve **IN+** (sağda), üstte
   **OUT−** (solda) ve **OUT+** (sağda). Çerçevenin içindeki ok yukarıyı (çıkışı) gösterir.
2. Modülü parçalı yüzü yukarı bakacak şekilde çerçevenin üstüne tut ve alt yüzündeki yazıların karttakilerle
   aynı köşelere geldiğini gör. **Ters ya da çapraz takılırsa modül ve ESP32 yanar; lehimlemeden önce iki kez bak.**
3. Kesilmiş dört direnç bacağını karttaki dört deliğe dik olarak lehimle. Modülü bu tellere geçir, kartın 1–2 mm
   üstünde kalsın, modülün üstünden dört teli lehimle ve fazlasını kes. Delikler tam hizalanmazsa telleri hafifçe eğ;
   modüller üretimden üretime birkaç onda bir milimetre değişir (kartta bunun için pay bırakıldı).
4. Kontrol (enerji yokken, süreklilik kademesi): modülün IN+ köşesi ↔ D10'un üst ucu ötmeli; OUT+ köşesi ↔ ESP_R
   soketindeki 5Vin deliği ötmeli; IN+ ↔ OUT+ **ötmemeli**.

Elindeki LM2596 modülü bu kartta kullanılmıyor; yedek olarak sakla.

## ECU'nun USB kablosu (USB1)

ECU'nun USB kablosu (FT232R çeviricili) ESP32'ye değil, karttaki `ECU USB` yazan sokete takılır. Soketin 5 V'u
doğrudan kartın 5 V hattından gelir. Soketin veri uçları ESP32'nin 19 ve 20 numaralı pinlerine, yani ESP32'nin
kendi "USB" (OTG) Type-C girişiyle **aynı iki tele** bağlıdır.

- **Kural:** ECU kablosu takılıyken ESP32'nin OTG Type-C'sine bir şey takma (ikisi aynı hattı kullanır).
  Yazılımı ESP32'nin öbür ("COM") Type-C'sinden yüklüyorsan sorun yok.
- Kılıfta ESP32'nin Type-C girişleri için üst kenarda açıklık bırak; yazılım yüklemek için gerekir.

## Genişleme başlığı (EXT) ve buzzer

`EXT`, ESP_L soketinin solunda dik duran 8'li pindir. Yanındaki yazılar, yukarıdan aşağı:

| EXT pini | Yazı | Bağlı olduğu yer |
|---|---|---|
| 1 | 5V | 5 V hattı |
| 2 | GND | Şase |
| 3 | 2 | ESP32 GPIO2 (analog ölçebilir) |
| 4 | 1 | ESP32 GPIO1 (analog ölçebilir) |
| 5 | 38 | ESP32 GPIO38 |
| 6 | 39 | ESP32 GPIO39 |
| 7 | 40 | ESP32 GPIO40 (serbest; buzzer devresi takılmıyor) |
| 8 | 3V3 | 3,3 V hattı |

- Bu pinlere en çok **3,3 V** verilir. 5V pini yalnızca besleme çıkışıdır; bir GPIO pinine değdirme.
- **Buzzer: takılmıyor** (9 Aralık 2026). Sesli uyarıyı DWIN ekranın kendi buzzer'ı veriyor; BZ1, Q1, R17, R18
  ve D12 boş kalır, 40 numaralı pin serbesttir. (Takılırsa GPIO40 yüksek olunca öter; yazılımda kodu yok.)
- GPIO16 (sağ sıradaki tek boş pin) başlığa çıkarılmadı; karşı sıraya geçirmek için kartı zorlamak gerekiyordu.

### Uyarı LED'i (kart dışı, isteğe bağlı)

Kart baskıya gittikten sonra (18 Kasım 2026) eklendi; kartta değişiklik gerektirmez. LED kılıfın duvarına takılır,
iki telle `EXT` başlığının yan yana duran iki pinine bağlanır:

| Nereden | Nereye |
|---|---|
| EXT pin 3 (yanında **2** yazan, GPIO2) | 150 Ω direnç, onun öbür ucu LED'in **uzun** bacağına (+) |
| EXT pin 2 (yanında **GND** yazan) | LED'in **kısa** bacağına (−) |

- **Tel:** artan dişi-dişi jumper kablodan iki tel yeter. Dişi uçlar başlığa takılır; öbür uçları kesip birini dirence,
  birini LED'in kısa bacağına lehimle. Lehim yerlerini elektrik bandı ya da ısıyla daralan makaronla sar, iki bacak
  birbirine değmesin.
- **Direnç:** 150 Ω (eldeki paketten). LED'den yaklaşık 9 mA geçer. Parlaklığı yazılım ekran ışığıyla birlikte kısar;
  yine de fazla parlak gelirse 1 kΩ tak (yaklaşık 1 mA). Dirençsiz bağlama; LED ve ESP32 pini zarar görebilir.
- **Yön:** LED ters bağlanırsa yanmaz ama bozulmaz; iki teli başlıkta yer değiştir.
- **Renk:** kırmızı, sarı ya da yeşil olsun. Mavi ve beyaz LED 3,3 V ile zayıf yanar.
- **Yazılım: hazır** (DWIN yazılımı 1.2.0, 9 Aralık 2026). Kırmızı alarm susturulana kadar ekrandaki kırmızı kutuyla
  birlikte yanıp söner; susturulunca alarm bitene kadar sabit yanar; sarı alarmda yanmaz. Parlaklığı ekran ışığını izler
  (gece kısık). **Lamba testi:** kontak açılınca açılış ekranı boyunca yanar; yanmıyorsa LED'in yönüne ve tellerine bak.
- 38 ve 39 numaralı pinler start-stop kartının bağlantısı için düşünüldü; LED bu yüzden 2 numaralı pinde.

## Montaj

Dört köşede M3 delik var (3,2 mm). Delik merkezleri arası **87,6 mm (yatay) × 92,2 mm (dikey)**; her delik iki
kart kenarından 3,5 mm içeridedir. Kılıfı bu ölçüye göre çiz.
Deliklerin çevresindeki metal halkalar hiçbir hatta bağlı değil; vida aracın gövdesine değebilir.
Kartın altı çıplak lehim uçlarıyla dolu olduğu için metale doğrudan yaslama, ara parça (standoff) kullan.
Kılıf için: USB-A soketinin ağzı üst kenarı 1 mm aşar (soket 14,7 mm geniş; ekseni sol kenardan 37,5 mm içeride;
yüksekliğini soket elindeyken ölç). ESP32'nin anten ucu son pinden sonra yaklaşık 7 mm taşar; kartta o bölge ("ANTEN" yazısı) boştur.
