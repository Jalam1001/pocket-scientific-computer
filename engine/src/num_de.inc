/* v0.6.1: ODE IVP/BVP and finite-difference PDE solvers */
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#define MAXS 8
static int ode_v[MAXS], ode_t, ode_n; static N *ode_f[MAXS]; static long ode_nf;
static void chkfree(N *e, int *ok_, int nok) {
  for (int i = 0; i < nsyms; i++) if (has(e, i)) { int f = 0; for (int k = 0; k < nok; k++) if (ok_[k] == i) f = 1; if (!f) { char b[160]; snprintf(b, sizeof b, "Unknown symbol '%s': give parameters numeric values", syms[i]); fail(1, b); } }
}
static void odef(double t, const double *y, double *dy) {
  for (int i = 0; i < ode_n; i++) symval[ode_v[i]] = y[i];
  for (int i = 0; i < ode_n; i++) dy[i] = evald(ode_f[i], ode_t, t);
  ode_nf++;
}
/* decimated output store */
#define OCAP 2000
static double out_t[OCAP], out_y[OCAP][MAXS]; static int on_, ostride, ocount;
static void ostore(double t, const double *y, int force) {
  if (!force && (ocount++ % ostride)) return;
  if (on_ == OCAP) { int k = 0; for (int i = 0; i < OCAP; i += 2) { out_t[k] = out_t[i]; memcpy(out_y[k], out_y[i], sizeof out_y[0]); k++; } on_ = k; ostride *= 2; }
  out_t[on_] = t; memcpy(out_y[on_], y, sizeof(double) * (size_t)ode_n); on_++;
}
static void lsolve_d(int n, double A[MAXS][MAXS], double *b) { /* Gaussian elimination, partial pivot; fails on singular */
  for (int k = 0; k < n; k++) { int p = k; for (int i = k + 1; i < n; i++) if (fabs(A[i][k]) > fabs(A[p][k])) p = i;
    if (fabs(A[p][k]) < 1e-300) fail(3, "Newton iteration hit a singular Jacobian; no solution reported");
    if (p != k) { for (int j = 0; j < n; j++) { double t = A[k][j]; A[k][j] = A[p][j]; A[p][j] = t; } double t = b[k]; b[k] = b[p]; b[p] = t; }
    for (int i = k + 1; i < n; i++) { double f = A[i][k] / A[k][k]; for (int j = k; j < n; j++) A[i][j] -= f * A[k][j]; b[i] -= f * b[k]; } }
  for (int i = n - 1; i >= 0; i--) { double s = b[i]; for (int j = i + 1; j < n; j++) s -= A[i][j] * b[j]; b[i] = s / A[i][i]; }
}
/* implicit step: solve y1 = c + g*h*f(t1, y1) (beuler: c=y0, g=1; bdf2: c=(4y0-y_1)/3, g=2/3) */
static int newton_imp(double t1, const double *c, double gh, double *y1) {
  double f[MAXS], J[MAXS][MAXS], r[MAXS], yp[MAXS], fp[MAXS];
  for (int it = 0; it < 30; it++) {
    odef(t1, y1, f); for (int i = 0; i < ode_n; i++) r[i] = -(y1[i] - c[i] - gh * f[i]);
    for (int j = 0; j < ode_n; j++) { memcpy(yp, y1, sizeof(double) * (size_t)ode_n); double d = 1e-7 * fmax(1, fabs(y1[j])); yp[j] += d; odef(t1, yp, fp); for (int i = 0; i < ode_n; i++) J[i][j] = (i == j) - gh * (fp[i] - f[i]) / d; }
    lsolve_d(ode_n, J, r); double nr = 0; for (int i = 0; i < ode_n; i++) { y1[i] += r[i]; nr = fmax(nr, fabs(r[i]) / (1 + fabs(y1[i]))); }
    if (nr < 1e-12) return it + 1;
  }
  return -1;
}
static N *odesolve(N **a, int n) {
  g_op = "ode";
  NARG(7, 9);
  N *F = a[0], *Y = a[1]; ode_n = F->k == K_VEC ? F->n : 1; int ny = Y->k == K_VEC ? Y->n : 1;
  if (ode_n != ny || ode_n < 1 || ode_n > MAXS) fail(1, "Give one equation per state variable (1 to 8): odesolve([f1, f2], [y1, y2], t, [y10, y20], t0, t1, method, h_or_tol)");
  ode_t = needsym(a[2]); int okv[MAXS + 1]; okv[0] = ode_t;
  for (int i = 0; i < ode_n; i++) { ode_v[i] = needsym(Y->k == K_VEC ? Y->a[i] : Y); ode_f[i] = F->k == K_VEC ? F->a[i] : F; okv[i + 1] = ode_v[i]; }
  for (int i = 0; i < ode_n; i++) chkfree(ode_f[i], okv, ode_n + 1);
  N *Y0 = a[3]; if ((Y0->k == K_VEC ? Y0->n : 1) != ode_n) fail(1, "Give one initial value per state variable");
  double y[MAXS], t0 = creal(zval(a[4])), t1 = creal(zval(a[5]));
  for (int i = 0; i < ode_n; i++) y[i] = creal(zval(Y0->k == K_VEC ? Y0->a[i] : Y0));
  if (!(t1 > t0) || t1 - t0 > 1e7) fail(1, "Need t1 > t0 (and a span below 1e7)");
  const char *m = a[6]->k == K_SYM ? syms[a[6]->p] : "?";
  int meth = !strcmp(m, "euler") ? 0 : !strcmp(m, "heun") ? 1 : !strcmp(m, "rk4") ? 2 : !strcmp(m, "rk45") ? 3 : !strcmp(m, "beuler") ? 4 : !strcmp(m, "bdf2") ? 5 : -1;
  if (meth < 0) fail(1, "Method must be euler, heun, rk4, rk45, beuler or bdf2");
  double hp = n >= 8 ? creal(zval(a[7])) : (meth == 3 ? 1e-8 : (t1 - t0) / 1000);
  N *ref = n == 9 ? a[8] : NULL; int refkind = 0; /* 1 exact y1(t), 2 invariant H(y) */
  if (ref) { chkfree(ref, okv, ode_n + 1); refkind = 1; for (int i = 0; i < ode_n; i++) if (has(ref, ode_v[i])) refkind = 2; }
  double H0 = 0, maxerr = 0; if (refkind == 2) { for (int i = 0; i < ode_n; i++) symval[ode_v[i]] = y[i]; H0 = evald(ref, ode_t, t0); }
  ode_nf = 0; on_ = 0; ostride = 1; ocount = 0; long steps = 0, rej = 0; double t = t0, hmin = INFINITY, hmax = 0;
  const long MAXSTEPS = 2000000;
  ostore(t, y, 1);
  if (meth == 3) {
    if (!(hp > 0) || hp > 0.1) fail(1, "Tolerance for rk45 must be in (0, 0.1]");
    static const double c2 = 1. / 5, c3 = 3. / 10, c4 = 4. / 5, c5 = 8. / 9, a21 = 1. / 5, a31 = 3. / 40, a32 = 9. / 40, a41 = 44. / 45, a42 = -56. / 15, a43 = 32. / 9,
      a51 = 19372. / 6561, a52 = -25360. / 2187, a53 = 64448. / 6561, a54 = -212. / 729, a61 = 9017. / 3168, a62 = -355. / 33, a63 = 46732. / 5247, a64 = 49. / 176, a65 = -5103. / 18656,
      b1 = 35. / 384, b3 = 500. / 1113, b4 = 125. / 192, b5 = -2187. / 6784, b6 = 11. / 84, e1 = 71. / 57600, e3 = -71. / 16695, e4 = 71. / 1920, e5 = -17253. / 339200, e6 = 22. / 525, e7 = -1. / 40;
    double h = (t1 - t0) * 1e-3, k1[MAXS], k2[MAXS], k3[MAXS], k4[MAXS], k5[MAXS], k6[MAXS], k7[MAXS], yt[MAXS], yn[MAXS];
    odef(t, y, k1);
    while (t < t1) {
      if (steps + rej > MAXSTEPS) fail(3, "Step limit reached (2,000,000 steps): the problem may be stiff; try beuler or bdf2");
      if (t + h > t1) h = t1 - t;
      int i;
      for (i = 0; i < ode_n; i++) yt[i] = y[i] + h * a21 * k1[i]; odef(t + c2 * h, yt, k2);
      for (i = 0; i < ode_n; i++) yt[i] = y[i] + h * (a31 * k1[i] + a32 * k2[i]); odef(t + c3 * h, yt, k3);
      for (i = 0; i < ode_n; i++) yt[i] = y[i] + h * (a41 * k1[i] + a42 * k2[i] + a43 * k3[i]); odef(t + c4 * h, yt, k4);
      for (i = 0; i < ode_n; i++) yt[i] = y[i] + h * (a51 * k1[i] + a52 * k2[i] + a53 * k3[i] + a54 * k4[i]); odef(t + c5 * h, yt, k5);
      for (i = 0; i < ode_n; i++) yt[i] = y[i] + h * (a61 * k1[i] + a62 * k2[i] + a63 * k3[i] + a64 * k4[i] + a65 * k5[i]); odef(t + h, yt, k6);
      for (i = 0; i < ode_n; i++) yn[i] = y[i] + h * (b1 * k1[i] + b3 * k3[i] + b4 * k4[i] + b5 * k5[i] + b6 * k6[i]); odef(t + h, yn, k7);
      double err = 0; for (i = 0; i < ode_n; i++) { double sc = hp + hp * fmax(fabs(y[i]), fabs(yn[i])); double e = h * (e1 * k1[i] + e3 * k3[i] + e4 * k4[i] + e5 * k5[i] + e6 * k6[i] + e7 * k7[i]) / sc; err += e * e; }
      err = sqrt(err / ode_n);
      if (!isfinite(err)) { char b[120]; snprintf(b, sizeof b, "Numerical instability: the solution became non-finite near t = %.6g", t); fail(3, b); }
      if (err <= 1) { t += h; memcpy(y, yn, sizeof(double) * (size_t)ode_n); memcpy(k1, k7, sizeof k1); steps++; hmin = fmin(hmin, h); hmax = fmax(hmax, h); ostore(t, y, t >= t1);
        if (refkind == 1) maxerr = fmax(maxerr, fabs(y[0] - evald(ref, ode_t, t))); else if (refkind == 2) { for (int q = 0; q < ode_n; q++) symval[ode_v[q]] = y[q]; maxerr = fmax(maxerr, fabs(evald(ref, ode_t, t) - H0)); } }
      else rej++;
      double fac = err > 0 ? 0.9 * pow(err, -0.2) : 5; if (fac > 5) fac = 5; if (fac < 0.2) fac = 0.2; h *= fac;
      if (h < 1e-14 * fmax(1, fabs(t))) { char b[140]; snprintf(b, sizeof b, "Step size underflow near t = %.6g: the solution may be singular or the problem stiff; no result reported", t); fail(3, b); }
    }
  } else {
    if (!(hp > 0)) fail(1, "Step size must be positive");
    double ns = ceil((t1 - t0) / hp - 1e-9); if (ns > MAXSTEPS) fail(1, "Too many steps (limit 2,000,000): increase the step size");
    long N_ = (long)ns; double h = (t1 - t0) / (double)N_, k1[MAXS], k2[MAXS], k3[MAXS], k4[MAXS], yt[MAXS], yprev[MAXS]; hmin = hmax = h;
    ostride = N_ > OCAP ? (int)(N_ / OCAP) + 1 : 1;
    for (long s = 1; s <= N_; s++) {
      double tn = t0 + (double)(s - 1) * h; int i;
      if (meth == 0) { odef(tn, y, k1); for (i = 0; i < ode_n; i++) y[i] += h * k1[i]; }
      else if (meth == 1) { odef(tn, y, k1); for (i = 0; i < ode_n; i++) yt[i] = y[i] + h * k1[i]; odef(tn + h, yt, k2); for (i = 0; i < ode_n; i++) y[i] += h / 2 * (k1[i] + k2[i]); }
      else if (meth == 2) { odef(tn, y, k1); for (i = 0; i < ode_n; i++) yt[i] = y[i] + h / 2 * k1[i]; odef(tn + h / 2, yt, k2); for (i = 0; i < ode_n; i++) yt[i] = y[i] + h / 2 * k2[i]; odef(tn + h / 2, yt, k3); for (i = 0; i < ode_n; i++) yt[i] = y[i] + h * k3[i]; odef(tn + h, yt, k4); for (i = 0; i < ode_n; i++) y[i] += h / 6 * (k1[i] + 2 * k2[i] + 2 * k3[i] + k4[i]); }
      else { double c[MAXS], y1[MAXS]; int bdf = meth == 5 && s > 1;
        for (i = 0; i < ode_n; i++) { c[i] = bdf ? (4 * y[i] - yprev[i]) / 3 : y[i]; y1[i] = y[i]; }
        if (newton_imp(tn + h, c, bdf ? 2 * h / 3 : h, y1) < 0) { char b[140]; snprintf(b, sizeof b, "Newton iteration did not converge at t = %.6g; try a smaller step", tn + h); fail(3, b); }
        memcpy(yprev, y, sizeof yprev); memcpy(y, y1, sizeof(double) * (size_t)ode_n); }
      for (i = 0; i < ode_n; i++) if (!isfinite(y[i])) { char b[160]; snprintf(b, sizeof b, "Numerical instability: the solution became non-finite near t = %.6g (step too large for this method?)", tn + h); fail(3, b); }
      steps++; t = t0 + (double)s * h; ostore(t, y, s == N_);
      if (refkind == 1) maxerr = fmax(maxerr, fabs(y[0] - evald(ref, ode_t, t))); else if (refkind == 2) { for (int q = 0; q < ode_n; q++) symval[ode_v[q]] = y[q]; maxerr = fmax(maxerr, fabs(evald(ref, ode_t, t) - H0)); }
    }
  }
  double ymax0 = 0, ymax1 = 0; for (int k = 0; k < on_; k++) for (int i = 0; i < ode_n; i++) { if (k == 0) ymax0 = fmax(ymax0, fabs(out_y[0][i])); ymax1 = fmax(ymax1, fabs(out_y[k][i])); }
  int blew = ymax1 > 1e10 * (1 + ymax0);
  static const char *MN[] = { "explicit Euler (order 1, fixed step)", "improved Euler / Heun (order 2, fixed step)", "classical Runge-Kutta RK4 (order 4, fixed step)", "adaptive Dormand-Prince RK45 (order 5(4), error control)", "implicit backward Euler (order 1, A-stable, Newton)", "implicit BDF2 (order 2, A-stable, Newton)" };
  g_op = "ode"; g_numeric = 1; g_method = MN[meth]; cbegin(); char b[40];
  for (int i = 0; i < ode_n; i++) { fmtd(y[i], b); ct("%s%s(%.10g) = %s", i ? ", " : "", syms[ode_v[i]], t1, b); cl("%s%s(%.10g) = %s", i ? ",\\quad " : "", syms[ode_v[i]], t1, b); }
  if (meth == 3) notef("%ld accepted and %ld rejected steps, h from %.3g to %.3g, %ld function evaluations, tolerance %.1g.", steps, rej, hmin, hmax, ode_nf, hp);
  else notef("%ld steps of h = %.6g, %ld function evaluations.", steps, hmin, ode_nf);
  if (blew) note("Warning: the solution grew by more than 10 orders of magnitude. This is likely numerical instability (for example a stiff problem with an explicit method); try beuler/bdf2, rk45 or a smaller step.");
  if (refkind == 1) { notef("Max |numerical - exact| for %s over the run = %.3g.", syms[ode_v[0]], maxerr); g_err = maxerr; }
  if (refkind == 2) { notef("Conserved-quantity drift max |H - H0| = %.3g (H0 = %.10g).", maxerr, H0); g_err = maxerr; }
  dput("{\"kind\":\"ode\",\"xlabel\":\"%s\",\"labels\":[", syms[ode_t]); for (int i = 0; i < ode_n; i++) dput("%s\"%s\"", i ? "," : "", syms[ode_v[i]]);
  dput("],\"x\":["); for (int k = 0; k < on_; k++) { if (k) dput(","); dnum(out_t[k]); } dput("],\"ys\":[");
  for (int i = 0; i < ode_n; i++) { dput(i ? ",[" : "["); for (int k = 0; k < on_; k++) { if (k) dput(","); dnum(out_y[k][i]); } dput("]"); }
  dput("]");
  if (refkind == 1) { dput(",\"exact\":["); for (int k = 0; k < on_; k++) { if (k) dput(","); dnum(evald(ref, ode_t, out_t[k])); } dput("]"); }
  dput(",\"steps\":%ld,\"fevals\":%ld,\"maxerr\":", steps, ode_nf); dnum(refkind ? maxerr : NAN); dput("}");
  return mkstr("ode");
}
/* constant-coefficient linear ODEs (order 1 or 2) with constant forcing: exact closed form */
static N *dsolve_(N **a, int n) {
  g_op = "dsolve";
  NARG(3, 4);
  if (a[0]->k != K_VEC || a[0]->n < 2 || a[0]->n > 3) fail(1, "dsolve([a, b, c], t, [y0, y0']) solves a*y'' + b*y' + c*y = d (or [a, b] for a*y' + b*y = d)");
  for (int i = 0; i < a[0]->n; i++) if (a[0]->a[i]->k != K_NUM) fail(2, "Symbolic solutions need exact numeric (rational) coefficients");
  int t = needsym(a[1]); N *ic = a[2]; N *d = n == 4 ? a[3] : ZERO; if (d->k != K_NUM) fail(2, "Only constant forcing is supported symbolically; use odesolve for other right-hand sides");
  N *T = sym(t), *res; g_op = "dsolve";
  if (a[0]->n == 2) {
    N *A = a[0]->a[0], *B = a[0]->a[1]; if (iszero(A)) fail(1, "The leading coefficient must be nonzero");
    N *y0 = ic->k == K_VEC ? ic->a[0] : ic; if (y0->k != K_NUM) fail(2, "Initial values must be exact numbers");
    if (iszero(B)) res = add2(y0, mul3(d, inv(A), T));
    else { N *yp = mul2(d, inv(B)); res = add2(yp, mul2(sub(y0, yp), pw(mk(K_E), mul3(neg(B), inv(A), T)))); }
    g_method = "first-order linear ODE: integrating factor (exact)";
  } else {
    N *A = a[0]->a[0], *B = a[0]->a[1], *C = a[0]->a[2];
    if (iszero(A)) fail(1, "The leading coefficient must be nonzero");
    if (ic->k != K_VEC || ic->n != 2 || ic->a[0]->k != K_NUM || ic->a[1]->k != K_NUM) fail(1, "Give [y(0), y'(0)] as exact numbers");
    if (iszero(C) && !iszero(d)) fail(2, "Constant forcing with c = 0 (resonant particular solution) needs a future capability");
    N *X = sub(ic->a[0], iszero(C) ? ZERO : mul2(d, inv(C))), *V = ic->a[1], *xp = iszero(C) ? ZERO : mul2(d, inv(C));
    N *disc = sub(mul2(B, B), mul3(num(4, 1), A, C)); N *al_ = mul2(neg(B), inv(mul2(num(2, 1), A)));
    double dv = nv(disc);
    if (dv < 0) { N *be = mul2(pw(neg(disc), num(1, 2)), inv(mul2(num(2, 1), A)));
      N *C2 = mul2(sub(V, mul2(al_, X)), inv(be));
      res = add2(xp, mul2(pw(mk(K_E), mul2(al_, T)), add2(mul2(X, fnc(F_COS, mul2(be, T))), mul2(C2, fnc(F_SIN, mul2(be, T)))))); g_method = "constant-coefficient linear ODE: complex characteristic roots (underdamped), exact"; }
    else if (dv == 0) { res = add2(xp, mul2(add2(X, mul2(sub(V, mul2(al_, X)), T)), pw(mk(K_E), mul2(al_, T)))); g_method = "constant-coefficient linear ODE: repeated characteristic root (critically damped), exact"; }
    else { N *sq = mul2(pw(disc, num(1, 2)), inv(mul2(num(2, 1), A))), *r1 = add2(al_, sq), *r2 = sub(al_, sq);
      N *C2 = mul2(sub(V, mul2(r1, X)), inv(sub(r2, r1))), *C1 = sub(X, C2);
      res = add2(xp, add2(mul2(C1, pw(mk(K_E), mul2(r1, T))), mul2(C2, pw(mk(K_E), mul2(r2, T))))); g_method = "constant-coefficient linear ODE: real characteristic roots (overdamped), exact"; }
    double rs = 0; for (int k = 1; k <= 3; k++) { double tt = 0.37 * k; N *r = add2(add2(mul2(A, D(D(res, t), t)), mul2(B, D(res, t))), sub(mul2(C, res), d)); rs = fmax(rs, fabs(evald(r, t, tt))); }
    if (rs > 1e-9) fail(1, "Internal check failed: the closed form did not satisfy the ODE; no result reported");
    note("Verified by substitution into the ODE and the initial conditions.");
  }
  return res;
}
static void thomas(int n, double *lo, double *di, double *up, double *r) { /* solves in place, r becomes x */
  for (int i = 1; i < n; i++) { double m = lo[i] / di[i - 1]; di[i] -= m * up[i - 1]; r[i] -= m * r[i - 1]; }
  r[n - 1] /= di[n - 1]; for (int i = n - 2; i >= 0; i--) r[i] = (r[i] - up[i] * r[i + 1]) / di[i];
}
#define GMAX 20001
static double G1[GMAX], G2[GMAX], G3[GMAX], G4[GMAX], G5[GMAX], G6[GMAX];
static N *bvp_(N **a, int n) {
  g_op = "bvp";
  NARG(8, 9); /* bvp(f, [y, yp], x, a, b, ya, yb, N, exact) for y'' = f(x, y, y') with Dirichlet ends */
  N *f = a[0]; if (a[1]->k != K_VEC || a[1]->n != 2) fail(1, "Name the unknown and its derivative: bvp(f, [y, yp], x, a, b, ya, yb, N)");
  int y = needsym(a[1]->a[0]), yp = needsym(a[1]->a[1]), x = needsym(a[2]); int okv[3] = { y, yp, x }; chkfree(f, okv, 3);
  double xa = creal(zval(a[3])), xb = creal(zval(a[4])), ya = creal(zval(a[5])), yb = creal(zval(a[6])); int Nn = needint(a[7], 4, GMAX - 1);
  N *ex = n == 9 ? a[8] : NULL; if (ex) { int ok2[1] = { x }; chkfree(ex, ok2, 1); }
  double h = (xb - xa) / Nn; int m = Nn - 1; double *Y = G1, *lo = G2, *di = G3, *up = G4, *r = G5;
  for (int i = 0; i <= Nn; i++) Y[i] = ya + (yb - ya) * i / Nn;
  int it, conv = 0; double rn = 0;
  for (it = 1; it <= 60; it++) {
    for (int i = 1; i <= m; i++) {
      double xi = xa + i * h, yy = Y[i], dd = (Y[i + 1] - Y[i - 1]) / (2 * h);
      symval[y] = yy; symval[yp] = dd; double fv = evald(f, x, xi);
      double e1 = 1e-7 * fmax(1, fabs(yy)); symval[y] = yy + e1; double fy = (evald(f, x, xi) - fv) / e1; symval[y] = yy;
      double e2 = 1e-7 * fmax(1, fabs(dd)); symval[yp] = dd + e2; double fd = (evald(f, x, xi) - fv) / e2;
      r[i - 1] = -((Y[i - 1] - 2 * yy + Y[i + 1]) / (h * h) - fv);
      lo[i - 1] = 1 / (h * h) + fd / (2 * h); di[i - 1] = -2 / (h * h) - fy; up[i - 1] = 1 / (h * h) - fd / (2 * h);
      numfin(fv + fy + fd, "the right-hand side");
    }
    rn = 0; for (int i = 0; i < m; i++) rn = fmax(rn, fabs(r[i]));
    thomas(m, lo, di, up, r); double dn = 0; for (int i = 1; i <= m; i++) { Y[i] += r[i - 1]; dn = fmax(dn, fabs(r[i - 1])); }
    for (int i = 1; i <= m; i++) numfin(Y[i], "the Newton iterate");
    if (dn < 1e-12 * (1 + fabs(Y[Nn / 2]))) { conv = 1; break; }
  }
  if (!conv) fail(3, "Newton's method did not converge for this boundary value problem (60 iterations); no solution reported. Try a better-posed problem or more grid points");
  double maxerr = 0; if (ex) for (int i = 0; i <= Nn; i++) maxerr = fmax(maxerr, fabs(Y[i] - evald(ex, x, xa + i * h)));
  g_op = "bvp"; g_numeric = 1; g_method = "finite differences (2nd-order central) + Newton's method, tridiagonal (Thomas) solves"; cbegin(); char b[40];
  ct("%s(%.10g) = %s", syms[y], xa + (Nn / 2) * h, fmtd(Y[Nn / 2], b)); cl("%s(%.10g) = %s", syms[y], xa + (Nn / 2) * h, b);
  notef("%d intervals (h = %.4g), Newton converged in %d iterations, final residual %.3g.", Nn, h, it, rn);
  if (ex) { notef("Max |numerical - exact| = %.3g.", maxerr); g_err = maxerr; }
  int st = Nn > 1500 ? Nn / 1500 + 1 : 1;
  dput("{\"kind\":\"bvp\",\"xlabel\":\"%s\",\"labels\":[\"%s\"],\"x\":[", syms[x], syms[y]); for (int i = 0, k = 0; i <= Nn; i += st, k++) { if (k) dput(","); dnum(xa + i * h); }
  dput("],\"ys\":[["); for (int i = 0, k = 0; i <= Nn; i += st, k++) { if (k) dput(","); dnum(Y[i]); } dput("]]");
  if (ex) { dput(",\"exact\":["); for (int i = 0, k = 0; i <= Nn; i += st, k++) { if (k) dput(","); dnum(evald(ex, x, xa + i * h)); } dput("]"); }
  dput(",\"iterations\":%d,\"maxerr\":", it); dnum(ex ? maxerr : NAN); dput("}");
  return mkstr("bvp");
}
/* heat(alpha, L, T, f0, x, t, nx, nt[, exact(x, t)]): u_t = alpha u_xx, u(0,t) = u(L,t) = 0, Crank-Nicolson
   wave(c, L, T, f, g, x, t, nx, nt[, exact]): u_tt = c^2 u_xx, fixed ends, explicit leapfrog (CFL checked) */
static void snap(int k, int nx, double *u, double tt) { if (k) dput(","); dput("{\"t\":"); dnum(tt); dput(",\"u\":["); for (int i = 0; i <= nx; i++) { if (i) dput(","); dnum(u[i]); } dput("]}"); }
static N *pde1(const char *nm, N **a, int n) {
  int wave = !strcmp(nm, "wave"), base = wave ? 1 : 0;
  NARG(8 + base, 9 + base);
  double k = creal(zval(a[0])), L = creal(zval(a[1])), T = creal(zval(a[2]));
  N *f = a[3], *g = wave ? a[4] : NULL; int x = needsym(a[4 + base]), t = needsym(a[5 + base]); int nx = needint(a[6 + base], 4, 4000), nt = needint(a[7 + base], 1, 1000000);
  N *ex = n == 9 + base ? a[8 + base] : NULL; int okv[2] = { x, t }; chkfree(f, okv, 2); if (g) chkfree(g, okv, 2); if (ex) chkfree(ex, okv, 2);
  if ((double)nx * nt > 4e8) fail(1, "Grid too large (nx*nt limit 4e8)");
  if (!(k > 0 && L > 0 && T > 0)) fail(1, "Coefficient, length and duration must be positive");
  double dx = L / nx, dt = T / nt, *u = G1, *v = G2, *w = G3; double maxerr = 0; int ns = 0;
  for (int i = 0; i <= nx; i++) u[i] = evald(f, x, i * dx);
  u[0] = u[nx] = 0;
  dput("{\"kind\":\"pde1\",\"xlabel\":\"%s\",\"x\":[", syms[x]); for (int i = 0; i <= nx; i++) { if (i) dput(","); dnum(i * dx); } dput("],\"snaps\":[");
  int every = nt / 5 > 0 ? nt / 5 : 1; snap(ns++, nx, u, 0);
  if (!wave) {
    double r = k * dt / (dx * dx); int m = nx - 1; double *lo = G4, *di = G5, *up = G6;
    for (int s = 1; s <= nt; s++) {
      for (int i = 1; i <= m; i++) { v[i - 1] = r / 2 * u[i - 1] + (1 - r) * u[i] + r / 2 * u[i + 1]; lo[i - 1] = -r / 2; di[i - 1] = 1 + r; up[i - 1] = -r / 2; }
      thomas(m, lo, di, up, v); for (int i = 1; i <= m; i++) u[i] = v[i - 1];
      if (ex) { symval[t] = s * dt; for (int i = 0; i <= nx; i++) maxerr = fmax(maxerr, fabs(u[i] - evald(ex, x, i * dx))); }
      if (s % every == 0 || s == nt) snap(ns++, nx, u, s * dt);
    }
    g_method = "Crank-Nicolson finite differences (2nd order in x and t, unconditionally stable), Dirichlet u = 0 at both ends";
    notef("nx = %d, nt = %d, dx = %.4g, dt = %.4g, r = alpha*dt/dx^2 = %.3g.", nx, nt, dx, dt, r);
  } else {
    double c2 = (k * dt / dx) * (k * dt / dx);
    if (c2 > 1 + 1e-12) { char b[200]; snprintf(b, sizeof b, "Unstable grid: the CFL number c*dt/dx = %.3g exceeds 1; increase nt to at least %d", sqrt(c2), (int)ceil(T * k / dx)); fail(3, b); }
    for (int i = 1; i < nx; i++) v[i] = u[i] + dt * evald(g, x, i * dx) + c2 / 2 * (u[i - 1] - 2 * u[i] + u[i + 1]);
    v[0] = v[nx] = 0;
    for (int s = 1; s <= nt; s++) {
      if (s > 1) { for (int i = 1; i < nx; i++) w[i] = 2 * v[i] - u[i] + c2 * (v[i - 1] - 2 * v[i] + v[i + 1]); w[0] = w[nx] = 0; for (int i = 0; i <= nx; i++) { u[i] = v[i]; v[i] = w[i]; } }
      double *cur = s == 1 ? v : v;
      if (ex) { symval[t] = s * dt; for (int i = 0; i <= nx; i++) maxerr = fmax(maxerr, fabs(cur[i] - evald(ex, x, i * dx))); }
      if (s % every == 0 || s == nt) snap(ns++, nx, cur, s * dt);
      for (int i = 0; i <= nx; i++) numfin(cur[i], "the solution");
    }
    for (int i = 0; i <= nx; i++) u[i] = v[i];
    g_method = "explicit leapfrog finite differences (2nd order, CFL-limited), fixed ends u = 0";
    notef("nx = %d, nt = %d, CFL number %.3g.", nx, nt, sqrt(c2));
  }
  dput("]");
  if (ex) { dput(",\"exact\":["); symval[t] = T; for (int i = 0; i <= nx; i++) { if (i) dput(","); dnum(evald(ex, x, i * dx)); } dput("],\"maxerr\":"); dnum(maxerr); notef("Max |numerical - exact| over all grid points and steps = %.3g.", maxerr); g_err = maxerr; }
  dput("}");
  g_op = wave ? "wave" : "heat"; g_numeric = 1; cbegin(); char b[40];
  ct("u(%.6g, %.6g) = %s", (nx / 2) * dx, T, fmtd(u[nx / 2], b)); cl("u(%.6g,\\ %.6g) = %s", (nx / 2) * dx, T, b);
  return mkstr("pde");
}
/* laplace2d(top, bottom, left, right, x, y, n[, exact]) on the unit square, SOR */
static N *laplace2d(N **a, int n) {
  NARG(7, 8); int x = needsym(a[4]), y = needsym(a[5]), m = needint(a[6], 4, 200); N *ex = n == 8 ? a[7] : NULL; int okv[2] = { x, y };
  for (int i = 0; i < 4; i++) chkfree(a[i], okv, 2); if (ex) chkfree(ex, okv, 2);
  static double U[201][201]; double h = 1.0 / m;
  for (int i = 0; i <= m; i++) for (int j = 0; j <= m; j++) U[i][j] = 0;
  for (int i = 0; i <= m; i++) { symval[y] = 1; U[i][m] = evald(a[0], x, i * h); symval[y] = 0; U[i][0] = evald(a[1], x, i * h); }
  for (int j = 1; j < m; j++) { symval[x] = 0; U[0][j] = evald(a[2], y, j * h); symval[x] = 1; U[m][j] = evald(a[3], y, j * h); }
  double w = 2 / (1 + sin(M_PI * h)), dmax = 0; int it;
  for (it = 1; it <= 50000; it++) { dmax = 0;
    for (int i = 1; i < m; i++) for (int j = 1; j < m; j++) { double nu = 0.25 * (U[i - 1][j] + U[i + 1][j] + U[i][j - 1] + U[i][j + 1]), d = w * (nu - U[i][j]); U[i][j] += d; if (fabs(d) > dmax) dmax = fabs(d); }
    if (!isfinite(dmax)) fail(3, "SOR iteration became non-finite; no solution reported");
    if (dmax < 1e-12) break; }
  if (it > 50000) fail(3, "SOR did not converge in 50,000 iterations; no solution reported");
  double res = 0; for (int i = 1; i < m; i++) for (int j = 1; j < m; j++) res = fmax(res, fabs(U[i - 1][j] + U[i + 1][j] + U[i][j - 1] + U[i][j + 1] - 4 * U[i][j]) / (h * h));
  double maxerr = 0; if (ex) for (int i = 0; i <= m; i++) for (int j = 0; j <= m; j++) { symval[y] = j * h; maxerr = fmax(maxerr, fabs(U[i][j] - evald(ex, x, i * h))); }
  g_op = "laplace2d"; g_numeric = 1; g_method = "5-point finite differences, successive over-relaxation (optimal omega)"; cbegin(); char b[40];
  ct("u(0.5, 0.5) = %s", fmtd(U[m / 2][m / 2], b)); cl("u(0.5,\\ 0.5) = %s", b);
  notef("%d x %d grid, %d SOR iterations (omega = %.4f), max discrete residual %.3g.", m, m, it, w, res); if (ex) { notef("Max |numerical - exact| = %.3g.", maxerr); g_err = maxerr; }
  dput("{\"kind\":\"grid\",\"n\":%d,\"z\":[", m); for (int j = 0; j <= m; j++) for (int i = 0; i <= m; i++) { if (i || j) dput(","); dnum(U[i][j]); } dput("]");
  if (ex) { dput(",\"maxerr\":"); dnum(maxerr); } dput(",\"iterations\":%d}", it);
  return mkstr("grid");
}
