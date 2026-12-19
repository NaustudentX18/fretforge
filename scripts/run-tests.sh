#!/usr/bin/env bash
# Build and run the host-side pure-logic tests (protocol, UF2, pin detection).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build-tests"
mkdir -p "$OUT"
g++ -std=c++17 -O2 -Wall -Wextra \
    -I"$ROOT/src/core" -I"$ROOT/src/platform" \
    "$ROOT/tests/test_protocol.cpp" "$ROOT/src/core/protocol.cpp" "$ROOT/src/core/sha256.cpp" \
    -o "$OUT/test_protocol"
g++ -std=c++17 -O2 -Wall -Wextra \
    -I"$ROOT/src/core" -I"$ROOT/src/platform" \
    "$ROOT/tests/test_keymap.cpp" "$ROOT/src/platform/keymap.cpp" \
    -o "$OUT/test_keymap"
g++ -std=c++17 -O2 -Wall -Wextra \
    -I"$ROOT/src/core" -I"$ROOT/src/platform" \
    "$ROOT/tests/test_presets.cpp" "$ROOT/src/core/presets.cpp" "$ROOT/src/core/protocol.cpp" \
    "$ROOT/src/core/sha256.cpp" -o "$OUT/test_presets"
cd "$ROOT"
"$OUT/test_protocol"
"$OUT/test_keymap"
"$OUT/test_presets"
