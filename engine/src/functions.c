/*
 * Function library and the registry the parser looks names up in.
 * Groups: trigonometric, hyperbolic, logarithmic/exponential, powers/roots,
 * combinatorics, misc real, complex, statistics. Future modules (numerical
 * methods, physics, engineering ...) add entries to FUNCTIONS[].
 *
 * Domain policy: a real input whose result is complex (sqrt(-4), ln(-1),
 * asin(2), acosh(0.5)) returns the principal complex value. Undefined
 * values (ln 0, tan 90 deg, atanh 1, negative-integer factorial) are
 * PSC_ERR_DOMAIN.
 */
#include "psc_internal.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void psc_fail(psc_status *st, int code, const char *fmt, ...) {
  if (st->err) return;
  st->err = code;
  va_list ap; va_start(ap, fmt);
  vsnprintf(st->detail, sizeof st->detail, fmt, ap);
  va_end(ap);
}

static int is_real(cplx z) { return cimag(z) == 0.0; }
static int is_int(double x) { return isfinite(x) && x == floor(x); }
static double deg_factor(void) { return psc_angle == PSC_DEG ? M_PI / 180.0 : 1.0; }
static cplx to_rad(cplx z) { return z * deg_factor(); }
static cplx from_rad(cplx z) { return z / deg_factor(); }
static int need_real(const cplx *a, int n, const char *fname, psc_status *st) {
  for (int k = 0; k < n; k++) if (!is_real(a[k])) { psc_fail(st, PSC_ERR_DOMAIN, "%s needs real arguments", fname); return 1; }
  return 0;
}
/* sin(pi) gives 1.2e-16 in floating point: snap such residues to zero */
static double snap(double res, double x_rad) {
  return (fabs(x_rad) > 0.5 && fabs(res) < 1e-15 * fabs(x_rad)) ? 0.0 : res;
}
/* exact quadrant values in degree mode; returns 1 if handled */
static int deg_quadrant(double x, int *q) {
  if (psc_angle != PSC_DEG || !isfinite(x)) return 0;
  double r = fmod(x, 360.0); if (r < 0) r += 360.0;
  if (fmod(r, 90.0) != 0.0) return 0;
  *q = (int)(r / 90.0) & 3; return 1;
}

cplx psc_finish(cplx z, psc_status *st) {
  double re = creal(z), im = cimag(z);
  if (isnan(re) || isnan(im)) { psc_fail(st, PSC_ERR_DOMAIN, "Math domain error"); return 0; }
  if (isinf(re) || isinf(im)) { psc_fail(st, PSC_ERR_OVERFLOW, "Result too large"); return 0; }
  if (re == 0.0) re = 0.0; /* normalise -0 */
  if (im == 0.0) im = 0.0;
  return CMPLX(re, im);
}

/* ---------- trigonometric ---------- */
static cplx f_sin(const cplx *a, int n, psc_status *st) {
  (void)n; (void)st; int q;
  if (is_real(a[0])) {
    double x = creal(a[0]);
    if (deg_quadrant(x, &q)) { static const double v[4] = {0, 1, 0, -1}; return v[q]; }
    double xr = x * deg_factor(); return snap(sin(xr), xr);
  }
  return csin(to_rad(a[0]));
}
static cplx f_cos(const cplx *a, int n, psc_status *st) {
  (void)n; (void)st; int q;
  if (is_real(a[0])) {
    double x = creal(a[0]);
    if (deg_quadrant(x, &q)) { static const double v[4] = {1, 0, -1, 0}; return v[q]; }
    double xr = x * deg_factor(); return snap(cos(xr), xr);
  }
  return ccos(to_rad(a[0]));
}
static cplx f_tan(const cplx *a, int n, psc_status *st) {
  (void)n; int q;
  if (is_real(a[0])) {
    double x = creal(a[0]);
    if (deg_quadrant(x, &q)) {
      if (q & 1) { psc_fail(st, PSC_ERR_DOMAIN, "tan is undefined at %g degrees", x); return 0; }
      return 0.0;
    }
    double xr = x * deg_factor(); return snap(tan(xr), xr);
  }
  return ctan(to_rad(a[0]));
}
static cplx f_asin(const cplx *a, int n, psc_status *st) {
  (void)n; (void)st;
  if (is_real(a[0]) && fabs(creal(a[0])) <= 1) return from_rad(asin(creal(a[0])));
  return from_rad(casin(a[0]));
}
static cplx f_acos(const cplx *a, int n, psc_status *st) {
  (void)n; (void)st;
  if (is_real(a[0]) && fabs(creal(a[0])) <= 1) return from_rad(acos(creal(a[0])));
  return from_rad(cacos(a[0]));
}
static cplx f_atan(const cplx *a, int n, psc_status *st) {
  (void)n;
  if (is_real(a[0])) return from_rad(atan(creal(a[0])));
  if (creal(a[0]) == 0 && fabs(cimag(a[0])) == 1) { psc_fail(st, PSC_ERR_DOMAIN, "atan is undefined at ±i"); return 0; }
  return from_rad(catan(a[0]));
}
/* ---------- hyperbolic ---------- */
static cplx f_sinh(const cplx *a, int n, psc_status *st) { (void)n; (void)st; return is_real(a[0]) ? sinh(creal(a[0])) : csinh(a[0]); }
static cplx f_cosh(const cplx *a, int n, psc_status *st) { (void)n; (void)st; return is_real(a[0]) ? cosh(creal(a[0])) : ccosh(a[0]); }
static cplx f_tanh(const cplx *a, int n, psc_status *st) { (void)n; (void)st; return is_real(a[0]) ? tanh(creal(a[0])) : ctanh(a[0]); }
static cplx f_asinh(const cplx *a, int n, psc_status *st) { (void)n; (void)st; return is_real(a[0]) ? asinh(creal(a[0])) : casinh(a[0]); }
static cplx f_acosh(const cplx *a, int n, psc_status *st) {
  (void)n; (void)st;
  if (is_real(a[0]) && creal(a[0]) >= 1) return acosh(creal(a[0]));
  return cacosh(a[0]);
}
static cplx f_atanh(const cplx *a, int n, psc_status *st) {
  (void)n;
  if (is_real(a[0])) {
    double x = creal(a[0]);
    if (fabs(x) == 1) { psc_fail(st, PSC_ERR_DOMAIN, "atanh is undefined at %g", x); return 0; }
    if (fabs(x) < 1) return atanh(x);
  }
  return catanh(a[0]);
}
/* ---------- logarithms / exponential ---------- */
static cplx ln_c(cplx z, psc_status *st) {
  if (z == 0) { psc_fail(st, PSC_ERR_DOMAIN, "Logarithm of zero is undefined"); return 0; }
  if (is_real(z) && creal(z) > 0) return log(creal(z));
  return clog(z);
}
static cplx f_ln(const cplx *a, int n, psc_status *st) { (void)n; return ln_c(a[0], st); }
static cplx f_log10(const cplx *a, int n, psc_status *st) {
  (void)n;
  if (is_real(a[0]) && creal(a[0]) > 0) return log10(creal(a[0]));
  cplx l = ln_c(a[0], st); return st->err ? 0 : l / log(10.0);
}
static cplx f_log(const cplx *a, int n, psc_status *st) {
  if (n == 1) return f_log10(a, 1, st);
  /* log(x, b): logarithm of x to base b */
  if (a[1] == 1) { psc_fail(st, PSC_ERR_DOMAIN, "Logarithm base cannot be 1"); return 0; }
  if (a[1] == 0) { psc_fail(st, PSC_ERR_DOMAIN, "Logarithm base cannot be 0"); return 0; }
  if (is_real(a[0]) && is_real(a[1]) && creal(a[0]) > 0 && creal(a[1]) > 0) {
    double x = creal(a[0]), b = creal(a[1]);
    if (b == 2) return log2(x);
    if (b == 10) return log10(x);
    return log(x) / log(b);
  }
  cplx lx = ln_c(a[0], st), lb = ln_c(a[1], st);
  return st->err ? 0 : lx / lb;
}
static cplx f_log2(const cplx *a, int n, psc_status *st) { cplx b[2] = {a[0], 2}; (void)n; return f_log(b, 2, st); }
static cplx f_exp(const cplx *a, int n, psc_status *st) { (void)n; (void)st; return is_real(a[0]) ? exp(creal(a[0])) : cexp(a[0]); }

/* ---------- powers / roots ---------- */
static cplx ipow(cplx a, long long e) {
  int neg = e < 0; unsigned long long m = neg ? (unsigned long long)(-e) : (unsigned long long)e;
  cplx r = 1, b = a;
  while (m) { if (m & 1) r *= b; b *= b; m >>= 1; }
  return neg ? 1.0 / r : r;
}
cplx psc_pow(cplx a, cplx b, psc_status *st) {
  if (a == 0) {
    if (is_real(b) && creal(b) == 0) return 1.0;                 /* 0^0 = 1 (convention) */
    if (creal(b) > 0) return 0.0;
    psc_fail(st, PSC_ERR_DIV_ZERO, "Cannot divide by zero (0 to a negative power)"); return 0;
  }
  if (is_real(a) && is_real(b)) {
    double x = creal(a), y = creal(b);
    if (x > 0 || is_int(y)) return pow(x, y);
    return cpow(a, b);                                           /* negative base, fractional power */
  }
  if (is_real(b) && is_int(creal(b)) && fabs(creal(b)) <= 1024) return ipow(a, (long long)creal(b));
  return cpow(a, b);
}
static cplx f_pow(const cplx *a, int n, psc_status *st) { (void)n; return psc_pow(a[0], a[1], st); }
static cplx f_sqrt(const cplx *a, int n, psc_status *st) {
  (void)n; (void)st;
  if (is_real(a[0])) { double x = creal(a[0]); return x >= 0 ? sqrt(x) : CMPLX(0.0, sqrt(-x)); }
  return csqrt(a[0]);
}
static cplx f_cbrt(const cplx *a, int n, psc_status *st) {
  (void)n; (void)st;
  if (is_real(a[0])) return cbrt(creal(a[0]));
  return cpow(a[0], 1.0 / 3.0);
}
static cplx f_root(const cplx *a, int n, psc_status *st) {
  (void)n; /* root(x, n): n-th root of x */
  if (a[1] == 0) { psc_fail(st, PSC_ERR_DOMAIN, "Zeroth root is undefined"); return 0; }
  if (is_real(a[0]) && is_real(a[1])) {
    double x = creal(a[0]), k = creal(a[1]);
    if (x >= 0) return pow(x, 1.0 / k);
    if (is_int(k) && fmod(fabs(k), 2.0) == 1.0) return -pow(-x, 1.0 / k); /* odd root of a negative */
  }
  if (a[0] == 0) return 0.0;
  return cpow(a[0], 1.0 / a[1]);
}
/* ---------- combinatorics ---------- */
cplx psc_factorial(cplx a, psc_status *st) {
  if (!is_real(a)) { psc_fail(st, PSC_ERR_DOMAIN, "Factorial needs a real number"); return 0; }
  double x = creal(a);
  if (is_int(x)) {
    if (x < 0) { psc_fail(st, PSC_ERR_DOMAIN, "Factorial of a negative integer is undefined"); return 0; }
    if (x > 170) { psc_fail(st, PSC_ERR_OVERFLOW, "Result too large"); return 0; }
    double r = 1; for (int k = 2; k <= (int)x; k++) r *= k; return r;
  }
  double g = tgamma(x + 1.0);           /* non-integer: Gamma(x+1) */
  if (isinf(g)) { psc_fail(st, PSC_ERR_OVERFLOW, "Result too large"); return 0; }
  return g;
}
static cplx f_fact(const cplx *a, int n, psc_status *st) { (void)n; return psc_factorial(a[0], st); }
static int nr_check(const cplx *a, const char *fname, double *nn, double *rr, psc_status *st) {
  if (need_real(a, 2, fname, st)) return 0;
  double n = creal(a[0]), r = creal(a[1]);
  if (!is_int(n) || !is_int(r) || n < 0 || r < 0) { psc_fail(st, PSC_ERR_DOMAIN, "%s needs non-negative integers", fname); return 0; }
  if (r > n) { psc_fail(st, PSC_ERR_DOMAIN, "%s needs r <= n", fname); return 0; }
  *nn = n; *rr = r; return 1;
}
static cplx f_npr(const cplx *a, int n_, psc_status *st) {
  (void)n_; double n, r; if (!nr_check(a, "nPr", &n, &r, st)) return 0;
  double v = 1; for (double k = n - r + 1; k <= n; k++) { v *= k; if (isinf(v)) break; }
  return v;
}
static cplx f_ncr(const cplx *a, int n_, psc_status *st) {
  (void)n_; double n, r; if (!nr_check(a, "nCr", &n, &r, st)) return 0;
  if (r > n - r) r = n - r;
  double v = 1; for (double k = 1; k <= r; k++) { v = v * (n - r + k) / k; if (isinf(v)) break; }
  return v > 9007199254740992.0 ? v : nearbyint(v);
}
/* ---------- misc ---------- */
static cplx f_abs(const cplx *a, int n, psc_status *st) { (void)n; (void)st; return is_real(a[0]) ? fabs(creal(a[0])) : cabs(a[0]); }
static cplx f_mod(const cplx *a, int n, psc_status *st) {
  (void)n; if (need_real(a, 2, "mod", st)) return 0;
  double x = creal(a[0]), m = creal(a[1]);
  if (m == 0) { psc_fail(st, PSC_ERR_DIV_ZERO, "Cannot divide by zero (mod 0)"); return 0; }
  double r = fmod(x, m);
  if (r != 0 && ((r < 0) != (m < 0))) r += m;   /* result has the sign of the divisor */
  return r;
}
static cplx f_recip(const cplx *a, int n, psc_status *st) {
  (void)n; if (a[0] == 0) { psc_fail(st, PSC_ERR_DIV_ZERO, "Cannot divide by zero"); return 0; }
  return is_real(a[0]) ? 1.0 / creal(a[0]) : 1.0 / a[0];
}
/* ---------- complex ---------- */
static cplx f_re(const cplx *a, int n, psc_status *st) { (void)n; (void)st; return creal(a[0]); }
static cplx f_im(const cplx *a, int n, psc_status *st) { (void)n; (void)st; return cimag(a[0]); }
static cplx f_conj(const cplx *a, int n, psc_status *st) { (void)n; (void)st; return conj(a[0]); }
static cplx f_arg(const cplx *a, int n, psc_status *st) {
  (void)n; if (a[0] == 0) { psc_fail(st, PSC_ERR_DOMAIN, "Argument of zero is undefined"); return 0; }
  return carg(a[0]) / deg_factor();
}
cplx psc_polar(double r, double theta, psc_status *st) {
  cplx t = theta; cplx c = f_cos(&t, 1, st), s = f_sin(&t, 1, st);
  return CMPLX(r * creal(c), r * creal(s));
}
static cplx f_polar(const cplx *a, int n, psc_status *st) {
  (void)n; if (need_real(a, 2, "polar", st)) return 0;
  return psc_polar(creal(a[0]), creal(a[1]), st);
}
/* ---------- statistics (real data) ---------- */
static int stat_check(const cplx *a, int n, const char *fname, int min_n, psc_status *st) {
  if (need_real(a, n, fname, st)) return 0;
  if (n < min_n) { psc_fail(st, PSC_ERR_DOMAIN, "%s needs at least %d values", fname, min_n); return 0; }
  return 1;
}
static double mean_of(const cplx *a, int n) { double s = 0; for (int k = 0; k < n; k++) s += creal(a[k]); return s / n; }
static double sumsq_dev(const cplx *a, int n) {
  double m = mean_of(a, n), s = 0, c = 0;
  for (int k = 0; k < n; k++) { double d = creal(a[k]) - m; s += d * d; c += d; }
  return s - c * c / n; /* corrected two-pass */
}
static cplx f_sum(const cplx *a, int n, psc_status *st) { (void)st; cplx s = 0; for (int k = 0; k < n; k++) s += a[k]; return s; }
static cplx f_mean(const cplx *a, int n, psc_status *st) { return stat_check(a, n, "mean", 1, st) ? mean_of(a, n) : 0; }
static int cmp_d(const void *x, const void *y) { double a = *(const double *)x, b = *(const double *)y; return (a > b) - (a < b); }
static double scratch[2048];
static cplx f_median(const cplx *a, int n, psc_status *st) {
  if (!stat_check(a, n, "median", 1, st)) return 0;
  for (int k = 0; k < n; k++) scratch[k] = creal(a[k]);
  qsort(scratch, (size_t)n, sizeof(double), cmp_d);
  return (n & 1) ? scratch[n / 2] : (scratch[n / 2 - 1] + scratch[n / 2]) / 2.0;
}
static cplx f_var(const cplx *a, int n, psc_status *st) { return stat_check(a, n, "var", 2, st) ? sumsq_dev(a, n) / (n - 1) : 0; }
static cplx f_varp(const cplx *a, int n, psc_status *st) { return stat_check(a, n, "varp", 1, st) ? sumsq_dev(a, n) / n : 0; }
static cplx f_stdev(const cplx *a, int n, psc_status *st) { return stat_check(a, n, "stdev", 2, st) ? sqrt(sumsq_dev(a, n) / (n - 1)) : 0; }
static cplx f_stdevp(const cplx *a, int n, psc_status *st) { return stat_check(a, n, "stdevp", 1, st) ? sqrt(sumsq_dev(a, n) / n) : 0; }
static cplx f_min(const cplx *a, int n, psc_status *st) {
  if (!stat_check(a, n, "min", 1, st)) return 0;
  double m = creal(a[0]); for (int k = 1; k < n; k++) if (creal(a[k]) < m) m = creal(a[k]); return m;
}
static cplx f_max(const cplx *a, int n, psc_status *st) {
  if (!stat_check(a, n, "max", 1, st)) return 0;
  double m = creal(a[0]); for (int k = 1; k < n; k++) if (creal(a[k]) > m) m = creal(a[k]); return m;
}

static const psc_function FUNCTIONS[] = {
  {"sin", 1, 1, f_sin, "sine (DEG/RAD)"}, {"cos", 1, 1, f_cos, "cosine"}, {"tan", 1, 1, f_tan, "tangent"},
  {"asin", 1, 1, f_asin, "inverse sine"}, {"acos", 1, 1, f_acos, "inverse cosine"}, {"atan", 1, 1, f_atan, "inverse tangent"},
  {"sinh", 1, 1, f_sinh, "hyperbolic sine"}, {"cosh", 1, 1, f_cosh, "hyperbolic cosine"}, {"tanh", 1, 1, f_tanh, "hyperbolic tangent"},
  {"asinh", 1, 1, f_asinh, "inverse hyperbolic sine"}, {"acosh", 1, 1, f_acosh, "inverse hyperbolic cosine"}, {"atanh", 1, 1, f_atanh, "inverse hyperbolic tangent"},
  {"ln", 1, 1, f_ln, "natural logarithm"}, {"log", 1, 2, f_log, "log(x) base 10; log(x,b) base b"},
  {"log10", 1, 1, f_log10, "base-10 logarithm"}, {"log2", 1, 1, f_log2, "base-2 logarithm"}, {"exp", 1, 1, f_exp, "e to the power x"},
  {"pow", 2, 2, f_pow, "pow(x,y) = x^y"}, {"sqrt", 1, 1, f_sqrt, "square root"}, {"cbrt", 1, 1, f_cbrt, "cube root"},
  {"root", 2, 2, f_root, "root(x,n): n-th root of x"},
  {"fact", 1, 1, f_fact, "factorial (Gamma(x+1) for non-integers)"}, {"nPr", 2, 2, f_npr, "permutations"}, {"nCr", 2, 2, f_ncr, "combinations"},
  {"abs", 1, 1, f_abs, "absolute value / modulus"}, {"mod", 2, 2, f_mod, "mod(a,b), sign of b"}, {"recip", 1, 1, f_recip, "reciprocal 1/x"},
  {"re", 1, 1, f_re, "real part"}, {"im", 1, 1, f_im, "imaginary part"}, {"conj", 1, 1, f_conj, "complex conjugate"},
  {"arg", 1, 1, f_arg, "argument (angle) of a complex number"}, {"polar", 2, 2, f_polar, "polar(r,theta) -> rectangular"},
  {"sum", 1, -1, f_sum, "sum of values"}, {"mean", 1, -1, f_mean, "arithmetic mean"}, {"median", 1, -1, f_median, "median"},
  {"var", 1, -1, f_var, "sample variance (n-1)"}, {"varp", 1, -1, f_varp, "population variance (n)"},
  {"stdev", 1, -1, f_stdev, "sample standard deviation (n-1)"}, {"stdevp", 1, -1, f_stdevp, "population standard deviation (n)"},
  {"min", 1, -1, f_min, "minimum"}, {"max", 1, -1, f_max, "maximum"},
};
#define NFUNC (int)(sizeof FUNCTIONS / sizeof FUNCTIONS[0])

const psc_function *psc_find_function(const char *name, size_t len) {
  for (int k = 0; k < NFUNC; k++)
    if (strlen(FUNCTIONS[k].name) == len && memcmp(FUNCTIONS[k].name, name, len) == 0) return &FUNCTIONS[k];
  return NULL;
}
const psc_function *psc_function_table(int *count) { *count = NFUNC; return FUNCTIONS; }
