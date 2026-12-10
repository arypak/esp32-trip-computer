#!/bin/bash
# Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

# SparkPerf masaustu testi: derle ve calistir. Hata varsa cikis kodu != 0.
# Kullanim: firmware/libraries/SparkEcu/test/perf_test.sh (her klasorden calisir)

set -euo pipefail

cd "$(dirname "$0")"

CIKTI="${TMPDIR:-/tmp}/sparkperf_test"

/usr/bin/clang++ -std=c++17 -O2 -Wall -Wextra -I../src perf_test.cpp ../src/SparkPerf.cpp -o "$CIKTI"

"$CIKTI"
