#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
GFX=".pio/libdeps/tdongle_s3/Adafruit GFX Library"
OUT=".pio/tdongle-tests"
mkdir -p "$OUT"
"${CXX:-c++}" -std=c++17 -O1 -DARDUINO=100 -Itools/sim/shim -I"$GFX" -Isrc \
  tools/test_tdongle.cpp "$GFX/Adafruit_GFX.cpp" -o "$OUT/test"
(cd "$OUT" && ./test)
python3 tools/sim/raw2png.py "$OUT"
