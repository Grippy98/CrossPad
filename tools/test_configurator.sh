#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d "${TMPDIR:-/tmp}/crosspad-configurator.XXXXXX")
trap 'rm "$out/test" 2>/dev/null || true; rmdir "$out"' EXIT
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -DTDONGLE_S3=1 "$@" \
  -Itools/sim/shim -Isrc tools/test_configurator.cpp -o "$out/test"
"$out/test"
