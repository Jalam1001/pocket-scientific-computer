# Pocket Scientific Computer v0.6.1 — Part 2: Linear Algebra, Differential Equations and Integral Transforms

Pre-release. v0.5.0 is still the stable ("Latest") release, and every earlier release is still published. GitHub Pages only hosts the newest build; older builds are on their release pages (website zip and APK).

## New
- **WORK workspaces** (top bar → WORK): Linear Algebra, Differential Equations, Transforms and Signals. Each has structured input fields, built-in examples (including all 10 mandatory verifications), KaTeX-rendered results with the method used, interactive plots (time history, phase plane, PDE snapshots, heat maps, spectra, stems), copy buttons and CSV export. Computations run in a Web Worker with a CANCEL button.
- **Linear algebra** (C/WASM, real and complex matrices up to 40×40): det, inv, rank, trace, transpose, ctranspose, eig/eigvals (symmetric: Jacobi; general: Hessenberg + Francis QR, eigenvectors by inverse iteration), LU, QR (Householder), Cholesky, SVD (one-sided Jacobi), expm, pinv, cond, norm, mmul/madd/msub/mpow, linsolve, lstsq, dot, cross. Results report residuals, reconstruction errors and condition numbers; singular matrices give explicit errors.
- **Differential equations**: odesolve with Euler, Heun, RK4, adaptive Dormand–Prince RK45, and implicit backward Euler / BDF2 for stiff problems. Supports coupled systems up to 8 states, higher-order equations through the UI, a comparison against an exact solution or a conserved quantity, and step/size limits with instability warnings. dsolve gives exact solutions of constant-coefficient 1st/2nd-order linear ODEs. bvp uses finite differences + Newton. heat (Crank–Nicolson), wave (leapfrog with a CFL check) and laplace2d (SOR) solve the PDEs.
- **Transforms**: laplace (table + shift + t^n rule, verified numerically); invlaplace (exact partial fractions/residues at rational poles, numeric residues otherwise, verified by transforming back); fourier/ifourier for Gaussian, e^(−a|t|) and Lorentzian forms; fourierseries.
- **Signals**: fft/ifft (radix-2 plus Bluestein for any length), dft, spectrum with peak detection, convolve, xcorr, filter (FIR/IIR difference equation), fir (Hamming windowed sinc), butter2, freqz.
- **Fix**: the v0.6.0 infinite-product error estimate was overoptimistic. log(1+u) is now evaluated with log1p, and the estimate is conservative and scaled by the product. prod(1+1/k², k, 1, ∞) is now correct to 1e-15, with an estimate of 8e-11.
- psc-ast/4 (the cas node gains fn); psc-ast/1–3 are still accepted. The API gains the ops linalg, ode, transform and signal, and the TOOLS list describes them (machine-readable function signatures).
- LaTeX: \mathcal{L}\left\{…\right\} and \mathcal{L}^{-1}\left\{…\right\}; \det and \operatorname{eig}/trace/… with bmatrix arguments.

## Mandatory verifications (automated: tests/test_num.mjs, tests/work_check.py)
1. eig([[2,-1,0],[-1,2,-1],[0,-1,2]]) = 0.585786437627 (2−√2), 2, 3.41421356237 (2+√2); max eigen-residual 9.9e-16.
2. svd([[1,2],[3,4],[5,6]]): σ = 9.52551809157, 0.514300580659; reconstruction error ‖USVᵀ−A‖ ≈ 1e-15.
3. x''+0.4x'+4x=0, x(0)=1, x'(0)=0: RK45 (tol 1e-10) max |error| vs exact over t∈[0,20] = 2.2e-10; RK4 h=0.01 also checked. Exact dsolve form e^(−t/5)(cos(3√11 t/5) + √11/33·sin(3√11 t/5)).
4. Lotka–Volterra x'=x−0.5xy, y'=−0.75y+0.25xy: invariant drift max |H−H0| = 2.3e-10 over t∈[0,30]; phase plane plotted.
5. Heat u_t=u_xx, u(x,0)=sin πx: Crank–Nicolson (50×200) max |error| vs e^(−π²t) sin πx = 1.2e-4; second-order convergence checked.
6. laplace(e^(−2t) sin 3t) = 3/((s+2)^2+9) (exact).
7. invlaplace(3/((s+2)^2+9)) = e^(−2t) sin(3t) (exact).
8. spectrum(sin(2π·50t)+0.5 sin(2π·120t), fs=1000, N=1000): peaks 50 Hz (amplitude 1) and 120 Hz (0.5).
9. inv([[4,7,2],[3,6,1],[2,5,3]]): ‖A·A⁻¹−I‖ = 9.7e-16, cond 29.1; linsolve(A, [1,2,3]) = [−8/3, 5/3, 0], residual 0.
10. Nonlinear BVP y''=1.5y², y(0)=4, y(1)=1: FD (200 intervals) + Newton (5 iterations), max |error| vs 4/(1+x)² = 1.2e-5; O(h²) convergence checked.

See docs/CAPABILITIES.md for the full matrix and what is omitted.
