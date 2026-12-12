# Pocket Scientific Computer v0.5.0: Computer Algebra and Calculus

v0.4.0 remains the stable release. v0.5.0 adds a computer algebra system (CAS) that works from LaTeX and from standard input, in the LaTeX/EXPR screen and through the JSON API.

## What is implemented

- **Differentiation:** symbolic derivatives, higher orders and partial derivatives. Examples: diff(f, x), diff(f, x, 2), diff(f, y), \frac{d}{dx}, \frac{\partial}{\partial y}, and primes.
- **Indefinite integration (rule-based):**
  - Supported forms: polynomials; powers of linear expressions; exp, sin, cos, tan, sinh, cosh, tanh, ln, atan, asin and acos of linear arguments; 1/(ax^2+c) gives atan; 1/sqrt(c-ax^2) gives asin; polynomial times exp/sin/cos/sinh/cosh (integration by parts); polynomial times ln(x).
  - Every antiderivative is checked by differentiating it numerically before it is shown. The result is printed with + C.
- **Definite integration:** antiderivative plus the fundamental theorem. The exact value is always cross-checked against numerical integration. If they disagree, the symbolic candidate is discarded.
- **Improper integrals** with infinite limits:
  - A Laplace-transform rule: polynomial × e^{-ax} × cos/sin(bx) on [0, ∞) gives an exact rational result. Example: ∫₀^∞ x² e^{-2x} cos 3x dx = −92/2197.
  - A Beta-function rule for even rational functions P(x²)/(ax²+c)^k on [0, ∞) or (−∞, ∞). Example: ∫₀^∞ x²/(x²+4)³ dx = π/128.
  - Limits of the antiderivative at ±∞.
- **Numerical integration with error estimates:** adaptive Gauss-Kronrod 7/15 with variable transforms for infinite ranges. Use nintegrate(f, x, a, b), or let the engine fall back to it automatically when no closed form is found.
- **Divergence detection:** an antiderivative that is unbounded at a limit, tail and endpoint growth tests, and failure of the numerical integration to converge. Divergent integrals are flagged and **no number is shown**.
- **Equation solving:**
  - Polynomials: exact rational roots, then the quadratic formula, including irrational and complex roots. Any remaining factor of degree 3 or more is solved numerically (Durand-Kerner).
  - Non-polynomial equations: numerical roots on [−100, 100], labelled as numerical.
- **Limits:** exact substitution, L'Hôpital's rule (repeated) for 0/0 and ∞/∞, two-sided numerical checks, and limits at ±∞. When no exact form is found, a numerical estimate is given and labelled as such.
- **Taylor and Maclaurin series** to order 20 about any finite point, with exact coefficients: taylor(f, x, a, n) or \operatorname{taylor}(f, x, a, n).
- **Exact arithmetic and finite sums/products:** rationals, π, e, i, radicals and exact trig values. Finite sums and products of up to 2000 terms.
- **Answers:** every exact answer also comes with a numerical approximation when it has no free variables.

## Acceptance tests (all pass from LaTeX and from standard input, in the UI and through the API)

| # | Problem | Result |
|---|---|---|
| 1 | d/dx (x³+2x²+5x) | 3x² + 4x + 5 |
| 2 | ∫₀² x² dx | 8/3 |
| 3 | ∫₀^∞ x²/(x²+4)³ dx | π/128 |
| 4 | ∫₀^∞ x² e^{−2x} cos(3x) dx | −92/2197 |
| 5 | x³ − 6x² + 11x − 6 = 0 | 1, 2, 3 |
| 6 | lim_{x→0} sin(x)/x | 1 |
| 7 | Maclaurin series of e^x, order 5 | 1 + x + x²/2 + x³/6 + x⁴/24 + x⁵/120 |

Also tested: partial derivatives, indefinite integrals, numerical integration with an error estimate, divergent integrals (∫₁^∞ 1/x, ∫₀¹ 1/x², ∫₀^∞ sin x) and unsupported cases (∫ e^{x²} dx, infinite series, matrices).

## Choice of backend

The candidates were GiNaC, SymEngine, Giac/Xcas compiled to WASM, an existing CAS written in C, and a purpose-built CAS in C. The priorities, in order, were low memory, offline use, accuracy, and speed on cheap Android phones.

- **Giac/Xcas:** the most complete. But its WASM builds are many megabytes and need tens of MB of memory. It is GPL-3, which would force the MIT-licensed app to change its licence.
- **GiNaC:** needs CLN and C++ exceptions. It has no general integration or limits, and it is GPL-2.
- **SymEngine:** MIT/BSD, but needs GMP or Boost multiprecision, adds over 1 MB of WASM, and has no integration or limits.
- **Chosen: a small deterministic CAS written for this project in C11** (engine/src/cas.c, about 1,200 lines, MIT). It compiles into the existing Emscripten engine.
  - It adds **86 KB** to the WASM module and uses a fixed **2 MB** arena. The acceptance problems peak at about 12 KB of it.
  - WASM memory stays at **8 MB**.
  - It has no runtime dependencies beyond libc/libm.

This follows the project rule: **all mathematics runs in C/WASM**. JavaScript only parses LaTeX or standard syntax into the AST and renders results. No LLM or network is involved, and math input is never executed as code.

## Interfaces

- C: const char *psc_cas(const char *command) returns JSON.
- JS binding: engine.cas(text).
- JSON API, new ops: cas, diff, integrate, nintegrate, limit, series, solve.
- compute now runs derivative, integral, limit, sum, product, series and solve nodes.
- The AST schema is now **psc-ast/2**. It adds series and solve nodes and makes the calculus nodes executable. psc-ast/1 documents are still accepted. See docs/AST.md and docs/API.md.

## Performance and memory (measured)

- The acceptance problems take a mean of about 0.1 ms each in Node on x86 WASM. Allow roughly 10× for a low-cost ARM phone.
- The peak arena use is about 12 KB of the 2 MB arena.
- WASM linear memory is 8 MB, unchanged.
- The WASM module grew from 118,907 B to 205,278 B.

## Limitations

- Integration is rule-based. There is no Risch algorithm, partial fractions or general substitution yet. Unknown antiderivatives are reported as unsupported, and definite integrals then fall back to numerical integration.
- Definite integrals with symbolic parameters are not supported.
- Infinite series (sums to ∞) are not supported.
- Solving is limited:
  - Polynomials in one unknown, with numerical roots once the degree is 3 or more and no rational root remains.
  - Non-polynomial equations are scanned numerically on [−100, 100] only.
  - There are no systems of equations.
- Limits are two-sided only. Oscillating limits are reported as not determined.
- The CAS always works in radians. The DEG/RAD setting applies to the calculator.
- Simplification is canonical but light. For example, sin² + cos² is not reduced to 1 symbolically, although it is evaluated numerically.
- Divergence detection for improper integrals is heuristic (decay tests). Conditionally convergent oscillatory integrals such as ∫ sin(x)/x to ∞ are flagged as not convergent rather than given a value.

## Libraries and licences

- Computer algebra: our own C code (MIT, same as the app).
- Rendering: KaTeX 0.16.47 (MIT), bundled offline as in v0.4.
- WASM toolchain: Emscripten (MIT/UIUC). Android shell: Capacitor (MIT).
- No other runtime libraries.
