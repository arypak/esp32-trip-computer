#!/bin/bash
# Kullanım: hazirla.sh <çıktı-klasörü> <dosya>...
#  HEIC/HEIF/JPG/PNG → 1600 px JPEG
#  MOV/MP4/M4V       → saniyede 4 kare + tüm videoyu kapsayan 4×3 özet ızgarası
set -u
if [ $# -lt 2 ]; then
  echo "Kullanım: $0 <çıktı-klasörü> <dosya>..." >&2
  exit 1
fi
OUT="$1"; shift
FFMPEG=/opt/homebrew/bin/ffmpeg
FFPROBE=/opt/homebrew/bin/ffprobe
mkdir -p "$OUT"

for f in "$@"; do
  if [ ! -f "$f" ]; then echo "bulunamadı: $f" >&2; continue; fi
  base=$(basename "$f"); name="${base%.*}"
  ext=$(printf '%s' "${base##*.}" | tr '[:upper:]' '[:lower:]')   # bash 3.2: ${x,,} yok
  case "$ext" in
    heic|heif|jpg|jpeg|png)
      sips -s format jpeg -Z 1600 "$f" --out "$OUT/$name.jpg" > /dev/null
      echo "foto:  $OUT/$name.jpg"
      ;;
    mov|mp4|m4v)
      dur=$("$FFPROBE" -v error -show_entries format=duration -of csv=p=0 "$f")
      mkdir -p "$OUT/$name"
      "$FFMPEG" -v error -y -i "$f" -vf "fps=4,scale=1200:-1" -q:v 3 "$OUT/$name/kare_%03d.jpg"
      # 12 kareyi süreye yay (+0.5 yuvarlama payı: tile en az 12 kare görsün)
      rate=$(awk -v d="$dur" 'BEGIN { if (d <= 0) d = 1; printf "%.4f", 12.5 / d }')
      "$FFMPEG" -v error -y -i "$f" -vf "fps=$rate,scale=480:-1,tile=4x3" -frames:v 1 -q:v 3 "$OUT/${name}_ozet.jpg"
      n=$(ls "$OUT/$name" | wc -l | tr -d ' ')
      echo "video: $base (${dur%.*} sn) → $n kare: $OUT/$name/"
      echo "özet:  $OUT/${name}_ozet.jpg"
      ;;
    *)
      echo "desteklenmeyen tür: $f" >&2
      ;;
  esac
done
