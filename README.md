# Pocket Scientific Computer

An exploratory engineering project: how far can an inexpensive Android phone or tablet
(8 GB RAM, midrange CPU) go as a general-purpose scientific and engineering computer,
eventually with small local AI models? Development is incremental, and every release is
functional, independently testable and publicly accessible.

**Current release: v0.2.0, a scientific calculator** ([CHANGELOG](CHANGELOG.md) · [engine reference](docs/ENGINE.md)).

| Delivery format | Where |
|---|---|
| Website (GitHub Pages) | https://jalam1001.github.io/pocket-scientific-computer/ |
| Installable offline PWA | same URL, then *Install app* (see below) |
| WASM computational module | [Releases](https://github.com/Jalam1001/pocket-scientific-computer/releases/latest): `psc_engine.wasm`, `psc_engine.mjs`, `psc-engine-wasm-v0.2.0.zip` |
| Android APK (no internet, no Termux, no server) | [Releases](https://github.com/Jalam1001/pocket-scientific-computer/releases/latest): `PocketScientificComputer-v0.2.0.apk` |

## Features (v0.2)

- Arithmetic with correct precedence, parentheses, decimals, negatives (v0.1)
- sin, cos, tan and inverses with a **DEG/RAD** toggle; hyperbolic functions and inverses
- ln, log, `log(x,b)`, log2, exp; xʸ, x², x³, x⁻¹, √, ∛, `root(x,n)`
- n!, nPr, nCr, |x|, mod, reciprocal
- Complex numbers: `i`, `3+4i`, polar `2∠30`, re/im/conj/arg; rectangular or polar display
- Statistics: mean, median, sample (var, stdev) and population (varp, stdevp) variance and SD, sum, min, max
- 18 physical and mathematical constants with units (exact SI values where defined)
- Unit conversion: length, area, volume, mass, time, temperature, velocity, acceleration, force,
  pressure, energy, power, frequency, angle
- NORM / SCI / ENG display, Ans memory, history (tap to edit or reuse, copy), copy buttons, specific error messages
- Hardware-calculator interface: LCD display, Basic and Scientific modes, SHIFT layer, editable
  expression with cursor (◀ ▶), keyboard input, phone and tablet layouts in portrait and landscape

### Using it
- **SHIFT** (amber) selects the amber function printed above a key (sin to sin⁻¹, ln to eˣ, and so on).
- **DRG** switches DEG/RAD; **FMT** cycles NORM/SCI/ENG; **BASIC/SCI** hides or shows the scientific keys.
- **CONST**, **UNITS** and **FUNC** open panels (FUNC has statistics, complex functions and display options).
- Multi-argument functions use commas: `nCr(5,2)`, `log(8,2)`, `mean(2,4,9)`.
- **PASTE** (v0.2.2) puts an expression from the clipboard into the expression field; long-press paste and Ctrl+V work too. Press **=** to evaluate. If clipboard access is blocked, or you long-press the display, a paste dialog opens: long-press in its box, choose Paste, then OK (v0.2.3).
- Implied multiplication and pasted formats are accepted by the engine: `2π`, `3(4+1)`, `2sin(30)`, `2**3`, `math.sqrt(16)`, `√3`, `1,234.5`, full-width digits, a trailing `=`. Implied multiplication has the same precedence as × and ÷, left to right (`1/2π` = (1/2)π), and binds looser than ^. See docs/ENGINE.md.

### GRAPH mode (v0.3)
- Tap **GRAPH**: plot y = f(x), parametric x(t), y(t) and polar r(theta) curves, several at once.
- Parameters (e.g. A, w, p in Asin(wx+p)) get sliders; pinch to zoom, drag to pan, TRACE to read coordinates, POINTS for roots, extrema and intersections, AUTO/RESET, full screen, PNG and CSV export.
- 8 built-in examples under EXAMPLES. Details: docs/GRAPH.md. Programmatic JSON API: docs/API.md.

## Architecture

    engine/include/psc_engine.h   public C API
    engine/src/                   parser.c functions.c constants.c units.c format.c api.c
    web/                          HTML/CSS/JS UI, psc-engine.js (WASM binding), PWA files, bundled fonts
    tests/                        cases.json (v0.1), cases_v02.json (+ generator), native/WASM/browser runners,
                                  cross-format comparison, benchmark
    android/                      Capacitor 7 project (wraps the same web bundle)
    .github/workflows/ci.yml      tests, WASM build, Pages deploy, APK build and verification, releases

    C engine --emcc--> psc_engine.wasm + .mjs --+
    web/ UI ------------------------------------+--> dist/ --> GitHub Pages (website + PWA)
                                                         +--> Capacitor --> Android APK

Every calculation, conversion and number format is done by the C engine. JavaScript only
handles input and display. New capabilities (graphing, numerical methods, physics, engineering,
local AI) plug in as new engine modules and registry entries; see [docs/ENGINE.md](docs/ENGINE.md).

## Building locally

Prerequisites: a C compiler, Node.js 20 or newer, [Emscripten](https://emscripten.org) (CI uses 7.0.5),
Python 3 (for regenerating test cases and the browser test), and JDK 21 + Android SDK 35 for the APK.

    bash scripts/test-native.sh                 # native engine tests (writes build/dump-native.tsv)
    source /path/to/emsdk/emsdk_env.sh
    bash scripts/build-wasm.sh                  # web/engine/psc_engine.{mjs,wasm}
    node tests/test_wasm.mjs                    # same 356 cases against the .wasm
    node tests/compare_dumps.mjs build/dump-native.tsv build/dump-wasm-node.json
    npm ci && bash scripts/build-web.sh         # dist/ (website + PWA)
    pip install playwright && python3 -m playwright install chromium
    python3 tests/e2e_browser.py dir:dist       # UI test in headless Chromium (or pass a URL)
    node tests/bench.mjs web/engine             # load time / evaluation speed
    npx cap sync android && (cd android && ./gradlew assembleRelease)

`python3 tests/make_cases_v02.py` regenerates `tests/cases_v02.json` from Python's math library.
CI signs the APK with the project key from the repository secrets
`PSC_KEYSTORE_BASE64`, `PSC_KEYSTORE_PASSWORD`, `PSC_KEY_ALIAS` and `PSC_KEY_PASSWORD`. The keystore is never
committed. Without them, the release build falls back to the debug key.

## Continuous integration
Every push runs native tests, the Emscripten build, the WASM tests, a native-vs-WASM equivalence check,
the web build, a headless-browser UI test (non-blocking), the GitHub Pages deploy (main), and the APK build,
which checks the signature and bundled files and re-runs the full test suite on the WASM extracted from the
APK. Pushing a tag `v*` publishes a GitHub Release.

## Install the PWA (Android, Chrome)
1. Open https://jalam1001.github.io/pocket-scientific-computer/ in Chrome and wait until the LCD shows "WASM engine v0.2.0".
2. Tap **INSTALL** in the top bar, or use Chrome's ⋮ menu, then **Add to home screen** / **Install app**.
3. Launch it from the home screen. Everything is cached, so it works in airplane mode. An installed
   v0.1 PWA picks up v0.2 automatically: open it once while online, then reopen it.

## Install the APK (sideload)
1. On the device, open the [latest release](https://github.com/Jalam1001/pocket-scientific-computer/releases/latest)
   and tap `PocketScientificComputer-v0.2.0.apk`.
2. Open the download, allow *Install unknown apps* for your browser if asked, then tap **Install** (or **Update** over v0.1.0).
3. The app never contacts a server (all assets are inside the APK).

Or from a computer: `adb install -r PocketScientificComputer-v0.2.0.apk`.

## License
MIT

## LaTeX mode (v0.4)

Tap **LaTeX** in the top bar, then type or paste LaTeX such as \frac{3+\sqrt{81}}{2^3}. The input is rendered as you type, using KaTeX bundled in the app, so it works offline.

- **CALCULATE** evaluates the input in the C engine.
- **PLOT** draws y = f(x), r = f(\theta) or f(x) = ...
- **COPY LaTeX** and **COPY EXPR** copy the input in either form.
- **EXPR** switches to conventional or Python-style input.

Notation that cannot be computed yet, such as integrals, derivatives, sums, matrices and systems, is still rendered, and is reported as needing a future capability.

Docs: docs/LATEX.md (grammar and limits), docs/AST.md (math AST psc-ast/1, schema in web/psc-ast-1.schema.json), docs/API.md (JSON interface).

## Computer algebra and calculus (v0.5)

Open the **LaTeX** screen, then type LaTeX, or switch to **EXPR** for standard syntax, and press **CALCULATE**.

| Task | LaTeX | Standard syntax |
|---|---|---|
| Derivative | \frac{d}{dx}\left(x^3+2x^2+5x\right) | diff(x^3+2x^2+5x, x) |
| Partial derivative | \frac{\partial}{\partial y}(x^2y) | diff(x^2*y, y) |
| Integral | \int_0^\infty \frac{x^2}{(x^2+4)^3}\,dx | integrate(x^2/(x^2+4)^3, x, 0, inf) |
| Numerical integral | | nintegrate(e^(-x^2), x, 0, 1) |
| Solve | x^3-6x^2+11x-6=0 | solve(x^3-6x^2+11x-6=0, x) |
| Limit | \lim_{x\to 0}\frac{\sin x}{x} | limit(sin(x)/x, x, 0) |
| Series | \operatorname{taylor}(e^x, x, 0, 5) | taylor(e^x, x, 0, 5) |

- All computation runs in the C/WASM engine (engine/src/cas.c), offline.
- Exact answers come with a numerical value.
- Numerical answers show an error estimate where one applies.
- Divergent and unsupported problems are flagged, and no value is shown.
- See docs/RELEASE-NOTES-v0.5.0.md, docs/API.md and docs/AST.md.

## Advanced algebra and calculus (v0.6)
factor, expand, simplify, apart, gcd/lcm, subs, solve([..],[..]), exact complex algebra; diff(f,x,n), idiff, grad/div/curl/laplacian, jacobian, hessian, double/triple integrals, one-sided limits (limit(f,x,a,1) or \lim_{x\to a^{+}}), infinite sums and products; gamma, beta, erf, erfc, besselj/y/i/k, zeta, ellipk/e/f, hyp2f1/hyp1f1, legendre/hermite/laguerre/chebyshevt/u; isprime, factorint, powmod, invmod, binomial, factorial, fib, seq, truthtable. Everything is computed in C/WASM and works offline.
The supported/unsupported matrix, the library and licence decision (own MIT C code; SymEngine, Boost.Math, GMP and MPFR were evaluated and not used) and the limitations are in [docs/CAPABILITIES.md](docs/CAPABILITIES.md). Release notes: [docs/RELEASE-NOTES-v0.6.0.md](docs/RELEASE-NOTES-v0.6.0.md).

## Linear algebra, differential equations and transforms (v0.6.1)
Open **WORK** in the top bar for four workspaces: Linear Algebra, Differential Equations, Transforms and Signals. Each has structured input, built-in examples (including the ten mandatory verifications), rendered results naming the numerical method, plots (time history, phase plane, PDE snapshots, spectra), copy buttons and CSV export. Long runs execute in a Web Worker and can be cancelled. The same functions work in the LaTeX/EXPR screen and the JSON API (ops linalg, ode, transform, signal). See [docs/CAPABILITIES.md](docs/CAPABILITIES.md) and [docs/RELEASE-NOTES-v0.6.1.md](docs/RELEASE-NOTES-v0.6.1.md).
\n### v0.6.2\nNumerical methods, optimization, statistics and advanced visualization (interactive 3D surfaces, contours, vector fields), in 12 WORK tabs covering 11 areas. See docs/RELEASE-NOTES-v0.6.2.md and docs/BENCHMARKS-v0.6.2.md.\n