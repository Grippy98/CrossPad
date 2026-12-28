#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d "${TMPDIR:-/tmp}/nintendo-protocol.XXXXXX")
trap 'rm -f "$out/test"; rmdir "$out"' EXIT
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -Itools/sim/shim -Isrc \
  "$@" tools/test_nintendo_protocol.cpp -o "$out/test"
"$out/test"
