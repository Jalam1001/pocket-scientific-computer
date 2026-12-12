/*
 * Number formatting: NORM (up to 15 significant digits, as in v0.1),
 * SCI (d significant digits, mantissa 1..9.99) and ENG (exponent a
 * multiple of 3). Complex values in rectangular a+bi or polar r∠θ form.
 */
#include "psc_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 1.5e-07 -> 1.5e-7, 1e+020 -> 1e+20 */
static void tidy_exponent(char *buf) {
  char *e = strchr(buf, 'e');
  if (!e) return;
  char *d = e + 2, *q = d;
  while (*q == '0' && q[1] != 0) q++;
  if (q != d) memmove(d, q, strlen(q) + 1);
}
static void trim_zeros(char *buf) { /* "12.3400" -> "12.34", "5.000" -> "5" */
  if (!strchr(buf, '.')) return;
  size_t n = strlen(buf);
  while (n > 0 && buf[n - 1] == '0') buf[--n] = 0;
  if (n > 0 && buf[n - 1] == '.') buf[--n] = 0;
}

const char *psc_format_real_mode(double v, int fmt, int digits, char *buf, size_t n) {
  if (isnan(v)) { snprintf(buf, n, "NaN"); return buf; }
  if (isinf(v)) { snprintf(buf, n, v > 0 ? "Infinity" : "-Infinity"); return buf; }
  if (v == 0.0) { snprintf(buf, n, "0"); return buf; }
  if (digits < 1) digits = 1;
  if (digits > 15) digits = 15;
  if (fmt == PSC_FMT_SCI) {
    snprintf(buf, n, "%.*e", digits - 1, v);
  } else if (fmt == PSC_FMT_ENG) {
    char tmp[64];
    snprintf(tmp, sizeof tmp, "%.*e", digits - 1, v);  /* round to digits first */
    double r = strtod(tmp, NULL);
    int e10 = (int)floor(log10(fabs(r)));
    int e3 = (int)floor(e10 / 3.0) * 3;
    double m = r / pow(10.0, e3);
    int dec = digits - 1 - (e10 - e3);
    if (dec < 0) dec = 0;
    char mant[64];
    snprintf(mant, sizeof mant, "%.*f", dec, m);
    trim_zeros(mant);
    if (e3 == 0) snprintf(buf, n, "%s", mant);
    else snprintf(buf, n, "%se%+d", mant, e3);
    return buf;
  } else {
    snprintf(buf, n, "%.15g", v);
  }
  tidy_exponent(buf);
  return buf;
}

static void fmt_real(double v, char *buf, size_t n) { psc_format_real_mode(v, psc_fmt, psc_digits, buf, n); }

const char *psc_format_value(cplx z, char *buf, size_t n) {
  double re = creal(z), im = cimag(z);
  /* hide floating-point residue: 1e-17+2i -> 2i, -1+1.2e-16i -> -1 */
  if (im != 0 && fabs(im) < 1e-14 * fabs(re)) im = 0;
  if (re != 0 && fabs(re) < 1e-14 * fabs(im)) re = 0;
  char a[64], b[64];
  if (im == 0) { fmt_real(re, buf, n); return buf; }
  if (psc_cplx_mode == PSC_CPLX_POLAR) {
    double r = hypot(re, im), t = atan2(im, re);
    if (psc_angle == PSC_DEG) t = t * 180.0 / M_PI;
    fmt_real(r, a, sizeof a); fmt_real(t, b, sizeof b);
    snprintf(buf, n, "%s\xE2\x88\xA0%s", a, b);      /* r∠θ */
    return buf;
  }
  if (fabs(im) == 1) snprintf(b, sizeof b, "i");
  else { fmt_real(fabs(im), b, sizeof b); strcat(b, "i"); }
  if (re == 0) { snprintf(buf, n, "%s%s", im < 0 ? "-" : "", b); return buf; }
  fmt_real(re, a, sizeof a);
  snprintf(buf, n, "%s%s%s", a, im < 0 ? "-" : "+", b);
  return buf;
}
