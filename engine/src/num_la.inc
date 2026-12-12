/* v0.6.1 numerical extension: linear algebra, ODE/BVP/PDE solvers, integral transforms, signal processing.
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
   Included by cas.c (shares the parser, expression trees and evaluator). All results are computed here, in C. */
typedef double _Complex zc;
#define MD 40
static char g_data[400000];
static int g_dn;
static int g_ctn, g_cln;
static void dput(const char *fmt, ...) { va_list ap_; va_start(ap_, fmt); if (g_dn < (int)sizeof g_data - 1) { int k = vsnprintf(g_data + g_dn, sizeof g_data - (size_t)g_dn, fmt, ap_); if (k > 0) g_dn += k; if (g_dn > (int)sizeof g_data - 1) g_dn = (int)sizeof g_data - 1; } va_end(ap_); }
static void dnum(double x) { if (isfinite(x)) dput("%.17g", x); else dput("null"); }
static void ct(const char *fmt, ...) { va_list ap_; va_start(ap_, fmt); if (g_ctn < (int)sizeof g_ctext - 1) { int k = vsnprintf(g_ctext + g_ctn, sizeof g_ctext - (size_t)g_ctn, fmt, ap_); if (k > 0) g_ctn += k; if (g_ctn > (int)sizeof g_ctext - 1) g_ctn = (int)sizeof g_ctext - 1; } va_end(ap_); }
static void cl(const char *fmt, ...) { va_list ap_; va_start(ap_, fmt); if (g_cln < (int)sizeof g_clatex - 1) { int k = vsnprintf(g_clatex + g_cln, sizeof g_clatex - (size_t)g_cln, fmt, ap_); if (k > 0) g_cln += k; if (g_cln > (int)sizeof g_clatex - 1) g_cln = (int)sizeof g_clatex - 1; } va_end(ap_); }
static void cbegin(void) { g_ctn = g_cln = 0; g_ctext[0] = g_clatex[0] = 0; }
static char *fmtd(double x, char *b) { if (x == 0 || fabs(x) < 1e-300) x = 0; snprintf(b, 32, "%.12g", x); if (!strcmp(b, "-0")) strcpy(b, "0"); return b; }
static char *fmtz(zc z, double zap, char *b) {
  double re = creal(z), im = cimag(z); char r1[32], r2[32];
  if (fabs(re) <= zap) re = 0;
  if (fabs(im) <= zap) im = 0;
  if (im == 0) return fmtd(re, b);
  if (re == 0) { snprintf(b, 64, "%si", fmtd(im, r2)); return b; }
  snprintf(b, 64, "%s%s%si", fmtd(re, r1), im < 0 ? "-" : "+", fmtd(fabs(im), r2)); return b;
}
static void numfin(double x, const char *what) { if (!isfinite(x)) { char m[160]; snprintf(m, sizeof m, "Numerical instability: %s became non-finite; no value is reported", what); fail(3, m); } }
/* numeric scalar from an expression (complex allowed) */
static zc zval(N *e) {
  if (hasany(e)) fail(2, "Symbolic matrix or list entries need a future capability; enter numbers");
  N *re, *im;
  if (hasI(e)) { if (!cplx(e, &re, &im)) fail(1, "Could not evaluate a complex entry"); double a = evald(re, -1, 0), b = evald(im, -1, 0); numfin(a + b, "an entry"); return a + b * _Complex_I; }
  double a = evald(e, -1, 0); numfin(a, "an entry"); return a;
}
typedef struct { int r, c, cx; zc v[MD * MD]; } Mat;
static Mat MA, MB, MC;
#define AT(M, i, j) ((M)->v[(i) * MD + (j)])
static void getmat(N *x, Mat *m, const char *nm) {
  if (x->k != K_VEC || x->n < 1) { char b[120]; snprintf(b, sizeof b, "%s must be a matrix [[a, b], [c, d]] or a vector [a, b]", nm); fail(1, b); }
  int rows = x->n, isrow = x->a[0]->k != K_VEC;
  if (isrow) { if (rows > MD) fail(1, "Vectors are limited to 40 entries in matrix operations"); m->r = rows; m->c = 1; }
  else { m->r = rows; m->c = x->a[0]->n; if (rows > MD || m->c > MD) fail(1, "Matrices are limited to 40 x 40 in this version"); }
  m->cx = 0;
  for (int i = 0; i < m->r; i++) for (int j = 0; j < m->c; j++) {
    N *e = isrow ? x->a[i] : (x->a[i]->k == K_VEC && x->a[i]->n == m->c ? x->a[i]->a[j] : NULL);
    if (!e) fail(1, "All matrix rows must have the same length");
    AT(m, i, j) = zval(e); if (cimag(AT(m, i, j)) != 0) m->cx = 1;
  }
}
static void needreal(Mat *m, const char *what) { if (m->cx) { char b[160]; snprintf(b, sizeof b, "%s of complex matrices needs a future capability (real matrices only)", what); fail(2, b); } }
static void needsq(Mat *m, const char *what) { if (m->r != m->c) { char b[120]; snprintf(b, sizeof b, "%s needs a square matrix", what); fail(1, b); } }
static double mmax(Mat *m) { double s = 0; for (int i = 0; i < m->r; i++) for (int j = 0; j < m->c; j++) if (cabs(AT(m, i, j)) > s) s = cabs(AT(m, i, j)); return s; }
static void emitmat(Mat *m, const char *name) {
  double zap = 1e-13 * (mmax(m) > 1 ? mmax(m) : 1); char b[80];
  if (name) { ct("%s = ", name); cl("%s = ", name); }
  int vec = m->c == 1;
  ct("["); cl(vec ? "\\begin{pmatrix} " : "\\begin{bmatrix} ");
  for (int i = 0; i < m->r; i++) {
    if (!vec) ct("%s[", i ? ", " : ""); else if (i) ct(", ");
    for (int j = 0; j < m->c; j++) { fmtz(AT(m, i, j), zap, b); ct("%s%s", j ? ", " : "", b); cl("%s%s", j ? " & " : "", b); }
    if (!vec) ct("]");
    cl(i < m->r - 1 ? " \\\\ " : "");
  }
  ct("]"); cl(vec ? " \\end{pmatrix}" : " \\end{bmatrix}");
}
static void datamat(Mat *m, const char *key) {
  dput("%s\"%s\":[", g_dn > 1 ? "," : "", key);
  for (int i = 0; i < m->r; i++) { dput(i ? ",[" : "["); for (int j = 0; j < m->c; j++) { if (j) dput(","); if (m->cx) { dput("["); dnum(creal(AT(m, i, j))); dput(","); dnum(cimag(AT(m, i, j))); dput("]"); } else dnum(creal(AT(m, i, j))); } dput("]"); }
  dput("]");
}
static void sep(void) { ct("; "); cl(",\\quad "); }
static void mcopy(Mat *d, Mat *s) { d->r = s->r; d->c = s->c; d->cx = s->cx; for (int i = 0; i < s->r; i++) for (int j = 0; j < s->c; j++) AT(d, i, j) = AT(s, i, j); }
static void mzero(Mat *m, int r, int c) { m->r = r; m->c = c; m->cx = 0; for (int i = 0; i < r; i++) for (int j = 0; j < c; j++) AT(m, i, j) = 0; }
static void mmulm(Mat *d, Mat *a, Mat *b) {
  if (a->c != b->r) fail(1, "Matrix dimensions do not agree for multiplication");
  static Mat t; mzero(&t, a->r, b->c);
  for (int i = 0; i < a->r; i++) for (int k = 0; k < a->c; k++) { zc x = AT(a, i, k); if (x != 0) for (int j = 0; j < b->c; j++) AT(&t, i, j) += x * AT(b, k, j); }
  t.cx = a->cx || b->cx; mcopy(d, &t);
}
static void mtrans(Mat *d, Mat *a, int conj_) { static Mat t; mzero(&t, a->c, a->r); for (int i = 0; i < a->r; i++) for (int j = 0; j < a->c; j++) AT(&t, j, i) = conj_ ? conj(AT(a, i, j)) : AT(a, i, j); t.cx = a->cx; mcopy(d, &t); }
/* LU with partial pivoting (complex); returns sign or 0 if singular to working precision */
static int perm[MD];
static int lu_(Mat *a, double *minpiv) {
  int n = a->r, s = 1; double scale = mmax(a); *minpiv = INFINITY;
  for (int i = 0; i < n; i++) perm[i] = i;
  for (int k = 0; k < n; k++) {
    int p = k; for (int i = k + 1; i < n; i++) if (cabs(AT(a, i, k)) > cabs(AT(a, p, k))) p = i;
    if (p != k) { for (int j = 0; j < n; j++) { zc t = AT(a, k, j); AT(a, k, j) = AT(a, p, j); AT(a, p, j) = t; } int t = perm[k]; perm[k] = perm[p]; perm[p] = t; s = -s; }
    double pv = cabs(AT(a, k, k)); if (pv < *minpiv) *minpiv = pv;
    if (pv <= 1e-14 * scale * n || pv == 0) return 0;
    for (int i = k + 1; i < n; i++) { zc f = AT(a, i, k) / AT(a, k, k); AT(a, i, k) = f; for (int j = k + 1; j < n; j++) AT(a, i, j) -= f * AT(a, k, j); }
  }
  return s;
}
static void lusolve(Mat *lu, zc *b, zc *x) {
  int n = lu->r; zc y[MD];
  for (int i = 0; i < n; i++) { zc s = b[perm[i]]; for (int j = 0; j < i; j++) s -= AT(lu, i, j) * y[j]; y[i] = s; }
  for (int i = n - 1; i >= 0; i--) { zc s = y[i]; for (int j = i + 1; j < n; j++) s -= AT(lu, i, j) * x[j]; x[i] = s / AT(lu, i, i); }
}
static void singular(void) { fail(1, "The matrix is singular (or numerically singular): no inverse or unique solution exists. Try pinv() or lstsq()"); }
static void minv(Mat *d, Mat *a) {
  static Mat lu; mcopy(&lu, a); double mp; if (!lu_(&lu, &mp)) singular();
  int n = a->r; mzero(d, n, n); d->cx = a->cx;
  for (int j = 0; j < n; j++) { zc e[MD], x[MD]; for (int i = 0; i < n; i++) e[i] = i == j; lusolve(&lu, e, x); for (int i = 0; i < n; i++) AT(d, i, j) = x[i]; }
}
static double norm1(Mat *a) { double m = 0; for (int j = 0; j < a->c; j++) { double s = 0; for (int i = 0; i < a->r; i++) s += cabs(AT(a, i, j)); if (s > m) m = s; } return m; }
static double fro(Mat *a) { double s = 0; for (int i = 0; i < a->r; i++) for (int j = 0; j < a->c; j++) s += creal(AT(a, i, j) * conj(AT(a, i, j))); return sqrt(s); }
/* one-sided Jacobi SVD (real): A (m x n, m >= n) = U S V^T; U m x n, S n, V n x n */

static void svd_(Mat *a, Mat *u, Mat *v, double *s) {
  int m = a->r, n = a->c; mcopy(u, a); mzero(v, n, n); for (int i = 0; i < n; i++) AT(v, i, i) = 1;
  for (int sweep = 0; sweep < 80; sweep++) {
    double off = 0;
    for (int p = 0; p < n - 1; p++) for (int q = p + 1; q < n; q++) {
      double al_ = 0, be = 0, ga = 0;
      for (int i = 0; i < m; i++) { double x = creal(AT(u, i, p)), y = creal(AT(u, i, q)); al_ += x * x; be += y * y; ga += x * y; }
      if (fabs(ga) <= 1e-15 * sqrt(al_ * be) || ga == 0) continue;
      off = fmax(off, fabs(ga) / sqrt(al_ * be));
      double ze = (be - al_) / (2 * ga), t = (ze >= 0 ? 1 : -1) / (fabs(ze) + sqrt(1 + ze * ze)), c = 1 / sqrt(1 + t * t), sn = c * t;
      for (int i = 0; i < m; i++) { double x = creal(AT(u, i, p)), y = creal(AT(u, i, q)); AT(u, i, p) = c * x - sn * y; AT(u, i, q) = sn * x + c * y; }
      for (int i = 0; i < n; i++) { double x = creal(AT(v, i, p)), y = creal(AT(v, i, q)); AT(v, i, p) = c * x - sn * y; AT(v, i, q) = sn * x + c * y; }
    }
    if (off < 1e-15) break;
  }
  for (int j = 0; j < n; j++) { double nr = 0; for (int i = 0; i < m; i++) nr += creal(AT(u, i, j)) * creal(AT(u, i, j)); nr = sqrt(nr); s[j] = nr; if (nr > 0) for (int i = 0; i < m; i++) AT(u, i, j) /= nr; }
  for (int i = 0; i < n; i++) { int b = i; for (int j = i + 1; j < n; j++) if (s[j] > s[b]) b = j; if (b != i) { double t = s[i]; s[i] = s[b]; s[b] = t; for (int k = 0; k < m; k++) { zc z = AT(u, k, i); AT(u, k, i) = AT(u, k, b); AT(u, k, b) = z; } for (int k = 0; k < n; k++) { zc z = AT(v, k, i); AT(v, k, i) = AT(v, k, b); AT(v, k, b) = z; } } }
}
/* thin SVD of any real matrix: A = U diag(s) V^T, k = min(m, n) */
static int svdany(Mat *a, Mat *u, Mat *v, double *s) {
  if (a->r >= a->c) { svd_(a, u, v, s); return a->c; }
  static Mat at; mtrans(&at, a, 0); svd_(&at, v, u, s); return a->r;
}
static double cond2(Mat *a, int *rank) {
  static Mat u, v; double s[MD]; int k = svdany(a, &u, &v, s);
  double tol = (a->r > a->c ? a->r : a->c) * 2.22e-16 * s[0]; int r = 0; for (int i = 0; i < k; i++) if (s[i] > tol) r++;
  if (rank) *rank = r;
  return s[k - 1] > 0 ? s[0] / s[k - 1] : INFINITY;
}
/* symmetric eigen (cyclic Jacobi) */
static void jacobi_(Mat *a, double *w, Mat *v) {
  int n = a->r; static Mat b; mcopy(&b, a); mzero(v, n, n); for (int i = 0; i < n; i++) AT(v, i, i) = 1;
  for (int sw = 0; sw < 100; sw++) {
    double off = 0; for (int p = 0; p < n; p++) for (int q = p + 1; q < n; q++) off += creal(AT(&b, p, q)) * creal(AT(&b, p, q));
    if (off < 1e-30 * (1 + fro(&b) * fro(&b))) break;
    for (int p = 0; p < n - 1; p++) for (int q = p + 1; q < n; q++) {
      double apq = creal(AT(&b, p, q)); if (fabs(apq) < 1e-300) continue;
      double th = (creal(AT(&b, q, q)) - creal(AT(&b, p, p))) / (2 * apq), t = (th >= 0 ? 1 : -1) / (fabs(th) + sqrt(th * th + 1)), c = 1 / sqrt(t * t + 1), s = t * c;
      for (int k = 0; k < n; k++) { double x = creal(AT(&b, k, p)), y = creal(AT(&b, k, q)); AT(&b, k, p) = c * x - s * y; AT(&b, k, q) = s * x + c * y; }
      for (int k = 0; k < n; k++) { double x = creal(AT(&b, p, k)), y = creal(AT(&b, q, k)); AT(&b, p, k) = c * x - s * y; AT(&b, q, k) = s * x + c * y; }
      for (int k = 0; k < n; k++) { double x = creal(AT(v, k, p)), y = creal(AT(v, k, q)); AT(v, k, p) = c * x - s * y; AT(v, k, q) = s * x + c * y; }
    }
  }
  for (int i = 0; i < n; i++) w[i] = creal(AT(&b, i, i));
  for (int i = 0; i < n; i++) { int m = i; for (int j = i + 1; j < n; j++) if (w[j] < w[m]) m = j; if (m != i) { double t = w[i]; w[i] = w[m]; w[m] = t; for (int k = 0; k < n; k++) { zc z = AT(v, k, i); AT(v, k, i) = AT(v, k, m); AT(v, k, m) = z; } } }
}
/* general real eigenvalues: Hessenberg reduction + shifted QR (Francis double shift, after EISPACK hqr) */
static int hqr_(Mat *a0, double *wr, double *wi) {
  int n = a0->r; static double h[MD][MD];
  for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) h[i][j] = creal(AT(a0, i, j));
  for (int m = 1; m < n - 1; m++) { double x = 0; int i = m;
    for (int j = m; j < n; j++) if (fabs(h[j][m - 1]) > fabs(x)) { x = h[j][m - 1]; i = j; }
    if (i != m) { for (int j = m - 1; j < n; j++) { double t = h[i][j]; h[i][j] = h[m][j]; h[m][j] = t; } for (int j = 0; j < n; j++) { double t = h[j][i]; h[j][i] = h[j][m]; h[j][m] = t; } }
    if (x != 0) for (i = m + 1; i < n; i++) { double y = h[i][m - 1]; if (y != 0) { y /= x; h[i][m - 1] = y; for (int j = m; j < n; j++) h[i][j] -= y * h[m][j]; for (int j = 0; j < n; j++) h[j][m] += y * h[j][i]; } }
  }
  for (int i = 2; i < n; i++) for (int j = 0; j < i - 1; j++) h[i][j] = 0;
  int nn = n - 1, its = 0; double anorm = 0, t = 0, p = 0, q = 0, r = 0, s, w, x, y, z;
  for (int i = 0; i < n; i++) for (int j = (i > 0 ? i - 1 : 0); j < n; j++) anorm += fabs(h[i][j]);
  while (nn >= 0) {
    int l;
    do {
      for (l = nn; l >= 1; l--) { s = fabs(h[l - 1][l - 1]) + fabs(h[l][l]); if (s == 0) s = anorm; if (fabs(h[l][l - 1]) + s == s) { h[l][l - 1] = 0; break; } }
      x = h[nn][nn];
      if (l == nn) { wr[nn] = x + t; wi[nn--] = 0; its = 0; }
      else {
        y = h[nn - 1][nn - 1]; w = h[nn][nn - 1] * h[nn - 1][nn];
        if (l == nn - 1) {
          p = 0.5 * (y - x); q = p * p + w; z = sqrt(fabs(q)); x += t;
          if (q >= 0) { z = p + (p >= 0 ? fabs(z) : -fabs(z)); wr[nn - 1] = wr[nn] = x + z; if (z != 0) wr[nn] = x - w / z; wi[nn - 1] = wi[nn] = 0; }
          else { wr[nn - 1] = wr[nn] = x + p; wi[nn - 1] = -(wi[nn] = z); }
          nn -= 2; its = 0;
        } else {
          if (its == 60) return 0;
          if (its == 10 || its == 20) { t += x; for (int i = 0; i <= nn; i++) h[i][i] -= x; s = fabs(h[nn][nn - 1]) + fabs(h[nn - 1][nn - 2]); y = x = 0.75 * s; w = -0.4375 * s * s; }
          ++its; int m;
          for (m = nn - 2; m >= l; m--) {
            z = h[m][m]; r = x - z; s = y - z; p = (r * s - w) / h[m + 1][m] + h[m][m + 1]; q = h[m + 1][m + 1] - z - r - s; r = h[m + 2][m + 1];
            s = fabs(p) + fabs(q) + fabs(r); p /= s; q /= s; r /= s;
            if (m == l) break;
            double u = fabs(h[m][m - 1]) * (fabs(q) + fabs(r)), v = fabs(p) * (fabs(h[m - 1][m - 1]) + fabs(z) + fabs(h[m + 1][m + 1]));
            if (u + v == v) break;
          }
          for (int i = m + 2; i <= nn; i++) { h[i][i - 2] = 0; if (i != m + 2) h[i][i - 3] = 0; }
          for (int k = m; k <= nn - 1; k++) {
            if (k != m) { p = h[k][k - 1]; q = h[k + 1][k - 1]; r = 0; if (k != nn - 1) r = h[k + 2][k - 1]; if ((x = fabs(p) + fabs(q) + fabs(r)) != 0) { p /= x; q /= x; r /= x; } }
            s = sqrt(p * p + q * q + r * r); if (p < 0) s = -s;
            if (s != 0) {
              if (k == m) { if (l != m) h[k][k - 1] = -h[k][k - 1]; } else h[k][k - 1] = -s * x;
              p += s; x = p / s; y = q / s; z = r / s; q /= p; r /= p;
              for (int j = k; j <= nn; j++) { p = h[k][j] + q * h[k + 1][j]; if (k != nn - 1) { p += r * h[k + 2][j]; h[k + 2][j] -= p * z; } h[k + 1][j] -= p * y; h[k][j] -= p * x; }
              int mmin = nn < k + 3 ? nn : k + 3;
              for (int i = l; i <= mmin; i++) { p = x * h[i][k] + y * h[i][k + 1]; if (k != nn - 1) { p += z * h[i][k + 2]; h[i][k + 2] -= p * r; } h[i][k + 1] -= p * q; h[i][k] -= p; }
            }
          }
        }
      }
    } while (l < nn - 1);
  }
  return 1;
}
static double eigvec_(Mat *a, zc lam, zc *x) { /* inverse iteration; returns residual ||Ax - lam x|| */
  int n = a->r; static Mat b; mcopy(&b, a); double sc = mmax(a) + 1;
  for (int i = 0; i < n; i++) AT(&b, i, i) -= lam + sc * 1e-10;
  double mp; if (!lu_(&b, &mp)) { mcopy(&b, a); for (int i = 0; i < n; i++) AT(&b, i, i) -= lam + sc * 1e-7; if (!lu_(&b, &mp)) return INFINITY; }
  zc y[MD]; for (int i = 0; i < n; i++) x[i] = 1.0 / sqrt((double)n) + 0.01 * i;
  for (int it = 0; it < 4; it++) { lusolve(&b, x, y); double nr = 0; for (int i = 0; i < n; i++) nr += creal(y[i] * conj(y[i])); nr = sqrt(nr); for (int i = 0; i < n; i++) x[i] = y[i] / nr; }
  int big = 0; for (int i = 1; i < n; i++) if (cabs(x[i]) > cabs(x[big]) + 1e-12) big = i;
  zc ph = cabs(x[big]) > 0 ? conj(x[big]) / cabs(x[big]) : 1; for (int i = 0; i < n; i++) x[i] *= ph;
  double res = 0; for (int i = 0; i < n; i++) { zc s = -lam * x[i]; for (int j = 0; j < n; j++) s += AT(a, i, j) * x[j]; res += creal(s * conj(s)); }
  return sqrt(res);
}
static void householder_qr(Mat *a, Mat *q, Mat *r) {
  int m = a->r, n = a->c; mcopy(r, a); mzero(q, m, m); for (int i = 0; i < m; i++) AT(q, i, i) = 1;
  for (int k = 0; k < n && k < m - 1; k++) {
    double nr = 0; for (int i = k; i < m; i++) nr += creal(AT(r, i, k)) * creal(AT(r, i, k)); nr = sqrt(nr); if (nr == 0) continue;
    double al_ = creal(AT(r, k, k)) > 0 ? -nr : nr, v[MD]; for (int i = 0; i < m; i++) v[i] = i < k ? 0 : creal(AT(r, i, k)); v[k] -= al_;
    double vn = 0; for (int i = k; i < m; i++) vn += v[i] * v[i]; if (vn == 0) continue;
    for (int j = 0; j < n; j++) { double s = 0; for (int i = k; i < m; i++) s += v[i] * creal(AT(r, i, j)); s = 2 * s / vn; for (int i = k; i < m; i++) AT(r, i, j) -= s * v[i]; }
    for (int j = 0; j < m; j++) { double s = 0; for (int i = k; i < m; i++) s += v[i] * creal(AT(q, j, i)); s = 2 * s / vn; for (int i = k; i < m; i++) AT(q, j, i) -= s * v[i]; }
  }
  for (int i = 0; i < m; i++) for (int j = 0; j < n && j < i; j++) AT(r, i, j) = 0;
}
static void pinv_(Mat *a, Mat *p, int *rank) {
  static Mat u, v; double s[MD]; int k = svdany(a, &u, &v, s);
  double tol = (a->r > a->c ? a->r : a->c) * 2.22e-16 * s[0]; int rk = 0;
  mzero(p, a->c, a->r);
  for (int t = 0; t < k; t++) if (s[t] > tol) { rk++; for (int i = 0; i < a->c; i++) for (int j = 0; j < a->r; j++) AT(p, i, j) += AT(&v, i, t) * AT(&u, j, t) / s[t]; }
  *rank = rk;
}
static void expm_(Mat *a, Mat *e) {
  int n = a->r; double nm = norm1(a); int sq = 0; while (nm > 0.5 && sq < 60) { nm /= 2; sq++; }
  static Mat x, term; mcopy(&x, a); for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) AT(&x, i, j) /= ldexp(1.0, sq);
  mzero(e, n, n); mzero(&term, n, n); for (int i = 0; i < n; i++) AT(e, i, i) = AT(&term, i, i) = 1;
  for (int k = 1; k <= 24; k++) { mmulm(&term, &term, &x); for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) { AT(&term, i, j) /= k; AT(e, i, j) += AT(&term, i, j); } }
  for (int k = 0; k < sq; k++) mmulm(e, e, e);
  e->cx = a->cx;
}
static double resid(Mat *a, zc *x, Mat *b, int col) { double s = 0; for (int i = 0; i < a->r; i++) { zc t = -AT(b, i, col); for (int j = 0; j < a->c; j++) t += AT(a, i, j) * x[j]; s += creal(t * conj(t)); } return sqrt(s); }
static void notef(const char *fmt, ...) { char b[400]; va_list ap_; va_start(ap_, fmt); vsnprintf(b, sizeof b, fmt, ap_); va_end(ap_); note(b); }
static void condnote(Mat *a) {
  if (a->cx || a->r != a->c) return;
  int rk; double c = cond2(a, &rk);
  notef("Condition number (2-norm) %.3g.", c);
  if (c > 1e12) note("Warning: the matrix is ill-conditioned; results may have lost many digits.");
}
static N *linalg(const char *nm, N **a, int n) {
#define LIS(s) (!strcmp(nm, s))
  char b[96];
  if (!(LIS("det") || LIS("inv") || LIS("rank") || LIS("trace") || LIS("transpose") || LIS("ctranspose") || LIS("eig") || LIS("eigvals") || LIS("lu") || LIS("qr") || LIS("chol") || LIS("svd") || LIS("expm") || LIS("pinv") || LIS("cond") || LIS("norm") || LIS("mmul") || LIS("madd") || LIS("msub") || LIS("mpow") || LIS("linsolve") || LIS("lstsq") || LIS("dot") || LIS("cross") || LIS("eye"))) return NULL;
  g_op = "linalg"; g_numeric = 1; cbegin();
  if (LIS("eye")) { NARG(1, 1); int k = needint(a[0], 1, MD); mzero(&MC, k, k); for (int i = 0; i < k; i++) AT(&MC, i, i) = 1; g_numeric = 0; g_method = "identity matrix"; emitmat(&MC, NULL); dput("{"); datamat(&MC, "matrix"); dput("}"); return mkstr("m"); }
  if (n < 1) fail(1, "Wrong number of arguments");
  getmat(a[0], &MA, "The first argument");
  dput("{");
  if (LIS("mmul") || LIS("madd") || LIS("msub")) {
    NARG(2, 8); mcopy(&MC, &MA);
    for (int k = 1; k < n; k++) { getmat(a[k], &MB, "Each argument");
      if (LIS("mmul")) mmulm(&MC, &MC, &MB);
      else { if (MB.r != MC.r || MB.c != MC.c) fail(1, "Matrix dimensions must agree"); for (int i = 0; i < MC.r; i++) for (int j = 0; j < MC.c; j++) AT(&MC, i, j) += (LIS("msub") ? -1.0 : 1.0) * AT(&MB, i, j); MC.cx |= MB.cx; } }
    g_method = LIS("mmul") ? "matrix multiplication" : "element-wise matrix arithmetic"; emitmat(&MC, NULL); datamat(&MC, "matrix");
  } else if (LIS("mpow")) {
    NARG(2, 2); needsq(&MA, "mpow"); int k = needint(a[1], -1000, 1000); mzero(&MC, MA.r, MA.r); for (int i = 0; i < MA.r; i++) AT(&MC, i, i) = 1;
    if (k < 0) { minv(&MB, &MA); mcopy(&MA, &MB); k = -k; }
    while (k) { if (k & 1) mmulm(&MC, &MC, &MA); mmulm(&MA, &MA, &MA); k >>= 1; }
    g_method = "repeated squaring"; emitmat(&MC, NULL); datamat(&MC, "matrix");
  } else if (LIS("transpose") || LIS("ctranspose")) { NARG(1, 1); mtrans(&MC, &MA, LIS("ctranspose")); g_numeric = 0; g_method = LIS("ctranspose") ? "conjugate transpose" : "transpose"; emitmat(&MC, NULL); datamat(&MC, "matrix"); }
  else if (LIS("trace")) { NARG(1, 1); needsq(&MA, "trace"); zc s = 0; for (int i = 0; i < MA.r; i++) s += AT(&MA, i, i); fmtz(s, 0, b); ct("%s", b); cl("%s", b); g_method = "sum of the diagonal"; }
  else if (LIS("det")) {
    NARG(1, 1); needsq(&MA, "det"); mcopy(&MB, &MA); double mp; int s = lu_(&MB, &mp); zc d = s;
    if (s) for (int i = 0; i < MA.r; i++) d *= AT(&MB, i, i); else d = 0;
    fmtz(d, 1e-13 * pow(mmax(&MA) + 1e-300, MA.r), b); ct("%s", b); cl("%s", b); g_method = "LU decomposition with partial pivoting";
    if (!s) note("The matrix is singular to working precision (a zero pivot), so the determinant is 0 within rounding."); else condnote(&MA);
  } else if (LIS("inv")) {
    NARG(1, 1); needsq(&MA, "inv"); minv(&MC, &MA); mmulm(&MB, &MA, &MC); double r = 0; for (int i = 0; i < MA.r; i++) for (int j = 0; j < MA.r; j++) { zc t = AT(&MB, i, j) - (i == j); r += creal(t * conj(t)); }
    emitmat(&MC, NULL); datamat(&MC, "matrix"); g_method = "LU decomposition with partial pivoting"; notef("Residual ||A·A^-1 - I||_F = %.3g.", sqrt(r)); condnote(&MA); g_err = sqrt(r);
  } else if (LIS("rank")) {
    NARG(1, 1); needreal(&MA, "rank"); int rk; double c = cond2(&MA, &rk); (void)c; ct("%d", rk); cl("%d", rk); g_method = "singular values above max(m,n)·eps·s_max";
  } else if (LIS("cond")) {
    NARG(1, 1); needreal(&MA, "cond"); int rk; double c = cond2(&MA, &rk); if (isinf(c)) { ct("inf"); cl("\\infty"); note("The matrix is singular."); } else { ct("%s", fmtd(c, b)); cl("%s", b); } g_method = "ratio of largest to smallest singular value (SVD)";
  } else if (LIS("norm")) {
    NARG(1, 2); const char *p = n == 2 ? (a[1]->k == K_SYM ? syms[a[1]->p] : a[1]->k == K_INF ? "inf" : NULL) : NULL; double v = 0; int pn = n == 2 && !p ? needint(a[1], 1, 2) : 0;
    int vec = MA.c == 1 || MA.r == 1;
    if (vec) { for (int i = 0; i < MA.r; i++) for (int j = 0; j < MA.c; j++) { double x = cabs(AT(&MA, i, j)); if (p && !strcmp(p, "inf")) v = fmax(v, x); else if (pn == 1) v += x; else v += x * x; } if (!(p && !strcmp(p, "inf")) && pn != 1) v = sqrt(v); g_method = "vector norm"; }
    else if (pn == 2) { needreal(&MA, "The matrix 2-norm"); static Mat u, w; double s[MD]; svdany(&MA, &u, &w, s); v = s[0]; g_method = "matrix 2-norm (largest singular value)"; }
    else if (pn == 1) { v = norm1(&MA); g_method = "matrix 1-norm (max column sum)"; }
    else if (p && !strcmp(p, "inf")) { mtrans(&MB, &MA, 0); v = norm1(&MB); g_method = "matrix infinity-norm (max row sum)"; }
    else { v = fro(&MA); g_method = "Frobenius norm"; }
    ct("%s", fmtd(v, b)); cl("%s", b);
  } else if (LIS("dot")) {
    NARG(2, 2); getmat(a[1], &MB, "The second argument"); if (MA.r * MA.c != MB.r * MB.c) fail(1, "Vectors must have the same length");
    zc s = 0; for (int i = 0; i < MA.r * MA.c; i++) s += conj(MA.v[(i / MA.c) * MD + i % MA.c]) * MB.v[(i / MB.c) * MD + i % MB.c];
    fmtz(s, 0, b); ct("%s", b); cl("%s", b); g_method = MA.cx ? "dot product (conjugating the first vector)" : "dot product";
  } else if (LIS("cross")) {
    NARG(2, 2); getmat(a[1], &MB, "The second argument"); if (MA.r != 3 || MB.r != 3 || MA.c != 1 || MB.c != 1) fail(1, "cross() needs two 3-vectors");
    mzero(&MC, 3, 1); zc *x = &AT(&MA, 0, 0); (void)x;
    zc a1 = AT(&MA, 0, 0), a2 = AT(&MA, 1, 0), a3 = AT(&MA, 2, 0), b1 = AT(&MB, 0, 0), b2 = AT(&MB, 1, 0), b3 = AT(&MB, 2, 0);
    AT(&MC, 0, 0) = a2 * b3 - a3 * b2; AT(&MC, 1, 0) = a3 * b1 - a1 * b3; AT(&MC, 2, 0) = a1 * b2 - a2 * b1; MC.cx = MA.cx || MB.cx;
    emitmat(&MC, NULL); datamat(&MC, "matrix"); g_method = "cross product";
  } else if (LIS("linsolve") || LIS("lstsq")) {
    NARG(2, 2); getmat(a[1], &MB, "The right-hand side"); if (MB.r != MA.r) fail(1, "The right-hand side must have one entry per matrix row");
    if (LIS("linsolve")) {
      needsq(&MA, "linsolve (use lstsq for rectangular systems)"); static Mat lu; mcopy(&lu, &MA); double mp; if (!lu_(&lu, &mp)) singular();
      mzero(&MC, MA.c, MB.c); MC.cx = MA.cx || MB.cx; double rr = 0;
      for (int j = 0; j < MB.c; j++) { zc bb[MD], x[MD]; for (int i = 0; i < MB.r; i++) bb[i] = AT(&MB, i, j); lusolve(&lu, bb, x); for (int i = 0; i < MA.c; i++) AT(&MC, i, j) = x[i]; double r = resid(&MA, x, &MB, j); if (r > rr) rr = r; }
      emitmat(&MC, "x"); datamat(&MC, "matrix"); g_method = "LU decomposition with partial pivoting"; notef("Residual ||Ax - b|| = %.3g.", rr); g_err = rr; condnote(&MA);
    } else {
      needreal(&MA, "lstsq"); needreal(&MB, "lstsq"); static Mat p; int rk; pinv_(&MA, &p, &rk); mmulm(&MC, &p, &MB); double rr = 0;
      for (int j = 0; j < MB.c; j++) { zc x[MD]; for (int i = 0; i < MA.c; i++) x[i] = AT(&MC, i, j); double r = resid(&MA, x, &MB, j); if (r > rr) rr = r; }
      emitmat(&MC, "x"); datamat(&MC, "matrix"); g_method = "least squares via the SVD pseudoinverse (minimum-norm solution)"; notef("Residual ||Ax - b|| = %.6g; rank %d of %d.", rr, rk, MA.c);
    }
  } else if (LIS("lu")) {
    NARG(1, 1); needsq(&MA, "lu"); mcopy(&MB, &MA); double mp; int s = lu_(&MB, &mp); int n_ = MA.r;
    if (!s) note("The matrix is singular: U has a zero pivot.");
    static Mat L, P; mzero(&L, n_, n_); mzero(&MC, n_, n_); mzero(&P, n_, n_); L.cx = MC.cx = MA.cx;
    for (int i = 0; i < n_; i++) { AT(&P, i, perm[i]) = 1; for (int j = 0; j < n_; j++) { if (j < i) AT(&L, i, j) = AT(&MB, i, j); else AT(&MC, i, j) = AT(&MB, i, j); } AT(&L, i, i) = 1; }
    emitmat(&P, "P"); sep(); emitmat(&L, "L"); sep(); emitmat(&MC, "U"); datamat(&P, "P"); datamat(&L, "L"); datamat(&MC, "U");
    static Mat t1, t2; mmulm(&t1, &P, &MA); mmulm(&t2, &L, &MC); for (int i = 0; i < n_; i++) for (int j = 0; j < n_; j++) AT(&t1, i, j) -= AT(&t2, i, j);
    g_method = "Doolittle LU with partial pivoting (PA = LU)"; notef("Reconstruction error ||PA - LU||_F = %.3g.", fro(&t1)); g_err = fro(&t1);
  } else if (LIS("qr")) {
    NARG(1, 1); needreal(&MA, "qr"); static Mat q, r, t; householder_qr(&MA, &q, &r); emitmat(&q, "Q"); sep(); emitmat(&r, "R"); datamat(&q, "Q"); datamat(&r, "R");
    mmulm(&t, &q, &r); for (int i = 0; i < MA.r; i++) for (int j = 0; j < MA.c; j++) AT(&t, i, j) -= AT(&MA, i, j);
    g_method = "Householder QR (A = QR, Q orthogonal)"; notef("Reconstruction error ||QR - A||_F = %.3g.", fro(&t)); g_err = fro(&t);
  } else if (LIS("chol")) {
    NARG(1, 1); needreal(&MA, "chol"); needsq(&MA, "chol"); int n_ = MA.r;
    for (int i = 0; i < n_; i++) for (int j = 0; j < i; j++) if (fabs(creal(AT(&MA, i, j) - AT(&MA, j, i))) > 1e-12 * (mmax(&MA) + 1)) fail(1, "Cholesky needs a symmetric matrix");
    mzero(&MC, n_, n_);
    for (int j = 0; j < n_; j++) { double s = creal(AT(&MA, j, j)); for (int k = 0; k < j; k++) s -= creal(AT(&MC, j, k)) * creal(AT(&MC, j, k)); if (s <= 0) fail(1, "The matrix is not positive definite, so no Cholesky factor exists"); AT(&MC, j, j) = sqrt(s);
      for (int i = j + 1; i < n_; i++) { double t = creal(AT(&MA, i, j)); for (int k = 0; k < j; k++) t -= creal(AT(&MC, i, k)) * creal(AT(&MC, j, k)); AT(&MC, i, j) = t / creal(AT(&MC, j, j)); } }
    static Mat t, lt; mtrans(&lt, &MC, 0); mmulm(&t, &MC, &lt); for (int i = 0; i < n_; i++) for (int j = 0; j < n_; j++) AT(&t, i, j) -= AT(&MA, i, j);
    emitmat(&MC, "L"); datamat(&MC, "L"); g_method = "Cholesky factorisation (A = L L^T)"; notef("Reconstruction error ||LL^T - A||_F = %.3g.", fro(&t)); g_err = fro(&t);
  } else if (LIS("svd")) {
    NARG(1, 1); needreal(&MA, "svd"); static Mat u, v, t, sm; double s[MD]; int k = svdany(&MA, &u, &v, s);
    mzero(&sm, k, 1); for (int i = 0; i < k; i++) AT(&sm, i, 0) = s[i];
    ct("singular values = "); cl("\\sigma = "); emitmat(&sm, NULL); sep(); emitmat(&u, "U"); sep(); emitmat(&v, "V");
    datamat(&sm, "s"); datamat(&u, "U"); datamat(&v, "V");
    mzero(&t, MA.r, MA.c); for (int i = 0; i < MA.r; i++) for (int j = 0; j < MA.c; j++) { zc z = 0; for (int q = 0; q < k; q++) z += AT(&u, i, q) * s[q] * AT(&v, j, q); AT(&t, i, j) = z - AT(&MA, i, j); }
    double re = fro(&t); g_err = re;
    g_method = "one-sided Jacobi SVD (A = U diag(s) V^T, thin)"; notef("Reconstruction error ||U S V^T - A||_F = %.3g; condition number %.3g.", re, s[k - 1] > 0 ? s[0] / s[k - 1] : INFINITY);
  } else if (LIS("pinv")) {
    NARG(1, 1); needreal(&MA, "pinv"); int rk; pinv_(&MA, &MC, &rk); emitmat(&MC, NULL); datamat(&MC, "matrix"); g_method = "Moore-Penrose pseudoinverse via SVD"; notef("Numerical rank %d.", rk);
  } else if (LIS("expm")) {
    NARG(1, 1); needsq(&MA, "expm"); expm_(&MA, &MC); emitmat(&MC, NULL); datamat(&MC, "matrix"); g_method = "scaling and squaring with a 24-term Taylor series";
  } else { /* eig, eigvals */
    NARG(1, 1); needsq(&MA, "eig"); needreal(&MA, "eig"); int n_ = MA.r, sym = 1;
    for (int i = 0; i < n_ && sym; i++) for (int j = 0; j < i; j++) if (fabs(creal(AT(&MA, i, j) - AT(&MA, j, i))) > 1e-13 * (mmax(&MA) + 1)) { sym = 0; break; }
    static Mat vec_, lam; double maxres = 0;
    if (sym) {
      double w[MD]; jacobi_(&MA, w, &vec_); mzero(&lam, n_, 1); for (int i = 0; i < n_; i++) AT(&lam, i, 0) = w[i];
      for (int j = 0; j < n_; j++) { zc x[MD]; for (int i = 0; i < n_; i++) x[i] = AT(&vec_, i, j); int big = 0; for (int i = 1; i < n_; i++) if (cabs(x[i]) > cabs(x[big]) + 1e-12) big = i; if (creal(x[big]) < 0) for (int i = 0; i < n_; i++) AT(&vec_, i, j) = -AT(&vec_, i, j);
        double r = 0; for (int i = 0; i < n_; i++) { zc s = -w[j] * AT(&vec_, i, j); for (int k = 0; k < n_; k++) s += AT(&MA, i, k) * AT(&vec_, k, j); r += creal(s * conj(s)); } if (sqrt(r) > maxres) maxres = sqrt(r); }
      g_method = "symmetric matrix: cyclic Jacobi rotations";
    } else {
      double wr[MD], wi[MD]; if (!hqr_(&MA, wr, wi)) fail(3, "The QR eigenvalue iteration did not converge; no values are reported");
      int idx[MD]; for (int i = 0; i < n_; i++) idx[i] = i;
      for (int i = 0; i < n_; i++) for (int j = i + 1; j < n_; j++) if (wr[idx[j]] < wr[idx[i]] - 1e-12 || (fabs(wr[idx[j]] - wr[idx[i]]) <= 1e-12 && wi[idx[j]] < wi[idx[i]])) { int t = idx[i]; idx[i] = idx[j]; idx[j] = t; }
      mzero(&lam, n_, 1); mzero(&vec_, n_, n_);
      for (int k = 0; k < n_; k++) { zc l = wr[idx[k]] + wi[idx[k]] * _Complex_I; AT(&lam, k, 0) = l; if (wi[idx[k]] != 0) lam.cx = vec_.cx = 1;
        zc x[MD]; double r = eigvec_(&MA, l, x); if (r > maxres) maxres = r; for (int i = 0; i < n_; i++) AT(&vec_, i, k) = x[i]; }
      g_method = "general matrix: Hessenberg reduction + shifted QR (Francis), eigenvectors by inverse iteration";
    }
    ct("eigenvalues = "); cl("\\lambda = "); emitmat(&lam, NULL); datamat(&lam, "values");
    if (LIS("eig")) { sep(); emitmat(&vec_, "V"); datamat(&vec_, "vectors"); notef("Eigenvectors are the columns of V (unit length). Max residual ||Av - lambda v|| = %.3g.", maxres); g_err = maxres; }
  }
  dput("}");
  return mkstr("m");
}
