#!/usr/bin/env bash
# Assemble the deployable web app (website + PWA + Capacitor webDir) in dist/.
# Requires web/engine/psc_engine.{mjs,wasm} (run scripts/build-wasm.sh first).
set -euo pipefail
cd "$(dirname "$0")/.."
test -f web/engine/psc_engine.wasm || { echo "missing web/engine/psc_engine.wasm - run scripts/build-wasm.sh"; exit 1; }
rm -rf dist && mkdir -p dist
cp -r web/. dist/
node scripts/finalize-sw.mjs dist
node --check dist/sw.js && node --check dist/app.js
du -ab dist | sort -k2
