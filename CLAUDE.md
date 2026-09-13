# Sierra Trip Computer

ESP32-WROOM + ILI9341 320×240 TFT (rot=3, yatay) + XPT2046 dokunmatik ile araç yol bilgisayarı.
Asıl sketch: `car_gauge_demo/car_gauge_demo.ino` (`sketch_mar13a` eski bir deneme).
Kullanıcıyla Türkçe konuş.

## Derleme ve yükleme

- Proje kökünden: `/opt/homebrew/bin/arduino-cli compile --fqbn esp32:esp32:esp32 --libraries "$HOME/Documents/Arduino/libraries" car_gauge_demo` — önbellek doluyken ~18 sn.
- Stop hook (`.claude/hooks/derle.sh`) tur sonunda, `car_gauge_demo` değiştiyse derler; başarılıysa sadece o klasörü commit'ler. Hook hata döndürürse düzelt.
- Karta yükleme sadece kullanıcı `/yukle` derse. Kendiliğinden yükleme yapma.
- Hook ve script'lerde araçları tam yoluyla çağır (`/opt/homebrew/bin/...`); PATH'te olmayabilirler.

## Bu projede yaşanmış tuzaklar

- Klasör adı `Tools-Demos`; `Tools:Demos` terminalde yok. Proje yolunda boşluk var, tırnakla.
- TFT_eSPI pinleri kütüphanedeki `User_Setup.h`'dan okur. Asıl kopya `car_gauge_demo/User_Setup.h`. Kütüphane güncellemesi onu ezer: kod derlenir ama ekran kararır. Hook bunu kontrol ediyor.
- `LOAD_GFXFF` FreeFont'ları zaten dahil ediyor; ayrıca `#include <Fonts/GFXFF/...>` yazılırsa çift tanım hatası çıkar.
- `drawSmoothArc` açıları (TFT_eSPI.cpp: `sx=-sin(a)`, `sy=+cos(a)`): 0°=alt, 90°=sol, 180°=üst, 270°=sağ, artan açı saat yönü. Göstergeler 60°→300°.
- `TFT_eSprite` üzerine `drawSmoothArc` çizmek güvenli: kullandığı `drawPixel`/`setWindow`/`pushColor` virtual ve sprite'ta override edilmiş.
- Arc'ı ekrana doğrudan track + dolgu olarak çizmek pırıltı yapar → `arcSpr`'ye çizip `pushSprite(x, y, C_BG)`. Sprite'ı her frame yaratıp silme (heap parçalanır).
- Sadece değişen dilimi çizen delta arc, AA kenarlarını biriktirip halkayı şişiriyordu; her güncellemede tam çiz.
- Yeni çizim eskisinden dar bir alanı temizlerse kalıntı kalır ("NSOR YOK"). Sensör durumu değişince sayfa baştan çiziliyor.

## Donanım ve araç durumu

- RPM girişi (GPIO26) bobine doğrudan bağlanırsa ESP32 yanar; bobin eksisinde yüzlerce volt oluşur. Optokuplörlü koşullandırma şart.
- GPIO34/35/36'da dahili pull direnci yok; sensör takılı değilken rastgele okur.
- Sensör kodu gerçek araçta hiç denenmedi. Bilinen eksikler: açılışta demo modu; RPM kesmesinde debounce yok; sensör durumu değişiminde histerezis yok (gevşek konnektör sayfayı yanıp söndürür); akü ölçümü ham `analogRead` (→ `analogReadMilliVolts`); yağ basıncı 0 bar'da "SENSOR YOK"; yakıt tüketimi formülü ölçüm değil; trip kaydedilmiyor; parlaklık kontrolü yok.
- Seri log (115200): `[boot]` reset sebebi, `[heap]`, `[sprite]` tahsis, `[page]`, `[sensor]` durum değişimi ve gerçek modda 2 sn'de bir ham ADC.

## Ekran fotoğrafı ve videosu

Kullanıcı ekranın HEIC/MOV dosyasını paylaşınca `ekran-analiz` skill'ini kullan. Telefon genelde dikey çeker, ekran yatay çalışır.
