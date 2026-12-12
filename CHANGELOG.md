# Changelog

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
