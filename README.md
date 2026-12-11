# Pocket Scientific Computer

An exploratory engineering project: how far can an inexpensive Android phone or tablet
(8 GB RAM, midrange CPU) be turned into a general-purpose scientific and engineering
computer — eventually with small local AI models? Development is incremental; every
release is functional, independently testable and publicly accessible.

**Current release: v0.1.0 — barebone calculator.**

| Delivery format | Where |
|---|---|
| Website (GitHub Pages) | https://jalam1001.github.io/pocket-scientific-computer/ |
| Installable offline PWA | same URL → *Install app* (see below) |
| WASM computational module | [Releases](https://github.com/Jalam1001/pocket-scientific-computer/releases/latest): `psc_engine.wasm`, `psc_engine.mjs`, `psc-engine-wasm-v0.1.0.zip` |
| Android APK (no internet, no Termux, no server) | [Releases](https://github.com/Jalam1001/pocket-scientific-computer/releases/latest): `PocketScientificComputer-v0.1.0.apk` |

## v0.1 features

- Addition, subtraction, multiplication, division
- Decimal numbers and negative numbers (unary minus, e.g. `3×−2`, `−(4+1)`)
- Parentheses with correct operator precedence (× ÷ before + −, left to right)
- Clear (C), backspace (⌫), calculation history (saved on the device; tap an
  expression to edit it again, tap a result to insert it)
- Clear messages for invalid expressions, mismatched parentheses, division by zero
  and overflow
- Live preview of the result while typing; hardware-keyboard support
- Responsive, touch-friendly layout for phones and tablets, portrait and landscape
  (history becomes a side panel on tablets / landscape)

No scientific functions or AI at this stage.

## Architecture

    engine/            C99 computational engine (shared by every platform)
      include/psc_engine.h
      src/psc_engine.c   recursive-descent parser + evaluator, number formatting
    web/               HTML/CSS/JS user interface + PWA (manifest, service worker, icons)
      app.js             UI only - every calculation is a call into WebAssembly
    scripts/           build scripts (WASM, web bundle, icons, service-worker manifest)
    tests/             shared test cases (cases.json), native C runner, WASM runner,
                       headless-browser end-to-end test
    android/           Capacitor 7 Android project (wraps the same web bundle)
    .github/workflows/ci.yml   build + test + Pages deploy + APK + release

    C engine ──emcc──> psc_engine.wasm + psc_engine.mjs ─┐
    web/ UI ───────────────────────────────────────────┴─> dist/ ──> GitHub Pages (website + PWA)
                                                              └──> Capacitor ──> Android APK

One engine and one UI are reused everywhere: the website, the installed PWA and the
APK all run the identical `dist/` bundle; the APK packages it inside the app
(`assets/public`) and serves it from the device, so it never needs a network.

The engine API (`psc_eval`, `psc_format`, `psc_eval_to_string`, `psc_last_error`)
is documented in `engine/include/psc_engine.h` and [docs/WASM-MODULE.md](docs/WASM-MODULE.md).
Numbers are IEEE-754 doubles, displayed with up to 15 significant digits
(so `0.1+0.2` shows `0.3`).

## Building locally

Prerequisites: a C compiler, Node.js ≥ 20, [Emscripten](https://emscripten.org/docs/getting_started/downloads.html)
(CI uses 7.0.5), and for the APK: JDK 21 + Android SDK (platform 35).

    # 1. native engine tests
    bash scripts/test-native.sh

    # 2. WebAssembly engine (+ tests against the .wasm)
    source /path/to/emsdk/emsdk_env.sh
    bash scripts/build-wasm.sh          # -> web/engine/psc_engine.{mjs,wasm}
    node tests/test_wasm.mjs

    # 3. website / PWA bundle
    npm ci
    bash scripts/build-web.sh           # -> dist/
    (cd dist && python3 -m http.server 8000)   # open http://localhost:8000

    # 4. browser end-to-end test (optional)
    pip install playwright && python3 -m playwright install chromium
    python3 tests/e2e_browser.py http://localhost:8000/

    # 5. Android APK
    npx cap sync android
    cd android && ./gradlew assembleRelease   # app/build/outputs/apk/release/app-release.apk

Without signing variables the release APK is signed with the local debug key.
CI signs it with the project release key supplied through the repository secrets
`PSC_KEYSTORE_BASE64`, `PSC_KEYSTORE_PASSWORD`, `PSC_KEY_ALIAS`, `PSC_KEY_PASSWORD`
(the keystore itself is never committed). Locally you can export
`PSC_KEYSTORE_FILE` and the same passwords to sign with your own key.

## Continuous integration

Every push runs [.github/workflows/ci.yml](.github/workflows/ci.yml):
native C tests → Emscripten build → the same tests against the .wasm → web bundle →
headless-Chromium test that taps the keypad → deploy to GitHub Pages (main) →
Capacitor APK build, signature and content verification. Pushing a tag `v*`
also publishes a GitHub Release with the WASM module and the APK. Artifact sizes are
written to each run's summary.

## Install the PWA (Android, Chrome)

1. Open https://jalam1001.github.io/pocket-scientific-computer/ in Chrome and wait
   for the status line to read *Engine: C → WebAssembly v0.1.0*.
2. Tap **Install** in the app's top bar, or Chrome's ⋮ menu → **Add to home screen** /
   **Install app** → **Install**.
3. Launch it from the home screen. Everything (including the .wasm engine) is cached
   on first visit, so it works in airplane mode.

(Desktop Chrome/Edge: install icon in the address bar. iPhone Safari: Share → Add to Home Screen.)

## Install the APK (sideload)

1. On the phone/tablet, open the
   [latest release](https://github.com/Jalam1001/pocket-scientific-computer/releases/latest)
   and tap `PocketScientificComputer-v0.1.0.apk` to download it.
2. Open the downloaded file. If Android asks, allow *Install unknown apps* for your
   browser or Files app, then tap **Install**.
3. Open **Pocket Scientific Computer**. It never contacts a server (the web assets are bundled in the APK);
   you can test it in airplane mode.

Or from a computer: `adb install PocketScientificComputer-v0.1.0.apk`.

## Roadmap

v0.1 calculator (this release). Next versions — scientific functions, engineering
tools, and later small local AI models — are planned one stage at a time after the
previous stage has been tested on a real device.

## License

MIT
