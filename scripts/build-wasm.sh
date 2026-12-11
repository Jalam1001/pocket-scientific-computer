#!/usr/bin/env bash
# Compile the C engine to WebAssembly with Emscripten.
# Output: web/engine/psc_engine.mjs (ES module glue) + web/engine/psc_engine.wasm
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p web/engine
emcc engine/src/psc_engine.c -Iengine/include \
  -O3 -flto \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createPscEngine \
  -sENVIRONMENT=web,worker,node \
  -sFILESYSTEM=0 -sINITIAL_MEMORY=1MB -sSTACK_SIZE=256KB -sALLOW_MEMORY_GROWTH=0 \
  -sEXPORTED_FUNCTIONS=_psc_eval_to_string,_psc_last_error,_psc_last_error_pos,_psc_version,_malloc,_free \
  -sEXPORTED_RUNTIME_METHODS=cwrap,ccall,UTF8ToString \
  -o web/engine/psc_engine.mjs
ls -l web/engine
