---
name: yukle
description: Eski TFT sürümünü (car_gauge_demo) derleyip USB'ye bağlı ESP32'ye yükler, ardından seri çıktıyı okuyup özetler. Sadece kullanıcı /yukle ile çalıştırır.
disable-model-invocation: true
argument-hint: "[port] [saniye]"
---

# Karta yükle

Şunu çalıştır (argüman yoksa port otomatik bulunur, seri çıktı 15 sn okunur):

```bash
"$CLAUDE_PROJECT_DIR"/.claude/skills/yukle/yukle.sh $ARGUMENTS
```

## Sonuca göre

- **Port bulunamadı:** Script bağlı portları listeler. Kullanıcıya kablonun takılı ve veri kablosu
  (sadece şarj kablosu değil) olduğunu sor. Tahminle port deneme.
- **`User_Setup.h` uyuşmazlığı:** Script durur. Kütüphane dosyasının üzerine yazmadan önce kullanıcıya sor.
- **`Failed to connect` / `Wrong boot mode`:** Kullanıcıya yükleme başlarken karttaki BOOT tuşunu
  basılı tutmasını söyle, sonra tekrar dene.
- **Başarılı:** Seri çıktıyı özetle:
  - `[boot] reset=` — `BROWNOUT` ise besleme düşüyor (araçta marş anı, zayıf kablo ya da adaptör).
  - `[heap] maxAlloc=` — motor sayfasının arc sprite'ı ~54 KB ister; altındaysa pırıltılı yedek çizime düşer.
  - `[sprite] ... FAIL` — hangi sprite'ın RAM'e sığmadığı.
  - `[sensor]` — gerçek modda ham ADC değerleri ve durum değişimleri. Sık durum değişimi =
    gevşek bağlantı ya da eşik sınırında gürültü.
- Seri çıktıda hiç satır yoksa kullanıcıdan ekranın yeni firmware ile açıldığını kontrol etmesini iste.
