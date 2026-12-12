# Capabilities (v0.6.0)

Every computation runs in the C engine compiled to WebAssembly (engine/src/cas.c, engine/src/*.c). JavaScript only parses LaTeX, builds the AST and renders results. The app does not use AI, OCR or the cloud, and it works offline.

Legend: **Yes** = supported, exact where noted. **Numeric** = double-precision value with an error estimate where one exists. **Partial** = only the forms listed. **No** = reported as unsupported, never guessed.

## Symbolic algebra
| Capability | Status | Syntax / notes |
|---|---|---|
| Simplification | Yes | simplify(e): common denominator, polynomial gcd cancel, sin²+cos²=1 |
| Expansion | Yes | expand(e) |
| Factorization | Partial | factor(p): univariate polynomial over Q with rational roots (degree ≤ 40); irreducible remainders are left as they are |
| Polynomial / rational expressions | Yes | gcd(p,q), lcm(p,q), together/cancel |
| Partial fractions | Partial | apart(r, x): denominators with rational roots, repeated roots included |
| Linear / polynomial solving | Yes | solve(eq, x): exact rational roots plus numeric roots |
| Nonlinear solving | Numeric | Newton multi-start; up to 3 unknowns for systems |
| Simultaneous equations | Yes | solve([e1, e2, …], [x, y, …]): exact Gauss-Jordan for linear systems, numeric for nonlinear ones |
| Substitution | Yes | subs(e, x, value) |
| Complex algebra | Yes | exact a+bi arithmetic, division and powers; Euler's formula; re, im, conj, arg |
| Exact rationals | Yes | 64-bit numerator and denominator; overflow gives an explicit error |
| Arbitrary precision | Partial | exact big integers (up to about 3,700 digits) for factorial, binomial, fib, lucas, catalan; everything else is IEEE double |

## Calculus
| Capability | Status | Notes |
|---|---|---|
| Higher-order derivatives | Yes | diff(f, x, n), \frac{d^n}{dx^n} |
| Partial derivatives | Yes | \frac{\partial}{\partial y} |
| Implicit differentiation | Yes | idiff(F, y, x) = −F_x/F_y |
| Gradient, divergence, curl, Laplacian | Yes | grad(f,[x,y,z]), div(F,[..]), curl(F,[x,y,z]), laplacian(f,[..]) |
| Jacobian, Hessian | Yes | jacobian([f1,f2..],[x,y..]), hessian(f,[x,y..]) |
| Indefinite integrals | Partial | polynomial×exp/trig (parts), substitution, rational functions with linear/quadratic factors; every antiderivative is checked by differentiation; e^{x²} is reported as unsupported |
| Definite / improper integrals | Yes | antiderivative + FTC, Laplace/Gamma rules, Bose-Einstein rule Γ(s)ζ(s); always checked numerically; divergence detected |
| Double / triple integrals | Yes | nested integrate(...) or \int\int, with variable limits |
| Numerical integration | Numeric | nintegrate: adaptive Gauss-Kronrod with an error estimate |
| Numerical differentiation | Numeric | nderiv(f, x, a): Richardson extrapolation with an error estimate |
| Limits | Yes | two-sided, one-sided (limit(f,x,a,±1), \lim_{x\to a^{+}}), at ±∞ |
| Taylor / Maclaurin | Yes | taylor(f, x, a, n) |
| Finite sums / products | Yes | exact term-by-term |
| Infinite sums | Partial | p-series → ζ, geometric series exactly; other convergent series numerically (Euler-Maclaurin tail); divergence reported |
| Infinite products | Numeric | about 1e-8 relative accuracy; the error estimate can be optimistic |

## Special functions
| Function | Status |
|---|---|
| gamma, beta | exact at integers and half-integers; numeric elsewhere |
| besselj, bessely, besseli, besselk | numeric (integer order), symbolic derivatives of J and I |
| erf, erfc | numeric, symbolic derivatives |
| legendre, hermite, laguerre, chebyshevt, chebyshevu | exact polynomials (recurrences) |
| zeta | exact at even positive and all negative integers; numeric elsewhere (Borwein) |
| ellipk, ellipe, ellipf | numeric (Carlson R_F/R_D), parameter m |
| hyp2f1, hyp1f1 | numeric series (convergent region, abs(z) < 1 for ₂F₁) |

## Discrete maths
isprime (deterministic Miller-Rabin, 64-bit), nextprime, prime(n), factorint (trial division + Pollard rho), gcd, lcm, mod, powmod, invmod, binomial/nCr, nPr, factorial, fib, lucas, catalan, seq(expr,k,a,b), Boolean and/or/not/xor/implies, truthtable(expr,[vars]) with canonical DNF.

## Not supported (reported, never guessed)
Gröbner bases and multivariate factoring; symbolic ODE/PDE solving; Risch-complete integration (for example ∫e^{x²}dx); non-integer Bessel orders; complex-argument special functions; MPFR-style arbitrary-precision floats; symbolic infinite products; series around essential singularities.

## Library evaluation and licences
| Library | Licence | Decision |
|---|---|---|
| SymEngine | MIT (but needs GMP or Boost.Multiprecision) | Not used: large WASM, a C++ dependency tree, and no definite integration or limits engine |
| Boost.Math | BSL-1.0 (MIT-compatible) | Not used: a heavy header-only C++ toolchain; the needed functions were small enough to write and test directly |
| GMP | LGPL-3 / GPL-2 | Not used: LGPL relinking obligations are impractical for a static WASM/APK |
| MPFR | LGPL-3 | Not used, for the same reason; it also needs GMP |

Choice: own C11 code under the project's MIT licence. Exact work uses 64-bit rationals plus base-10⁹ big integers. Numerics use double-precision algorithms with published error behaviour. Correctness is checked against SymPy 1.14 / mpmath 1.3 at test time only (tests/oracle_check.py); neither is shipped.
