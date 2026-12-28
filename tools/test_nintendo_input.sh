#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d "${TMPDIR:-/tmp}/nintendo-input.XXXXXX")
trap 'rm "$out/test" 2>/dev/null || true; rmdir "$out"' EXIT
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -Itools/sim/shim -Isrc \
  tools/test_nintendo_input.cpp -o "$out/test"
"$out/test"
