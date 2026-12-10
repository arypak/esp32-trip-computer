#!/bin/sh
# Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

# <uretim klasoru, varsayilan build>/DWIN_SET icindeki dosyalari SD karttaki DWIN_SET'e yazar, dogrular ve macOS'un
# urettigi ._* dosyalarini siler (kullanici kalici izin verdi; baska bir sey silinmez).
set -e
cd "$(dirname "$0")"
K="${1:-/Volumes/NO NAME}/DWIN_SET"
S="${2:-../build}/DWIN_SET"
[ -d "$K" ] || { echo "SD kart yok: $K"; exit 1; }
for f in "$S"/*; do
  n=$(basename "$f")
  COPYFILE_DISABLE=1 /bin/cp -X "$f" "$K/$n"
  cmp "$f" "$K/$n"
done
for f in "$K"/._*; do [ -e "$f" ] && rm "$f" && echo "silindi: $f"; done
# Ekranda artik bu dosyalar var: WiFi yazimi (wifi_yaz.py) sadece bunlardan farkli bloklari yollasin
mkdir -p ../.yuklenen
for f in "$S"/*; do COPYFILE_DISABLE=1 /bin/cp -X "$f" "../.yuklenen/$(basename "$f")"; done
sync
ls -la "$K"
