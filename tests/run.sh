#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tools/embed_web.py
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CXX="${CXX:-c++}"
python3 tests/check_static.py
python3 tests/check_storage.py
for src in tests/test_engine.cpp tests/test_neuron.cpp; do
 "$CXX" -std=c++17 -O2 -Wall -Wextra "$src" -o "$T/engine"
 "$T/engine"
 "$CXX" -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie "$src" -o "$T/san"
 ASAN_OPTIONS=detect_leaks=${LEAK_CHECK:-1} "$T/san"
done
if [ -n "${CHROMIUM:-}" ]; then python3 tests/gui.py; fi
echo 'PASS SYNAPSE 2.0 RC1'
