#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d "${TMPDIR:-/tmp}/crosspad-switch.XXXXXX")
trap 'rm "$out/tusb.h" "$out/test" 2>/dev/null || true; rmdir "$out"' EXIT
cat > "$out/tusb.h" <<'EOF'
#pragma once
#include <stdint.h>
#define CFG_TUD_HID 1
#define CFG_TUD_HID_BUFSIZE 64
struct tusb_control_request_t;
enum hid_report_type_t { HID_REPORT_TYPE_INPUT = 1, HID_REPORT_TYPE_OUTPUT = 2 };
bool tud_hid_n_ready(uint8_t instance);
bool tud_hid_n_report(uint8_t instance, uint8_t id, const void *data, uint16_t size);
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(mux) ((void)(mux))
#define portEXIT_CRITICAL(mux) ((void)(mux))
EOF
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -DTDONGLE_S3=1 "$@" \
  -I"$out" -Itools/sim/shim -Isrc tools/test_switch_wired.cpp src/switch_wired.cpp -o "$out/test"
"$out/test"
