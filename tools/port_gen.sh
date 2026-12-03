#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# TONITOR: the generated tables, fonts and voice dictionary the firmware's sources include, written into
# firmware/port/gen for the Android port (kept in the repository so that Android Studio builds without Python).
# Run again after changing tools/gen_tables.py, gen_font.py, gen_voice.py or voice_words.txt; tests/run_tests.sh
# fails while they differ.
set -e
cd "$(dirname "$0")/.."
PY=python3
[ -x .venv/bin/python ] && PY=.venv/bin/python
OUT=${1:-firmware/port/gen}
mkdir -p "$OUT"
$PY tools/gen_tables.py "$OUT/tonitor_tables.h" >/dev/null
$PY tools/gen_font.py "$OUT/tonitor_font.h" >/dev/null
$PY tools/gen_voice.py tools/voice_words.txt "$OUT/voice_dict.h" >/dev/null
echo "port_gen: $OUT"
