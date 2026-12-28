#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cat > "$out/Arduino.h" <<'EOF'
#pragma once
#include <stdint.h>
#include <string.h>
uint32_t millis();
EOF

check_mixed_pads() {
  "${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror "$@" -I"$out" -Isrc \
    tools/test_mixed.cpp src/gip.cpp -o "$out/test"
  "$out/test"
}

check_mixed_pads -DTDONGLE_S3=1
check_mixed_pads
echo "Mixed pad tests passed for T-Dongle and default configurations"
