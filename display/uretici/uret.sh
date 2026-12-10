#!/bin/sh
# ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

# DWIN arayuzunu bastan uretir: resimler -> DWIN_SET + ESP32 basligi
set -e
cd "$(dirname "$0")"
B="${1:-../build}"
rm -rf "$B/16" "$B/23" "$B/32" "$B/33" "$B/36" "$B/40" "$B/rozet" "$B/DWIN_SET"
mkdir -p "$B"
# acilis animasyonu: sahne yarilari (23, 36), SIERRA yazisi (rozet), zaman cizelgesi (acilis.json)
/usr/bin/swiftc -O acilis.swift -o "$B/acilis"
"$B/acilis" "$B"
/usr/bin/swiftc -O arayuz.swift -o "$B/arayuz"
"$B/arayuz" "$B"
/usr/bin/python3 paketle.py "$B" "$B/DWIN_SET" ../../firmware/trip_computer/dwin_arayuz.h
