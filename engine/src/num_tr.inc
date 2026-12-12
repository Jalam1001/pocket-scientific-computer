/* v0.6.1: integral transforms and signal processing */
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
static int polyroots(int d, const double *c, zc *z) { /* Durand-Kerner on c[0] + c[1] x + ... + c[d] x^d */
  zc p[64]; for (int i = 0; i <= d; i++) p[i] = c[i] / c[d];
  for (int i = 0; i < d; i++) z[i] = cpow(0.4 + 0.9 * _Complex_I, i) * (1 + fabs(creal(p[0])));
  for (int it = 0; it < 2000; it++) { double mv = 0;
    for (int i = 0; i < d; i++) { zc num_ = 1, den = 1; num_ = p[d]; for (int k = d - 1; k >= 0; k--) num_ = num_ * z[i] + p[k]; for (int j = 0; j < d; j++) if (j != i) den *= z[i] - z[j]; if (den == 0) den = 1e-12; zc dz = num_ / den; z[i] -= dz; if (cabs(dz) > mv) mv = cabs(dz); }
    if (mv < 1e-15) break; }
  return 1;
}
static int ratapprox_t(double x, int64_t *pp, int64_t *qq, double tol) {
  if (!isfinite(x) || fabs(x) > 1e9) return 0;
  double r = x; int64_t h0 = 0, h1 = 1, k0 = 1, k1 = 0;
  for (int i = 0; i < 40; i++) { double a_ = floor(r); int64_t ai = (int64_t)a_; int64_t h2 = ai * h1 + h0, k2 = ai * k1 + k0; if (k2 > 100000) break; h0 = h1; h1 = h2; k0 = k1; k1 = k2;
    if (fabs((double)h1 / (double)k1 - x) <= tol * fmax(1, fabs(x))) { *pp = h1; *qq = k1; return 1; } if (r - a_ < 1e-15) break; r = 1 / (r - a_); }
  return 0;
}
static int ratapprox(double x, int64_t *pp, int64_t *qq) { return ratapprox_t(x, pp, qq, 1e-9); }
static N *numlike(double x, int *exact) { int64_t p, q; if (ratapprox(x, &p, &q) && fabs((double)p / (double)q - x) <= 1e-12 * fmax(1, fabs(x))) return num(p, q); *exact = 0; return flt(x); }
static void ratsplit(N *F, N **nu, N **de) {
  *nu = ONE; *de = ONE; int nf = F->k == K_MUL ? F->n : 1;
  for (int i = 0; i < nf; i++) { N *g = F->k == K_MUL ? F->a[i] : F;
    if (g->k == K_POW && isint(g->a[1]) && g->a[1]->p < 0) *de = mul2(*de, pw(g->a[0], num(-g->a[1]->p, 1))); else *nu = mul2(*nu, g); }
  *nu = expand(*nu); *de = expand(*de);
}
static double vfy_laplace(N *f, int t, N *F, int s, double s0) {
  static N *g_f; N *ig = mul2(f, pw(mk(K_E), mul2(num(-1, 1), mul2(flt(s0), sym(t))))); g_f = ig; double r, e;
  if (numint(g_f, t, 0, 0, 0, 1, &r, &e) != 0) return INFINITY;
  return fabs(r - evald(F, s, s0)) / fmax(1, fabs(r));
}
static N *laplace_(N **a, int n) {
  g_op = "laplace";
  NARG(3, 3); int t = needsym(a[1]), s = needsym(a[2]); N *f = expand(a[0]); int okv[1] = { t }; chkfree(f, okv, 1);
  int nt = f->k == K_ADD ? f->n : 1; N *sum = ZERO; double amax = -INFINITY;
  for (int q = 0; q < nt; q++) {
    N *term = f->k == K_ADD ? f->a[q] : f, *c = ONE, *A = ZERO, *b = NULL; int k = 0, tr = 0; int nf = term->k == K_MUL ? term->n : 1;
    for (int i = 0; i < nf; i++) { N *g = term->k == K_MUL ? term->a[i] : term, *L1, *L0;
      if (!has(g, t)) { c = mul2(c, g); continue; }
      if (g->k == K_SYM) { k++; continue; }
      if (g->k == K_POW && g->a[0]->k == K_SYM && g->a[0]->p == t && isint(g->a[1]) && g->a[1]->p > 0 && g->a[1]->p < 30) { k += (int)g->a[1]->p; continue; }
      if (g->k == K_POW && g->a[0]->k == K_E && lin(g->a[1], t, &L1, &L0) && !hasany(L1)) { A = add2(A, L1); c = mul2(c, pw(mk(K_E), L0)); continue; }
      if (g->k == K_FN && !tr && (g->fn == F_SIN || g->fn == F_COS || g->fn == F_SINH || g->fn == F_COSH) && lin(g->a[0], t, &L1, &L0) && !hasany(L1)) {
        if (!iszero(L0)) fail(2, "Phase-shifted sin/cos (e.g. sin(3t+1)) is not in the transform table; expand it first");
        tr = g->fn == F_SIN ? 1 : g->fn == F_COS ? 2 : g->fn == F_SINH ? 3 : 4; b = L1; continue; }
      fail(2, "The Laplace transform of this term is not in the table (supported: sums of c*t^n*e^(a*t)*{1, sin, cos, sinh, cosh}(b*t))");
    }
    if (hasany(A) || (b && hasany(b))) fail(2, "Symbolic exponents need numeric coefficients in this version");
    double av = evald(A, -1, 0) + (tr >= 3 ? fabs(evald(b, -1, 0)) : 0); if (av > amax) amax = av;
    N *S = sub(sym(s), A), *G;
    if (!tr) { int64_t fk = 1; for (int i = 2; i <= k; i++) fk *= i; G = mul2(num(fk, 1), pw(S, num(-(k + 1), 1))); }
    else {
      N *den = tr <= 2 ? add2(pw(S, num(2, 1)), mul2(b, b)) : sub(pw(S, num(2, 1)), mul2(b, b));
      G = mul2(tr == 1 || tr == 3 ? b : S, inv(den));
      for (int i = 0; i < k; i++) G = neg(D(G, s));
      if (k) G = simplify_(G);
    }
    sum = add2(sum, mul2(c, G));
  }
  double s0 = (isfinite(amax) ? amax : 0) + 1.7, rel = vfy_laplace(a[0], t, sum, s, s0);
  if (!(rel < 1e-7)) fail(1, "Internal check failed: the table result did not match numerical integration; no result reported");
  g_op = "laplace"; g_method = "Laplace transform table + frequency shift + multiplication by t^n (-d/ds)"; notef("Valid for Re(s) > %.6g. Verified by numerical integration at s = %.4g.", isfinite(amax) ? amax : 0, s0);
  return sum;
}
static N *invlaplace_(N **a, int n) {
  g_op = "invlaplace";
  NARG(3, 3); int s = needsym(a[1]), t = needsym(a[2]); int okv[1] = { s }; chkfree(a[0], okv, 1);
  N *F = simplify_(a[0]), *nu, *de; ratsplit(F, &nu, &de); P Pn, Pd;
  if (!topoly(nu, s, &Pn) || !topoly(de, s, &Pd)) fail(2, "Inverse Laplace needs a rational function of s with numeric coefficients");
  if (Pd.d < 1) fail(2, "A polynomial in s transforms to impulses (Dirac delta), which need a future capability");
  if (Pn.d >= Pd.d) fail(2, "deg(numerator) >= deg(denominator): the inverse contains impulses (Dirac delta terms), which need a future capability");
  if (Pd.d > 20) fail(2, "Denominators above degree 20 are not supported");
  double cd[41]; for (int i = 0; i <= Pd.d; i++) cd[i] = nv(Pd.c[i]);
  zc z[40]; polyroots(Pd.d, cd, z);
  /* cluster */
  zc rt[40]; int mult[40], nr = 0, used[40] = { 0 };
  for (int i = 0; i < Pd.d; i++) { if (used[i]) continue; zc sum_ = z[i]; int m = 1; used[i] = 1; for (int j = i + 1; j < Pd.d; j++) if (!used[j] && cabs(z[j] - z[i]) < 1e-4 * fmax(1, cabs(z[i]))) { used[j] = 1; sum_ += z[j]; m++; } rt[nr] = sum_ / m; mult[nr++] = m; }
  N *De = frompoly(&Pd, s), *Nu = frompoly(&Pn, s), *dDe = D(De, s), *res = ZERO; int exact = 1; double maxre = -INFINITY;
  for (int r = 0; r < nr; r++) {
    double re = creal(rt[r]), im = cimag(rt[r]); if (re > maxre) maxre = re;
    double zt = (mult[r] > 1 ? 1e-5 : 1e-9) * fmax(1, cabs(rt[r]));
    if (fabs(im) <= zt) im = 0; else if (im < 0) continue;
    int64_t p1, q1, p2 = 0, q2 = 1; N *R = NULL;
    double tl = mult[r] > 1 ? 1e-5 : 1e-9;
    if (ratapprox_t(re, &p1, &q1, tl) && (im == 0 || ratapprox_t(im, &p2, &q2, tl))) {
      N *cand = add2(num(p1, q1), mul2(num(p2, q2), mk(K_I))), *v = subst(De, s, cand), *vr, *vi;
      if (cplx(v, &vr, &vi) && iszero(vr) && iszero(vi)) R = cand;
    }
    int m = mult[r];
    if (!R && m > 1) fail(2, "Repeated irrational or complex poles need a future capability");
    if (im != 0 && m > 1) fail(2, "Repeated complex poles need a future capability");
    N *T = sym(t);
    if (R && im == 0) { /* real rational pole, any multiplicity */
      N *rr = num(p1, q1); P lin_, Q = Pd, rem; lin_.d = 1; lin_.c[0] = num(-p1, q1); lin_.c[1] = ONE;
      for (int k = 0; k < m; k++) { P qq; pdivmod(&Q, &lin_, &qq, &rem); Q = qq; }
      N *G = mul2(Nu, inv(frompoly(&Q, s)));
      int64_t fac = 1;
      for (int j = m; j >= 1; j--) { int dk = m - j; N *Gd = G; for (int q = 0; q < dk; q++) Gd = D(Gd, s); if (dk > 1) fac *= dk; else fac = 1;
        int64_t f2 = 1; for (int q = 2; q <= dk; q++) f2 *= q; int64_t f3 = 1; for (int q = 2; q < j; q++) f3 *= q;
        N *Aj = mul2(subst(Gd, s, rr), num(1, f2)); Aj = simplify_(Aj);
        if (!iszero(Aj)) res = add2(res, mul3(mul2(Aj, num(1, f3)), pw(T, num(j - 1, 1)), pw(mk(K_E), mul2(rr, T)))); }
    } else if (R) { /* complex rational simple pair */
      N *Rv = mul2(subst(Nu, s, R), inv(subst(dDe, s, R))), *u, *v; if (!cplx(Rv, &u, &v)) fail(1, "Could not evaluate a residue");
      N *al_ = num(p1, q1), *be = num(p2, q2);
      res = add2(res, mul3(num(2, 1), pw(mk(K_E), mul2(al_, T)), sub(mul2(u, fnc(F_COS, mul2(be, T))), mul2(v, fnc(F_SIN, mul2(be, T))))));
    } else { /* numeric simple pole */
      exact = 0; zc r0 = re + im * _Complex_I, nn = 0, dd = 0; for (int i = Pn.d; i >= 0; i--) nn = nn * r0 + nv(Pn.c[i]); for (int i = Pd.d; i >= 1; i--) dd = dd * r0 + i * nv(Pd.c[i]);
      zc Rv = nn / dd;
      if (im == 0) res = add2(res, mul2(flt(creal(Rv)), pw(mk(K_E), mul2(flt(re), T))));
      else res = add2(res, mul3(num(2, 1), pw(mk(K_E), mul2(flt(re), T)), sub(mul2(flt(creal(Rv)), fnc(F_COS, mul2(flt(im), T))), mul2(flt(cimag(Rv)), fnc(F_SIN, mul2(flt(im), T))))));
    }
  }
  double s0 = maxre + 1.3, rel = vfy_laplace(res, t, a[0], s, s0);
  if (!(rel < 1e-6)) fail(1, "Internal check failed: the inverse did not transform back to F(s); no result reported");
  g_op = "invlaplace"; g_method = exact ? "partial fractions / residues at exact rational poles (Heaviside cover-up), exact" : "residues at numerically located poles (Durand-Kerner)";
  if (!exact) { g_numeric = 1; note("Some poles are irrational, so coefficients are numerical (about 12 digits)."); }
  notef("Valid for t >= 0. Verified by transforming back numerically at s = %.4g.", s0);
  return res;
}
/* Fourier transform table (F(w) = integral f(t) e^(-i w t) dt) for Gaussian, two-sided exponential and Lorentzian terms */
static N *fourier_(N **a, int n, int inverse) {
  g_op = inverse ? "ifourier" : "fourier";
  NARG(3, 3); int t = needsym(a[1]), w = needsym(a[2]); N *f = expand(a[0]); int okv[1] = { t }; chkfree(f, okv, 1);
  int nt = f->k == K_ADD ? f->n : 1, exact = 1; N *sum = ZERO, *W = sym(w);
  for (int q = 0; q < nt; q++) {
    N *g = f->k == K_ADD ? f->a[q] : f;
    double g0 = evald(g, t, 0), g1 = evald(g, t, 1), ok = 0;
    if (fabs(evald(g, t, 0.7) - evald(g, t, -0.7)) > 1e-12 * (fabs(g0) + 1)) fail(2, "Only even standard forms are in the Fourier table (Gaussian, e^(-a|t|), 1/(t^2+a^2)); this term is not");
    static const double P_[3] = { 0.37, 1.3, 2.1 };
    if (g0 != 0 && g1 / g0 > 0 && g1 / g0 < 1) {
      double A = -log(g1 / g0); ok = 1; for (int i = 0; i < 3; i++) if (fabs(evald(g, t, P_[i]) - g0 * exp(-A * P_[i] * P_[i])) > 1e-10 * fabs(g0)) ok = 0;
      if (ok) { N *C = numlike(g0, &exact), *An = numlike(A, &exact);
        sum = add2(sum, mul3(C, pw(mul2(mk(K_PI), inv(An)), num(1, 2)), pw(mk(K_E), mul2(neg(pw(W, num(2, 1))), inv(mul2(num(4, 1), An)))))); continue; }
      ok = 1; for (int i = 0; i < 3; i++) if (fabs(evald(g, t, P_[i]) - g0 * exp(-A * P_[i])) > 1e-10 * fabs(g0)) ok = 0;
      if (ok) { N *C = numlike(g0, &exact), *An = numlike(A, &exact);
        sum = add2(sum, mul3(num(2, 1), mul2(C, An), inv(add2(mul2(An, An), pw(W, num(2, 1)))))); continue; }
      double Cl = 1 / (1 / g1 - 1 / g0), B = Cl / g0; ok = B > 0;
      for (int i = 0; i < 3 && ok; i++) if (fabs(evald(g, t, P_[i]) - Cl / (P_[i] * P_[i] + B)) > 1e-10 * fabs(g0)) ok = 0;
      if (ok) { N *C = numlike(Cl, &exact), *Bn = numlike(B, &exact), *An = pw(Bn, num(1, 2));
        sum = add2(sum, mul3(mul2(C, mk(K_PI)), inv(An), pw(mk(K_E), mul2(neg(An), fnc(F_ABS, W))))); continue; }
    }
    fail(2, "This term is not a standard Fourier form (supported: c*e^(-a t^2), c*e^(-a|t|), c/(t^2+a^2) with a > 0, and sums of them)");
  }
  if (inverse) sum = mul2(sum, inv(mul2(num(2, 1), mk(K_PI))));
  g_op = inverse ? "ifourier" : "fourier"; g_method = inverse ? "Fourier table (inverse, f(t) = 1/(2 pi) integral F(w) e^(i w t) dw), standard form identified numerically" : "Fourier table (F(w) = integral f(t) e^(-i w t) dt), standard form identified numerically";
  if (!exact) { g_numeric = 1; note("A parameter is not a simple rational number, so it is shown as a decimal."); }
  return sum;
}
static N *fseries_(N **a, int n) {
  g_op = "fourierseries";
  NARG(4, 4); int x = needsym(a[1]); double L = creal(zval(a[2])); int K = needint(a[3], 1, 50); N *f = a[0]; int okv[1] = { x }; chkfree(f, okv, 1);
  if (!(L > 0)) fail(1, "The half-period L must be positive");
  double A[51], B[51], err = 0, e1, r;
  for (int k = 0; k <= K; k++) {
    N *cs = fnc(F_COS, mul2(flt(k * M_PI / L), sym(x))), *sn = fnc(F_SIN, mul2(flt(k * M_PI / L), sym(x)));
    if (numint(mul2(f, cs), x, -L, 0, L, 0, &r, &e1) != 0) fail(3, "A Fourier coefficient integral did not converge"); A[k] = r / L; err = fmax(err, e1 / L);
    if (k) { if (numint(mul2(f, sn), x, -L, 0, L, 0, &r, &e1) != 0) fail(3, "A Fourier coefficient integral did not converge"); B[k] = r / L; err = fmax(err, e1 / L); } else B[0] = 0;
  }
  double mx = 0; for (int k = 0; k <= K; k++) mx = fmax(mx, fmax(fabs(A[k]), fabs(B[k]))); double zap = 1e-10 * fmax(mx, 1e-300) + 10 * err;
  cbegin(); char b1[40]; int any = 0;
  if (fabs(A[0]) > zap) { ct("%s", fmtd(A[0] / 2, b1)); cl("%s", b1); any = 1; }
  for (int k = 1; k <= K; k++) for (int w = 0; w < 2; w++) { double c = w ? B[k] : A[k]; if (fabs(c) <= zap) continue; fmtd(fabs(c), b1);
    ct("%s%s*%s(%d*pi*%s/%.10g)", any ? (c < 0 ? " - " : " + ") : (c < 0 ? "-" : ""), b1, w ? "sin" : "cos", k, syms[x], L);
    cl("%s%s\\%s\\left(\\frac{%d\\pi %s}{%.10g}\\right)", any ? (c < 0 ? " - " : " + ") : (c < 0 ? "-" : ""), b1, w ? "sin" : "cos", k, syms[x], L); any = 1; }
  if (!any) { ct("0"); cl("0"); }
  dput("{\"kind\":\"fseries\",\"xlabel\":\"%s\",\"a\":[", syms[x]); for (int k = 0; k <= K; k++) { if (k) dput(","); dnum(fabs(A[k]) <= zap ? 0 : A[k]); } dput("],\"b\":["); for (int k = 0; k <= K; k++) { if (k) dput(","); dnum(fabs(B[k]) <= zap ? 0 : B[k]); }
  dput("],\"labels\":[\"f\",\"S_%d\"],\"x\":[", K); for (int i = 0; i <= 400; i++) { if (i) dput(","); dnum(-L + 2 * L * i / 400); } dput("],\"ys\":[[");
  for (int i = 0; i <= 400; i++) { if (i) dput(","); dnum(evald(f, x, -L + 2 * L * i / 400)); } dput("],[");
  for (int i = 0; i <= 400; i++) { double xx = -L + 2 * L * i / 400, s_ = A[0] / 2; for (int k = 1; k <= K; k++) s_ += A[k] * cos(k * M_PI * xx / L) + B[k] * sin(k * M_PI * xx / L); if (i) dput(","); dnum(s_); } dput("]]}");
  g_op = "fourierseries"; g_numeric = 1; g_err = err; g_method = "Fourier coefficients by adaptive Gauss-Kronrod quadrature on [-L, L]";
  notef("Partial sum through k = %d; coefficients below %.2g are shown as 0.", K, zap);
  return mkstr("fs");
}
/* ---- FFT ---- */
#define FMAX 16384
static zc FA[4 * FMAX], FB[4 * FMAX], FX[FMAX];
static void fft2(zc *x, int n, int inv_) {
  for (int i = 1, j = 0; i < n; i++) { int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { zc t = x[i]; x[i] = x[j]; x[j] = t; } }
  for (int len = 2; len <= n; len <<= 1) { double ang = 2 * M_PI / len * (inv_ ? 1 : -1); zc wl = cos(ang) + sin(ang) * _Complex_I;
    for (int i = 0; i < n; i += len) { zc w_ = 1; for (int j = 0; j < len / 2; j++) { zc u = x[i + j], v = x[i + j + len / 2] * w_; x[i + j] = u + v; x[i + j + len / 2] = u - v; w_ *= wl; } } }
}
static int fftany(zc *x, int n, int inv_) { /* returns 0 radix-2, 1 Bluestein */
  if ((n & (n - 1)) == 0) { fft2(x, n, inv_); return 0; }
  int m = 1; while (m < 2 * n - 1) m <<= 1;
  double sg = inv_ ? 1 : -1;
  for (int i = 0; i < m; i++) FA[i] = FB[i] = 0;
  for (int k = 0; k < n; k++) { double ang = sg * M_PI * (double)((long long)k * k % (2LL * n)) / n; zc w_ = cos(ang) + sin(ang) * _Complex_I; FA[k] = x[k] * w_; FB[k] = conj(w_); if (k) FB[m - k] = conj(w_); }
  fft2(FA, m, 0); fft2(FB, m, 0); for (int i = 0; i < m; i++) FA[i] *= FB[i]; fft2(FA, m, 1);
  for (int k = 0; k < n; k++) { double ang = sg * M_PI * (double)((long long)k * k % (2LL * n)) / n; zc w_ = cos(ang) + sin(ang) * _Complex_I; x[k] = FA[k] / m * w_; }
  return 1;
}
static int getlist(N *v, zc *x, int maxn, const char *what) {
  if (v->k != K_VEC || v->n < 1) { char b[100]; snprintf(b, sizeof b, "%s must be a list [x0, x1, ...]", what); fail(1, b); }
  if (v->n > maxn) fail(1, "List too long for this operation");
  for (int i = 0; i < v->n; i++) x[i] = zval(v->a[i]);
  return v->n;
}
static void emitlist(zc *x, int n, const char *key) {
  double mx = 0; for (int i = 0; i < n; i++) mx = fmax(mx, cabs(x[i])); double zap = 1e-12 * (mx > 1 ? mx : 1); char b[80];
  int show = n > 64 ? 64 : n; ct("["); cl("\\left[");
  for (int i = 0; i < show; i++) { fmtz(x[i], zap, b); ct("%s%s", i ? ", " : "", b); cl("%s%s", i ? ",\\ " : "", b); }
  if (show < n) { ct(", ... (%d values)", n); cl(",\\ \\ldots\\ (%d\\ values)", n); }
  ct("]"); cl("\\right]");
  dput("%s\"%s\":{\"re\":[", g_dn > 1 ? "," : "", key); for (int i = 0; i < n; i++) { if (i) dput(","); dnum(fabs(creal(x[i])) <= zap ? 0 : creal(x[i])); } dput("],\"im\":[");
  for (int i = 0; i < n; i++) { if (i) dput(","); dnum(fabs(cimag(x[i])) <= zap ? 0 : cimag(x[i])); } dput("]}");
}
static N *signal_(const char *nm, N **a, int n) {
#define SIS(s) (!strcmp(nm, s))
  if (!(SIS("fft") || SIS("ifft") || SIS("dft") || SIS("spectrum") || SIS("convolve") || SIS("xcorr") || SIS("filter") || SIS("fir") || SIS("butter2") || SIS("freqz"))) return NULL;
  g_op = "signal"; g_numeric = 1; cbegin(); dput("{");
  if (SIS("fft") || SIS("ifft") || SIS("dft")) {
    NARG(1, 1); int len = getlist(a[0], FX, FMAX, "The signal"), inv_ = SIS("ifft");
    if (SIS("dft")) { if (len > 4096) fail(1, "dft() is the O(n^2) reference; use fft() above 4096 points"); static zc y[4096]; for (int k = 0; k < len; k++) { zc s = 0; for (int j = 0; j < len; j++) { double ang = -2 * M_PI * (double)((long long)j * k % len) / len; s += FX[j] * (cos(ang) + sin(ang) * _Complex_I); } y[k] = s; } memcpy(FX, y, sizeof(zc) * (size_t)len); g_method = "direct DFT, O(n^2)"; }
    else { int bl = fftany(FX, len, inv_); if (inv_) for (int i = 0; i < len; i++) FX[i] /= len; g_method = bl ? "FFT via Bluestein's chirp-z algorithm (exact DFT for any length)" : "radix-2 Cooley-Tukey FFT"; }
    dput("\"kind\":\"fft\""); emitlist(FX, len, "X"); notef("%s of %d points; X_k = sum x_n e^(%si 2 pi k n / N)%s.", inv_ ? "Inverse transform" : "Transform", len, inv_ ? "+" : "-", inv_ ? ", divided by N" : "");
  } else if (SIS("spectrum")) {
    NARG(4, 4); int t = needsym(a[1]); double fs = creal(zval(a[2])); int len = needint(a[3], 8, FMAX); int okv[1] = { t }; chkfree(a[0], okv, 1);
    if (!(fs > 0)) fail(1, "The sampling rate must be positive");
    for (int i = 0; i < len; i++) FX[i] = evald(a[0], t, i / fs);
    static double xs[FMAX]; for (int i = 0; i < len; i++) xs[i] = creal(FX[i]);
    int bl = fftany(FX, len, 0); int half = len / 2; static double amp[FMAX / 2 + 1];
    for (int k = 0; k <= half; k++) amp[k] = cabs(FX[k]) / len * (k == 0 || (len % 2 == 0 && k == half) ? 1 : 2);
    double mx = 0; for (int k = 0; k <= half; k++) mx = fmax(mx, amp[k]);
    int pk[16], np = 0; for (int k = 1; k < half && np < 16; k++) if (amp[k] > 0.05 * mx && amp[k] >= amp[k - 1] && amp[k] > amp[k + 1]) pk[np++] = k;
    if (amp[0] > 0.05 * mx && np < 16) { for (int i = np; i > 0; i--) pk[i] = pk[i - 1]; pk[0] = 0; np++; }
    ct("peaks: "); cl("\\text{peaks: }");
    for (int i = 0; i < np; i++) { char b1[40], b2[40]; fmtd(pk[i] * fs / len, b1); fmtd(amp[pk[i]], b2); ct("%s%s Hz (amplitude %s)", i ? ", " : "", b1, b2); cl("%s%s\\,\\mathrm{Hz}\\ (%s)", i ? ",\\ " : "", b1, b2); }
    if (!np) { ct("none"); cl("\\text{none}"); }
    dput("\"kind\":\"spectrum\",\"xlabel\":\"f (Hz)\",\"labels\":[\"amplitude\"],\"x\":["); for (int k = 0; k <= half; k++) { if (k) dput(","); dnum(k * fs / len); } dput("],\"ys\":[["); for (int k = 0; k <= half; k++) { if (k) dput(","); dnum(amp[k]); }
    dput("]],\"time\":{\"x\":["); int sh = len < 1000 ? len : 1000; for (int i = 0; i < sh; i++) { if (i) dput(","); dnum(i / fs); } dput("],\"y\":["); for (int i = 0; i < sh; i++) { if (i) dput(","); dnum(xs[i]); } dput("]},\"peaks\":[");
    for (int i = 0; i < np; i++) { if (i) dput(","); dput("["); dnum(pk[i] * fs / len); dput(","); dnum(amp[pk[i]]); dput("]"); } dput("]");
    g_method = bl ? "one-sided amplitude spectrum, FFT via Bluestein (any length), rectangular window" : "one-sided amplitude spectrum, radix-2 FFT, rectangular window";
    notef("%d samples at %.6g Hz, resolution %.4g Hz. Peaks above 5%% of the maximum are listed; off-bin frequencies leak into neighbouring bins.", len, fs, fs / len);
  } else if (SIS("convolve") || SIS("xcorr")) {
    NARG(2, 2); static zc xa_[8192], xb_[8192], y[16384]; int na = getlist(a[0], xa_, 8192, "The first signal"), nb = getlist(a[1], xb_, 8192, "The second signal"), ny = na + nb - 1;
    for (int k = 0; k < ny; k++) { zc s = 0;
      if (SIS("convolve")) { for (int i = 0; i < na; i++) { int j = k - i; if (j >= 0 && j < nb) s += xa_[i] * xb_[j]; } }
      else { int lag = k - (nb - 1); for (int i = 0; i < nb; i++) { int j = i + lag; if (j >= 0 && j < na) s += xa_[j] * conj(xb_[i]); } }
      y[k] = s; }
    dput("\"kind\":\"%s\"", nm); emitlist(y, ny, "y");
    g_method = SIS("convolve") ? "direct linear convolution (full, length na+nb-1)" : "cross-correlation c[k] = sum a[n+k] conj(b[n]), lags -(nb-1)...(na-1) (full)";
  } else if (SIS("filter")) {
    NARG(3, 3); static zc bb[512], aa[512], xx[FMAX], yy[FMAX]; int nb = getlist(a[0], bb, 512, "b"), na = getlist(a[1], aa, 512, "a"), nx = getlist(a[2], xx, FMAX, "x");
    if (aa[0] == 0) fail(1, "a[0] must be nonzero");
    for (int i = 0; i < nx; i++) { zc s = 0; for (int k = 0; k < nb && k <= i; k++) s += bb[k] * xx[i - k]; for (int k = 1; k < na && k <= i; k++) s -= aa[k] * yy[i - k]; yy[i] = s / aa[0]; if (!isfinite(cabs(yy[i]))) fail(3, "The filter output became non-finite (unstable IIR filter?)"); }
    dput("\"kind\":\"filter\""); emitlist(yy, nx, "y"); g_method = na > 1 ? "IIR difference equation a[0] y[n] = sum b[k] x[n-k] - sum a[k] y[n-k] (direct form I)" : "FIR filter (direct convolution)";
  } else if (SIS("fir")) {
    NARG(3, 4); int nt = needint(a[0], 3, 511); double fc = creal(zval(a[1])), fs = creal(zval(a[2])); int hp = n == 4 && a[3]->k == K_SYM && !strcmp(syms[a[3]->p], "highpass");
    if (!(fc > 0 && fc < fs / 2)) fail(1, "The cutoff must be between 0 and fs/2"); if (hp && nt % 2 == 0) fail(1, "High-pass FIR filters need an odd number of taps");
    static zc h[512]; double wc = 2 * fc / fs, M = nt - 1, sum = 0;
    for (int i = 0; i < nt; i++) { double k = i - M / 2, sc = k == 0 ? wc : sin(M_PI * wc * k) / (M_PI * k), w_ = 0.54 - 0.46 * cos(2 * M_PI * i / M); h[i] = sc * w_; sum += creal(h[i]); }
    for (int i = 0; i < nt; i++) h[i] /= sum;
    if (hp) { for (int i = 0; i < nt; i++) h[i] = -h[i]; h[nt / 2] += 1; }
    dput("\"kind\":\"fir\""); emitlist(h, nt, "h"); g_method = hp ? "windowed-sinc FIR (Hamming window), spectral inversion for high-pass" : "windowed-sinc FIR low-pass (Hamming window), unit DC gain";
  } else if (SIS("butter2")) {
    NARG(2, 2); double fc = creal(zval(a[0])), fs = creal(zval(a[1])); if (!(fc > 0 && fc < fs / 2)) fail(1, "The cutoff must be between 0 and fs/2");
    double K = tan(M_PI * fc / fs), q = M_SQRT2, nrm = 1 / (1 + K * q + K * K); zc b3[3] = { K * K * nrm, 2 * K * K * nrm, K * K * nrm }, a3[3] = { 1, 2 * (K * K - 1) * nrm, (1 - K * q + K * K) * nrm };
    ct("b = "); cl("b = "); emitlist(b3, 3, "b"); sep(); ct("a = "); cl("a = "); emitlist(a3, 3, "a"); dput(",\"kind\":\"iir\""); g_method = "2nd-order Butterworth low-pass by the bilinear transform (prewarped)";
  } else {
    NARG(4, 4); static zc bb[512], aa[512]; int nb = getlist(a[0], bb, 512, "b"), na = getlist(a[1], aa, 512, "a"), np = needint(a[2], 8, 8192); double fs = creal(zval(a[3]));
    dput("\"kind\":\"freqz\",\"xlabel\":\"f (Hz)\",\"labels\":[\"|H| (dB)\",\"phase (rad)\"],\"x\":["); for (int k = 0; k < np; k++) { if (k) dput(","); dnum(k * fs / 2 / (np - 1)); } dput("],\"ys\":[[");
    static double mag[8192], ph[8192]; double f3 = NAN, g0 = 0;
    for (int k = 0; k < np; k++) { double w_ = M_PI * k / (np - 1); zc z1 = cos(w_) - sin(w_) * _Complex_I, num_ = 0, den = 0, zp = 1; for (int i = 0; i < nb || i < na; i++) { if (i < nb) num_ += bb[i] * zp; if (i < na) den += aa[i] * zp; zp *= z1; }
      zc H = num_ / den; mag[k] = 20 * log10(cabs(H) + 1e-300); ph[k] = carg(H); if (!k) g0 = mag[0]; else if (isnan(f3) && mag[k] < g0 - 3.0103) f3 = k * fs / 2 / (np - 1); }
    for (int k = 0; k < np; k++) { if (k) dput(","); dnum(mag[k]); } dput("],["); for (int k = 0; k < np; k++) { if (k) dput(","); dnum(ph[k]); } dput("]]");
    char b1[40], b2[40]; fmtd(mag[0], b1); fmtd(mag[np - 1], b2); ct("gain at 0 Hz = %s dB, at Nyquist = %s dB", b1, b2); cl("|H(0)| = %s\\,\\mathrm{dB},\\ |H(f_s/2)| = %s\\,\\mathrm{dB}", b1, b2);
    if (!isnan(f3)) notef("-3 dB point near %.4g Hz (grid resolution %.3g Hz).", f3, fs / 2 / (np - 1));
    g_method = "frequency response H(e^{iw}) = B/A evaluated on a uniform grid";
  }
  dput("}");
  return mkstr("sig");
}
static N *call_num2(const char *nm, N **a, int n);
static N *call_num(const char *nm, N **a, int n) {
  N *r = call_num2(nm, a, n); if (r) return r;
  r = linalg(nm, a, n); if (r) return r;
  r = signal_(nm, a, n); if (r) return r;
  if (!strcmp(nm, "odesolve")) return odesolve(a, n);
  if (!strcmp(nm, "dsolve")) return dsolve_(a, n);
  if (!strcmp(nm, "bvp")) return bvp_(a, n);
  if (!strcmp(nm, "heat") || !strcmp(nm, "wave")) return pde1(nm, a, n);
  if (!strcmp(nm, "laplace2d")) return laplace2d(a, n);
  if (!strcmp(nm, "laplace")) return laplace_(a, n);
  if (!strcmp(nm, "invlaplace")) return invlaplace_(a, n);
  if (!strcmp(nm, "fourier")) return fourier_(a, n, 0);
  if (!strcmp(nm, "ifourier")) return fourier_(a, n, 1);
  if (!strcmp(nm, "fourierseries")) return fseries_(a, n);
  return NULL;
}
