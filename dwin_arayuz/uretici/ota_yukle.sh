#!/bin/sh
# ESP32 yazilimini WiFi ile yukler (USB kablosuz).
# Kullanim: ./ota_yukle.sh <derleme_klasoru> [adres]        adres varsayilan: sierra.local
# ESP32 guncelleme modunda olmali (AYARLAR > BAGLANTI > KABLOSUZ GUNCELLEME). Derleme klasoru
# arduino-cli --build-path ile verilen yer (icinde ardunio_trip_computer_dwin.ino.bin). Super Mini ve PCB
# ayri derlenir; yanlis kartin yazilimi yuklenirse PCB derlemesi Super Mini'yi USB host'a alir.
set -e
B="$1"
A="${2:-sierra.local}"
[ -n "$B" ] || { echo "kullanim: $0 <derleme_klasoru> [adres]"; exit 1; }
BIN="$B/ardunio_trip_computer_dwin.ino.bin"
[ -f "$BIN" ] || { echo "yok: $BIN"; exit 1; }
ESPOTA=$(ls "$HOME"/Library/Arduino15/packages/esp32/hardware/esp32/*/tools/espota.py | tail -1)
echo "yukleniyor: $BIN -> $A"
/usr/bin/python3 "$ESPOTA" -i "$A" -p 3232 -f "$BIN" -r
