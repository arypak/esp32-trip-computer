---
name: ekran-analiz
description: ESP32 Trip Computer'ın eski TFT ekranının fotoğraflarını (.HEIC/.JPG/.PNG) veya videolarını (.MOV/.MP4) kare kare inceleyip render hatalarını bulur. Kullanıcı ekran fotoğrafı ya da videosu paylaştığında, "bug'ları görüyor musun", "ekrana bak", "videodan bak" dediğinde kullan.
---

# Ekran analizi

HEIC dosyaları Read ile doğrudan okunamaz (256 KB sınırı). Videolar kare kare incelenmezse
pırıltı ve kalıntı hataları kaçar — bu projede fotoğraflarda görülmeyen "NSOR YOK" kalıntıları
ancak videodan çıkarılan karelerde görüldü. Önce hazırla, sonra kontrol listesiyle bak.

## 1. Hazırla

```bash
"$CLAUDE_PROJECT_DIR"/.claude/skills/ekran-analiz/hazirla.sh <çıktı-klasörü> <dosya>...
```

- Çıktı klasörü olarak oturumun scratchpad dizinini kullan; proje klasörüne yazma.
- Fotoğraflar 1600 px JPEG olur. Videolardan saniyede 4 kare ve tüm videoyu kapsayan
  4×3 özet ızgarası (`<ad>_ozet.jpg`) çıkar. Script üretilen yolları yazar.

## 2. Bak

Önce özet ızgarayla genel resmi gör, sonra şüpheli anların karelerini tek tek aç.
Aynı sayfanın ardışık karelerini karşılaştır — tek fotoğraf pırıltıyı göstermez.

## 3. Kontrol listesi

1. **Yön:** Ekran rot=3 yatay (320×240) çalışır; telefon genelde dikey çeker. Önce kafanda çevir.
2. **Sayfa:** Üst bardaki başlıktan teyit et — MOTOR, TERMAL ya da YAKIT.
3. **Kalıntı:** Yarım yazı ya da rozet parçası ("NSOR YOK", "SE … OK"). Sebep genelde yeni
   çizimin temizlediği alanın eskisinden dar olması.
4. **Arc yönü:** Boşluk altta olmalı. Dolgu sol-alttan başlayıp üstten geçerek sağ-alta gider
   (`ARC_START_DEG=60`, 240° sweep).
5. **Arc şişmesi:** Halka tam daire gibi ya da olması gerekenden kalın görünüyorsa AA kenar birikimi.
6. **Çakışma:** Değer yazısı ile bar ya da etiket üst üste ("37R4", "5.8" solunda çizgi).
7. **Pırıltı:** Ardışık karelerde bir alanın boşalıp dolması (dolgusuz gri halka, kaybolan yazı).

## 4. Raporla

Her bulgu için: hangi kare ya da fotoğraf, ne görülüyor, `firmware/legacy/car_gauge_demo/car_gauge_demo.ino` içinde muhtemel
fonksiyon ve koordinat. Net görülmeyen bulguyu kesinmiş gibi yazma; hangi karede belirsiz olduğunu söyle.
