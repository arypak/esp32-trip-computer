# Kutu ve ekran çerçevesi

**Taslak:** henüz basılıp denenmedi.

| Kart kutusu | Ekran çerçevesi |
|---|---|
| ![Kutu](kutu-1-kapali-on.png) | ![Çerçeve](cerceve-1-on.png) |

| Dosya | İçerik |
|---|---|
| `kart-kutusu_tepsi.stl`, `kart-kutusu_kapak.stl` | Kartın kutusu: tepsi ve kapak (kapak baskı yönünde, ters duruyor). Dış ölçü 100,8 × 105,4 × 39,4 mm. Dört M3 × 12 vida alttan girer; tepsiyi, kartı ve kapağı birlikte sıkar |
| `ekran-cercevesi_taslak.stl` | DWIN ekranı torpidodaki göze oturtan çerçeve. Ekran arkadan dört M3 × 6 vidayla tutturulur |
| `ekran-cercevesi_deneme-halkasi.stl` | Çerçevenin dış hattını hızlıca denemek için ince halka |
| `kart.json` | Kartın parça konumları (mm); kutu buna göre çizildi |
| `kutu-*.png`, `cerceve-*.png` | Görüntüler |
| `ekran-boslugu-olcu-yerleri.jpg` | Torpidodaki ekran gözünde ölçülen yerler |

Notlar:

- Araç içi çok ısınır: PETG ya da ASA ile bas.
- Kartın üstündeki yükseklik (28 mm) tahmin. Kart dizilince ölçülüp gerekirse kutu yeniden çizilecek.
- Kapaktaki buzzer delikleri artık gereksiz: kartın buzzer'ı takılmıyor.
- Modeller Python ile koddan üretiliyor; betikler kartın çalışma klasöründe, bu depoda değil.
