/* v0.6.2: numerical methods, optimisation, probability & statistics, visualisation grids.
   Included by cas.c after num_tr.inc; reuses the parser, evald, symbolic D(), quad() (Gauss-Kronrod), polyroots, Mat/minv. */
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#define NV MAXS
#define DMAX 20000
#define HMAX 2000
static double getr(N *e) { zc z = zval(e); if (cimag(z) != 0) fail(1, "A real number is needed here"); return creal(z); }
static int getd(N *v, double *x, int maxn, const char *what) {
  if (v->k != K_VEC || v->n < 1) { char b[120]; snprintf(b, sizeof b, "%s must be a list [x1, x2, ...]", what); fail(1, b); }
  if (v->n > maxn) { char b[120]; snprintf(b, sizeof b, "%s: too many values (limit %d)", what, maxn); fail(1, b); }
  for (int i = 0; i < v->n; i++) x[i] = getr(v->a[i]);
  return v->n;
}
static int isnone(N *e) { return (e->k == K_VEC && e->n == 0) || (isnum(e) && nv(e) == 0); }
static const char *sname(N *e) { return e->k == K_SYM ? syms[e->p] : "?"; }
static int nvar, vv[NV];
static int getvs(N *V) { int n = V->k == K_VEC ? V->n : 1; if (n < 1 || n > NV) fail(1, "Give 1 to 8 variables"); for (int i = 0; i < n; i++) vv[i] = needsym(V->k == K_VEC ? V->a[i] : V); nvar = n; return n; }
static void chkvars(N *e) { chkfree(e, vv, nvar); }
static double fat(N *f, const double *x) { for (int i = 0; i < nvar; i++) symval[vv[i]] = x[i]; return evald(f, -1, 0); }
static void getpt(N *X, double *x, const char *what) { int n = X->k == K_VEC ? X->n : 1; if (n != nvar) { char b[120]; snprintf(b, sizeof b, "%s needs one value per variable", what); fail(1, b); } for (int i = 0; i < n; i++) x[i] = getr(X->k == K_VEC ? X->a[i] : X); }
static double hx[HMAX], hy[HMAX], hz[HMAX], hp1[HMAX]; static int hn;
static void hpush(double x, double y, double z) { if (hn < HMAX) { hx[hn] = x; hy[hn] = y; hz[hn] = z; hn++; } }
static void darr(const char *key, const double *v, int n) { dput(",\"%s\":[", key); for (int i = 0; i < n; i++) { if (i) dput(","); dnum(v[i]); } dput("]"); }
static double lg10(double v) { v = fabs(v); return v > 1e-300 ? log10(v) : -300; }
static void tolit(N **a, int n, int k, double *tol, int *maxit, double dt, int dm) { *tol = n > k ? getr(a[k]) : dt; *maxit = n > k + 1 ? needint(a[k + 1], 1, 1000000) : dm; if (!(*tol > 0)) fail(1, "The tolerance must be positive"); }
static double obsorder(const double *x, int n, double xs) { /* observed order from the last three useful errors */
  double p = NAN; for (int k = 2; k < n; k++) { double e0 = fabs(x[k - 2] - xs), e1 = fabs(x[k - 1] - xs), e2 = fabs(x[k] - xs); if (e2 > 1e-14 * (1 + fabs(xs)) && e1 > e2 && e0 > e1) p = log(e2 / e1) / log(e1 / e0); }
  return p;
}
static char *f15(double x, char *b) { if (x == 0 || fabs(x) < 1e-300) x = 0; snprintf(b, 40, "%.15g", x); if (!strcmp(b, "-0")) strcpy(b, "0"); return b; }

/* ---------------- root finding ---------------- */
static N *fzero_(N **a, int n) {
  g_op = "numerics"; NARG(4, 7); N *f = a[0]; vv[0] = needsym(a[1]); nvar = 1; chkvars(f);
  const char *m = sname(a[2]); int meth = !strcmp(m, "bisect") ? 0 : !strcmp(m, "newton") ? 1 : !strcmp(m, "secant") ? 2 : !strcmp(m, "brent") ? 3 : -1;
  if (meth < 0) fail(1, "Method must be bisect, newton, secant or brent");
  if (meth != 1 && n < 5) fail(1, "This method needs two starting values: fzero(f, x, method, a, b[, tol, maxit])");
  double A = getr(a[3]), B = meth == 1 ? (n > 4 ? getr(a[4]) : A) : getr(a[4]), tol; int maxit;
  tolit(a, n, 5, &tol, &maxit, 1e-14, meth == 0 ? 200 : 100);
  int V = vv[0]; double x = NAN, fxv = NAN; int it = 0, conv = 0; hn = 0; const char *crit = "";
#define FX(t) evald(f, V, (t))
  if (meth == 0 || meth == 3) {
    double fa = FX(A), fb = FX(B); if (!isfinite(fa) || !isfinite(fb)) fail(3, "f is not finite at an end of the bracket");
    if (fa * fb > 0) fail(1, "f(a) and f(b) must have opposite signs (no sign change in the bracket)");
    if (fa == 0) { x = A; fxv = 0; conv = 1; } else if (fb == 0) { x = B; fxv = 0; conv = 1; }
    else if (meth == 0) {
      for (it = 1; it <= maxit; it++) { double c = A + (B - A) / 2, fc = FX(c); hpush(c, fc, B - A); x = c; fxv = fc;
        if (fc == 0 || (B - A) / 2 <= tol * (1 + fabs(c))) { conv = 1; crit = "half bracket width <= tol*(1+|x|)"; break; }
        if ((fc < 0) == (fa < 0)) { A = c; fa = fc; } else { B = c; fb = fc; } }
    } else { /* Brent (Brent 1973; zbrent form) */
      double c = B, fc = fb, d = B - A, e = d;
      for (it = 1; it <= maxit; it++) {
        if ((fb > 0 && fc > 0) || (fb < 0 && fc < 0)) { c = A; fc = fa; e = d = B - A; }
        if (fabs(fc) < fabs(fb)) { A = B; B = c; c = A; fa = fb; fb = fc; fc = fa; }
        double t1 = 2 * 2.2e-16 * fabs(B) + 0.5 * tol, xm = 0.5 * (c - B); x = B; fxv = fb; hpush(B, fb, fabs(xm));
        if (fabs(xm) <= t1 || fb == 0) { conv = 1; crit = "bracket half-width <= 2 eps|x| + tol/2"; break; }
        if (fabs(e) >= t1 && fabs(fa) > fabs(fb)) { double s = fb / fa, p, q, r;
          if (A == c) { p = 2 * xm * s; q = 1 - s; } else { q = fa / fc; r = fb / fc; p = s * (2 * xm * q * (q - r) - (B - A) * (r - 1)); q = (q - 1) * (r - 1) * (s - 1); }
          if (p > 0) q = -q; p = fabs(p);
          if (2 * p < fmin(3 * xm * q - fabs(t1 * q), fabs(e * q))) { e = d; d = p / q; } else { d = xm; e = d; } }
        else { d = xm; e = d; }
        A = B; fa = fb; B += fabs(d) > t1 ? d : (xm >= 0 ? t1 : -t1); fb = FX(B); if (!isfinite(fb)) fail(3, "f became non-finite during Brent iteration"); }
    }
  } else if (meth == 1) {
    N *df = D(f, V); x = A;
    for (it = 1; it <= maxit; it++) { double fv = FX(x), dv = evald(df, V, x); fxv = fv; hpush(x, fv, 0);
      if (!isfinite(fv) || !isfinite(dv)) fail(3, "Newton iteration produced a non-finite value; no root reported");
      if (fv == 0) { conv = 1; crit = "f(x) = 0 exactly"; break; }
      if (dv == 0) { char b[160]; snprintf(b, sizeof b, "Newton's method stopped: f'(x) = 0 at x = %.10g; try another starting point", x); fail(3, b); }
      double dx = fv / dv; x -= dx; if (fabs(dx) <= tol * (1 + fabs(x))) { fxv = FX(x); hpush(x, fxv, 0); conv = 1; crit = "|dx| <= tol*(1+|x|)"; break; } }
  } else {
    double x0 = A, x1 = B, f0 = FX(x0), f1 = FX(x1); hpush(x0, f0, 0);
    for (it = 1; it <= maxit; it++) { hpush(x1, f1, 0); x = x1; fxv = f1;
      if (f1 == 0) { conv = 1; crit = "f(x) = 0 exactly"; break; }
      if (f1 == f0) fail(3, "Secant method stopped: equal function values (zero slope)");
      double x2 = x1 - f1 * (x1 - x0) / (f1 - f0); x0 = x1; f0 = f1; x1 = x2; f1 = FX(x1);
      if (!isfinite(x1) || !isfinite(f1)) fail(3, "Secant iteration produced a non-finite value; no root reported");
      if (fabs(x1 - x0) <= tol * (1 + fabs(x1))) { x = x1; fxv = f1; hpush(x1, f1, 0); conv = 1; crit = "|dx| <= tol*(1+|x|)"; break; } }
  }
#undef FX
  if (!conv) { char b[220]; snprintf(b, sizeof b, "No convergence in %d iterations (last x = %.12g, f(x) = %.3g); no root is reported. Increase maxit, loosen tol or change the start", maxit, x, fxv); fail(3, b); }
  static const char *MN[] = { "bisection (linear convergence, guaranteed with a sign change)", "Newton-Raphson with the symbolic derivative (quadratic convergence near a simple root)", "secant method (superlinear, order about 1.618)", "Brent's method (bisection + secant + inverse quadratic interpolation)" };
  g_numeric = 1; g_method = MN[meth]; cbegin(); char b[40]; f15(x, b); ct("%s = %s", syms[V], b); cl("%s \\approx %s", syms[V], b);
  double po = obsorder(hx, hn, x); g_err = fabs(fxv);
  notef("Converged in %d iterations (%s, tol %.1g); residual |f(x)| = %.3g.", it, crit, tol, fabs(fxv));
  if (isfinite(po)) notef("Observed order of convergence about %.2f.", po);
  for (int i = 0; i < hn; i++) { hz[i] = lg10(hy[i]); hp1[i] = i; }
  dput("{\"kind\":\"iter\",\"xlabel\":\"iteration\",\"labels\":[\"log10 |f(x_k)|\"],\"x\":["); for (int i = 0; i < hn; i++) { if (i) dput(","); dnum(hp1[i]); } dput("],\"ys\":[[");
  for (int i = 0; i < hn; i++) { if (i) dput(","); dnum(hz[i]); } dput("]]"); darr("xk", hx, hn); darr("fk", hy, hn);
  dput(",\"root\":"); dnum(x); dput(",\"residual\":"); dnum(fabs(fxv)); dput(",\"iterations\":%d,\"order\":", it); dnum(po); dput(",\"converged\":true}");
  return mkstr("root");
}
static N *proots_(N **a, int n) {
  g_op = "numerics"; NARG(1, 1); static double c[64]; int m = getd(a[0], c, 41, "The coefficient list");
  while (m > 1 && c[0] == 0) { memmove(c, c + 1, sizeof(double) * (size_t)(m - 1)); m--; }
  int d = m - 1; if (d < 1) fail(1, "Give a polynomial of degree at least 1: proots([a_n, ..., a_1, a_0])");
  double lc[64]; for (int i = 0; i <= d; i++) lc[i] = c[d - i]; zc z[64]; polyroots(d, lc, z);
  double mx = 0; cbegin(); dput("{\"kind\":\"roots\",\"re\":["); char b[80];
  for (int k = 0; k < d; k++) { for (int it = 0; it < 3; it++) { zc p = 0, dp = 0; for (int i = d; i >= 0; i--) { dp = dp * z[k] + p; p = p * z[k] + lc[i]; } if (dp != 0) z[k] -= p / dp; } }
  for (int k = 0; k < d; k++) { dput("%s", k ? "," : ""); dnum(creal(z[k])); } dput("],\"im\":["); for (int k = 0; k < d; k++) { dput("%s", k ? "," : ""); dnum(cimag(z[k])); } dput("],\"residuals\":[");
  ct("roots = ["); cl("x \\in \\left\\{");
  for (int k = 0; k < d; k++) { zc p = 0; double s = 0; for (int i = d; i >= 0; i--) { p = p * z[k] + lc[i]; s = s * cabs(z[k]) + fabs(lc[i]); } double r = cabs(p) / (s > 0 ? s : 1); mx = fmax(mx, r); dput("%s", k ? "," : ""); dnum(cabs(p));
    fmtz(z[k], 1e-12 * (1 + cabs(z[k])), b); ct("%s%s", k ? ", " : "", b); cl("%s%s", k ? ",\\ " : "", b); }
  ct("]"); cl("\\right\\}"); dput("]}");
  g_numeric = 1; g_err = mx; g_method = "Durand-Kerner simultaneous iteration + Newton polishing (all complex roots)"; notef("Degree %d; max relative residual |p(r)|/sum|a_i||r|^i = %.3g.", d, mx);
  if (mx > 1e-8) note("Warning: a large residual suggests clustered or multiple roots; their accuracy is limited.");
  return mkstr("roots");
}
static N *nsolve_(N **a, int n) {
  g_op = "numerics"; NARG(3, 5); N *F = a[0]; int m = F->k == K_VEC ? F->n : 1; getvs(a[1]);
  if (m != nvar) fail(1, "Give as many equations as unknowns: nsolve([f1, f2], [x, y], [x0, y0])");
  N *fs[NV], *J[NV][NV]; for (int i = 0; i < m; i++) { fs[i] = F->k == K_VEC ? F->a[i] : F; chkvars(fs[i]); for (int j = 0; j < m; j++) J[i][j] = D(fs[i], vv[j]); }
  double x[NV], tol; int maxit; getpt(a[2], x, "The starting point"); tolit(a, n, 3, &tol, &maxit, 1e-12, 100);
  double fv[NV], nf = 0; hn = 0; int it, conv = 0, damp = 0;
  for (int i = 0; i < m; i++) { fv[i] = fat(fs[i], x); nf = fmax(nf, fabs(fv[i])); } numfin(nf, "F(x0)"); hpush(0, nf, 0);
  for (it = 1; it <= maxit; it++) {
    double A[MAXS][MAXS], r[MAXS]; for (int i = 0; i < m; i++) { r[i] = -fv[i]; for (int j = 0; j < m; j++) A[i][j] = fat(J[i][j], x); }
    lsolve_d(m, A, r); double lam = 1, xn[NV], fn[NV], nn = 0;
    for (int k = 0; k < 40; k++) { nn = 0; for (int i = 0; i < m; i++) xn[i] = x[i] + lam * r[i]; for (int i = 0; i < m; i++) { fn[i] = fat(fs[i], xn); nn = fmax(nn, fabs(fn[i])); } if (isfinite(nn) && nn <= (1 - 1e-4 * lam) * nf) break; lam /= 2; }
    if (lam < 1) damp++; double dx = 0; for (int i = 0; i < m; i++) { dx = fmax(dx, fabs(lam * r[i]) / (1 + fabs(xn[i]))); x[i] = xn[i]; fv[i] = fn[i]; } nf = nn; hpush(it, nf, lam);
    if (!isfinite(nf)) fail(3, "Newton iteration diverged (non-finite residual)");
    if (dx <= tol || nf == 0) { conv = 1; break; } }
  if (!conv) { char b[200]; snprintf(b, sizeof b, "Damped Newton did not converge in %d iterations (residual %.3g); no solution reported. Try another starting point", maxit, nf); fail(3, b); }
  if (nf > 1e-6) { char b[200]; snprintf(b, sizeof b, "Iteration stalled at residual %.3g (no root near this start, or a singular Jacobian); no solution reported", nf); fail(3, b); }
  g_numeric = 1; g_err = nf; g_method = "Newton's method with the symbolic Jacobian and backtracking (damped) line search"; cbegin(); char b[40];
  for (int i = 0; i < m; i++) { f15(x[i], b); ct("%s%s = %s", i ? ", " : "", syms[vv[i]], b); cl("%s%s = %s", i ? ",\\quad " : "", syms[vv[i]], b); }
  notef("Converged in %d iterations (%d damped); max residual |F(x)| = %.3g.", it, damp, nf);
  for (int i = 0; i < hn; i++) hz[i] = lg10(hy[i]);
  dput("{\"kind\":\"iter\",\"xlabel\":\"iteration\",\"labels\":[\"log10 max|F|\"]"); darr("x", hx, hn); dput(",\"ys\":[["); for (int i = 0; i < hn; i++) { if (i) dput(","); dnum(hz[i]); } dput("]]"); darr("solution", x, m); dput(",\"residual\":"); dnum(nf); dput(",\"iterations\":%d}", it);
  return mkstr("nsolve");
}
/* ---------------- quadrature ---------------- */
static N *quadn_(N **a, int n) {
  g_op = "numerics"; NARG(5, 6); N *f = a[0]; int V = needsym(a[1]); vv[0] = V; nvar = 1; chkvars(f);
  double A = getr(a[2]), B = getr(a[3]); const char *m = sname(a[4]); double tol = n > 5 ? getr(a[5]) : 1e-12, Iq = NAN, E = NAN; long nev = 0; int lev = 0;
  if (!(B > A)) fail(1, "Need a < b (finite limits; use integrate() for infinite ranges)");
  if (!strcmp(m, "gk")) { qF = f; qV = V; qmode = 0; int st = quad(A, B, &Iq, &E);
    if (st == 2) fail(3, "The integrand is not finite somewhere on the interval; no value reported (try tanhsinh for endpoint singularities)");
    if (st == 1) fail(3, "Adaptive Gauss-Kronrod did not reach the tolerance; no value reported");
    g_method = "adaptive Gauss-Kronrod 7/15 (shared with integrate)"; }
  else if (!strcmp(m, "tanhsinh")) { double c = (A + B) / 2, hw = (B - A) / 2, prev = NAN, h = 1, S;
    { double f0 = evald(f, V, c); if (!isfinite(f0)) fail(3, "The integrand is not finite at the midpoint"); S = f0 * M_PI / 2; nev = 1; }
    for (lev = 0; lev <= 12; lev++) { double add = 0; int step = lev ? 2 : 1;
      for (int j = 1; ; j += step) { double t = j * h; if (t > 6.5) break; double u = M_PI / 2 * sinh(t), ch = cosh(u), w = M_PI / 2 * cosh(t) / (ch * ch), dd = hw * 2 / (1 + exp(2 * u));
        if (!(w > 1e-300)) break; double x1 = B - dd, x2 = A + dd; if (!(x1 < B) && !(x2 > A)) break; double y1 = x1 < B ? evald(f, V, x1) : 0, y2 = x2 > A ? evald(f, V, x2) : 0; nev += 2;
        if (!isfinite(y1) || !isfinite(y2)) fail(3, "The integrand is not finite at an interior point; no value reported");
        add += w * (y1 + y2); }
      S += add; double In = hw * h * S; E = fabs(In - prev); Iq = In; prev = In; if (lev >= 3 && E <= tol * (1 + fabs(Iq))) break; h /= 2; }
    if (!(E <= fmax(tol, 1e-9) * (1 + fabs(Iq)))) { char b[160]; snprintf(b, sizeof b, "tanh-sinh did not converge (last change %.3g); no value reported", E); fail(3, b); }
    g_method = "tanh-sinh (double-exponential) quadrature, level halving"; }
  else if (!strcmp(m, "simpson")) { int N_ = n > 5 ? 2 * needint(a[5], 1, 500000) : 1000; double h = (B - A) / N_, s1 = evald(f, V, A) + evald(f, V, B), s2 = 0;
    for (int i = 1; i < N_; i++) s2 += (i & 1 ? 4 : 2) * evald(f, V, A + i * h); Iq = h / 3 * (s1 + s2); double I2 = 0; { double h2 = 2 * h; double t = evald(f, V, A) + evald(f, V, B); for (int i = 1; i < N_ / 2; i++) t += (i & 1 ? 4 : 2) * evald(f, V, A + i * h2); I2 = h2 / 3 * t; }
    if (!isfinite(Iq)) fail(3, "The integrand is not finite on the grid; no value reported"); E = fabs(Iq - I2) / 15; nev = N_ + 1; tol = 0;
    g_method = "composite Simpson rule with a Richardson (step-halving) error estimate"; }
  else fail(1, "Method must be gk, tanhsinh or simpson");
  g_numeric = 1; g_err = E; cbegin(); char b[40]; f15(Iq, b); ct("%s", b); cl("\\int_{%.10g}^{%.10g} \\approx %s", A, B, b);
  notef("Estimated error %.3g.", E); if (nev) notef("%ld function evaluations.", nev);
  dput("{\"kind\":\"quad\",\"value\":"); dnum(Iq); dput(",\"error\":"); dnum(E); dput("}"); return mkstr("quad");
}
/* ---------------- interpolation ---------------- */
static double XS[DMAX], YS[DMAX];
static void curve(int np, double x0, double x1, double (*g)(double, int), int nc, const char **labels, const char *xl) {
  dput(",\"xlabel\":\"%s\",\"labels\":[", xl); for (int k = 0; k < nc; k++) dput("%s\"%s\"", k ? "," : "", labels[k]);
  dput("],\"x\":["); for (int i = 0; i < np; i++) { if (i) dput(","); dnum(x0 + (x1 - x0) * i / (np - 1)); } dput("],\"ys\":[");
  for (int k = 0; k < nc; k++) { dput(k ? ",[" : "["); for (int i = 0; i < np; i++) { if (i) dput(","); dnum(g(x0 + (x1 - x0) * i / (np - 1), k)); } dput("]"); } dput("]");
}
static double ic_[64]; static int in_;
static double ipoly(double x, int k) { (void)k; double s = 0; for (int i = in_ - 1; i >= 0; i--) s = s * x + ic_[i]; return s; }
static N *interp_(N **a, int n) {
  g_op = "numerics"; NARG(2, 3); int m = getd(a[0], XS, 30, "x values"); if (getd(a[1], YS, 30, "y values") != m) fail(1, "x and y lists must have the same length");
  for (int i = 0; i < m; i++) for (int j = 0; j < i; j++) if (XS[i] == XS[j]) fail(1, "Interpolation nodes must be distinct");
  double dd[32] = { 0 }; for (int i = 0; i < m; i++) dd[i] = YS[i]; for (int j = 1; j < m; j++) for (int i = m - 1; i >= j; i--) dd[i] = (dd[i] - dd[i - 1]) / (XS[i] - XS[i - j]);
  for (int i = 0; i < m; i++) ic_[i] = 0; in_ = m; /* expand Newton form to monomials */
  double pc[32] = { 0 }; pc[0] = dd[m - 1]; int deg = 0;
  for (int k = m - 2; k >= 0; k--) { for (int i = deg + 1; i >= 1; i--) pc[i] = pc[i - 1] - XS[k] * pc[i]; pc[0] = -XS[k] * pc[0] + dd[k]; deg++; }
  for (int i = 0; i < m; i++) ic_[i] = pc[i];
  double maxr = 0; for (int i = 0; i < m; i++) maxr = fmax(maxr, fabs(ipoly(XS[i], 0) - YS[i]));
  cbegin(); char b[40]; int first = 1; ct("p(x) = "); cl("p(x) = ");
  for (int i = m - 1; i >= 0; i--) { double c = pc[i]; if (fabs(c) < 1e-13 * (1 + fabs(pc[m - 1]))) continue; fmtd(fabs(c), b);
    { int one = fabs(fabs(c) - 1) < 1e-15 && i; ct("%s%s%s", first ? (c < 0 ? "-" : "") : (c < 0 ? " - " : " + "), one ? "" : b, i ? (one ? (i > 1 ? "x^" : "x") : (i > 1 ? "*x^" : "*x")) : ""); } if (i > 1) ct("%d", i);
    cl("%s%s%s", first ? (c < 0 ? "-" : "") : (c < 0 ? " - " : " + "), (fabs(fabs(c) - 1) < 1e-15 && i) ? "" : b, i ? "x" : ""); if (i > 1) cl("^{%d}", i); first = 0; }
  if (first) { ct("0"); cl("0"); }
  if (n == 3) { double x0 = getr(a[2]); fmtd(ipoly(x0, 0), b); ct("; p(%.10g) = %s", x0, b); cl(",\\quad p(%.10g) = %s", x0, b); }
  g_numeric = 1; g_err = maxr; g_method = "Newton divided differences, expanded to monomial form"; notef("Degree %d; max |p(x_i) - y_i| at the nodes = %.3g.", m - 1, maxr);
  if (m > 10) note("Warning: high-degree interpolation can oscillate between nodes (Runge phenomenon); consider spline().");
  double lo = XS[0], hi = XS[0]; for (int i = 1; i < m; i++) { lo = fmin(lo, XS[i]); hi = fmax(hi, XS[i]); }
  const char *lb_[] = { "p(x)" }; dput("{\"kind\":\"fit\""); curve(400, lo, hi, ipoly, 1, lb_, "x"); darr("px", XS, m); darr("py", YS, m); darr("coeffs", pc, m); dput("}");
  return mkstr("interp");
}
static double SM[202 * 202], Mv[202], sa[202], sb[202], sc[202], sd[202]; static int sn;
static double spl(double x, int k) { int i = 0; while (i < sn - 2 && x > XS[i + 1]) i++; double t = x - XS[i];
  return k == 0 ? sa[i] + t * (sb[i] + t * (sc[i] + t * sd[i])) : k == 1 ? sb[i] + t * (2 * sc[i] + 3 * t * sd[i]) : 2 * sc[i] + 6 * t * sd[i]; }
static void dsolve_dense(int m, double *A, double *b) {
  for (int k = 0; k < m; k++) { int p = k; for (int i = k + 1; i < m; i++) if (fabs(A[i * m + k]) > fabs(A[p * m + k])) p = i; if (fabs(A[p * m + k]) < 1e-300) fail(1, "Singular spline system (check the knots)");
    if (p != k) { for (int j = 0; j < m; j++) { double t = A[k * m + j]; A[k * m + j] = A[p * m + j]; A[p * m + j] = t; } double t = b[k]; b[k] = b[p]; b[p] = t; }
    for (int i = k + 1; i < m; i++) { double f = A[i * m + k] / A[k * m + k]; if (f != 0) { for (int j = k; j < m; j++) A[i * m + j] -= f * A[k * m + j]; b[i] -= f * b[k]; } } }
  for (int i = m - 1; i >= 0; i--) { double s = b[i]; for (int j = i + 1; j < m; j++) s -= A[i * m + j] * b[j]; b[i] = s / A[i * m + i]; }
}
static N *spline_(N **a, int n) {
  g_op = "numerics"; NARG(3, 6); int m = getd(a[0], XS, 200, "x values"); if (getd(a[1], YS, 200, "y values") != m) fail(1, "x and y lists must have the same length");
  if (m < 3) fail(1, "A cubic spline needs at least 3 points"); for (int i = 1; i < m; i++) if (!(XS[i] > XS[i - 1])) fail(1, "Knots must be strictly increasing");
  const char *ty = sname(a[2]); int t = !strcmp(ty, "natural") ? 0 : !strcmp(ty, "clamped") ? 1 : !strcmp(ty, "notaknot") ? 2 : -1; if (t < 0) fail(1, "Type must be natural, clamped or notaknot");
  if (t == 2 && m < 4) fail(1, "not-a-knot needs at least 4 points");
  double d0 = 0, dn = 0; int ix = 3; if (t == 1) { if (n < 5) fail(1, "clamped needs end slopes: spline(xs, ys, clamped, s0, sn[, x0])"); d0 = getr(a[3]); dn = getr(a[4]); ix = 5; }
  double *A = SM; for (int i = 0; i < m * m; i++) A[i] = 0; double h[202]; for (int i = 0; i < m - 1; i++) h[i] = XS[i + 1] - XS[i];
  for (int i = 1; i < m - 1; i++) { A[i * m + i - 1] = h[i - 1]; A[i * m + i] = 2 * (h[i - 1] + h[i]); A[i * m + i + 1] = h[i]; Mv[i] = 6 * ((YS[i + 1] - YS[i]) / h[i] - (YS[i] - YS[i - 1]) / h[i - 1]); }
  if (t == 0) { A[0] = 1; Mv[0] = 0; A[(m - 1) * m + m - 1] = 1; Mv[m - 1] = 0; }
  else if (t == 1) { A[0] = 2 * h[0]; A[1] = h[0]; Mv[0] = 6 * ((YS[1] - YS[0]) / h[0] - d0); A[(m - 1) * m + m - 2] = h[m - 2]; A[(m - 1) * m + m - 1] = 2 * h[m - 2]; Mv[m - 1] = 6 * (dn - (YS[m - 1] - YS[m - 2]) / h[m - 2]); }
  else { A[0] = h[1]; A[1] = -(h[0] + h[1]); A[2] = h[0]; Mv[0] = 0; int r = m - 1; A[r * m + m - 3] = h[m - 2]; A[r * m + m - 2] = -(h[m - 3] + h[m - 2]); A[r * m + m - 1] = h[m - 3]; Mv[r] = 0; }
  dsolve_dense(m, A, Mv); sn = m;
  for (int i = 0; i < m - 1; i++) { sa[i] = YS[i]; sc[i] = Mv[i] / 2; sd[i] = (Mv[i + 1] - Mv[i]) / (6 * h[i]); sb[i] = (YS[i + 1] - YS[i]) / h[i] - h[i] * (2 * Mv[i] + Mv[i + 1]) / 6; }
  double j0 = 0, j1 = 0, j2 = 0, sc1 = 0, sc2 = 0; /* continuity check at interior knots: left piece vs right piece */
  for (int i = 1; i < m - 1; i++) { double hh = h[i - 1]; double vl = sa[i - 1] + hh * (sb[i - 1] + hh * (sc[i - 1] + hh * sd[i - 1])), dl = sb[i - 1] + hh * (2 * sc[i - 1] + 3 * hh * sd[i - 1]), ql = 2 * sc[i - 1] + 6 * hh * sd[i - 1];
    j0 = fmax(j0, fabs(vl - sa[i])); j1 = fmax(j1, fabs(dl - sb[i])); j2 = fmax(j2, fabs(ql - 2 * sc[i])); sc1 = fmax(sc1, fabs(sb[i])); sc2 = fmax(sc2, fabs(2 * sc[i])); }
  cbegin(); char b1[40], b2[40], b3[40], b4[40]; ct("S_i(x) = a_i + b_i (x - x_i) + c_i (x - x_i)^2 + d_i (x - x_i)^3 on %d intervals", m - 1); cl("S_i(x) = a_i + b_i(x-x_i) + c_i(x-x_i)^2 + d_i(x-x_i)^3\\ \\text{on %d intervals}", m - 1);
  for (int i = 0; i < m - 1 && i < 6; i++) { fmtd(sa[i], b1); fmtd(sb[i], b2); fmtd(sc[i], b3); fmtd(sd[i], b4); ct("; [%.6g, %.6g]: %s, %s, %s, %s", XS[i], XS[i + 1], b1, b2, b3, b4); cl("\\\\ [%.6g, %.6g]:\\ %s,\\ %s,\\ %s,\\ %s", XS[i], XS[i + 1], b1, b2, b3, b4); }
  if (m - 1 > 6) { ct("; ..."); cl("\\\\ \\ldots"); }
  if (n > ix) { double x0 = getr(a[ix]); if (x0 < XS[0] || x0 > XS[m - 1]) note("x0 is outside the knot range: the value is an extrapolation."); fmtd(spl(x0, 0), b1); ct("; S(%.10g) = %s", x0, b1); cl("\\\\ S(%.10g) = %s", x0, b1); }
  static const char *TN[] = { "natural (S''=0 at the ends)", "clamped (given end slopes)", "not-a-knot (S''' continuous at x_1 and x_{n-1})" };
  g_numeric = 1; g_err = fmax(j1, j2); g_method = "cubic spline from the second-derivative (moment) equations"; notef("%s end conditions.", TN[t]);
  notef("Continuity at %d interior knots: max |jump S| = %.3g, max |jump S'| = %.3g, max |jump S''| = %.3g (C1 and C2 verified to round-off).", m - 2, j0, j1, j2);
  (void)sc1; (void)sc2;
  const char *lb_[] = { "S(x)", "S'(x)", "S''(x)" }; dput("{\"kind\":\"fit\""); curve(400, XS[0], XS[m - 1], spl, 3, lb_, "x"); darr("px", XS, m); darr("py", YS, m);
  dput(",\"jumps\":["); dnum(j0); dput(","); dnum(j1); dput(","); dnum(j2); dput("],\"coef\":["); for (int i = 0; i < m - 1; i++) { dput("%s[", i ? "," : ""); dnum(sa[i]); dput(","); dnum(sb[i]); dput(","); dnum(sc[i]); dput(","); dnum(sd[i]); dput("]"); } dput("]}");
  return mkstr("spline");
}
/* ---------------- optimisation ---------------- */
static N *fminbnd_(N **a, int n) {
  g_op = "optimize"; NARG(5, 6); N *f = a[0]; int V = needsym(a[1]); vv[0] = V; nvar = 1; chkvars(f); double A = getr(a[2]), B = getr(a[3]); const char *m = sname(a[4]); double tol = n > 5 ? getr(a[5]) : 1e-10;
  if (!(B > A)) fail(1, "Need a < b"); int brent = !strcmp(m, "brent"); if (!brent && strcmp(m, "golden")) fail(1, "Method must be golden or brent");
  const double g = (3 - sqrt(5)) / 2; double x, fx_; int it = 0; hn = 0;
#define FV(t) evald(f, V, (t))
  if (!brent) { double c = A + g * (B - A), d = B - g * (B - A), fc = FV(c), fd = FV(d);
    for (it = 1; it <= 500 && (B - A) > tol * (1 + fabs(c)); it++) { if (fc < fd) { B = d; d = c; fd = fc; c = A + g * (B - A); fc = FV(c); } else { A = c; c = d; fc = fd; d = B - g * (B - A); fd = FV(d); } hpush(it, fmin(fc, fd), B - A); if (!isfinite(fc) || !isfinite(fd)) fail(3, "f became non-finite"); }
    x = fc < fd ? c : d; fx_ = fmin(fc, fd); }
  else { double v = A + g * (B - A), w = v, xx = v, e = 0, d = 0, fv_ = FV(xx), fw = fv_, fxx = fv_;
    for (it = 1; it <= 500; it++) { double xm = (A + B) / 2, t1 = tol * fabs(xx) + 1e-12, t2 = 2 * t1; hpush(it, fxx, B - A);
      if (fabs(xx - xm) <= t2 - (B - A) / 2) break;
      int gold = 1; if (fabs(e) > t1) { double r = (xx - w) * (fxx - fv_), q = (xx - v) * (fxx - fw), p = (xx - v) * q - (xx - w) * r; q = 2 * (q - r); if (q > 0) p = -p; q = fabs(q); double et = e; e = d;
        if (fabs(p) < fabs(q * et / 2) && p > q * (A - xx) && p < q * (B - xx)) { d = p / q; double u = xx + d; if (u - A < t2 || B - u < t2) d = xm >= xx ? t1 : -t1; gold = 0; } }
      if (gold) { e = (xx >= xm ? A : B) - xx; d = g * e; }
      double u = xx + (fabs(d) >= t1 ? d : (d > 0 ? t1 : -t1)), fu = FV(u); if (!isfinite(fu)) fail(3, "f became non-finite");
      if (fu <= fxx) { if (u >= xx) A = xx; else B = xx; v = w; fv_ = fw; w = xx; fw = fxx; xx = u; fxx = fu; }
      else { if (u < xx) A = u; else B = u; if (fu <= fw || w == xx) { v = w; fv_ = fw; w = u; fw = fu; } else if (fu <= fv_ || v == xx || v == w) { v = u; fv_ = fu; } } }
    x = xx; fx_ = fxx; }
#undef FV
  g_numeric = 1; g_err = (B - A) / 2; g_method = brent ? "Brent's parabolic interpolation + golden section" : "golden-section search"; cbegin(); char b1[40], b2[40];
  ct("min f = %s at %s = %s", f15(fx_, b1), syms[V], f15(x, b2)); cl("\\min f = %s \\text{ at } %s = %s", b1, syms[V], b2);
  notef("%d iterations; final bracket width %.3g. A local minimum on [a, b] (global only if f is unimodal there).", it, B - A);
  if (fabs(x - getr(a[2])) < 1e-6 * (1 + fabs(x)) || fabs(x - getr(a[3])) < 1e-6 * (1 + fabs(x))) note("The minimum is at an end of the interval: f may keep decreasing outside it.");
  dput("{\"kind\":\"iter\",\"xlabel\":\"iteration\",\"labels\":[\"f(x_k)\"]"); darr("x", hx, hn); dput(",\"ys\":["); dput("["); for (int i = 0; i < hn; i++) { if (i) dput(","); dnum(hy[i]); } dput("]]"); dput(",\"xmin\":"); dnum(x); dput(",\"fmin\":"); dnum(fx_); dput("}");
  return mkstr("min1");
}
static N *og[NV], *oh[NV][NV]; static N *obj_; static long nfe;
static double ofun(const double *x) { nfe++; return fat(obj_, x); }
static void ograd(const double *x, double *g) { for (int i = 0; i < nvar; i++) g[i] = fat(og[i], x); }
static double gnorm(const double *g) { double s = 0; for (int i = 0; i < nvar; i++) s = fmax(s, fabs(g[i])); return s; }
static double PX[HMAX], PY[HMAX]; static int pn;
static void ppush(const double *x) { if (pn < HMAX) { PX[pn] = x[0]; PY[pn] = nvar > 1 ? x[1] : 0; pn++; } }
/* augmented-Lagrangian state (cminimize); when ncon == 0 the objective is plain f */
static int neq, nin; static N *ce[NV], *ci_[NV], *ceg[NV][NV], *cig[NV][NV]; static double lam_[NV], nu_[NV], mu_;
static double Lfun(const double *x) { double s = ofun(x); for (int i = 0; i < neq; i++) { double h = fat(ce[i], x); s += lam_[i] * h + mu_ / 2 * h * h; } for (int i = 0; i < nin; i++) { double gg = fat(ci_[i], x), t = fmax(0, nu_[i] + mu_ * gg); s += (t * t - nu_[i] * nu_[i]) / (2 * mu_); } return s; }
static void Lgrad(const double *x, double *g) { ograd(x, g); for (int i = 0; i < neq; i++) { double h = fat(ce[i], x), c = lam_[i] + mu_ * h; for (int j = 0; j < nvar; j++) g[j] += c * fat(ceg[i][j], x); } for (int i = 0; i < nin; i++) { double t = fmax(0, nu_[i] + mu_ * fat(ci_[i], x)); if (t > 0) for (int j = 0; j < nvar; j++) g[j] += t * fat(cig[i][j], x); } }
static int bfgs(double *x, double tol, int maxit, int rec, double *fout) {
  int n = nvar; double H[NV][NV], g[NV], gn[NV], s[NV], y[NV], p[NV], xn[NV]; for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) H[i][j] = i == j;
  double f = Lfun(x); Lgrad(x, g); int it;
  for (it = 1; it <= maxit; it++) { if (gnorm(g) <= tol) { *fout = f; return it - 1; }
    for (int i = 0; i < n; i++) { p[i] = 0; for (int j = 0; j < n; j++) p[i] -= H[i][j] * g[j]; }
    double gp = 0; for (int i = 0; i < n; i++) gp += g[i] * p[i]; if (gp >= 0) { for (int i = 0; i < n; i++) { for (int j = 0; j < n; j++) H[i][j] = i == j; p[i] = -g[i]; } gp = 0; for (int i = 0; i < n; i++) gp -= g[i] * g[i]; }
    double t = 1, fn = 0; int k; for (k = 0; k < 60; k++) { for (int i = 0; i < n; i++) xn[i] = x[i] + t * p[i]; fn = Lfun(xn); if (isfinite(fn) && fn <= f + 1e-4 * t * gp) break; t /= 2; }
    if (k == 60) { *fout = f; return gnorm(g) <= tol * 1e3 ? it : -it; }
    Lgrad(xn, gn); double sy = 0; for (int i = 0; i < n; i++) { s[i] = xn[i] - x[i]; y[i] = gn[i] - g[i]; sy += s[i] * y[i]; }
    if (sy > 1e-300) { double Hy[NV], yHy = 0; for (int i = 0; i < n; i++) { Hy[i] = 0; for (int j = 0; j < n; j++) Hy[i] += H[i][j] * y[j]; yHy += y[i] * Hy[i]; }
      for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) H[i][j] += (sy + yHy) * s[i] * s[j] / (sy * sy) - (Hy[i] * s[j] + s[i] * Hy[j]) / sy; }
    double df = f - fn; for (int i = 0; i < n; i++) { x[i] = xn[i]; g[i] = gn[i]; } f = fn; if (rec) { ppush(x); hpush(it, f, lg10(gnorm(g))); }
    if (df == 0 && t < 1e-10) break; }
  *fout = f; return gnorm(g) <= tol ? it : -it;
}
static double OG[41 * 41]; static double gx0, gx1, gy0, gy1;
static void optgrid(N *f, double *x) { /* contour background for 2-variable problems */
  gx0 = gx1 = PX[0]; gy0 = gy1 = PY[0]; for (int i = 0; i < pn; i++) { gx0 = fmin(gx0, PX[i]); gx1 = fmax(gx1, PX[i]); gy0 = fmin(gy0, PY[i]); gy1 = fmax(gy1, PY[i]); }
  double dx = fmax(gx1 - gx0, 0.5), dy = fmax(gy1 - gy0, 0.5); gx0 -= 0.25 * dx; gx1 += 0.25 * dx; gy0 -= 0.25 * dy; gy1 += 0.25 * dy;
  double s[NV]; for (int i = 0; i < nvar; i++) s[i] = x[i];
  for (int j = 0; j <= 40; j++) for (int i = 0; i <= 40; i++) { s[0] = gx0 + (gx1 - gx0) * i / 40; s[1] = gy0 + (gy1 - gy0) * j / 40; OG[j * 41 + i] = fat(f, s); }
  dput(",\"grid\":{\"nx\":41,\"ny\":41,\"x0\":"); dnum(gx0); dput(",\"x1\":"); dnum(gx1); dput(",\"y0\":"); dnum(gy0); dput(",\"y1\":"); dnum(gy1); dput(",\"z\":["); for (int i = 0; i < 41 * 41; i++) { if (i) dput(","); dnum(OG[i]); } dput("]}");
  darr("px", PX, pn); darr("py", PY, pn);
}
static void opt_emit(const char *what, double fx_, double *x, int it) {
  cbegin(); char b[40]; ct("min f = %s at ", f15(fx_, b)); cl("\\min f = %s\\ \\text{at}\\ ", b);
  for (int i = 0; i < nvar; i++) { f15(x[i], b); ct("%s%s = %s", i ? ", " : "", syms[vv[i]], b); cl("%s%s = %s", i ? ",\\ " : "", syms[vv[i]], b); }
  (void)what; (void)it;
}
static N *minimize_(N **a, int n) {
  g_op = "optimize"; NARG(4, 6); obj_ = a[0]; getvs(a[1]); chkvars(obj_); double x[NV], tol; int maxit; getpt(a[2], x, "The starting point");
  const char *m = sname(a[3]); int meth = !strcmp(m, "gd") ? 0 : !strcmp(m, "newton") ? 1 : !strcmp(m, "bfgs") ? 2 : !strcmp(m, "nm") ? 3 : -1; if (meth < 0) fail(1, "Method must be gd, newton, bfgs or nm");
  tolit(a, n, 4, &tol, &maxit, 1e-8, meth == 0 ? 50000 : meth == 3 ? 20000 : 1000);
  for (int i = 0; i < nvar; i++) { og[i] = D(obj_, vv[i]); if (meth == 1) for (int j = 0; j <= i; j++) oh[i][j] = oh[j][i] = D(og[i], vv[j]); }
  neq = nin = 0; mu_ = 1; nfe = 0; hn = 0; pn = 0; ppush(x); double f = ofun(x), g[NV]; numfin(f, "f at the start"); int it = 0, conv = 0;
  if (meth == 2) { hpush(0, f, 0); ograd(x, g); hz[0] = lg10(gnorm(g)); it = bfgs(x, tol, maxit, 1, &f); conv = it >= 0; if (it < 0) it = -it; ograd(x, g); }
  else if (meth == 0 || meth == 1) { ograd(x, g); hpush(0, f, lg10(gnorm(g)));
    for (it = 1; it <= maxit; it++) { if (gnorm(g) <= tol) { conv = 1; it--; break; }
      double p[NV]; if (meth == 0) for (int i = 0; i < nvar; i++) p[i] = -g[i];
      else { double lam = 0; for (int tries = 0; tries < 30; tries++) { double A[MAXS][MAXS], r[MAXS]; int ok = 1; for (int i = 0; i < nvar; i++) { r[i] = -g[i]; for (int j = 0; j < nvar; j++) A[i][j] = fat(oh[i][j], x) + (i == j) * lam; }
          double L[MAXS][MAXS]; for (int i = 0; i < nvar && ok; i++) for (int j = 0; j <= i; j++) { double s = A[i][j]; for (int k = 0; k < j; k++) s -= L[i][k] * L[j][k]; if (i == j) { if (s <= 0) { ok = 0; break; } L[i][i] = sqrt(s); } else L[i][j] = s / L[j][j]; }
          if (ok) { lsolve_d(nvar, A, r); for (int i = 0; i < nvar; i++) p[i] = r[i]; break; } lam = lam ? lam * 10 : 1e-3 * (1 + gnorm(g)); } }
      double gp = 0; for (int i = 0; i < nvar; i++) gp += g[i] * p[i]; double t = 1, fn = 0, xn[NV]; int k;
      for (k = 0; k < 60; k++) { for (int i = 0; i < nvar; i++) xn[i] = x[i] + t * p[i]; fn = ofun(xn); if (isfinite(fn) && fn <= f + 1e-4 * t * gp) break; t /= 2; }
      if (k == 60) break;
      for (int i = 0; i < nvar; i++) x[i] = xn[i]; f = fn; ograd(x, g); ppush(x); hpush(it, f, lg10(gnorm(g))); }
    if (it > maxit) it = maxit; }
  else { /* Nelder-Mead (standard coefficients 1, 2, 0.5, 0.5) */
    int n1 = nvar + 1; double S[NV + 1][NV], F[NV + 1];
    for (int k = 0; k < n1; k++) { for (int i = 0; i < nvar; i++) S[k][i] = x[i] + (k == i + 1 ? (x[i] != 0 ? 0.05 * x[i] : 0.00025) : 0); F[k] = ofun(S[k]); }
    for (it = 1; it <= maxit; it++) {
      for (int i = 0; i < n1; i++) for (int j = i + 1; j < n1; j++) if (F[j] < F[i]) { double t = F[i]; F[i] = F[j]; F[j] = t; for (int q = 0; q < nvar; q++) { t = S[i][q]; S[i][q] = S[j][q]; S[j][q] = t; } }
      double sz = 0; for (int k = 1; k < n1; k++) for (int i = 0; i < nvar; i++) sz = fmax(sz, fabs(S[k][i] - S[0][i])); hpush(it, F[0], lg10(sz)); ppush(S[0]);
      if (sz <= tol * (1 + gnorm(S[0])) && fabs(F[nvar] - F[0]) <= tol * (1 + fabs(F[0]))) { conv = 1; break; }
      double c[NV], xr[NV], xe[NV], xc[NV]; for (int i = 0; i < nvar; i++) { c[i] = 0; for (int k = 0; k < nvar; k++) c[i] += S[k][i] / nvar; xr[i] = c[i] + (c[i] - S[nvar][i]); } double fr = ofun(xr);
      if (fr < F[0]) { for (int i = 0; i < nvar; i++) xe[i] = c[i] + 2 * (xr[i] - c[i]); double fe = ofun(xe); if (fe < fr) { memcpy(S[nvar], xe, sizeof xe); F[nvar] = fe; } else { memcpy(S[nvar], xr, sizeof xr); F[nvar] = fr; } }
      else if (fr < F[nvar - 1]) { memcpy(S[nvar], xr, sizeof xr); F[nvar] = fr; }
      else { int out = fr < F[nvar]; for (int i = 0; i < nvar; i++) xc[i] = c[i] + 0.5 * ((out ? xr[i] : S[nvar][i]) - c[i]); double fc = ofun(xc);
        if (fc < (out ? fr : F[nvar])) { memcpy(S[nvar], xc, sizeof xc); F[nvar] = fc; }
        else for (int k = 1; k < n1; k++) { for (int i = 0; i < nvar; i++) S[k][i] = S[0][i] + 0.5 * (S[k][i] - S[0][i]); F[k] = ofun(S[k]); } } }
    for (int i = 0; i < nvar; i++) x[i] = S[0][i]; f = F[0]; ograd(x, g); if (it > maxit) it = maxit; }
  if (!conv) { char b[260]; snprintf(b, sizeof b, "No convergence in %d iterations (last f = %.6g, ||grad|| = %.3g at %s = %.6g%s); no optimum is reported. Increase maxit or try bfgs/newton", it, f, gnorm(g), syms[vv[0]], x[0], nvar > 1 ? ", ..." : ""); fail(3, b); }
  static const char *MN[] = { "gradient descent with Armijo backtracking (symbolic gradient)", "Newton's method with the symbolic Hessian, Levenberg shift when not positive definite, line search", "BFGS quasi-Newton (inverse-Hessian update, Armijo line search, symbolic gradient)", "Nelder-Mead simplex (derivative-free)" };
  g_numeric = 1; g_method = MN[meth]; g_err = gnorm(g); opt_emit("", f, x, it);
  notef("Converged in %d iterations, %ld function evaluations; ||grad f||_inf = %.3g at the optimum (tol %.1g).", it, nfe, gnorm(g), tol);
  if (meth != 3) { int ok = 1; double A[MAXS][MAXS], L[MAXS][MAXS]; for (int i = 0; i < nvar; i++) for (int j = 0; j <= i; j++) { N *h = D(og[i], vv[j]); A[i][j] = fat(h, x); }
    for (int i = 0; i < nvar && ok; i++) for (int j = 0; j <= i; j++) { double s = A[i][j]; for (int k = 0; k < j; k++) s -= L[i][k] * L[j][k]; if (i == j) { if (s <= 0) { ok = 0; break; } L[i][i] = sqrt(s); } else L[i][j] = s / L[j][j]; }
    note(ok ? "Hessian positive definite there: a strict local minimum." : "Hessian not positive definite there: possibly a saddle or flat minimum."); }
  dput("{\"kind\":\"opt\",\"xlabel\":\"iteration\",\"labels\":[\"f(x_k)\",\"log10 progress\"]"); darr("x", hx, hn); dput(",\"ys\":[["); for (int i = 0; i < hn; i++) { if (i) dput(","); dnum(hy[i]); } dput("],["); for (int i = 0; i < hn; i++) { if (i) dput(","); dnum(hz[i]); } dput("]]");
  darr("xopt", x, nvar); dput(",\"fopt\":"); dnum(f); dput(",\"iterations\":%d,\"fevals\":%ld,\"gradnorm\":", it, nfe); dnum(gnorm(g)); if (nvar == 2) optgrid(obj_, x); dput("}");
  return mkstr("opt");
}
static int getcons(N *L, N **out, N *G[NV][NV], const char *what) {
  if (isnone(L)) return 0; int k = L->k == K_VEC ? L->n : 1; if (k > NV) { char b[80]; snprintf(b, sizeof b, "At most 8 %s constraints", what); fail(1, b); }
  for (int i = 0; i < k; i++) { N *e = L->k == K_VEC ? L->a[i] : L; chkvars(e); out[i] = e; for (int j = 0; j < nvar; j++) G[i][j] = D(e, vv[j]); }
  return k;
}
static N *cminimize_(N **a, int n) {
  g_op = "optimize"; NARG(5, 6); obj_ = a[0]; getvs(a[1]); chkvars(obj_); double x[NV]; getpt(a[2], x, "The starting point");
  for (int i = 0; i < nvar; i++) og[i] = D(obj_, vv[i]); neq = getcons(a[3], ce, ceg, "equality"); nin = getcons(a[4], ci_, cig, "inequality"); double tol = n > 5 ? getr(a[5]) : 1e-8;
  if (!neq && !nin) fail(1, "Give at least one constraint (use minimize() for unconstrained problems)");
  for (int i = 0; i < NV; i++) lam_[i] = nu_[i] = 0; mu_ = 10; nfe = 0; hn = 0; pn = 0; ppush(x); double f = 0, viol = INFINITY, pv = INFINITY; int outer, inner = 0, ok = 0;
  for (outer = 1; outer <= 60; outer++) { int it = bfgs(x, fmax(tol * 0.1, 1e-12), 2000, 0, &f); inner += it < 0 ? -it : it; ppush(x);
    viol = 0; for (int i = 0; i < neq; i++) viol = fmax(viol, fabs(fat(ce[i], x))); for (int i = 0; i < nin; i++) viol = fmax(viol, fmax(0, fat(ci_[i], x)));
    for (int i = 0; i < neq; i++) lam_[i] += mu_ * fat(ce[i], x); for (int i = 0; i < nin; i++) nu_[i] = fmax(0, nu_[i] + mu_ * fat(ci_[i], x));
    hpush(outer, ofun(x), lg10(viol)); if (!isfinite(viol)) fail(3, "Augmented Lagrangian iteration diverged");
    double gL[NV]; ograd(x, gL); for (int i = 0; i < neq; i++) for (int j = 0; j < nvar; j++) gL[j] += lam_[i] * fat(ceg[i][j], x); for (int i = 0; i < nin; i++) for (int j = 0; j < nvar; j++) gL[j] += nu_[i] * fat(cig[i][j], x);
    if (viol <= tol && gnorm(gL) <= fmax(tol * 100, 1e-6)) { ok = 1; break; } if (viol > 0.25 * pv) mu_ = fmin(mu_ * 10, 1e10); pv = viol; }
  f = ofun(x);
  if (!ok) { char b[220]; snprintf(b, sizeof b, "Constrained optimisation did not converge (max constraint violation %.3g after %d outer iterations). The problem may be infeasible or unbounded; no optimum reported", viol, outer - 1); fail(3, b); }
  g_numeric = 1; g_err = viol; g_method = "augmented Lagrangian (Powell-Hestenes-Rockafellar) with BFGS inner solves and symbolic gradients"; opt_emit("", f, x, outer);
  notef("%d outer / %d inner iterations; max constraint violation %.3g.", outer, inner, viol);
  { char b[400]; int k = 0; k += snprintf(b + k, sizeof b - (size_t)k, "Multipliers:"); for (int i = 0; i < neq && k < 360; i++) k += snprintf(b + k, sizeof b - (size_t)k, " lambda%d = %.6g", i + 1, lam_[i]); for (int i = 0; i < nin && k < 360; i++) k += snprintf(b + k, sizeof b - (size_t)k, " mu%d = %.6g%s", i + 1, nu_[i], nu_[i] > 1e-9 ? " (active)" : ""); note(b); }
  dput("{\"kind\":\"opt\",\"xlabel\":\"outer iteration\",\"labels\":[\"f(x_k)\",\"log10 violation\"]"); darr("x", hx, hn); dput(",\"ys\":[["); for (int i = 0; i < hn; i++) { if (i) dput(","); dnum(hy[i]); } dput("],["); for (int i = 0; i < hn; i++) { if (i) dput(","); dnum(hz[i]); } dput("]]");
  darr("xopt", x, nvar); dput(",\"fopt\":"); dnum(f); darr("lambda", lam_, neq); darr("mu", nu_, nin); dput(",\"violation\":"); dnum(viol); if (nvar == 2) optgrid(obj_, x); dput("}");
  return mkstr("copt");
}
/* two-phase simplex, Bland's rule: min c.x s.t. A x <= b, Aeq x = beq, x >= 0 */
#define LR 41
#define LC 125
static double TB[LR][LC]; static int basis_[LR];
static int lp_pivot_loop(int m, int nc, int *iters) {
  for (;;) { int e = -1; for (int j = 0; j < nc; j++) if (TB[m][j] < -1e-11) { e = j; break; } if (e < 0) return 0;
    int l = -1; double best = INFINITY; for (int i = 0; i < m; i++) if (TB[i][e] > 1e-11) { double r = TB[i][nc] / TB[i][e]; if (r < best - 1e-14 || (fabs(r - best) <= 1e-14 && l >= 0 && basis_[i] < basis_[l])) { best = r; l = i; } }
    if (l < 0) return 1; double p = TB[l][e]; for (int j = 0; j <= nc; j++) TB[l][j] /= p;
    for (int i = 0; i <= m; i++) if (i != l && TB[i][e] != 0) { double f = TB[i][e]; for (int j = 0; j <= nc; j++) TB[i][j] -= f * TB[l][j]; }
    basis_[l] = e; if (++*iters > 50000) fail(3, "Simplex iteration limit reached"); }
}
static N *linprog_(N **a, int n) {
  g_op = "optimize"; NARG(3, 6); static double c[40], A[40][40], b[40]; int nv_ = getd(a[0], c, 40, "c"); int mi = 0, me = 0; int sense = 0;
  N *last = a[n - 1]; if (last->k == K_SYM) { const char *s = sname(last); if (!strcmp(s, "max")) sense = 1; else if (strcmp(s, "min")) fail(1, "Last argument must be min or max"); n--; }
  if (n != 3 && n != 5) fail(1, "Use linprog(c, A, b[, Aeq, beq][, min|max])  (A x <= b, Aeq x = beq, x >= 0)");
  for (int pass = 0; pass < (n == 5 ? 2 : 1); pass++) { N *AM = a[1 + 2 * pass], *BV = a[2 + 2 * pass]; if (isnone(AM)) continue;
    getmat(AM, &MA, "A"); needreal(&MA, "linprog"); if (MA.c == 1 && MA.r == nv_ && AM->a[0]->k != K_VEC) { MA.c = nv_; MA.r = 1; for (int j = 0; j < nv_; j++) AT(&MA, 0, j) = AT(&MA, j, 0); }
    if (MA.c != nv_) fail(1, "Each constraint row needs one coefficient per variable"); double bb[40]; int nb = getd(BV, bb, 40, "b"); if (nb != MA.r) fail(1, "b needs one value per constraint row");
    if (mi + me + MA.r > 40) fail(1, "At most 40 constraints");
    for (int i = 0; i < MA.r; i++) { int r = mi + me; for (int j = 0; j < nv_; j++) A[r][j] = creal(AT(&MA, i, j)); b[r] = bb[i]; basis_[r] = pass; if (pass) me++; else mi++; } }
  int m = mi + me; if (!m) fail(1, "Give at least one constraint");
  int ns = mi, na = m, nc = nv_ + ns + na; if (nc >= LC) fail(1, "Problem too large");
  for (int i = 0; i <= m; i++) for (int j = 0; j <= nc; j++) TB[i][j] = 0;
  for (int i = 0; i < m; i++) { double sg = b[i] < 0 ? -1 : 1; for (int j = 0; j < nv_; j++) TB[i][j] = sg * A[i][j]; if (i < mi) TB[i][nv_ + i] = sg; TB[i][nv_ + ns + i] = 1; TB[i][nc] = sg * b[i]; basis_[i] = nv_ + ns + i; }
  for (int i = 0; i < m; i++) for (int j = 0; j <= nc; j++) if (j < nv_ + ns || j == nc) TB[m][j] -= TB[i][j];
  int iters = 0; lp_pivot_loop(m, nc, &iters);
  if (-TB[m][nc] > 1e-9 * (1 + fabs(b[0]))) fail(3, "The linear program is infeasible: no point satisfies all constraints (phase-1 minimum of the artificial variables is positive)");
  for (int i = 0; i < m; i++) if (basis_[i] >= nv_ + ns) { for (int j = 0; j < nv_ + ns; j++) if (fabs(TB[i][j]) > 1e-11) { double p = TB[i][j]; for (int q = 0; q <= nc; q++) TB[i][q] /= p; for (int r = 0; r <= m; r++) if (r != i && TB[r][j] != 0) { double f = TB[r][j]; for (int q = 0; q <= nc; q++) TB[r][q] -= f * TB[i][q]; } basis_[i] = j; break; } }
  for (int i = 0; i < m; i++) for (int j = nv_ + ns; j < nc; j++) TB[i][j] = 0; /* drop artificials */
  for (int j = 0; j <= nc; j++) TB[m][j] = 0; for (int j = 0; j < nv_; j++) TB[m][j] = sense ? -c[j] : c[j];
  for (int i = 0; i < m; i++) if (basis_[i] < nv_ + ns) { double f = TB[m][basis_[i]]; if (f != 0) for (int j = 0; j <= nc; j++) TB[m][j] -= f * TB[i][j]; }
  int unb = lp_pivot_loop(m, nv_ + ns, &iters); if (unb) fail(3, "The linear program is unbounded: the objective can be improved without limit");
  double x[40] = { 0 }; for (int i = 0; i < m; i++) if (basis_[i] < nv_) x[basis_[i]] = TB[i][nc]; double z = 0; for (int j = 0; j < nv_; j++) z += c[j] * x[j];
  double viol = 0; int bind = 0; for (int i = 0; i < m; i++) { double s = -b[i]; for (int j = 0; j < nv_; j++) s += A[i][j] * x[j]; if (i < mi) { viol = fmax(viol, s); if (fabs(s) < 1e-9 * (1 + fabs(b[i]))) bind++; } else viol = fmax(viol, fabs(s)); } for (int j = 0; j < nv_; j++) viol = fmax(viol, -x[j]);
  g_numeric = 1; g_err = viol; g_method = "two-phase simplex with Bland's anti-cycling rule"; cbegin(); char bf[40];
  ct("%s = %s at x = [", sense ? "max" : "min", f15(z, bf)); cl("\\%s\\ c^T x = %s\\ \\text{at}\\ x = \\left(", sense ? "max" : "min", bf); for (int j = 0; j < nv_; j++) { fmtd(x[j], bf); ct("%s%s", j ? ", " : "", bf); cl("%s%s", j ? ",\\ " : "", bf); } ct("]"); cl("\\right)");
  notef("%d pivots; %d of %d inequality constraints binding; max constraint violation %.3g.", iters, bind, mi, viol);
  dput("{\"kind\":\"lp\""); darr("xopt", x, nv_); dput(",\"fopt\":"); dnum(z); dput(",\"iterations\":%d}", iters);
  return mkstr("lp");
}
/* ---------------- special functions for distributions ---------------- */
static double gser(double a, double x) { double ap = a, s = 1 / a, d = s; for (int i = 0; i < 1000; i++) { ap++; d *= x / ap; s += d; if (fabs(d) < fabs(s) * 1e-17) break; } return s * exp(-x + a * log(x) - lgamma(a)); }
static double gcf(double a, double x) { double b = x + 1 - a, c = 1e300, d = 1 / b, h = d; for (int i = 1; i < 1000; i++) { double an = -i * (i - a); b += 2; d = an * d + b; if (fabs(d) < 1e-300) d = 1e-300; c = b + an / c; if (fabs(c) < 1e-300) c = 1e-300; d = 1 / d; double del = d * c; h *= del; if (fabs(del - 1) < 1e-16) break; } return exp(-x + a * log(x) - lgamma(a)) * h; }
static void gammpq(double a, double x, double *P, double *Q) { if (x <= 0) { *P = 0; *Q = 1; return; } if (x < a + 1) { *P = gser(a, x); *Q = 1 - *P; } else { *Q = gcf(a, x); *P = 1 - *Q; } }
static double betacf(double a, double b, double x) { double qab = a + b, qap = a + 1, qam = a - 1, c = 1, d = 1 - qab * x / qap; if (fabs(d) < 1e-300) d = 1e-300; d = 1 / d; double h = d;
  for (int m = 1; m <= 3000; m++) { int m2 = 2 * m; double aa = m * (b - m) * x / ((qam + m2) * (a + m2)); d = 1 + aa * d; if (fabs(d) < 1e-300) d = 1e-300; c = 1 + aa / c; if (fabs(c) < 1e-300) c = 1e-300; d = 1 / d; h *= d * c;
    aa = -(a + m) * (qab + m) * x / ((a + m2) * (qap + m2)); d = 1 + aa * d; if (fabs(d) < 1e-300) d = 1e-300; c = 1 + aa / c; if (fabs(c) < 1e-300) c = 1e-300; d = 1 / d; double del = d * c; h *= del; if (fabs(del - 1) < 1e-16) break; } return h; }
static void ibeta(double a, double b, double x, double *pI, double *pJ) { /* I = I_x(a,b), J = 1 - I, both accurate */
  if (x <= 0) { *pI = 0; *pJ = 1; return; } if (x >= 1) { *pI = 1; *pJ = 0; return; }
  double bt = exp(lgamma(a + b) - lgamma(a) - lgamma(b) + a * log(x) + b * log1p(-x));
  if (x < (a + 1) / (a + b + 2)) { *pI = bt * betacf(a, b, x) / a; *pJ = 1 - *pI; } else { *pJ = bt * betacf(b, a, 1 - x) / b; *pI = 1 - *pJ; }
}
enum { DN, DBIN, DPOI, DEXP, DUNI, DT, DCHI, DF };
static int dist_id(N *e) { const char *s = sname(e);
  if (!strcmp(s, "normal") || !strcmp(s, "norm")) return DN; if (!strcmp(s, "binomial") || !strcmp(s, "binom")) return DBIN; if (!strcmp(s, "poisson")) return DPOI; if (!strcmp(s, "exponential") || !strcmp(s, "expon")) return DEXP;
  if (!strcmp(s, "uniform")) return DUNI; if (!strcmp(s, "t") || !strcmp(s, "student")) return DT; if (!strcmp(s, "chi2") || !strcmp(s, "chisq")) return DCHI; if (!strcmp(s, "F") || !strcmp(s, "fdist")) return DF;
  fail(1, "Distribution must be normal, binomial, poisson, exponential, uniform, t, chi2 or F"); return -1; }
static const char *DNAME[] = { "normal", "binomial", "poisson", "exponential", "uniform", "t", "chi2", "F" };
static const int DNP[] = { 2, 2, 1, 1, 2, 1, 1, 2 };
static double P1, P2;
static void dcheck(int d) {
  int bad = 0; switch (d) { case DN: bad = !(P2 > 0); break; case DBIN: bad = !(P1 >= 0 && P1 == floor(P1) && P2 >= 0 && P2 <= 1); break; case DPOI: case DEXP: bad = !(P1 > 0); break; case DUNI: bad = !(P2 > P1); break; case DT: case DCHI: bad = !(P1 > 0); break; case DF: bad = !(P1 > 0 && P2 > 0); break; }
  if (bad) fail(1, "Invalid distribution parameters (normal: mu, sigma>0; binomial: n, p; poisson: lambda>0; exponential: rate>0; uniform: a<b; t: df>0; chi2: df>0; F: d1, d2>0)");
}
static double dpdf(int d, double x) {
  switch (d) {
  case DN: { double z = (x - P1) / P2; return exp(-z * z / 2) / (P2 * sqrt(2 * M_PI)); }
  case DBIN: { if (x != floor(x) || x < 0 || x > P1) return 0; if (P2 == 0) return x == 0; if (P2 == 1) return x == P1; return exp(lgamma(P1 + 1) - lgamma(x + 1) - lgamma(P1 - x + 1) + x * log(P2) + (P1 - x) * log1p(-P2)); }
  case DPOI: if (x != floor(x) || x < 0) return 0; return exp(x * log(P1) - P1 - lgamma(x + 1));
  case DEXP: return x < 0 ? 0 : P1 * exp(-P1 * x);
  case DUNI: return x < P1 || x > P2 ? 0 : 1 / (P2 - P1);
  case DT: return exp(lgamma((P1 + 1) / 2) - lgamma(P1 / 2) - 0.5 * log(P1 * M_PI) - (P1 + 1) / 2 * log1p(x * x / P1));
  case DCHI: if (x < 0) return 0; if (x == 0) return P1 == 2 ? 0.5 : P1 < 2 ? INFINITY : 0; return exp((P1 / 2 - 1) * log(x) - x / 2 - P1 / 2 * log(2.0) - lgamma(P1 / 2));
  default: if (x < 0) return 0; if (x == 0) return P1 == 2 ? 1 : P1 < 2 ? INFINITY : 0; return exp(0.5 * (P1 * log(P1 * x) + P2 * log(P2) - (P1 + P2) * log(P1 * x + P2)) - log(x) - (lgamma(P1 / 2) + lgamma(P2 / 2) - lgamma((P1 + P2) / 2)));
  } }
static double dcdf(int d, double x, double *sf) { double P = 0, Q = 1;
  switch (d) {
  case DN: { double z = (x - P1) / P2; P = 0.5 * erfc(-z / M_SQRT2); Q = 0.5 * erfc(z / M_SQRT2); break; }
  case DBIN: { double k = floor(x); if (k < 0) { P = 0; Q = 1; } else if (k >= P1) { P = 1; Q = 0; } else ibeta(P1 - k, k + 1, 1 - P2, &P, &Q); break; }
  case DPOI: { double k = floor(x); if (k < 0) { P = 0; Q = 1; } else gammpq(k + 1, P1, &Q, &P); break; }
  case DEXP: if (x <= 0) { P = 0; Q = 1; } else { P = -expm1(-P1 * x); Q = exp(-P1 * x); } break;
  case DUNI: P = x <= P1 ? 0 : x >= P2 ? 1 : (x - P1) / (P2 - P1); Q = 1 - P; break;
  case DT: { double bI, bJ; ibeta(P1 / 2, 0.5, P1 / (P1 + x * x), &bI, &bJ); (void)bJ; if (x >= 0) { Q = bI / 2; P = 1 - Q; } else { P = bI / 2; Q = 1 - P; } break; }
  case DCHI: gammpq(P1 / 2, x / 2, &P, &Q); break;
  default: if (x <= 0) { P = 0; Q = 1; } else ibeta(P1 / 2, P2 / 2, P1 * x / (P1 * x + P2), &P, &Q); break;
  }
  if (sf) *sf = Q; return P; }
static int discrete(int d) { return d == DBIN || d == DPOI; }
static double dicdf(int d, double p) {
  if (!(p >= 0 && p <= 1)) fail(1, "The probability must be between 0 and 1");
  if (discrete(d)) { double lo = 0, hi = d == DBIN ? P1 : fmax(10, P1 + 40 * sqrt(P1) + 40); if (p == 0) return 0; if (d == DBIN && p == 1) return P1;
    while (lo < hi) { double mid = floor((lo + hi) / 2); if (dcdf(d, mid, NULL) >= p * (1 - 1e-14)) hi = mid; else lo = mid + 1; } return lo; }
  if (p == 0) return d == DN || d == DT ? -INFINITY : d == DUNI ? P1 : 0; if (p == 1) return d == DUNI ? P2 : INFINITY;
  if (d == DUNI) return P1 + p * (P2 - P1); if (d == DEXP) return -log1p(-p) / P1;
  double lo, hi; if (d == DN || d == DT) { lo = -1; hi = 1; while (dcdf(d, lo, NULL) > p) lo *= 2; while (dcdf(d, hi, NULL) < p) hi *= 2; } else { lo = 0; hi = 1; while (dcdf(d, hi, NULL) < p) hi *= 2; }
  if (d == DN) { lo = P1 + P2 * lo * 40; hi = P1 + P2 * hi * 40; lo = fmin(lo, P1 - 40 * P2); hi = fmax(hi, P1 + 40 * P2); }
  int up = p > 0.5; for (int i = 0; i < 300 && hi - lo > 1e-16 * fmax(1, fabs(lo)); i++) { double mid = (lo + hi) / 2, q, P = dcdf(d, mid, &q); if (up ? (q > 1 - p) : (P < p)) lo = mid; else hi = mid; }
  double x = (lo + hi) / 2; for (int i = 0; i < 3; i++) { double q, P = dcdf(d, x, &q), f = dpdf(d, x); if (!(f > 0)) break; double r = up ? -(q - (1 - p)) : (P - p); double nx = x - r / f; if (!(nx > lo - (hi - lo) && nx < hi + (hi - lo))) break; x = nx; }
  return x; }
static N *dist_(const char *nm, N **a, int n) {
  g_op = "stats"; int fn = !strcmp(nm, "pdf") ? 0 : !strcmp(nm, "cdf") ? 1 : 2; if (n < 3) fail(1, "Use pdf(dist, x, params...), cdf(dist, x, params...) or icdf(dist, p, params...)");
  int d = dist_id(a[0]); if (n - 2 != DNP[d]) { char b[120]; snprintf(b, sizeof b, "The %s distribution takes %d parameter(s)", DNAME[d], DNP[d]); fail(1, b); }
  double x = getr(a[1]); P1 = getr(a[2]); P2 = DNP[d] > 1 ? getr(a[3]) : 0; dcheck(d);
  double v, sf = NAN; if (fn == 0) v = dpdf(d, x); else if (fn == 1) v = dcdf(d, x, &sf); else v = dicdf(d, x);
  g_numeric = 1; cbegin(); char b[40]; f15(v, b); const char *FN[] = { discrete(d) ? "pmf" : "pdf", "cdf", "icdf" };
  ct("%s", b); cl("\\mathrm{%s}_{\\mathrm{%s}}(%.10g) = %s", FN[fn], DNAME[d], x, b);
  if (fn == 1) notef("Upper tail 1 - F = %.15g (computed directly).", sf);
  static const char *MN[] = { "closed form (erfc)", "regularized incomplete beta (continued fraction)", "regularized incomplete gamma (series / continued fraction)", "closed form", "closed form", "regularized incomplete beta", "regularized incomplete gamma", "regularized incomplete beta" };
  g_method = fn == 2 ? (discrete(d) ? "smallest k with F(k) >= p (bisection on the integer support)" : "bracketing bisection on the cdf (or tail) + Newton polishing") : fn == 0 ? "closed-form density (log-gamma)" : MN[d];
  double lo, hi; if (discrete(d)) { lo = 0; hi = d == DBIN ? P1 : dicdf(d, 0.9999); if (hi > 400) hi = 400; } else { lo = d == DUNI ? P1 - (P2 - P1) * 0.1 : dicdf(d, 0.001); hi = d == DUNI ? P2 + (P2 - P1) * 0.1 : dicdf(d, 0.999); if (d == DEXP || d == DCHI || d == DF) lo = 0; }
  if (fn == 0 || fn == 1) { if (x < lo) lo = x; if (x > hi) hi = x; }
  dput("{\"kind\":\"dist\",\"discrete\":%s,\"xlabel\":\"x\",\"labels\":[\"%s\",\"cdf\"],\"x\":[", discrete(d) ? "true" : "false", discrete(d) ? "pmf" : "pdf");
  int np = discrete(d) ? (int)(hi - lo) + 1 : 300; for (int i = 0; i < np; i++) { if (i) dput(","); dnum(discrete(d) ? lo + i : lo + (hi - lo) * i / (np - 1)); }
  dput("],\"ys\":[["); for (int i = 0; i < np; i++) { if (i) dput(","); dnum(dpdf(d, discrete(d) ? lo + i : lo + (hi - lo) * i / (np - 1))); } dput("],["); for (int i = 0; i < np; i++) { if (i) dput(","); dnum(dcdf(d, discrete(d) ? lo + i : lo + (hi - lo) * i / (np - 1), NULL)); } dput("]],\"value\":"); dnum(v); dput(",\"mark\":"); dnum(fn == 2 ? v : x); dput("}");
  return mkstr("dist");
}
/* ---------------- descriptive statistics, tests, regression ---------------- */
static int dcmp(const void *p, const void *q) { double a = *(const double *)p, b = *(const double *)q; return a < b ? -1 : a > b; }
static double D1[DMAX], D2[DMAX], DS[DMAX];
static double meanv(const double *x, int n) { double s = 0; for (int i = 0; i < n; i++) s += x[i]; double m = s / n, c = 0; for (int i = 0; i < n; i++) c += x[i] - m; return m + c / n; }
static double varv(const double *x, int n, double m) { double s = 0, c = 0; for (int i = 0; i < n; i++) { s += (x[i] - m) * (x[i] - m); c += x[i] - m; } return (s - c * c / n) / (n - 1); }
static double qtile(const double *s, int n, double p) { double h = (n - 1) * p; int i = (int)floor(h); if (i >= n - 1) return s[n - 1]; return s[i] + (h - i) * (s[i + 1] - s[i]); }
static void histo(const double *x, int n) { double lo = x[0], hi = x[0]; for (int i = 1; i < n; i++) { lo = fmin(lo, x[i]); hi = fmax(hi, x[i]); } int nb = (int)ceil(log2(n) + 1); if (nb < 5) nb = 5; if (nb > 40) nb = 40; if (hi == lo) { lo -= 0.5; hi += 0.5; }
  int cnt[40] = { 0 }; for (int i = 0; i < n; i++) { int k = (int)((x[i] - lo) / (hi - lo) * nb); if (k >= nb) k = nb - 1; cnt[k]++; }
  dput(",\"hist\":{\"lo\":"); dnum(lo); dput(",\"hi\":"); dnum(hi); dput(",\"counts\":["); for (int k = 0; k < nb; k++) dput("%s%d", k ? "," : "", cnt[k]); dput("]}"); }
static void kv(const char *k, double v, int last) { char b[40]; fmtd(v, b); ct("%s = %s%s", k, b, last ? "" : ", "); cl("\\mathrm{%s} = %s%s", k, b, last ? "" : ",\\ "); dput(",\"%s\":", k); dnum(v); }
static N *describe_(N **a, int n) {
  g_op = "stats"; NARG(1, 1); int m = getd(a[0], D1, DMAX, "The data"); if (m < 2) fail(1, "Need at least 2 data values");
  memcpy(DS, D1, sizeof(double) * (size_t)m); qsort(DS, (size_t)m, sizeof(double), dcmp); double mu = meanv(D1, m), var = varv(D1, m, mu), sd = sqrt(var), m3 = 0, m4 = 0;
  for (int i = 0; i < m; i++) { double z = D1[i] - mu; m3 += z * z * z; m4 += z * z * z * z; } double vp = var * (m - 1) / m; double sk = m3 / m / pow(vp, 1.5), ku = m4 / m / (vp * vp) - 3;
  g_numeric = 1; g_method = "two-pass compensated mean and variance; linear-interpolation quartiles (type 7)"; cbegin(); dput("{\"kind\":\"stats\"");
  kv("n", m, 0); kv("mean", mu, 0); kv("median", qtile(DS, m, 0.5), 0); kv("var", var, 0); kv("sd", sd, 0); kv("sem", sd / sqrt(m), 0); kv("min", DS[0], 0); kv("Q1", qtile(DS, m, 0.25), 0); kv("Q3", qtile(DS, m, 0.75), 0); kv("max", DS[m - 1], 0); kv("sum", mu * m, 0);
  if (var > 0) { kv("skewness", sk, 0); kv("kurtosis", ku, 1); } else { ct("(all values equal)"); }
  note("var and sd use the sample (n - 1) denominator; skewness and excess kurtosis are the population (biased) moments."); histo(D1, m); darr("data", D1, m < 4000 ? m : 4000); dput("}");
  return mkstr("describe");
}
static double tp(double t, double df, int tail) { double q; P1 = df; double P = dcdf(DT, t, &q); return tail == 0 ? 2 * fmin(P, q) : tail < 0 ? P : q; }
static double zp(double z, int tail) { double q; P1 = 0; P2 = 1; double P = dcdf(DN, z, &q); return tail == 0 ? 2 * fmin(P, q) : tail < 0 ? P : q; }
static int gettail(N **a, int n, int k) { if (n <= k) return 0; const char *s = sname(a[k]); if (!strcmp(s, "two")) return 0; if (!strcmp(s, "left") || !strcmp(s, "less")) return -1; if (!strcmp(s, "right") || !strcmp(s, "greater")) return 1; fail(1, "Tail must be two, left or right"); return 0; }
static const char *TAILN[] = { "left-tailed", "two-sided", "right-tailed" };
static void testout(const char *nm, const char *sym, double stat, double df, double df2, double p) {
  cbegin(); char b1[40], b2[40]; fmtd(stat, b1); fmtd(p, b2); const char *ts = sym[0] == '\\' ? "chi2" : sym;
  if (df2 > 0) { ct("%s = %s, df = (%.10g, %.10g), p = %s", ts, b1, df, df2, b2); cl("%s = %s,\\ \\mathrm{df} = (%.10g, %.10g),\\ p = %s", sym, b1, df, df2, b2); }
  else if (df > 0) { ct("%s = %s, df = %.10g, p = %s", ts, b1, df, b2); cl("%s = %s,\\ \\mathrm{df} = %.10g,\\ p = %s", sym, b1, df, b2); }
  else { ct("%s = %s, p = %s", ts, b1, b2); cl("%s = %s,\\ p = %s", sym, b1, b2); }
  dput("{\"kind\":\"test\",\"test\":\"%s\",\"statistic\":", nm); dnum(stat); dput(",\"df\":"); dnum(df); if (df2 > 0) { dput(",\"df2\":"); dnum(df2); } dput(",\"p\":"); dnum(p);
  g_numeric = 1; notef("%s at the 5%% level (p %s 0.05).", p < 0.05 ? "Reject H0" : "Do not reject H0", p < 0.05 ? "<" : ">=");
}
static void ciout(double lo, double hi, double lev) { dput(",\"ci\":["); dnum(lo); dput(","); dnum(hi); dput("],\"level\":"); dnum(lev); char b1[40], b2[40]; ct("; %.10g%% CI [%s, %s]", lev * 100, fmtd(lo, b1), fmtd(hi, b2)); cl(",\\ %.10g\\%%\\ \\mathrm{CI}\\ [%s, %s]", lev * 100, b1, b2); }
static double tcrit(double df, double lev) { P1 = df; return dicdf(DT, 1 - (1 - lev) / 2); }
static N *tests_(const char *nm, N **a, int n) {
#define TIS(s) (!strcmp(nm, s))
  if (!(TIS("ztest") || TIS("ttest") || TIS("ttest2") || TIS("pairedt") || TIS("chi2gof") || TIS("chi2ind") || TIS("ftest") || TIS("ci") || TIS("corr"))) return NULL;
  g_op = "stats";
  if (TIS("ci")) { NARG(2, 3); int m = getd(a[0], D1, DMAX, "The data"); if (m < 2) fail(1, "Need at least 2 data values"); double lev = getr(a[1]); if (!(lev > 0 && lev < 1)) fail(1, "The confidence level must be between 0 and 1 (e.g. 0.95)");
    double mu = meanv(D1, m), s = sqrt(varv(D1, m, mu)); double hw, sg = n == 3 ? getr(a[2]) : 0; if (n == 3) { P1 = 0; P2 = 1; hw = dicdf(DN, 1 - (1 - lev) / 2) * sg / sqrt(m); } else hw = tcrit(m - 1, lev) * s / sqrt(m);
    g_numeric = 1; cbegin(); char b[40]; ct("mean = %s", fmtd(mu, b)); cl("\\bar x = %s", b); dput("{\"kind\":\"test\",\"test\":\"ci\",\"mean\":"); dnum(mu); ciout(mu - hw, mu + hw, lev);
    g_method = n == 3 ? "z interval (known sigma)" : "Student t interval (sample sd, n - 1 df)"; notef("n = %d, sd = %.10g, half-width %.10g.", m, s, hw); histo(D1, m); dput("}"); return mkstr("ci"); }
  if (TIS("ztest")) { NARG(3, 4); int m = getd(a[0], D1, DMAX, "The data"); double mu0 = getr(a[1]), sg = getr(a[2]); if (!(sg > 0)) fail(1, "sigma must be positive"); int tail = gettail(a, n, 3);
    double mu = meanv(D1, m), z = (mu - mu0) / (sg / sqrt(m)), p = zp(z, tail); testout("z", "z", z, 0, 0, p); P1 = 0; P2 = 1; double zc_ = dicdf(DN, 0.975); ciout(mu - zc_ * sg / sqrt(m), mu + zc_ * sg / sqrt(m), 0.95); dput(",\"mean\":"); dnum(mu); dput("}");
    g_method = "one-sample z test (known sigma)"; notef("%s; n = %d, mean = %.10g.", TAILN[tail + 1], m, mu); return mkstr("test"); }
  if (TIS("ttest")) { NARG(2, 3); int m = getd(a[0], D1, DMAX, "The data"); if (m < 2) fail(1, "Need at least 2 data values"); double mu0 = getr(a[1]); int tail = gettail(a, n, 2);
    double mu = meanv(D1, m), s = sqrt(varv(D1, m, mu)); if (s == 0) fail(1, "The data have zero variance; the t statistic is undefined"); double t = (mu - mu0) / (s / sqrt(m)), p = tp(t, m - 1, tail);
    testout("t1", "t", t, m - 1, 0, p); double hw = tcrit(m - 1, 0.95) * s / sqrt(m); ciout(mu - hw, mu + hw, 0.95); dput(",\"mean\":"); dnum(mu); dput("}"); g_method = "one-sample Student t test"; notef("%s; n = %d, mean = %.10g, sd = %.10g.", TAILN[tail + 1], m, mu, s); return mkstr("test"); }
  if (TIS("pairedt")) { NARG(2, 3); int m = getd(a[0], D1, DMAX, "x"); if (getd(a[1], D2, DMAX, "y") != m) fail(1, "Paired data need equal lengths"); if (m < 2) fail(1, "Need at least 2 pairs"); int tail = gettail(a, n, 2);
    for (int i = 0; i < m; i++) D1[i] -= D2[i]; double mu = meanv(D1, m), s = sqrt(varv(D1, m, mu)); if (s == 0) fail(1, "The differences have zero variance"); double t = mu / (s / sqrt(m)), p = tp(t, m - 1, tail);
    testout("paired", "t", t, m - 1, 0, p); double hw = tcrit(m - 1, 0.95) * s / sqrt(m); ciout(mu - hw, mu + hw, 0.95); dput(",\"mean\":"); dnum(mu); dput("}"); g_method = "paired t test (one-sample t on the differences x - y)"; notef("%s; %d pairs, mean difference %.10g.", TAILN[tail + 1], m, mu); return mkstr("test"); }
  if (TIS("ttest2") || TIS("ftest")) { NARG(2, 4); int m1 = getd(a[0], D1, DMAX, "x"), m2 = getd(a[1], D2, DMAX, "y"); if (m1 < 2 || m2 < 2) fail(1, "Each sample needs at least 2 values");
    double u1 = meanv(D1, m1), u2 = meanv(D2, m2), v1 = varv(D1, m1, u1), v2 = varv(D2, m2, u2);
    if (TIS("ftest")) { if (v2 == 0) fail(1, "The second sample has zero variance"); int tail = gettail(a, n, 2); double F = v1 / v2, q; P1 = m1 - 1; P2 = m2 - 1; double P = dcdf(DF, F, &q), p = tail == 0 ? fmin(1, 2 * fmin(P, q)) : tail < 0 ? P : q;
      testout("F", "F", F, m1 - 1, m2 - 1, p); dput("}"); g_method = "F test for equal variances (ratio of sample variances)"; notef("%s; s1^2 = %.10g, s2^2 = %.10g.", TAILN[tail + 1], v1, v2); return mkstr("test"); }
    int pooled = 0, k = 2; if (n > 2 && a[2]->k == K_SYM && (!strcmp(sname(a[2]), "pooled") || !strcmp(sname(a[2]), "welch"))) { pooled = !strcmp(sname(a[2]), "pooled"); k = 3; } int tail = gettail(a, n, k);
    double se, df; if (pooled) { double sp = ((m1 - 1) * v1 + (m2 - 1) * v2) / (m1 + m2 - 2); se = sqrt(sp * (1.0 / m1 + 1.0 / m2)); df = m1 + m2 - 2; } else { double q1 = v1 / m1, q2 = v2 / m2; se = sqrt(q1 + q2); df = (q1 + q2) * (q1 + q2) / (q1 * q1 / (m1 - 1) + q2 * q2 / (m2 - 1)); }
    if (se == 0) fail(1, "Both samples have zero variance"); double t = (u1 - u2) / se, p = tp(t, df, tail); testout("t2", "t", t, df, 0, p); double hw = tcrit(df, 0.95) * se; ciout(u1 - u2 - hw, u1 - u2 + hw, 0.95); dput(",\"diff\":"); dnum(u1 - u2); dput("}");
    g_method = pooled ? "two-sample t test, pooled variance" : "Welch two-sample t test (unequal variances, Welch-Satterthwaite df)"; notef("%s; means %.10g and %.10g.", TAILN[tail + 1], u1, u2); return mkstr("test"); }
  if (TIS("chi2gof")) { NARG(1, 2); int m = getd(a[0], D1, DMAX, "Observed counts"); double tot = 0; for (int i = 0; i < m; i++) tot += D1[i]; if (m < 2) fail(1, "Need at least 2 categories");
    if (n == 2) { if (getd(a[1], D2, DMAX, "Expected") != m) fail(1, "Observed and expected need the same length"); double te = 0; for (int i = 0; i < m; i++) te += D2[i]; for (int i = 0; i < m; i++) D2[i] *= tot / te; } else for (int i = 0; i < m; i++) D2[i] = tot / m;
    double X = 0, small = 0; for (int i = 0; i < m; i++) { if (!(D2[i] > 0)) fail(1, "Expected counts must be positive"); X += (D1[i] - D2[i]) * (D1[i] - D2[i]) / D2[i]; if (D2[i] < 5) small = 1; }
    double q; P1 = m - 1; dcdf(DCHI, X, &q); testout("chi2gof", "\\chi^2", X, m - 1, 0, q); dput("}"); g_method = "Pearson chi-square goodness-of-fit test"; if (small) note("Warning: some expected counts are below 5; the chi-square approximation may be poor."); return mkstr("test"); }
  if (TIS("chi2ind")) { NARG(1, 1); getmat(a[0], &MA, "The contingency table"); needreal(&MA, "chi2ind"); int r = MA.r, c = MA.c; if (r < 2 || c < 2) fail(1, "Need at least a 2 x 2 table");
    double R[MD] = { 0 }, Cc[MD] = { 0 }, T_ = 0; for (int i = 0; i < r; i++) for (int j = 0; j < c; j++) { double v = creal(AT(&MA, i, j)); if (v < 0) fail(1, "Counts must be non-negative"); R[i] += v; Cc[j] += v; T_ += v; }
    double X = 0, small = 0; for (int i = 0; i < r; i++) for (int j = 0; j < c; j++) { double e = R[i] * Cc[j] / T_; if (!(e > 0)) fail(1, "A row or column total is zero"); X += (creal(AT(&MA, i, j)) - e) * (creal(AT(&MA, i, j)) - e) / e; if (e < 5) small = 1; }
    double q; P1 = (r - 1) * (c - 1); dcdf(DCHI, X, &q); testout("chi2ind", "\\chi^2", X, (r - 1) * (c - 1), 0, q); dput("}"); g_method = "Pearson chi-square test of independence (no continuity correction)"; if (small) note("Warning: some expected counts are below 5."); return mkstr("test"); }
  /* corr */
  NARG(2, 2); int m = getd(a[0], D1, DMAX, "x"); if (getd(a[1], D2, DMAX, "y") != m) fail(1, "x and y need the same length"); if (m < 3) fail(1, "Need at least 3 pairs");
  double u1 = meanv(D1, m), u2 = meanv(D2, m), sxy = 0, sxx = 0, syy = 0; for (int i = 0; i < m; i++) { sxy += (D1[i] - u1) * (D2[i] - u2); sxx += (D1[i] - u1) * (D1[i] - u1); syy += (D2[i] - u2) * (D2[i] - u2); }
  if (sxx == 0 || syy == 0) fail(1, "A variable has zero variance; correlation is undefined"); double r = sxy / sqrt(sxx * syy), t = r * sqrt((m - 2) / fmax(1e-300, 1 - r * r)), p = fabs(r) >= 1 ? 0 : tp(t, m - 2, 0);
  g_numeric = 1; cbegin(); dput("{\"kind\":\"scatter\""); kv("cov", sxy / (m - 1), 0); kv("r", r, 0); kv("R2", r * r, 0); kv("p", p, 1); darr("px", D1, m); darr("py", D2, m); dput("}");
  g_method = "Pearson product-moment correlation; sample covariance (n - 1); p from t = r sqrt((n-2)/(1-r^2))"; notef("n = %d; two-sided test of zero correlation.", m); return mkstr("corr");
}
#define RMAX 5000
static double XR[10][RMAX];
static N *regress_(N **a, int n) {
  g_op = "stats"; NARG(2, 2); N *X = a[0]; int k = (X->k == K_VEC && X->n > 0 && X->a[0]->k == K_VEC) ? X->n : 1; if (k > 9) fail(1, "At most 9 predictors");
  int m = 0; for (int j = 0; j < k; j++) { int mm = getd(k == 1 ? X : X->a[j], XR[j + 1], RMAX, "Predictor"); if (j && mm != m) fail(1, "All predictors need the same length"); m = mm; }
  if (getd(a[1], YS, DMAX, "y") != m) fail(1, "y needs one value per observation"); int p = k + 1; if (m <= p) fail(1, "Need more observations than coefficients");
  for (int i = 0; i < m; i++) XR[0][i] = 1;
  /* Householder QR of the m x p design (column-major in XR) */
  static double Q[10][RMAX], R[10][10], qy[RMAX]; for (int j = 0; j < p; j++) memcpy(Q[j], XR[j], sizeof(double) * (size_t)m); memcpy(qy, YS, sizeof(double) * (size_t)m);
  for (int j = 0; j < p; j++) { double nr = 0; for (int i = j; i < m; i++) nr += Q[j][i] * Q[j][i]; nr = sqrt(nr); if (nr == 0) fail(1, "The predictors are linearly dependent (singular design matrix)");
    double al = Q[j][j] > 0 ? -nr : nr; Q[j][j] -= al; double vn = 0; for (int i = j; i < m; i++) vn += Q[j][i] * Q[j][i];
    for (int c = j + 1; c < p; c++) { double s = 0; for (int i = j; i < m; i++) s += Q[j][i] * Q[c][i]; s = 2 * s / vn; for (int i = j; i < m; i++) Q[c][i] -= s * Q[j][i]; }
    { double s = 0; for (int i = j; i < m; i++) s += Q[j][i] * qy[i]; s = 2 * s / vn; for (int i = j; i < m; i++) qy[i] -= s * Q[j][i]; }
    R[j][j] = al; for (int c = j + 1; c < p; c++) R[j][c] = Q[c][j]; if (fabs(al) < 1e-12 * nr) fail(1, "The predictors are (nearly) collinear"); }
  double beta[10]; for (int j = p - 1; j >= 0; j--) { double s = qy[j]; for (int c = j + 1; c < p; c++) s -= R[j][c] * beta[c]; beta[j] = s / R[j][j]; }
  double Ri[10][10] = { { 0 } }; for (int c = 0; c < p; c++) for (int j = c; j >= 0; j--) { double s = (j == c); for (int q = j + 1; q <= c; q++) s -= R[j][q] * Ri[q][c]; Ri[j][c] = s / R[j][j]; }
  double ym = meanv(YS, m), sse = 0, sst = 0; for (int i = 0; i < m; i++) { double f = 0; for (int j = 0; j < p; j++) f += beta[j] * XR[j][i]; DS[i] = f; sse += (YS[i] - f) * (YS[i] - f); sst += (YS[i] - ym) * (YS[i] - ym); }
  int dfe = m - p; double s2 = sse / dfe, R2 = sst > 0 ? 1 - sse / sst : 1, aR2 = 1 - (1 - R2) * (m - 1) / dfe, Fs = ((sst - sse) / k) / s2, Fq; P1 = k; P2 = dfe; dcdf(DF, Fs, &Fq);
  cbegin(); g_numeric = 1; char b1[40]; ct("y = "); cl("\\hat y = "); dput("{\"kind\":\"%s\",\"coef\":[", k == 1 ? "fit" : "regress");
  double se[10], pv[10]; for (int j = 0; j < p; j++) { double v = 0; for (int c = j; c < p; c++) v += Ri[j][c] * Ri[j][c]; se[j] = sqrt(s2 * v); double t = se[j] > 0 ? beta[j] / se[j] : INFINITY; pv[j] = se[j] > 0 ? tp(t, dfe, 0) : 0;
    dput("%s{\"b\":", j ? "," : ""); dnum(beta[j]); dput(",\"se\":"); dnum(se[j]); dput(",\"t\":"); dnum(t); dput(",\"p\":"); dnum(pv[j]); dput("}");
    fmtd(fabs(beta[j]), b1); if (!j) { ct("%s%s", beta[j] < 0 ? "-" : "", b1); cl("%s%s", beta[j] < 0 ? "-" : "", b1); } else { ct(" %s %s*x%d", beta[j] < 0 ? "-" : "+", b1, j); cl(" %s %s\\,x_{%d}", beta[j] < 0 ? "-" : "+", b1, j); } }
  dput("]"); ct("; R^2 = %.10g", R2); cl(",\\quad R^2 = %.10g", R2);
  { char b[400]; int q = 0; q += snprintf(b, sizeof b, "Coefficients (estimate, SE, p):"); for (int j = 0; j < p && q < 340; j++) q += snprintf(b + q, sizeof b - (size_t)q, " b%d = %.8g (SE %.4g, p = %.3g)%s", j, beta[j], se[j], pv[j], j < p - 1 ? ";" : "."); note(b); }
  notef("n = %d, adjusted R^2 = %.8g, residual SE = %.8g, F = %.6g on (%d, %d) df, p = %.3g.", m, aR2, sqrt(s2), Fs, k, dfe, Fq);
  dput(",\"R2\":"); dnum(R2); dput(",\"adjR2\":"); dnum(aR2); dput(",\"F\":"); dnum(Fs); dput(",\"Fp\":"); dnum(Fq); dput(",\"s\":"); dnum(sqrt(s2)); dput(",\"df\":%d", dfe);
  if (k == 1) { double lo = XR[1][0], hi = lo; for (int i = 0; i < m; i++) { lo = fmin(lo, XR[1][i]); hi = fmax(hi, XR[1][i]); } dput(",\"xlabel\":\"x\",\"labels\":[\"fit\"],\"x\":["); dnum(lo); dput(","); dnum(hi); dput("],\"ys\":[["); dnum(beta[0] + beta[1] * lo); dput(","); dnum(beta[0] + beta[1] * hi); dput("]]"); darr("px", XR[1], m); darr("py", YS, m); }
  else { darr("px", YS, m); darr("py", DS, m); }
  dput("}"); g_err = sqrt(s2); g_method = "ordinary least squares via Householder QR; SE from s^2 (R^T R)^-1; t-distribution p-values";
  return mkstr("regress");
}
static N *nlfmod; static int nlx, nlp; static N *nlJ[NV];
static double nlres(const double *pp, double *r, int m) { for (int j = 0; j < nlp; j++) symval[vv[j]] = pp[j]; double s = 0; for (int i = 0; i < m; i++) { r[i] = YS[i] - evald(nlfmod, nlx, XS[i]); s += r[i] * r[i]; } return s; }
static double nlcurve(double x, int k) { (void)k; return evald(nlfmod, nlx, x); }
static N *nlfit_(N **a, int n) {
  g_op = "stats"; NARG(6, 7); nlfmod = a[0]; nlx = needsym(a[1]); getvs(a[2]); nlp = nvar; int ok_[NV + 1]; for (int i = 0; i < nvar; i++) ok_[i] = vv[i]; ok_[nvar] = nlx; chkfree(nlfmod, ok_, nvar + 1);
  double pp[NV]; getpt(a[3], pp, "The starting parameters"); int m = getd(a[4], XS, DMAX, "x data"); if (getd(a[5], YS, DMAX, "y data") != m) fail(1, "x and y data need the same length"); if (m <= nlp) fail(1, "Need more data points than parameters");
  int maxit = n > 6 ? needint(a[6], 1, 100000) : 500; for (int j = 0; j < nlp; j++) nlJ[j] = D(nlfmod, vv[j]);
  static double r[DMAX], rn[DMAX]; double S = nlres(pp, r, m), lam = 1e-3; numfin(S, "the residual at the start"); hn = 0; hpush(0, S, 0); int it, conv = 0;
  double JTJ[MAXS][MAXS], g[MAXS];
  for (it = 1; it <= maxit; it++) {
    for (int j = 0; j < nlp; j++) { g[j] = 0; for (int q = 0; q < nlp; q++) JTJ[j][q] = 0; }
    for (int i = 0; i < m; i++) { double Ji[NV]; for (int j = 0; j < nlp; j++) Ji[j] = evald(nlJ[j], nlx, XS[i]); for (int j = 0; j < nlp; j++) { g[j] += Ji[j] * r[i]; for (int q = 0; q < nlp; q++) JTJ[j][q] += Ji[j] * Ji[q]; } }
    double Sn = S, step[NV], pn_[NV]; int acc = 0;
    for (int tries = 0; tries < 40; tries++) { double A[MAXS][MAXS], d[MAXS]; for (int j = 0; j < nlp; j++) { d[j] = g[j]; for (int q = 0; q < nlp; q++) A[j][q] = JTJ[j][q] + (j == q) * lam * fmax(JTJ[j][j], 1e-12); }
      lsolve_d(nlp, A, d); for (int j = 0; j < nlp; j++) { step[j] = d[j]; pn_[j] = pp[j] + d[j]; } Sn = nlres(pn_, rn, m); if (isfinite(Sn) && Sn < S) { acc = 1; break; } lam *= 10; if (lam > 1e16) break; }
    if (!acc) { nlres(pp, r, m); double gn = 0; for (int j = 0; j < nlp; j++) gn = fmax(gn, fabs(g[j])); if (gn <= 1e-8 * (1 + S)) conv = 1; break; }
    double rel = 0; for (int j = 0; j < nlp; j++) { rel = fmax(rel, fabs(step[j]) / (1e-12 + fabs(pp[j]))); pp[j] = pn_[j]; } memcpy(r, rn, sizeof(double) * (size_t)m); double dS = S - Sn; S = Sn; lam = fmax(lam / 10, 1e-15); hpush(it, S, lam);
    if (rel < 1e-12 || dS <= 1e-15 * S || S == 0) { conv = 1; break; } }
  if (!conv) { char b[200]; snprintf(b, sizeof b, "Levenberg-Marquardt did not converge in %d iterations (SSR %.6g); no fit reported. Try better starting values", maxit, S); fail(3, b); }
  nlres(pp, r, m); for (int j = 0; j < nlp; j++) for (int q = 0; q < nlp; q++) JTJ[j][q] = 0;
  for (int i = 0; i < m; i++) { double Ji[NV]; for (int j = 0; j < nlp; j++) Ji[j] = evald(nlJ[j], nlx, XS[i]); for (int j = 0; j < nlp; j++) for (int q = 0; q < nlp; q++) JTJ[j][q] += Ji[j] * Ji[q]; }
  MA.r = MA.c = nlp; MA.cx = 0; for (int j = 0; j < nlp; j++) for (int q = 0; q < nlp; q++) AT(&MA, j, q) = JTJ[j][q]; minv(&MB, &MA);
  double ym = meanv(YS, m), sst = 0; for (int i = 0; i < m; i++) sst += (YS[i] - ym) * (YS[i] - ym); double s2 = S / (m - nlp), R2 = sst > 0 ? 1 - S / sst : 1;
  g_numeric = 1; g_err = sqrt(s2); g_method = "Levenberg-Marquardt with the symbolic Jacobian; SE from s^2 (J^T J)^-1"; cbegin(); char b[40]; dput("{\"kind\":\"fit\",\"params\":[");
  for (int j = 0; j < nlp; j++) { double se = sqrt(s2 * creal(AT(&MB, j, j))); f15(pp[j], b); ct("%s%s = %s", j ? ", " : "", syms[vv[j]], b); cl("%s%s = %s", j ? ",\\ " : "", syms[vv[j]], b); dput("%s{\"value\":", j ? "," : ""); dnum(pp[j]); dput(",\"se\":"); dnum(se); dput("}"); notef("SE(%s) = %.4g.", syms[vv[j]], se); }
  dput("]"); ct("; R^2 = %.10g", R2); cl(",\\quad R^2 = %.10g", R2); notef("%d iterations; SSR = %.6g, residual SE = %.6g, n = %d.", it, S, sqrt(s2), m);
  double lo = XS[0], hi = XS[0]; for (int i = 0; i < m; i++) { lo = fmin(lo, XS[i]); hi = fmax(hi, XS[i]); } for (int j = 0; j < nlp; j++) symval[vv[j]] = pp[j];
  const char *lb_[] = { "model" }; curve(300, lo, hi, nlcurve, 1, lb_, "x"); darr("px", XS, m); darr("py", YS, m); dput(",\"R2\":"); dnum(R2); dput(",\"ssr\":"); dnum(S); dput(",\"iterations\":%d}", it);
  return mkstr("nlfit");
}
/* ---------------- seeded random numbers (xoshiro256**) and Monte Carlo ---------------- */
static uint64_t xs_[4];
static uint64_t rotl_(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
static uint64_t xnext(void) { uint64_t r = rotl_(xs_[1] * 5, 7) * 9, t = xs_[1] << 17; xs_[2] ^= xs_[0]; xs_[3] ^= xs_[1]; xs_[1] ^= xs_[2]; xs_[0] ^= xs_[3]; xs_[2] ^= t; xs_[3] = rotl_(xs_[3], 45); return r; }
static void xseed(uint64_t s) { for (int i = 0; i < 4; i++) { uint64_t z = (s += 0x9E3779B97F4A7C15ULL); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL; z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL; xs_[i] = z ^ (z >> 31); } }
static double xu(void) { return (double)(xnext() >> 11) * 0x1.0p-53; }
static double xnorm(void) { double u, v, s; do { u = 2 * xu() - 1; v = 2 * xu() - 1; s = u * u + v * v; } while (s >= 1 || s == 0); return u * sqrt(-2 * log(s) / s); }
static uint64_t getseed(N *e) { if (!isint(e) || e->p < 0) fail(1, "The seed must be a non-negative whole number"); return (uint64_t)e->p; }
static N *rng_(N **a, int n) {
  g_op = "stats"; NARG(2, 5); int m = needint(a[0], 1, DMAX); xseed(getseed(a[1])); int d = n > 2 ? dist_id(a[2]) : DUNI; P1 = 0; P2 = 1; if (d == DN) { P1 = 0; P2 = 1; } if (d == DEXP) P1 = 1;
  if (n > 3) P1 = getr(a[3]); if (n > 4) P2 = getr(a[4]); dcheck(d); if (d != DUNI && d != DN && d != DEXP && d != DPOI) fail(2, "rng supports uniform, normal, exponential and poisson");
  for (int i = 0; i < m; i++) { double v; if (d == DUNI) v = P1 + (P2 - P1) * xu(); else if (d == DN) v = P1 + P2 * xnorm(); else if (d == DEXP) v = -log1p(-xu()) / P1; else { double L = exp(-P1), p = 1; int k = 0; if (P1 > 500) fail(1, "Poisson rate too large for the inversion sampler (limit 500)"); do { k++; p *= xu(); } while (p > L); v = k - 1; } D1[i] = v; }
  double mu = meanv(D1, m), sd = m > 1 ? sqrt(varv(D1, m, mu)) : 0; cbegin(); int sh = m < 64 ? m : 64; char bq[40]; ct("["); cl("\\left["); for (int i = 0; i < sh; i++) { fmtd(D1[i], bq); ct("%s%s", i ? ", " : "", bq); cl("%s%s", i ? ",\\ " : "", bq); } ct("]"); cl("\\right]");
  if (sh < m) { ct(" ... (%d values)", m); cl("\\ \\ldots\\ (%d)", m); }
  g_numeric = 1; g_method = "xoshiro256** generator seeded by splitmix64 (reproducible); Marsaglia polar method for normals; inversion for exponential/Poisson"; notef("%d %s samples, seed %llu: sample mean %.8g, sd %.8g.", m, DNAME[d], (unsigned long long)getseed(a[1]), mu, sd);
  dput("{\"kind\":\"stats\""); histo(D1, m); darr("data", D1, m < 4000 ? m : 4000); dput("}"); return mkstr("rng");
}
static N *mc_(const char *nm, N **a, int n) {
  g_op = "stats"; int ispi = !strcmp(nm, "mcpi"); long m; static double cx[64], cy[64]; int nc = 0; double est, se;
  if (ispi) { NARG(2, 2); if (!isint(a[0]) || a[0]->p < 10 || a[0]->p > 50000000) fail(1, "Samples must be between 10 and 50,000,000"); m = (long)a[0]->p; xseed(getseed(a[1]));
    long hit = 0; long nxt = 10; for (long i = 1; i <= m; i++) { double x = xu(), y = xu(); if (x * x + y * y < 1) hit++; if (i == nxt || i == m) { if (nc < 64) { cx[nc] = (double)i; cy[nc] = 4.0 * hit / i; nc++; } nxt = (long)(nxt * 1.4) + 1; } }
    double p = (double)hit / m; est = 4 * p; se = 4 * sqrt(p * (1 - p) / m); }
  else { NARG(6, 6); N *f = a[0]; vv[0] = needsym(a[1]); nvar = 1; chkvars(f); double A = getr(a[2]), B = getr(a[3]); if (!isint(a[4]) || a[4]->p < 10 || a[4]->p > 20000000) fail(1, "Samples must be between 10 and 20,000,000"); m = (long)a[4]->p; xseed(getseed(a[5]));
    double s = 0, s2 = 0; long nxt = 10; for (long i = 1; i <= m; i++) { double y = evald(f, vv[0], A + (B - A) * xu()); if (!isfinite(y)) fail(3, "The integrand is not finite at a sampled point"); s += y; s2 += y * y; if (i == nxt || i == m) { if (nc < 64) { cx[nc] = (double)i; cy[nc] = (B - A) * s / i; nc++; } nxt = (long)(nxt * 1.4) + 1; } }
    double mu = s / m, var = fmax(0, (s2 - m * mu * mu) / (m - 1)); est = (B - A) * mu; se = (B - A) * sqrt(var / m); }
  g_numeric = 1; g_err = se; cbegin(); char b1[40], b2[40]; f15(est, b1); fmtd(se, b2); ct("%s ± %s (1 SE)", b1, b2); cl("%s \\pm %s\\ (1\\,\\mathrm{SE})", b1, b2);
  notef("%ld samples, seed %llu; 95%% interval [%.10g, %.10g]. The error decreases like 1/sqrt(n).", m, (unsigned long long)getseed(a[ispi ? 1 : 5]), est - 1.959963984540054 * se, est + 1.959963984540054 * se);
  if (ispi) notef("|estimate - pi| = %.3g (%.2f standard errors).", fabs(est - M_PI), fabs(est - M_PI) / se);
  g_method = ispi ? "Monte Carlo: fraction of uniform points in the unit quarter disc, x4 (xoshiro256**)" : "plain Monte Carlo integration with uniform sampling (xoshiro256**)";
  dput("{\"kind\":\"mc\",\"xlabel\":\"samples n\",\"labels\":[\"estimate\"]"); darr("x", cx, nc); dput(",\"ys\":["); dput("["); for (int i = 0; i < nc; i++) { if (i) dput(","); dnum(cy[i]); } dput("]]"); if (ispi) { dput(",\"ref\":"); dnum(M_PI); }
  dput(",\"estimate\":"); dnum(est); dput(",\"se\":"); dnum(se); dput(",\"n\":%ld}", m); return mkstr("mc");
}
/* ---------------- visualisation grids ---------------- */
static double VG[121 * 121], VU[41 * 41], VW[41 * 41];
static N *grid_(const char *nm, N **a, int n) {
  g_op = "visual"; int vf = !strcmp(nm, "vfield");
  if (!vf) { NARG(7, 8); N *f = a[0]; vv[0] = needsym(a[1]); vv[1] = needsym(a[4]); nvar = 2; chkvars(f); double x0 = getr(a[2]), x1 = getr(a[3]), y0 = getr(a[5]), y1 = getr(a[6]); int g = n > 7 ? needint(a[7], 4, 100) : 40;
    if (!(x1 > x0 && y1 > y0)) fail(1, "Need x0 < x1 and y0 < y1"); double lo = INFINITY, hi = -INFINITY; int bad = 0;
    for (int j = 0; j <= g; j++) for (int i = 0; i <= g; i++) { double p[2] = { x0 + (x1 - x0) * i / g, y0 + (y1 - y0) * j / g }, z = fat(f, p); VG[j * (g + 1) + i] = z; if (isfinite(z)) { lo = fmin(lo, z); hi = fmax(hi, z); } else bad++; }
    if (!isfinite(lo)) fail(3, "The function is not finite anywhere on the grid");
    g_numeric = 1; g_method = !strcmp(nm, "surface") ? "function sampled on a uniform grid in C; drawn as a shaded 3D mesh (canvas, painter's algorithm)" : "function sampled on a uniform grid in C; contour lines by marching squares at 12 levels"; cbegin();
    ct("z = f(%s, %s) on [%.6g, %.6g] x [%.6g, %.6g], %d x %d grid; z in [%.6g, %.6g]", syms[vv[0]], syms[vv[1]], x0, x1, y0, y1, g + 1, g + 1, lo, hi); cl("z\\ \\text{on}\\ [%.6g, %.6g]\\times[%.6g, %.6g],\\ z \\in [%.6g, %.6g]", x0, x1, y0, y1, lo, hi);
    if (bad) notef("%d grid points were not finite and are left as gaps.", bad);
    dput("{\"kind\":\"%s\",\"nx\":%d,\"ny\":%d,\"x0\":", nm, g + 1, g + 1); dnum(x0); dput(",\"x1\":"); dnum(x1); dput(",\"y0\":"); dnum(y0); dput(",\"y1\":"); dnum(y1); dput(",\"zmin\":"); dnum(lo); dput(",\"zmax\":"); dnum(hi);
    dput(",\"xlabel\":\"%s\",\"ylabel\":\"%s\",\"z\":[", syms[vv[0]], syms[vv[1]]); for (int i = 0; i < (g + 1) * (g + 1); i++) { if (i) dput(","); dnum(VG[i]); } dput("],\"levels\":[");
    for (int k = 1; k <= 12; k++) { if (k > 1) dput(","); dnum(lo + (hi - lo) * k / 13); } dput("]}"); return mkstr(nm); }
  NARG(8, 11); N *P = a[0], *Q = a[1]; vv[0] = needsym(a[2]); vv[1] = needsym(a[5]); nvar = 2; chkvars(P); chkvars(Q); double x0 = getr(a[3]), x1 = getr(a[4]), y0 = getr(a[6]), y1 = getr(a[7]); int g = n > 8 ? needint(a[8], 4, 40) : 20;
  if (!(x1 > x0 && y1 > y0)) fail(1, "Need x0 < x1 and y0 < y1"); double mx = 0;
  for (int j = 0; j <= g; j++) for (int i = 0; i <= g; i++) { double p[2] = { x0 + (x1 - x0) * i / g, y0 + (y1 - y0) * j / g }; double u = fat(P, p), w = fat(Q, p); VU[j * (g + 1) + i] = u; VW[j * (g + 1) + i] = w; if (isfinite(u) && isfinite(w)) mx = fmax(mx, hypot(u, w)); }
  dput("{\"kind\":\"vfield\",\"nx\":%d,\"ny\":%d,\"x0\":", g + 1, g + 1); dnum(x0); dput(",\"x1\":"); dnum(x1); dput(",\"y0\":"); dnum(y0); dput(",\"y1\":"); dnum(y1); dput(",\"xlabel\":\"%s\",\"ylabel\":\"%s\"", syms[vv[0]], syms[vv[1]]);
  darr("u", VU, (g + 1) * (g + 1)); darr("v", VW, (g + 1) * (g + 1)); dput(",\"maxnorm\":"); dnum(mx); int ntr = 0;
  if (n > 9 && !isnone(a[9])) { N *S = a[9]; if (S->k != K_VEC) fail(1, "Starting points must be a list [[x0, y0], ...]"); double T = n > 10 ? getr(a[10]) : 10; if (!(T > 0) || T > 1e4) fail(1, "The trajectory time must be in (0, 1e4]");
    int ns = S->a[0]->k == K_VEC ? S->n : 1; if (ns > 12) fail(1, "At most 12 starting points"); dput(",\"traj\":[");
    for (int s = 0; s < ns; s++) { N *pt = S->a[0]->k == K_VEC ? S->a[s] : S; if (pt->k != K_VEC || pt->n != 2) fail(1, "Each starting point must be [x, y]"); if (s) dput(",");
      dput("[");  for (int dir = -1; dir <= 1; dir += 2) { double y[2] = { getr(pt->a[0]), getr(pt->a[1]) }, h = dir * T / 400; static double tx[401], ty[401]; int k = 0; tx[k] = y[0]; ty[k] = y[1]; k++;
        for (int st = 0; st < 400; st++) { double k1[2], k2[2], k3[2], k4[2], t[2]; k1[0] = fat(P, y); k1[1] = fat(Q, y); t[0] = y[0] + h / 2 * k1[0]; t[1] = y[1] + h / 2 * k1[1]; k2[0] = fat(P, t); k2[1] = fat(Q, t); t[0] = y[0] + h / 2 * k2[0]; t[1] = y[1] + h / 2 * k2[1]; k3[0] = fat(P, t); k3[1] = fat(Q, t); t[0] = y[0] + h * k3[0]; t[1] = y[1] + h * k3[1]; k4[0] = fat(P, t); k4[1] = fat(Q, t);
          for (int q = 0; q < 2; q++) y[q] += h / 6 * (k1[q] + 2 * k2[q] + 2 * k3[q] + k4[q]); if (!isfinite(y[0]) || !isfinite(y[1]) || fabs(y[0] - (x0 + x1) / 2) > 3 * (x1 - x0) || fabs(y[1] - (y0 + y1) / 2) > 3 * (y1 - y0)) break; tx[k] = y[0]; ty[k] = y[1]; k++; }
        if (dir > 0) dput(","); dput("{\"x\":["); for (int i = 0; i < k; i++) { if (i) dput(","); dnum(tx[i]); } dput("],\"y\":["); for (int i = 0; i < k; i++) { if (i) dput(","); dnum(ty[i]); } dput("]}"); }
      dput("]"); ntr++; } dput("]"); }
  dput("}"); g_numeric = 1; g_method = ntr ? "vector field sampled in C; trajectories by fixed-step RK4 forward and backward in time" : "vector field (P, Q) sampled on a uniform grid in C"; cbegin();
  ct("(dx/dt, dy/dt) = (P, Q) on [%.6g, %.6g] x [%.6g, %.6g]; max |F| = %.6g", x0, x1, y0, y1, mx); cl("\\vec F = (P, Q)\\ \\text{on}\\ [%.6g, %.6g]\\times[%.6g, %.6g],\\ \\max|\\vec F| = %.6g", x0, x1, y0, y1, mx);
  if (ntr) notef("%d trajectories (phase portrait), 400 RK4 steps each way.", ntr); return mkstr("vfield");
}
static N *call_num2(const char *nm, N **a, int n) {
#define NIS(s) (!strcmp(nm, s))
  if (NIS("fzero")) return fzero_(a, n); if (NIS("proots")) return proots_(a, n); if (NIS("nsolve")) return nsolve_(a, n); if (NIS("quadn")) return quadn_(a, n);
  if (NIS("interp")) return interp_(a, n); if (NIS("spline")) return spline_(a, n); if (NIS("fminbnd")) return fminbnd_(a, n); if (NIS("minimize")) return minimize_(a, n);
  if (NIS("cminimize")) return cminimize_(a, n); if (NIS("linprog")) return linprog_(a, n); if (NIS("nlfit")) return nlfit_(a, n); if (NIS("regress")) return regress_(a, n);
  if (NIS("describe")) return describe_(a, n); if (NIS("pdf") || NIS("cdf") || NIS("icdf")) return dist_(nm, a, n); if (NIS("rng")) return rng_(a, n);
  if (NIS("mcpi") || NIS("mcint")) return mc_(nm, a, n); if (NIS("surface") || NIS("contour") || NIS("vfield")) return grid_(nm, a, n);
  return tests_(nm, a, n);
}
