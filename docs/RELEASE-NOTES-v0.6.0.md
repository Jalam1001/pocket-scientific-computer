# Pocket Scientific Computer v0.6.0 — Advanced Algebra and Calculus

Pre-release. v0.5.0 remains the stable ("Latest") release.

## New
- Symbolic algebra: factor, expand, simplify/together/cancel, apart (partial fractions), polynomial gcd/lcm, subs, exact complex algebra, simultaneous equations (exact linear, numeric nonlinear).
- Calculus: n-th derivatives, implicit differentiation, grad/div/curl/laplacian, Jacobian, Hessian, double and triple integrals, one-sided limits, infinite sums (ζ, geometric, numeric with divergence detection), infinite products (numeric), nderiv.
- Special functions: Γ, B, erf, erfc, Bessel J/Y/I/K, ζ, elliptic K/E/F, ₂F₁, ₁F₁, and the Legendre/Hermite/Laguerre/Chebyshev polynomials.
- Discrete maths: primes, factorisation, modular arithmetic, big-integer combinatorics, sequences, Boolean truth tables.
- AST psc-ast/3 adds a "cas" node and limit "dir"; psc-ast/1 and /2 are still accepted. The API has a "cas" op plus a TOOLS list for AI tool calling.
- 20 new examples in the LaTeX screen (v0.6: …).

## Mandatory examples (all exact)
∫x²e^{3x}dx = e^{3x}(x²/3 − 2x/9 + 2/27) + C · d⁴/dx⁴ e^{−2x}sin3x = e^{−2x}(120cos3x − 119sin3x) · ∫₀^∞ x³/(eˣ−1)dx = π⁴/15 · lim sin x/x = 1 · e^x cos x = 1 + x − x³/3 − x⁴/6 − x⁵/30 + x⁷/630 + x⁸/2520 · Γ(1/2) = √π · ∫₀¹∫₀ˣ xy dy dx = 1/8 · tetrahedron volume = 1/6.

## Validation
tests/test_adv.mjs: 82 checks. tests/oracle_check.py compares 66 results against SymPy/mpmath and all 66 agree. Earlier suites are unchanged (one v0.5 expectation changed: ∫x eˣ dx now prints e^x*(x-1)+C).

See docs/CAPABILITIES.md for the full matrix, the limitations and the library/licence decision.
