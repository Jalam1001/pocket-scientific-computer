/*
 * Pocket Scientific Computer - computational engine (v0.1)
 *
 * Grammar (recursive descent, standard precedence, left associative):
 *   expression := term  { ("+" | "-") term }
 *   term       := unary { ("*" | "/") unary }
 *   unary      := ("-" | "+") unary | primary
 *   primary    := number | "(" expression ")"
 *   number     := digits [ "." digits ] [ ("e"|"E") ["+"|"-"] digits ]
 *                 | "." digits ...
 *
 * Accepted operator spellings: + - * / and the Unicode symbols
 * U+00D7 (multiplication), U+00F7 (division), U+2212 (minus).
 * Whitespace is ignored.
 */
#include "psc_engine.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define PSC_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define PSC_EXPORT
#endif

#define PSC_VERSION "0.1.0"

typedef enum { T_NUM, T_PLUS, T_MINUS, T_MUL, T_DIV, T_LP, T_RP, T_END, T_BAD } TokType;

typedef struct {
  const char *s;
  int pos;      /* current byte offset   */
  TokType tok;  /* current token         */
  int tok_pos;  /* offset of the token   */
  double num;   /* value if T_NUM        */
  int err;
  int err_pos;
  int depth;
} Parser;

static void fail(Parser *p, int code, int pos) {
  if (p->err == PSC_OK) { p->err = code; p->err_pos = pos; }
}

static int is_digit(char c) { return c >= '0' && c <= '9'; }

static void next(Parser *p) {
  const unsigned char *s = (const unsigned char *)p->s;
  while (s[p->pos] == ' ' || s[p->pos] == '\t' || s[p->pos] == '\n' || s[p->pos] == '\r') p->pos++;
  p->tok_pos = p->pos;
  unsigned char c = s[p->pos];
  if (c == 0) { p->tok = T_END; return; }
  if (is_digit((char)c) || c == '.') {
    int start = p->pos, digits = 0;
    while (is_digit((char)s[p->pos])) { p->pos++; digits++; }
    if (s[p->pos] == '.') {
      p->pos++;
      while (is_digit((char)s[p->pos])) { p->pos++; digits++; }
      if (s[p->pos] == '.') { p->tok = T_BAD; p->tok_pos = p->pos; return; } /* 1.2.3 */
    }
    if (digits == 0) { p->tok = T_BAD; return; } /* lone "." */
    if (s[p->pos] == 'e' || s[p->pos] == 'E') {
      int save = p->pos, exp_digits = 0;
      p->pos++;
      if (s[p->pos] == '+' || s[p->pos] == '-') p->pos++;
      while (is_digit((char)s[p->pos])) { p->pos++; exp_digits++; }
      if (exp_digits == 0) { p->pos = save; p->tok = T_BAD; p->tok_pos = save; return; }
    }
    char buf[400];
    int len = p->pos - start;
    if (len >= (int)sizeof(buf)) { p->tok = T_BAD; return; }
    memcpy(buf, p->s + start, (size_t)len);
    buf[len] = 0;
    p->num = strtod(buf, NULL);
    p->tok = T_NUM;
    return;
  }
  switch (c) {
    case '+': p->pos++; p->tok = T_PLUS; return;
    case '-': p->pos++; p->tok = T_MINUS; return;
    case '*': p->pos++; p->tok = T_MUL; return;
    case '/': p->pos++; p->tok = T_DIV; return;
    case '(': p->pos++; p->tok = T_LP; return;
    case ')': p->pos++; p->tok = T_RP; return;
    default: break;
  }
  /* UTF-8 multi-byte operator symbols */
  if (c == 0xC3 && s[p->pos + 1] == 0x97) { p->pos += 2; p->tok = T_MUL; return; }   /* × */
  if (c == 0xC3 && s[p->pos + 1] == 0xB7) { p->pos += 2; p->tok = T_DIV; return; }   /* ÷ */
  if (c == 0xE2 && s[p->pos + 1] == 0x88 && s[p->pos + 2] == 0x92) { p->pos += 3; p->tok = T_MINUS; return; } /* − */
  p->tok = T_BAD;
}

static double expression(Parser *p);

static double primary(Parser *p) {
  if (p->err) return 0;
  if (p->tok == T_NUM) { double v = p->num; next(p); return v; }
  if (p->tok == T_LP) {
    int open_pos = p->tok_pos;
    next(p);
    if (p->tok == T_RP) { fail(p, PSC_ERR_SYNTAX, p->tok_pos); return 0; } /* "()" */
    double v = expression(p);
    if (p->err) return 0;
    if (p->tok != T_RP) {
      if (p->tok == T_END) fail(p, PSC_ERR_PAREN, open_pos);
      else fail(p, PSC_ERR_SYNTAX, p->tok_pos);
      return 0;
    }
    next(p);
    return v;
  }
  if (p->tok == T_RP) { fail(p, PSC_ERR_PAREN, p->tok_pos); return 0; }
  fail(p, PSC_ERR_SYNTAX, p->tok_pos);
  return 0;
}

static double unary(Parser *p) {
  if (p->err) return 0;
  if (++p->depth > PSC_MAX_DEPTH) { fail(p, PSC_ERR_TOO_COMPLEX, p->tok_pos); return 0; }
  double v;
  if (p->tok == T_MINUS) { next(p); v = -unary(p); }
  else if (p->tok == T_PLUS) { next(p); v = unary(p); }
  else v = primary(p);
  p->depth--;
  return v;
}

static double term(Parser *p) {
  double v = unary(p);
  while (!p->err && (p->tok == T_MUL || p->tok == T_DIV)) {
    TokType op = p->tok;
    int op_pos = p->tok_pos;
    next(p);
    double r = unary(p);
    if (p->err) return 0;
    if (op == T_MUL) v *= r;
    else {
      if (r == 0.0) { fail(p, PSC_ERR_DIV_ZERO, op_pos); return 0; }
      v /= r;
    }
  }
  return v;
}

static double expression(Parser *p) {
  if (++p->depth > PSC_MAX_DEPTH) { fail(p, PSC_ERR_TOO_COMPLEX, p->tok_pos); return 0; }
  double v = term(p);
  while (!p->err && (p->tok == T_PLUS || p->tok == T_MINUS)) {
    TokType op = p->tok;
    next(p);
    double r = term(p);
    if (p->err) return 0;
    v = (op == T_PLUS) ? v + r : v - r;
  }
  p->depth--;
  return v;
}

PSC_EXPORT int psc_eval(const char *expr, double *out, int *err_pos) {
  Parser p;
  memset(&p, 0, sizeof p);
  if (err_pos) *err_pos = 0;
  if (!expr) return PSC_ERR_EMPTY;
  if (strlen(expr) > PSC_MAX_INPUT) return PSC_ERR_TOO_COMPLEX;
  p.s = expr;
  next(&p);
  if (p.tok == T_END) return PSC_ERR_EMPTY;
  double v = expression(&p);
  if (!p.err && p.tok != T_END) {
    if (p.tok == T_RP) fail(&p, PSC_ERR_PAREN, p.tok_pos);
    else fail(&p, PSC_ERR_SYNTAX, p.tok_pos);
  }
  if (!p.err && !isfinite(v)) fail(&p, PSC_ERR_OVERFLOW, 0);
  if (p.err) { if (err_pos) *err_pos = p.err_pos; return p.err; }
  if (v == 0.0) v = 0.0; /* normalise -0 */
  if (out) *out = v;
  return PSC_OK;
}

PSC_EXPORT const char *psc_format(double value) {
  static char buf[64];
  if (isnan(value)) return "NaN";
  if (isinf(value)) return value > 0 ? "Infinity" : "-Infinity";
  if (value == 0.0) return "0";
  snprintf(buf, sizeof buf, "%.15g", value);
  /* %.15g never leaves trailing zeros in the mantissa, but tidy the
   * exponent: 1e+20 stays, 1.5e-07 -> 1.5e-7 */
  char *e = strchr(buf, 'e');
  if (e) {
    char *d = e + 2; /* after sign */
    char *q = d;
    while (*q == '0' && q[1] != 0) q++;
    if (q != d) memmove(d, q, strlen(q) + 1);
  }
  return buf;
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
    default: return "Unknown error";
  }
}

static int g_last_error = PSC_OK;
static int g_last_error_pos = 0;

PSC_EXPORT const char *psc_eval_to_string(const char *expr) {
  double v = 0;
  g_last_error = psc_eval(expr, &v, &g_last_error_pos);
  if (g_last_error != PSC_OK) return psc_error_message(g_last_error);
  return psc_format(v);
}

PSC_EXPORT int psc_last_error(void) { return g_last_error; }
PSC_EXPORT int psc_last_error_pos(void) { return g_last_error_pos; }
PSC_EXPORT const char *psc_version(void) { return PSC_VERSION; }
