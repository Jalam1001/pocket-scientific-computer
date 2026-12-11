First release of **Pocket Scientific Computer**: a barebone calculator whose arithmetic runs in a C engine compiled to WebAssembly.

- Website / PWA: https://jalam1001.github.io/pocket-scientific-computer/
- **Android:** download `PocketScientificComputer-v0.1.0.apk` below on the device, open it, allow "install unknown apps" for your browser/files app when asked. Works fully offline.
- **WASM module:** `psc_engine.wasm` + `psc_engine.mjs` (or the zip, which adds the C header and usage notes).

Scope (v0.1): + − × ÷, decimals, negative numbers, parentheses with correct precedence, clear, backspace, history, clean errors for invalid input and division by zero. No scientific functions or AI yet.
