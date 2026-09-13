#!/bin/bash
# ════════════════════════════════════════════════════════════════
#  Stop hook · car_gauge_demo değiştiyse ESP32 için derler
#
#  exit 0 → sessiz (değişiklik yok ya da derleme başarılı)
#  exit 2 → hata stderr'den Claude'a döner, Claude düzeltmeye devam eder
#
#  Değişikliği tool türünden değil dosya hash'inden anlar: Edit, Write,
#  Bash (sed/python) ya da Arduino IDE ile değişse de yakalar.
#  Aynı hal ikinci kez denenmez → Claude düzeltmeden durursa döngü olmaz.
# ════════════════════════════════════════════════════════════════
set -u

PROJ="${CLAUDE_PROJECT_DIR:-$(cd "$(dirname "$0")/../.." && pwd)}"
SKETCH="$PROJ/car_gauge_demo"
LIBS="$HOME/Documents/Arduino/libraries"
LIB_SETUP="$LIBS/TFT_eSPI/User_Setup.h"
CLI=/opt/homebrew/bin/arduino-cli          # hook ortamında PATH'te olmayabilir
STATE="$PROJ/.claude/hooks/.state"
COMMITTED=""

cat > /dev/null                              # stdin JSON'u tüket, kullanılmıyor
mkdir -p "$STATE"

# 1) Değişiklik var mı? Kütüphanedeki User_Setup.h da hash'te:
#    TFT_eSPI güncellemesi onu ezerse kontrol yeniden çalışır.
HASH=$(cat "$SKETCH"/*.ino "$SKETCH"/*.h "$LIB_SETUP" 2>/dev/null | shasum | cut -d' ' -f1)
[ "$HASH" = "$(cat "$STATE/son_hash" 2>/dev/null)" ] && exit 0
echo "$HASH" > "$STATE/son_hash"            # sonuç ne olursa olsun bu hal denendi

# 2) Kütüphanedeki User_Setup.h projedekiyle aynı mı?
#    Değilse kod YİNE DERLENİR ama pinler yanlış olur → siyah ekran.
if ! cmp -s "$SKETCH/User_Setup.h" "$LIB_SETUP"; then
  {
    echo "User_Setup.h projedeki kopyayla aynı değil: $LIB_SETUP"
    echo "Muhtemel sebep: TFT_eSPI güncellendi ve dosyayı ezdi."
    echo "Derleme başarılı görünür ama pinler yanlış olur (siyah ekran)."
    echo "Düzeltme: cp \"$SKETCH/User_Setup.h\" \"$LIB_SETUP\""
    echo "Kütüphane dosyasının üzerine yazmadan önce kullanıcıya sor."
  } >&2
  exit 2
fi

# 3) Derle
if [ ! -x "$CLI" ]; then
  echo "arduino-cli bulunamadı: $CLI  (kurulum: brew install arduino-cli)" >&2
  exit 2
fi
OUT=$("$CLI" compile --fqbn esp32:esp32:esp32 --libraries "$LIBS" "$SKETCH" 2>&1)
RC=$?
if [ $RC -ne 0 ]; then
  ERR=$(echo "$OUT" | grep -E -A3 "error:|undefined reference|fatal error|Error during build" | head -40)
  [ -z "$ERR" ] && ERR=$(echo "$OUT" | tail -20)
  printf 'ESP32 derlemesi başarısız (arduino-cli çıkış kodu %s):\n%s\n' "$RC" "$ERR" >&2
  exit 2
fi

# 4) Başarılı derleme → git kaydı. Sadece car_gauge_demo: derlenen şey o.
if git -C "$PROJ" rev-parse --git-dir > /dev/null 2>&1; then
  git -C "$PROJ" add car_gauge_demo
  if ! git -C "$PROJ" diff --cached --quiet -- car_gauge_demo; then
    SIZE=$(echo "$OUT" | grep -E "Sketch uses|Global variables" | sed 's/ of .*//')
    MSG=(-m "auto: derleme OK")
    [ -n "$SIZE" ] && MSG+=(-m "$SIZE")
    MSG+=(-m "Co-Authored-By: Claude Opus 5 <noreply@anthropic.com>")
    git -C "$PROJ" commit -q "${MSG[@]}" -- car_gauge_demo && COMMITTED=1
  fi
fi

# Kullanıcıya görünür kısa not (Stop hook JSON systemMessage)
SHORT=$(git -C "$PROJ" rev-parse --short HEAD 2>/dev/null)
printf '{"systemMessage": "ESP32 derlemesi OK%s"}\n' "${COMMITTED:+ · commit $SHORT}"
exit 0
