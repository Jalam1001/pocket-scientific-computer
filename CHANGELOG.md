## 0.6.2\n- Part 3: numerical methods, optimization, probability & statistics, advanced visualization; 12 workspace tabs covering the 11 areas; psc-ast/5. See docs/RELEASE-NOTES-v0.6.2.md.\n\n# Changelog

## 0.6.1 (2026-12-12) - Part 2: Linear Algebra, Differential Equations and Integral Transforms (pre-release; 0.5.0 stays stable)
- WORK workspaces (Linear Algebra, Differential Equations, Transforms, Signals) with structured input, examples, KaTeX results, plots, CSV export, Web Worker + CANCEL.
- C/WASM linear algebra (det/inv/rank/eig/LU/QR/Cholesky/SVD/expm/pinv/lstsq/norms; complex arithmetic, det, inv, linsolve), ODE solvers (Euler, Heun, RK4, RK45, backward Euler, BDF2), exact constant-coefficient dsolve, FD BVP, heat/wave/Laplace PDEs, Laplace/inverse Laplace, Fourier table, Fourier series, FFT (radix-2 + Bluestein), spectrum, convolution/correlation, FIR/IIR filters.
- Fixed the overoptimistic infinite-product error estimate (log1p + conservative bound).
- psc-ast/4; API ops linalg/ode/transform/signal with machine-readable TOOLS entries.
- Tests: tests/test_num.mjs (90 checks), tests/oracle_num.py (49/49 agree with NumPy/SciPy/SymPy/mpmath), tests/work_check.py (browser).

## 0.6.0 (2026-12-11) - Advanced Algebra and Calculus (pre-release; 0.5.0 stays stable)
- Symbolic algebra in C/WASM: factor, expand, simplify, apart, polynomial gcd/lcm, subs, exact complex algebra, simultaneous equations.
- Calculus: higher-order and implicit derivatives, grad/div/curl/laplacian, Jacobian, Hessian, double/triple integrals, the Bose-Einstein integral rule, one-sided limits, infinite sums and products, nderiv.
- Special functions (Gamma, Beta, erf/erfc, Bessel J/Y/I/K, zeta, elliptic K/E/F, 2F1/1F1, orthogonal polynomials) and discrete maths (primes, factorint, modular arithmetic, big-integer combinatorics, truth tables).
- psc-ast/3 ("cas" node, limit dir; /1 and /2 still accepted); the API gains the "cas" op and a TOOLS list.
- Tests: tests/test_adv.mjs (82 checks) and tests/oracle_check.py (66/66 agree with SymPy/mpmath, test time only). Docs: docs/CAPABILITIES.md, docs/RELEASE-NOTES-v0.6.0.md.

## 0.5.0 (2026-12-11) - Computer Algebra and Calculus
- New C/WASM computer algebra engine (engine/src/cas.c): symbolic and partial derivatives, indefinite and definite integrals, improper integrals (Laplace and Beta-function rules), numerical integration with error estimates (adaptive Gauss-Kronrod), divergence flags, limits (L'Hopital), Taylor/Maclaurin series, polynomial and numeric equation solving, exact answers with numerical approximations.
- LaTeX and standard input: \frac{d}{dx}, \int, \lim, \sum, \operatorname{taylor}/solve(...), equations; diff/integrate/nintegrate/limit/taylor/solve/sum commands.
- AST psc-ast/2 (series, solve; calculus nodes executable); API ops cas, diff, integrate, nintegrate, limit, series, solve.
- Tests: tests/test_cas.mjs (76 checks incl. the 7 acceptance problems x LaTeX/standard x UI path/API), UI acceptance in tests/latex_check.py.

## 0.4.0 (2026-12-11)
- LaTeX mode: typed or pasted LaTeX, live KaTeX preview (bundled offline), CALCULATE, PLOT, copy as LaTeX or computational syntax, EXPR mode, examples.
- Common math AST psc-ast/1 with JSON schema; API ops parse, compute, convert, render, schema; plot/analyze accept LaTeX or AST.
- Unsupported notation (integrals, derivatives, sums, products, limits, matrices, systems...) is rendered and reported, never given a fabricated value.
- Collapsible graph analysis panel. Tests: tests/test_latex.mjs (166 checks), tests/latex_check.py.

## v0.3.0 - 2026-12-11 - Graphing calculator
- New GRAPH mode: cartesian, parametric and polar curves (up to 7), legend, grid, axis labels; pinch-zoom, pan, wheel zoom; trace; roots, extrema and intersections; autoscale, reset, full screen; PNG and CSV export; DEG/RAD; editable x, y and t/theta ranges.
- Parameters detected automatically with sliders (editable min, max, step) and live updates; shared parameter model (docs/API.md).
- 8 built-in examples.
- Engine: the parser now compiles to a postfix IR that is evaluated with variable bindings (compile once, evaluate many times); calculator results are unchanged (all 432 v0.1/v0.2 cases pass). New graph.c: adaptive sampling with discontinuity detection, autoscale, roots, extrema, intersections. Graph-mode tokenization splits letter runs into known names and single-letter variables (docs/GRAPH.md).
- JSON-in/JSON-out API layer (web/psc-api.js, window.pscApi).
- Tests: native and WASM graph tests against analytical answers; browser graph test (examples, sliders, trace, pinch/pan, rotation, paste, PNG/CSV export, offline, performance).
- WASM memory is 8 MB (was 1 MB) for compiled functions and sample buffers.
- Android: versionCode 6 / versionName 0.3.0, same release key. PWA cache version bumped.

## v0.2.3 - 2026-12-11 - Easier paste on phones
- Long-press anywhere on the LCD (result or indicator row) opens a paste dialog with a normal text box, so Android's Paste menu and the keyboard clipboard work.
- PASTE key opens the paste dialog when clipboard access is denied or unavailable, and does not ask again after a denial in the same session.
- Result and indicator areas are not selectable, so long-press no longer selects the "=" or the result. Copy buttons unchanged.
- Expression line is at least 44 px tall when empty and shows "Type or long-press to paste".
- Android: versionCode 5 / versionName 0.2.3, same release key. PWA cache version bumped.

## v0.2.2 - 2026-12-11 - Paste an expression
- New **PASTE** key in the top row reads the clipboard (web Clipboard API; bundled Capacitor Clipboard plugin in the APK). Long-press paste and Ctrl+V are handled through the paste event.
- Pasted text is inserted at the caret (replacing a selection), or replaces the expression after `=`. It is evaluated only when you press `=` or Enter.
- Engine: implied multiplication (`2pi`, `3(4+1)`, `2sin(30)`), same precedence as `*` and `/`, left to right; `**`, `·`, `÷`, unicode dashes; `√3` without parentheses; `math.`/`np.` prefixes; whitespace, newlines, trailing `=`, full-width characters; thousands separators outside function calls. Errors name the unexpected character and position.
- `ehaviour change: `2**3`, `2(3)`, `(1+2)(3)`, `3 4` and `1e` are now valid (previously syntax errors).
- Tests: shared case suite extended with tolerant-input cases, plus a browser paste test.
- Android: versionCode 4 / versionName 0.2.2, same release key. PWA cache version bumped.

## v0.2.1 - 2026-12-11 - Display fit fix
- Fixed long results being clipped at the right edge of the LCD on phones. The result font now shrinks to fit (down to 55% of its normal size). If the result still doesn't fit, it is shown with fewer digits in scientific notation, using the engine's own formatter.
- Copy and history keep the full-precision result.
- A long expression shows its tail (the end of the expression) after evaluation or when the field loses focus, and can still be scrolled.
- Scientific keys on phones are slightly taller, with slightly larger labels.
- Android: versionCode 3 / versionName 0.2.1, signed with the same release key. The PWA cache version is bumped.

## v0.2.0 — 2026-12-11 — Scientific calculator
- **Engine (C → WASM)** rewritten as modules (`parser.c`, `functions.c`, `constants.c`, `units.c`, `format.c`, `api.c`) with complex-valued evaluation.
- Trig and inverse trig with DEG/RAD (exact values at multiples of 90° in DEG); hyperbolic and inverse hyperbolic functions.
- ln, log (base 10 and `log(x,b)`), log10, log2, exp; powers (`^`, ², ³, ⁻¹), sqrt/√, cbrt/∛, `root(x,n)`.
- n! (Gamma for non-integers), nPr, nCr, abs, mod (sign of divisor), recip.
- Complex numbers: `i`, `3+4i` literals, polar input `r∠θ` / `polar(r,θ)`, re, im, conj, arg, abs; rectangular or polar display.
- Statistics: mean, median, var/stdev (sample, n−1), varp/stdevp (population, n), sum, min, max.
- 18 constants (exact 2019-SI values; CODATA 2022 for measured ones) with units.
- Unit conversion in 14 categories (110 units), including affine temperature.
- Display formats NORM / SCI / ENG with selectable digits; Ans memory; specific error messages (new codes 7 domain, 8 arguments, 9 unit).
- **UI redesign**: hardware-calculator look with LCD display, bundled fonts, matte keys, "POCKET SCIENTIFIC / PSC-01" brand bar; Basic/Scientific modes, SHIFT layer, editable expression with cursor, DEG/RAD and format indicators, Constants / Units / Functions panels, history with tap-to-reuse and copy, keyboard input.
- Tests: 356 cases (69 v0.1 regression + 287 new) run natively and in WASM; cross-format equivalence (native, WASM in Node, website in headless Chromium, WASM extracted from the APK).
- Android: versionCode 2 / versionName 0.2.0, same release key (installs over v0.1.0). PWA cache version bumped.

## v0.1.0 — 2026-12-11 — Barebone calculator
- C engine compiled to WebAssembly: + − × ÷, decimals, negatives, parentheses, precedence; clear, backspace, history; errors for invalid input and division by zero.
- Website on GitHub Pages, offline PWA, Capacitor Android APK, GitHub Actions CI.
