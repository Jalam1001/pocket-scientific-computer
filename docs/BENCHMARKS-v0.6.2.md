# v0.6.2 benchmarks (automated; Node 24 running the WASM engine on the build box, x86-64)
Engine load: about 5–6 ms. WASM linear memory: 16,777,216 B, fixed (no growth).

| Task | Time |
|---|---|
| fzero cos x = x, all 4 methods (first call includes warm-up) | 22 ms total |
| Rosenbrock, BFGS (35 iterations) | 3–6 ms |
| nsolve 2×2 | 0.1 ms |
| Linear regression, 10 points / 5,000 points | 0.3 ms / 7.6 ms |
| nlfit, 7 points | 0.9 ms |
| Monte Carlo π, 10⁶ / 10⁷ samples | 13–17 ms / 125 ms |
| Spline, 6 knots | 0.8 ms |
| Surface grid, 41×41 / 101×101 | 0.9 ms / 4.4 ms |
| Constrained optimization | 1 ms |
| LP 2×3 | 0.2 ms |
| describe, 10,000 values | 11 ms |
| 40×40 linsolve / eig | 2.5 ms / 6.5 ms |
| 8-state ODE, rk45 | 0.5 ms |
| 8-variable BFGS | 0.1 ms |

Practical limits:
- Matrices up to 40×40.
- ODE systems up to 8 states.
- Optimization up to 8 variables.
- About 10,000 values per data list (the CAS memory area).

Browser surface render time and frame rate: see the release report (measured with headless Chromium).
