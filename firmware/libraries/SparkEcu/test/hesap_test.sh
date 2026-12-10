#!/bin/sh
# Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

# SparkHesap birim testleri: bilgisayarda derler ve calistirir.
# Herhangi bir klasorden: firmware/libraries/SparkEcu/test/hesap_test.sh
# Derleme ya da test hatasinda cikis kodu != 0. Ikili dosya $TMPDIR'e yazilir.
set -e
cd "$(dirname "$0")"
OUT="${TMPDIR:-/tmp}/sparkecu_hesap_test"
/usr/bin/clang++ -std=c++17 -O2 -Wall -Wextra -I../src hesap_test.cpp ../src/SparkHesap.cpp -o "$OUT"
"$OUT"
