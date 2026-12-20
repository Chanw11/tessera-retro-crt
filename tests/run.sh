#!/bin/sh
set -eu
cd "$(dirname "$0")/../components/retro_crt"
out="$(mktemp -d)"
trap 'rm -f "$out/player_test"; rmdir "$out"' EXIT
sources=""
for src in *.cpp; do
  if [ "$src" != retro_crt.cpp ]; then sources="$sources $src"; fi
done
${CXX:-c++} -std=c++17 -O2 -Wall -Wextra -Werror -I. ${CXXFLAGS:-} $sources ../../tests/player_test.cpp -o "$out/player_test"
"$out/player_test" "$@"
