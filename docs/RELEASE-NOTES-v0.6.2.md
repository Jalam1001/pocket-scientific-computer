# Pocket Scientific Computer v0.6.2 — Part 3: Numerical Methods, Optimization, Statistics and Advanced Visualization

Pre-release. Extends v0.6.1. All mathematics runs in the custom C engine, compiled to WebAssembly (engine/src/num_opt.inc, about 600 lines). JavaScript only builds commands, renders KaTeX and draws the canvas plots. The code is deterministic, with no LLM, OCR or cloud dependencies, and input is never passed to eval.

## New engine functions (computational syntax; also exposed in window.pscApi as ops numerics / optimize / stats / visual)
- Numerical methods:
  - fzero(f, x, bisect|newton|secant|brent, a[, b][, tol, maxit]): iteration history, residual and observed order of convergence.
  - proots: Durand–Kerner, reusing the existing routine, plus Newton polishing.
  - nsolve: damped Newton with a symbolic Jacobian.
  - quadn(f, x, a, b, gk|tanhsinh|simpson): Gauss–Kronrod is shared with integrate().
  - interp: Newton divided differences.
  - spline(natural|clamped|notaknot): reports the C0/C1/C2 jumps at the knots.
- Optimization:
  - fminbnd (golden, brent).
  - minimize (gd, newton with Levenberg shift, bfgs, nm), using symbolic gradients and Hessians.
  - cminimize: augmented Lagrangian, equality and inequality constraints, reports the multipliers.
  - linprog: two-phase simplex with Bland's rule; infeasible and unbounded problems are reported.
  - nlfit: Levenberg–Marquardt, with parameter standard errors and R².
- Statistics:
  - describe, corr.
  - pdf/cdf/icdf for normal, binomial, poisson, exponential, uniform, t, chi2 and F, using incomplete gamma/beta; upper tails are computed directly.
  - ci, ztest, ttest, ttest2 (Welch/pooled), pairedt, chi2gof, chi2ind, ftest.
  - regress: multiple regression by Householder QR, with SE, t, p, R², adjusted R² and F.
  - rng: xoshiro256** seeded by splitmix64, with a user seed.
  - mcpi, mcint: Monte Carlo with standard error.
- Visualization:
  - surface and contour grids, up to 101×101.
  - vfield: vector field, with RK4 phase-portrait trajectories.

## UI
- WORK mode now has 12 workspace tabs covering the 11 requested areas (transforms and signals keep two tabs): CALC, ALGEBRA, CALCULUS, LIN ALG, DIFF EQ, TRANSFORMS, SIGNALS, NUMERICAL, OPTIMIZE, STATS, DISCRETE, VISUAL.
- 38 new built-in examples, including the 12 mandatory verifications (14 examples labelled P3-1 to P3-12b).
- Any text field accepts LaTeX, which is converted by the existing parser.
- Visualization:
  - interactive 3D surface: drag to rotate, pinch or wheel to zoom, two-finger or shift-drag to pan;
  - contour lines (marching squares) and vector fields;
  - optimization path drawn on contours, next to the convergence history;
  - histograms, scatter plots with fitted curves, and distribution plots;
  - a parameter slider `a`, substituted into the text and re-run;
  - tracing on 2D plots.
- CSV import for data tools, plus CSV and PNG export.
- Calculations run in the existing Web Worker, with progress shown and CANCEL available.

## Compatibility
- The AST is now psc-ast/5 (web/psc-ast-5.schema.json); psc-ast/1–4 are still accepted.
- Every previous test suite passes unchanged.

## Limits (documented, reported explicitly)
- Optimization and nonlinear systems: up to 8 variables.
- Lists: up to 20,000 items in the parser. In practice about 10,000 data values per command (the 2 MB CAS memory area).
- Regression: up to 5,000 observations and 9 predictors.
- LP: up to 40 constraints and 40 variables.
- Splines: up to 200 knots. Interpolation: up to 30 nodes.
- Monte Carlo: up to 5×10⁷ samples.
- Surface grids: up to 101×101.
- WASM memory stays at a fixed 16 MB.
