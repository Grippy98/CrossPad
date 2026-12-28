#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d "${TMPDIR:-/tmp}/crosspad-remap.XXXXXX")
trap 'rm "$out/Preferences.h" "$out/test" 2>/dev/null || true; rmdir "$out"' EXIT
cat > "$out/Preferences.h" <<'EOF'
#pragma once
#include <stddef.h>
class Preferences {
  bool open = false, readOnly = false;
 public:
  bool begin(const char *, bool);
  size_t getBytes(const char *, void *, size_t);
  size_t putBytes(const char *, const void *, size_t);
  void end() { open = false; }
};
EOF
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -DTDONGLE_S3=1 "$@" \
  -I"$out" -Itools/sim/shim -Isrc tools/test_remap.cpp src/remap.cpp -o "$out/test"
"$out/test"
