# Capabilities (v0.6.1)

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
| Infinite products | Numeric | log1p-accurate partial sums plus Euler-Maclaurin tail; conservative error estimate (fixed in v0.6.1) |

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


# v0.6.1 additions: linear algebra, differential equations, transforms, signals

All of these are computed in C (engine/src/num_la.inc, num_de.inc, num_tr.inc, compiled into the WASM engine). The JavaScript only builds commands, renders KaTeX and draws plots.

## Linear algebra (numerical, IEEE double; complex where marked)
| Function | Status | Notes |
|---|---|---|
| mmul, madd, msub, mpow, transpose, ctranspose, trace | Yes (complex) | up to 40×40 |
| det, inv, linsolve | Yes (complex) | LU with partial pivoting; residual and 2-norm condition number (real) reported; singular → explicit error |
| rank, cond, norm (1, 2, inf, Frobenius) | Yes (real; vector norms complex) | SVD based |
| eig, eigvals | Yes (real input) | symmetric: cyclic Jacobi; general: Hessenberg + Francis QR (complex eigenvalues), eigenvectors by inverse iteration; residual reported |
| lu, qr, chol, svd | Yes (lu complex; others real) | reconstruction errors reported |
| expm, pinv, lstsq | Yes (expm complex; others real) | scaling-and-squaring Taylor; SVD pseudoinverse; least-squares residual and rank |
| dot, cross | Yes (complex) | |
| Sparse matrices | **Omitted** | no sparse storage or solvers in this version (dense 40×40 limit) |
| Complex eig/SVD/QR/Cholesky | **Omitted** | real matrices only for these |

## Differential equations
| Capability | Status | Notes |
|---|---|---|
| IVPs, systems up to 8 states, higher order (via the UI's y'' → states) | Yes | odesolve(F, Y, t, Y0, t0, t1, method, h_or_tol[, exact or invariant]) |
| Euler, Heun, RK4 | Yes | fixed step, up to 2,000,000 steps |
| Adaptive RK45 (Dormand–Prince) | Yes | accepted/rejected steps, h range, step-size underflow detection |
| Stiff: backward Euler, BDF2 | Yes | Newton with finite-difference Jacobian; nonconvergence reported |
| Instability | Reported | non-finite → error; growth > 10 orders of magnitude → explicit warning |
| Symbolic solutions | Partial | dsolve: constant-coefficient linear 1st/2nd order with constant forcing (all three damping cases), verified by substitution. **Omitted:** variable-coefficient, separable and nonlinear symbolic solutions; higher than 2nd order |
| BVP | Yes | bvp: y'' = f(x, y, y') with Dirichlet ends, finite differences + Newton (no shooting method) |
| Heat equation | Yes | Crank–Nicolson, u = 0 at both ends |
| Wave equation | Yes | explicit leapfrog, fixed ends, CFL check |
| Laplace equation | Yes | unit square, Dirichlet boundaries, SOR |
| Phase plane / time history | Yes | UI plots; CSV export |
| Cancellation | Yes | Web Worker + CANCEL (worker terminated) |
| Neumann/Robin BCs, 2D heat/wave, nonuniform grids | **Omitted** | |

## Transforms and signals
| Capability | Status | Notes |
|---|---|---|
| Laplace transform | Yes | sums of c·tⁿ·e^(at)·{1, sin, cos, sinh, cosh}(bt); verified by numerical integration. **Omitted:** Heaviside/Dirac, phase-shifted trig, arbitrary functions |
| Inverse Laplace | Yes | proper rational F(s): exact at rational real poles (any multiplicity) and simple rational complex poles; numerical residues for irrational simple poles; verified by transforming back. **Omitted:** impulses (deg N ≥ deg D), repeated complex/irrational poles, non-rational F |
| Fourier / inverse Fourier | Partial | table of Gaussian, e^(−a\|t\|) and 1/(t²+a²) terms (and sums), F(ω) = ∫ f e^(−iωt) dt |
| Fourier series | Yes | numerical coefficients on [−L, L] (Gauss–Kronrod), partial-sum plot |
| DFT, FFT, inverse FFT | Yes | radix-2, plus Bluestein for any length up to 16,384 |
| Spectrum analysis | Yes | one-sided amplitude spectrum, peak list, rectangular window |
| Convolution, correlation | Yes | direct, up to 8,192 samples each |
| FIR / IIR filtering | Yes | filter(b, a, x), fir (Hamming windowed sinc, low/high-pass), butter2 (2nd-order Butterworth low-pass), freqz |
| Z-transform | **Omitted** | not in this version |
| Window choice, higher-order IIR design | **Omitted** | |

## Library evaluation (v0.6.1)
| Library | Licence | Decision |
|---|---|---|
| LAPACK / reference BLAS | BSD-3 | Not used: Fortran (needs f2c/flang for WASM), several hundred KB, and dense 40×40 problems are handled accurately by the textbook algorithms used here |
| Eigen | MPL-2.0 | Not used: C++ templates; would need a C++ build and adds significant WASM size; MPL file-level copyleft is manageable but unnecessary |
| KissFFT | BSD-3 | Not needed: radix-2 + Bluestein in about 40 lines of C gives an exact DFT for any length, checked against NumPy to 1e-13 |
| SUNDIALS (CVODE) | BSD-3 | Not used: large, and its build is heavy for WASM; RK45 + BDF2 cover the target problems, with explicit failure reporting |

The WASM engine grew from 286,684 B to 435,567 B. Initial memory is 16 MB (it was 8 MB) for the matrix, PDE-grid and FFT work buffers. All results are checked against NumPy 2.5 / SciPy 1.18 / SymPy 1.14 / mpmath 1.3 at test time only (tests/oracle_num.py).


## v0.6.2 — Part 3: numerical methods, optimization, statistics, visualization

| Area | Capability | Method (C engine) | Verified |
|---|---|---|---|
| Roots | fzero: bisect / newton / secant / brent; history, residual, observed order | classical; symbolic f' for Newton | cos x = x → 0.739085133215161 (all four; mpmath) |
| Polynomial roots | proots | Durand–Kerner + Newton polish (reused) | x³−6x²+11x−6 |
| Nonlinear systems | nsolve (≤ 8 unknowns) | damped Newton, symbolic Jacobian | x²+y²=5, xy=2 → (2, 1), residual 0 (SymPy) |
| Quadrature | quadn gk / tanhsinh / simpson | GK 7/15 (shared with integrate), double-exponential, Simpson + Richardson | ∫1/√x = 2 (err 3e-15) |
| Interpolation | interp (≤ 30 nodes), spline natural / clamped / not-a-knot (≤ 200 knots) | Newton divided differences; moment equations | SciPy CubicSpline coefficients to 1e-12; C1/C2 jumps < 1e-13 |
| 1-D optimization | fminbnd golden / brent | golden section, Brent | |
| Unconstrained | minimize gd / newton / bfgs / nm (≤ 8 variables) | Armijo line search; Levenberg-shifted Newton; BFGS; Nelder–Mead | Rosenbrock → 0 at (1,1), error < 1e-11 (SciPy BFGS) |
| Constrained | cminimize equality + inequality | augmented Lagrangian + BFGS | min x²+y² s.t. x+y=1 → 0.5 (SciPy SLSQP) |
| Linear programming | linprog (≤ 40×40) ≤, =, ≥ (via negative b), min/max | two-phase simplex, Bland's rule | 36 at (2, 6) (SciPy HiGHS); infeasible/unbounded detected |
| Least squares | lstsq (v0.6.1), nlfit | QR / SVD; Levenberg–Marquardt | y = 2e^{0.5x} recovered to 1e-9 (curve_fit) |
| Descriptive stats | describe, corr | compensated two-pass | SciPy describe / pearsonr |
| Distributions | pdf/cdf/icdf: normal, binomial, poisson, exponential, uniform, t, chi2, F | erfc, incomplete gamma/beta (continued fractions), bracketing + Newton for quantiles | 19 reference values to 1e-11 (SciPy) |
| Inference | ci, ztest, ttest, ttest2 (Welch/pooled), pairedt, chi2gof, chi2ind, ftest | standard formulas, direct upper tails | SciPy to 1e-12 |
| Regression | regress (≤ 9 predictors, ≤ 5000 rows) with SE, t, p, R², adj. R², F | Householder QR | exact recovery; NumPy lstsq |
| Random / Monte Carlo | rng (uniform, normal, exponential, poisson), mcpi, mcint | xoshiro256** + splitmix64 seed, polar normal | π from 10⁶ seeded samples within 4 SE; reproducible |
| Visualization | surface, contour (≤ 101²), vfield + RK4 trajectories | grids computed in C, drawn on canvas (no WebGL, no CDN) | z = sin x cos y exact to 1e-15 (NumPy) |

### v0.6.2 omissions and limitations
- No L-BFGS for large n (at most 8 variables), no SQP, no integer programming, and no interior-point LP.
- No sparse matrices. The matrix limit is 40×40.
- ODE systems are limited to 8 states (9 or more is rejected explicitly).
- No Spearman/Kendall correlation, ANOVA, nonparametric tests, logistic regression or GLMs.
- No gamma, beta, lognormal or Weibull distributions.
- quadn needs finite limits; use integrate() for infinite ranges.
- The 3D surface uses a canvas painter's algorithm, not WebGL, and has no lighting. Contour levels are fixed at 12.
- About 10,000 data values per command, set by the 2 MB CAS memory area.
- Bisection's "observed order" is only an indicator.
