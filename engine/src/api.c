/* Public API: settings, evaluation entry points, catalogues. */
#include "psc_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PSC_VERSION "0.3.0"

int psc_angle = PSC_DEG;
int psc_fmt = PSC_FMT_NORM, psc_digits = 10, psc_cplx_mode = PSC_CPLX_RECT;
cplx psc_ans = 0;

static psc_status g_st;
static cplx g_last = 0;
static int g_last_ok = 0;
static char g_out[160];

PSC_EXPORT void psc_set_angle_mode(int mode) { psc_angle = mode == PSC_RAD ? PSC_RAD : PSC_DEG; }
PSC_EXPORT int psc_get_angle_mode(void) { return psc_angle; }
PSC_EXPORT void psc_set_display(int fmt, int digits) {
  psc_fmt = (fmt == PSC_FMT_SCI || fmt == PSC_FMT_ENG) ? fmt : PSC_FMT_NORM;
  psc_digits = digits < 1 ? 1 : digits > 15 ? 15 : digits;
}
PSC_EXPORT void psc_set_complex_mode(int mode) { psc_cplx_mode = mode == PSC_CPLX_POLAR ? PSC_CPLX_POLAR : PSC_CPLX_RECT; }

PSC_EXPORT int psc_eval_complex(const char *expr, double *re, double *im, int *err_pos) {
  psc_status st;
  cplx v = psc_parse(expr, &st);
  if (err_pos) *err_pos = st.err ? st.pos : 0;
  if (st.err) return st.err;
  if (re) *re = creal(v);
  if (im) *im = cimag(v);
  return PSC_OK;
}

PSC_EXPORT int psc_eval(const char *expr, double *out, int *err_pos) {
  double re = 0, im = 0;
  int e = psc_eval_complex(expr, &re, &im, err_pos);
  if (e) return e;
  if (im != 0) return PSC_ERR_DOMAIN;
  if (out) *out = re;
  return PSC_OK;
}

PSC_EXPORT const char *psc_format(double value) {
  static char buf[64];
  return psc_format_real_mode(value, PSC_FMT_NORM, 15, buf, sizeof buf);
}

PSC_EXPORT const char *psc_error_message(int code) {
  switch (code) {
    case PSC_OK: return "OK";
    case PSC_ERR_EMPTY: return "Empty expression";
    case PSC_ERR_SYNTAX: return "Invalid expression";
    case PSC_ERR_PAREN: return "Mismatched parentheses";
    case PSC_ERR_DIV_ZERO: return "Cannot divide by zero";
    case PSC_ERR_OVERFLOW: return "Result too large";
    case PSC_ERR_TOO_COMPLEX: return "Expression too complex";
    case PSC_ERR_DOMAIN: return "Math domain error";
    case PSC_ERR_ARGS: return "Wrong number of arguments";
    case PSC_ERR_UNIT: return "Unit error";
    default: return "Unknown error";
  }
}

PSC_EXPORT const char *psc_eval_to_string(const char *expr) {
  g_last = psc_parse(expr, &g_st);
  g_last_ok = !g_st.err;
  if (g_st.err) return psc_error_message(g_st.err);
  return psc_format_value(g_last, g_out, sizeof g_out);
}
PSC_EXPORT int psc_last_error(void) { return g_st.err; }
PSC_EXPORT int psc_last_error_pos(void) { return g_st.err ? g_st.pos : 0; }
PSC_EXPORT const char *psc_last_error_detail(void) { return g_st.err ? (g_st.detail[0] ? g_st.detail : psc_error_message(g_st.err)) : ""; }
PSC_EXPORT double psc_last_re(void) { return g_last_ok ? creal(g_last) : 0; }
PSC_EXPORT double psc_last_im(void) { return g_last_ok ? cimag(g_last) : 0; }
PSC_EXPORT void psc_store_ans(void) { if (g_last_ok) psc_ans = g_last; }

PSC_EXPORT const char *psc_convert_to_string(const char *value_expr, const char *from, const char *to) {
  cplx v = psc_parse(value_expr, &g_st);
  g_last_ok = 0;
  if (!g_st.err && cimag(v) != 0) { psc_fail(&g_st, PSC_ERR_UNIT, "Unit conversion needs a real value"); }
  double out = 0;
  if (!g_st.err) psc_convert(creal(v), from, to, &out, &g_st);
  if (g_st.err) return psc_error_message(g_st.err);
  /* unit factors are exact to ~12-15 digits and affine scales add rounding
   * noise (1 C -> 33.7999999999999 F): report 12 significant digits */
  { char t[40]; snprintf(t, sizeof t, "%.12g", out); out = strtod(t, NULL); }
  g_last = out; g_last_ok = 1;
  return psc_format_value(g_last, g_out, sizeof g_out);
}

static void json_str(char *buf, size_t n, size_t *o, const char *s) {
  *o += (size_t)snprintf(buf + *o, n - *o, "\"");
  for (; *s && *o + 3 < n; s++) {
    if (*s == '"' || *s == '\\') buf[(*o)++] = '\\';
    buf[(*o)++] = *s;
  }
  buf[*o] = 0;
  *o += (size_t)snprintf(buf + *o, n - *o, "\"");
}

PSC_EXPORT const char *psc_constants_json(void) {
  static char buf[4096]; size_t o = 0; int n; const psc_constant *c = psc_constant_table(&n);
  o += (size_t)snprintf(buf + o, sizeof buf - o, "[");
  for (int k = 0; k < n; k++) {
    o += (size_t)snprintf(buf + o, sizeof buf - o, "%s{\"symbol\":", k ? "," : "");
    json_str(buf, sizeof buf, &o, c[k].symbol);
    o += (size_t)snprintf(buf + o, sizeof buf - o, ",\"name\":"); json_str(buf, sizeof buf, &o, c[k].name);
    o += (size_t)snprintf(buf + o, sizeof buf - o, ",\"value\":\"%.17g\",\"display\":\"%s\",\"unit\":", c[k].value, psc_format(c[k].value));
    json_str(buf, sizeof buf, &o, c[k].unit);
    o += (size_t)snprintf(buf + o, sizeof buf - o, ",\"exact\":%s}", c[k].exact ? "true" : "false");
  }
  snprintf(buf + o, sizeof buf - o, "]");
  return buf;
}

const char *psc_units_json_impl(char *buf, size_t n);
PSC_EXPORT const char *psc_units_json(void) { static char buf[12288]; return psc_units_json_impl(buf, sizeof buf); }

PSC_EXPORT const char *psc_functions_json(void) {
  static char buf[6144]; size_t o = 0; int n; const psc_function *f = psc_function_table(&n);
  o += (size_t)snprintf(buf + o, sizeof buf - o, "[");
  for (int k = 0; k < n; k++)
    o += (size_t)snprintf(buf + o, sizeof buf - o, "%s{\"name\":\"%s\",\"min\":%d,\"max\":%d,\"help\":\"%s\"}", k ? "," : "",
                          f[k].name, f[k].min_args, f[k].max_args, f[k].help);
  snprintf(buf + o, sizeof buf - o, "]");
  return buf;
}

PSC_EXPORT const char *psc_version(void) { return PSC_VERSION; }
