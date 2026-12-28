#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d "${TMPDIR:-/tmp}/usb-rumble.XXXXXX")
trap 'rm "$out/test" 2>/dev/null || true; rmdir "$out"' EXIT
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -Isrc tools/test_usb_rumble.cpp -o "$out/test"
"$out/test"
