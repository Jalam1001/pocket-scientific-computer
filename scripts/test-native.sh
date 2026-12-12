#!/usr/bin/env bash
# Build and run the native C correctness tests (writes build/dump-native.tsv).
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
node tests/gen_c_cases.mjs build/test_cases.h
${CC:-cc} -std=c11 -O2 -Wall -Wextra -Werror -pedantic -Iengine/include -Ibuild \
  engine/src/*.c tests/test_native.c -lm -o build/test_native
./build/test_native build/dump-native.tsv
${CC:-cc} -std=c11 -O2 -Wall -Wextra -Werror -pedantic -Iengine/include engine/src/*.c tests/test_graph.c -lm -o build/test_graph
./build/test_graph
