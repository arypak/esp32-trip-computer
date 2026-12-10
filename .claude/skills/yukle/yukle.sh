#!/bin/bash
# Kullanım: yukle.sh [port] [saniye]
#  Derler, bağlı ESP32'ye yükler, seri çıktıyı belirtilen süre (varsayılan 15 sn) okur.
set -u
CLI=/opt/homebrew/bin/arduino-cli
TIMEOUT=/opt/homebrew/bin/timeout
PROJ="${CLAUDE_PROJECT_DIR:-$(cd "$(dirname "$0")/../../.." && pwd)}"
SKETCH="$PROJ/firmware/legacy/car_gauge_demo"
LIBS="$HOME/Documents/Arduino/libraries"
PORT="${1:-}"
SURE="${2:-15}"

if [ -z "$PORT" ]; then
  PORT=$("$CLI" board list 2>/dev/null \
         | awk '$1 ~ /usbserial|usbmodem|SLAB_USBtoUART|wchusbserial/ { print $1; exit }')
fi
if [ -z "$PORT" ]; then
  echo "ESP32 portu bulunamadı. Bağlı seri portlar:" >&2
  "$CLI" board list >&2
  exit 1
fi

# Kütüphanedeki User_Setup.h ezilmişse yükleme siyah ekran verir → önce kontrol
if ! cmp -s "$SKETCH/User_Setup.h" "$LIBS/TFT_eSPI/User_Setup.h"; then
  echo "DURDURULDU: TFT_eSPI/User_Setup.h projedekiyle aynı değil (pinler yanlış olurdu)." >&2
  exit 1
fi

echo "Port: $PORT"
"$CLI" compile --fqbn esp32:esp32:esp32 --libraries "$LIBS" --upload --port "$PORT" "$SKETCH" || exit 1

echo "=== Seri çıktı ($SURE sn, 115200) ==="
"$TIMEOUT" "$SURE" "$CLI" monitor --port "$PORT" --config baudrate=115200 --quiet 2>&1
exit 0
