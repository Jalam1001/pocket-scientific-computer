#!/usr/bin/env bash
# Build and run the native C correctness tests.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
node tests/gen_c_cases.mjs build/test_cases.h
${CC:-cc} -std=c99 -O2 -Wall -Wextra -Werror -pedantic -Iengine/include -Ibuild \
  engine/src/psc_engine.c tests/test_native.c -lm -o build/test_native
./build/test_native
