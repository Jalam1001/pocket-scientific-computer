# Changelog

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
