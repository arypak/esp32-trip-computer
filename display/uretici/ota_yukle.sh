#!/bin/sh
# Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

# ESP32 yazilimini WiFi ile yukler (USB kablosuz) ve yeni surumun actigini kontrol eder.
# Kullanim: ./ota_yukle.sh <derleme_klasoru> [adres] [--onay]        adres varsayilan: sierra.local
# ESP32 guncelleme modunda olmali (AYARLAR > BAGLANTI > KABLOSUZ GUNCELLEME). Derleme klasoru
# arduino-cli --build-path ile verilen yer (icinde sierra_dwin.ino.bin). Super Mini ve PCB
# ayri derlenir; yanlis kartin yazilimi yuklenirse PCB derlemesi Super Mini'yi USB host'a alir.
# Yeni surum ilk 60 sn "deneniyor"dur: o sure dolmadan yeniden baslarsa cihaz eski surume doner
# (firmware/sierra_dwin/koruma.ino). --onay verilirse betik bu 60 sn'yi de bekleyip sonucu soyler.
set -e
B="$1"
A="sierra.local"
ONAY=0
for x in "$2" "$3"; do
  case "$x" in --onay) ONAY=1 ;; "") ;; *) A="$x" ;; esac
done
[ -n "$B" ] || { echo "kullanim: $0 <derleme_klasoru> [adres] [--onay]"; exit 1; }
BIN=$(ls "$B"/*.ino.bin 2>/dev/null | head -1)
[ -f "$BIN" ] || { echo "yok: $B/*.ino.bin"; exit 1; }
ESPOTA=$(ls "$HOME"/Library/Arduino15/packages/esp32/hardware/esp32/*/tools/espota.py | tail -1)
echo "yukleniyor: $BIN -> $A"
/usr/bin/python3 "$ESPOTA" -i "$A" -p 3232 -f "$BIN" -r

# Yeniden baslamis cihazi bekle (calisma suresi kucuk olan cevap = yeni acilis)
deger() { echo "$D" | sed -n "s/^$1=//p"; }
D=""
i=0
while [ $i -lt 45 ]; do
  sleep 2; i=$((i + 1))
  D=$(curl -s -m 2 "http://$A/durum" || true)
  [ -n "$D" ] && [ "$(deger calisma_sn)" -lt 90 ] 2>/dev/null && break
  D=""
done
[ -n "$D" ] || { echo "cihaz 90 sn icinde cevap vermedi (guncelleme modu acik mi?)"; exit 1; }
S=$(deger surum)
echo "acildi: surum $S, deneniyor=$(deger deneniyor)"
[ -n "$(deger geri_alinan)" ] && echo "DIKKAT: daha once geri alinan surum: $(deger geri_alinan)"
[ "$ONAY" = 1 ] || exit 0

echo "60 sn onayi bekleniyor..."
while :; do
  sleep 5
  D=$(curl -s -m 3 "http://$A/durum" || true)
  [ -n "$D" ] || continue
  if [ "$(deger surum)" != "$S" ]; then echo "GERI ALINDI: cihaz $(deger surum) surumunde ($S acilista yeniden basladi)"; exit 2; fi
  if [ "$(deger deneniyor)" = 0 ]; then echo "onaylandi: $S kalici"; exit 0; fi
done
