/*
 * Expression parser / evaluator (recursive descent, complex-valued).
 *
 * Grammar, lowest to highest precedence:
 *   expression := term   { ("+" | "-") term }
 *   term       := unary  { ("*" | "/") unary }
 *   unary      := ("-" | "+") unary | power
 *   power      := postfix [ ("^" | "∠") unary ]     (right associative)
 *   postfix    := primary { "!" | "²" | "³" | "⁻¹" }
 *   primary    := number ["i"] | name | name "(" args ")" | "(" expression ")"
 * Implicit multiplication (v0.2.2): a value directly followed by a number,
 * name, radical or "(" multiplies, e.g. 2pi, 3(4+1), (1+2)(3+4), 2sin(30).
 * It has the same precedence as * and /, evaluated left to right, so
 * 1/2pi = (1/2)*pi and 1/2(3+1) = (1/2)*(3+1). It binds looser than ^, so
 * 2pi^2 = 2*(pi^2). A function name directly followed by "(" is a call.
 * Tolerant input (v0.2.2): ** = ^, · ∗ = *, ∕ = /, unicode dashes = -,
 * "math." / "cmath." / "np." prefixes, full-width ASCII, NBSP and other
 * spaces, thousands separators "1,234,567.5" outside function calls, a
 * trailing "=", radicals without parentheses (√3, √ 3, cbrt 8).
 * Unicode spellings accepted: × ÷ − π √ ∛ ∠ ² ³ ⁻¹
 */
#include "psc_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { T_NUM, T_IMAG, T_NAME, T_PLUS, T_MINUS, T_MUL, T_DIV, T_POW, T_ANGLE,
               T_FACT, T_SQ, T_CUBE, T_INV, T_LP, T_RP, T_COMMA, T_END, T_BAD } TokType;

#define ARG_STACK 2048
typedef struct {
  const char *s;
  int pos, tok_pos;
  TokType tok;
  double num;
  const char *name; size_t name_len;
  psc_status *st;
  int depth;
  cplx args[ARG_STACK];
  int arg_top;
  int prev_end;          /* previous token can end a value            */
  int prev_func;         /* previous token was a function name        */
  int radical;           /* current token is √ or ∛ (may omit parens) */
  int func_depth;        /* parenthesis depth inside function calls   */
  unsigned char fstack[PSC_MAX_DEPTH + 2];
  int fsp;
  int pending_rescan, rescan_pos;
  int cur_radical_used;
} Parser;

/* map positions in the input; error messages name the offending text */
static int fail(Parser *p, int code, int pos, const char *msg);
static void describe_bad(Parser *p) {
  const unsigned char *u = (const unsigned char *)p->s + p->tok_pos;
  char msg[96];
  int n = u[0] < 0x80 ? 1 : (u[0] & 0xE0) == 0xC0 ? 2 : (u[0] & 0xF0) == 0xE0 ? 3 : 4;
  snprintf(msg, sizeof msg, "Unexpected character '%.*s'", n, (const char *)u);
  fail(p, PSC_ERR_SYNTAX, p->tok_pos, msg);
}
static int is_func_name(const char *nm, size_t len) { return psc_find_function(nm, len) != NULL; }

static int is_digit(int c) { return c >= '0' && c <= '9'; }
static int is_alpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int fail(Parser *p, int code, int pos, const char *msg) {
  if (!p->st->err) { psc_fail(p->st, code, "%s", msg); p->st->pos = pos; }
  return 0;
}

/* if position holds an ASCII or full-width digit/dot, store it in *c and return 1 for full-width */
static int fw_digit_or_dot(const unsigned char *s, int pos, int *c) {
  int ch = s[pos];
  if (ch == 0xEF && (s[pos + 1] == 0xBC || s[pos + 1] == 0xBD)) {
    unsigned cp = ((unsigned)(s[pos] & 0x0F) << 12) | ((unsigned)(s[pos + 1] & 0x3F) << 6) | (s[pos + 2] & 0x3F);
    if (cp >= 0xFF01 && cp <= 0xFF5E) { *c = (int)(cp - 0xFEE0); return 1; }
  }
  *c = ch;
  return 0;
}
/* look ahead n characters (ASCII or full-width) and return the ASCII value */
static int peek_ch(const unsigned char *s, int pos, int n) {
  for (int k = 0; k < n; k++) {
    int ch = s[pos];
    if (ch == 0) return 0;
    int len = ch < 0x80 ? 1 : (ch & 0xE0) == 0xC0 ? 2 : (ch & 0xF0) == 0xE0 ? 3 : 4;
    pos += len;
  }
  int c; fw_digit_or_dot(s, pos, &c); return c;
}

static void scan(Parser *p) {
  const unsigned char *s = (const unsigned char *)p->s;
  p->radical = 0;
  for (;;) {
    unsigned char c = s[p->pos];
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f') { p->pos++; continue; }
    if (c == 0xC2 && s[p->pos + 1] == 0xA0) { p->pos += 2; continue; }                 /* NBSP */
    if (c == 0xE2 && s[p->pos + 1] == 0x80 && ((s[p->pos + 2] >= 0x80 && s[p->pos + 2] <= 0x8A) || s[p->pos + 2] == 0xAF)) { p->pos += 3; continue; } /* thin/em spaces */
    if (c == 0xE3 && s[p->pos + 1] == 0x80 && s[p->pos + 2] == 0x80) { p->pos += 3; continue; } /* ideographic space */
    break;
  }
  p->tok_pos = p->pos;
  int c = s[p->pos];
  if (c == 0) { p->tok = T_END; return; }
  /* full-width ASCII (U+FF01..U+FF5E) -> ASCII */
  int fw = 0;
  if (c == 0xEF && (s[p->pos + 1] == 0xBC || s[p->pos + 1] == 0xBD)) {
    unsigned cp = ((unsigned)(s[p->pos] & 0x0F) << 12) | ((unsigned)(s[p->pos + 1] & 0x3F) << 6) | (s[p->pos + 2] & 0x3F);
    if (cp >= 0xFF01 && cp <= 0xFF5E) { c = (int)(cp - 0xFEE0); fw = 1; }
  }
  #define ADV(n) (p->pos += fw ? 3 : (n))
  if (is_digit(c) || c == '.') {
    int digits = 0;
    char buf[400]; int len = 0;
    #define PUT(ch) do { if (len < (int)sizeof buf - 1) buf[len++] = (char)(ch); } while (0)
    int grp_len = 0, in_group = 0, grouped = 0;
    while (is_digit(c)) { PUT(c); digits++; grp_len++; ADV(1); fw = fw_digit_or_dot(s, p->pos, &c); }
    /* thousands separators: "," or thin/NBSP between digit groups, e.g. 1,234,567.5.
       Only outside function calls (there commas separate arguments), only when the
       first group has 1-3 digits and every following group has exactly 3. */
    while (!p->func_depth && grp_len >= 1 && grp_len <= 3) {
      int sep = 0;
      if (c == ',' ) sep = 1;
      else if (!fw && s[p->pos] == 0xC2 && s[p->pos + 1] == 0xA0) sep = 2;
      else if (!fw && s[p->pos] == 0xE2 && s[p->pos + 1] == 0x80 && (s[p->pos + 2] == 0x89 || s[p->pos + 2] == 0xAF)) sep = 3;
      if (!sep) break;
      int d1 = peek_ch(s, p->pos, 1), d2 = peek_ch(s, p->pos, 2), d3 = peek_ch(s, p->pos, 3), d4 = peek_ch(s, p->pos, 4);
      if (!(is_digit(d1) && is_digit(d2) && is_digit(d3)) || is_digit(d4)) break;
      p->pos += sep;
      grouped = 1; in_group = 0;
      for (int k = 0; k < 3; k++) { fw = fw_digit_or_dot(s, p->pos, &c); PUT(c); digits++; ADV(1); }
      fw = fw_digit_or_dot(s, p->pos, &c);
      grp_len = 3;
    }
    (void)in_group; (void)grouped;
    if (c == '.') {
      PUT('.'); ADV(1); c = s[p->pos];
      fw = fw_digit_or_dot(s, p->pos, &c);
      while (is_digit(c)) {
        PUT(c); digits++; ADV(1); c = s[p->pos];
        fw = fw_digit_or_dot(s, p->pos, &c);
      }
      if (c == '.') { p->tok = T_BAD; p->tok_pos = p->pos; describe_bad(p); p->tok = T_BAD; return; }
    }
    if (digits == 0) { p->tok = T_BAD; describe_bad(p); return; }
    if (c == 'e' || c == 'E') {
      int save = p->pos, savefw = fw, ed = 0;
      ADV(1); c = s[p->pos];
      fw = fw_digit_or_dot(s, p->pos, &c);
      int sign = 0;
      if (c == '+' || c == '-') { sign = c; ADV(1); c = s[p->pos]; if (c == 0xEF && s[p->pos + 1] == 0xBC && s[p->pos + 2] >= 0x81) { c = s[p->pos + 2] - 0x80; fw = 1; } else fw = 0; }
      int estart = p->pos;
      while (is_digit(c)) { ed++; ADV(1); c = s[p->pos]; if (c == 0xEF && s[p->pos + 1] == 0xBC && s[p->pos + 2] >= 0x81) { c = s[p->pos + 2] - 0x80; fw = 1; } else fw = 0; }
      if (ed == 0) { p->pos = save; fw = savefw; } /* not an exponent: leave 'e' for the next token */
      else { PUT('e'); if (sign) PUT(sign); for (int k = estart; k < p->pos; k++) if (is_digit((unsigned char)p->s[k])) PUT(p->s[k]); }
    }
    buf[len] = 0;
    p->num = strtod(buf, NULL);
    p->tok = T_NUM;
    /* imaginary literal: 4i (not followed by more letters) */
    if (s[p->pos] == 'i' && !is_alpha(s[p->pos + 1]) && !is_digit(s[p->pos + 1])) { p->pos++; p->tok = T_IMAG; }
    return;
  }
  if (is_alpha(c) || (fw && is_alpha(c))) {
    int start = p->pos;
    if (fw) { p->tok = T_BAD; describe_bad(p); return; }
    while (is_alpha(s[p->pos]) || is_digit(s[p->pos])) p->pos++;
    p->name = p->s + start; p->name_len = (size_t)(p->pos - start); p->tok = T_NAME;
    /* module prefixes: math.sin, cmath.sqrt, np.pi, numpy.log */
    if (s[p->pos] == '.' && ((p->name_len == 4 && (memcmp(p->name, "math", 4) == 0 || memcmp(p->name, "Math", 4) == 0)) ||
                             (p->name_len == 5 && memcmp(p->name, "cmath", 5) == 0) ||
                             (p->name_len == 2 && memcmp(p->name, "np", 2) == 0) ||
                             (p->name_len == 5 && memcmp(p->name, "numpy", 5) == 0)) && is_alpha(s[p->pos + 1])) {
      p->pos++;
      start = p->pos;
      while (is_alpha(s[p->pos]) || is_digit(s[p->pos])) p->pos++;
      p->name = p->s + start; p->name_len = (size_t)(p->pos - start);
    }
    return;
  }
  switch (c) {
    case '+': ADV(1); p->tok = T_PLUS; return;
    case '-': ADV(1); p->tok = T_MINUS; return;
    case '*':
      ADV(1);
      if (!fw && s[p->pos] == '*') { p->pos++; p->tok = T_POW; return; }   /* ** */
      p->tok = T_MUL; return;
    case '/': ADV(1); p->tok = T_DIV; return;
    case '^': ADV(1); p->tok = T_POW; return;
    case '!': ADV(1); p->tok = T_FACT; return;
    case '(': ADV(1); p->tok = T_LP; return;
    case ')': ADV(1); p->tok = T_RP; return;
    case ',': ADV(1); p->tok = T_COMMA; return;
    case '=': { /* a trailing '=' (and spaces) is ignored */
      int k = p->pos + (fw ? 3 : 1);
      while (s[k] == ' ' || s[k] == '\t' || s[k] == '\n' || s[k] == '\r') k++;
      if (s[k] == 0) { p->pos = k; p->tok = T_END; return; }
      ADV(1); p->tok = T_BAD; describe_bad(p); return;
    }
    default: break;
  }
  if (fw) { ADV(1); p->tok = T_BAD; describe_bad(p); return; }
  const unsigned char *u = s + p->pos;
  if (u[0] == 0xC3 && u[1] == 0x97) { p->pos += 2; p->tok = T_MUL; return; }            /* × */
  if (u[0] == 0xC2 && u[1] == 0xB7) { p->pos += 2; p->tok = T_MUL; return; }            /* · */
  if (u[0] == 0xC3 && u[1] == 0xB7) { p->pos += 2; p->tok = T_DIV; return; }            /* ÷ */
  if (u[0] == 0xC2 && u[1] == 0xB2) { p->pos += 2; p->tok = T_SQ; return; }             /* ² */
  if (u[0] == 0xC2 && u[1] == 0xB3) { p->pos += 2; p->tok = T_CUBE; return; }           /* ³ */
  if (u[0] == 0xCF && u[1] == 0x80) { p->pos += 2; p->name = "pi"; p->name_len = 2; p->tok = T_NAME; return; } /* π */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0x92) { p->pos += 3; p->tok = T_MINUS; return; } /* − */
  if (u[0] == 0xE2 && u[1] == 0x80 && (u[2] == 0x90 || u[2] == 0x91 || u[2] == 0x92 || u[2] == 0x93 || u[2] == 0x94 || u[2] == 0x95)) { p->pos += 3; p->tok = T_MINUS; return; } /* ‐ ‑ ‒ – — ― */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0x97) { p->pos += 3; p->tok = T_MUL; return; } /* ∗ */
  if (u[0] == 0xE2 && u[1] == 0x8B && u[2] == 0x85) { p->pos += 3; p->tok = T_MUL; return; } /* ⋅ */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0x95) { p->pos += 3; p->tok = T_DIV; return; } /* ∕ */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0xA0) { p->pos += 3; p->tok = T_ANGLE; return; } /* ∠ */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0x9A) { p->pos += 3; p->name = "sqrt"; p->name_len = 4; p->tok = T_NAME; p->radical = 1; return; } /* √ */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0x9B) { p->pos += 3; p->name = "cbrt"; p->name_len = 4; p->tok = T_NAME; p->radical = 1; return; } /* ∛ */
  if (u[0] == 0xE2 && u[1] == 0x81 && u[2] == 0xBB && u[3] == 0xC2 && u[4] == 0xB9) { p->pos += 5; p->tok = T_INV; return; } /* ⁻¹ */
  p->tok = T_BAD;
  describe_bad(p);
}

static int ends_value(TokType t) {
  return t == T_NUM || t == T_IMAG || t == T_NAME || t == T_RP || t == T_FACT || t == T_SQ || t == T_CUBE || t == T_INV;
}

static void next(Parser *p) {
  int prev = p->tok, pend = p->prev_end, pfunc = p->prev_func;
  scan(p);
  /* track parenthesis context: commas inside function calls separate arguments */
  if (p->tok == T_LP) {
    if (p->fsp < (int)sizeof p->fstack) p->fstack[p->fsp++] = (unsigned char)(pfunc ? 1 : 0);
    if (pfunc) p->func_depth++;
  } else if (p->tok == T_RP && p->fsp > 0) {
    if (p->fstack[--p->fsp] && p->func_depth > 0) p->func_depth--;
  }
  int starts = p->tok == T_NUM || p->tok == T_IMAG || p->tok == T_LP || p->tok == T_NAME;
  int prev_ends = ends_value(prev) && !(prev == T_NAME && pfunc);
  if (prev == T_NAME && pfunc && p->tok != T_LP) prev_ends = 0;  /* "sin 30": report missing parentheses */
  (void)pend;
  p->prev_end = ends_value(p->tok);
  p->prev_func = p->tok == T_NAME && is_func_name(p->name, p->name_len);
  if (prev_ends && starts && !p->st->err) {
    /* implicit multiplication: hand back T_MUL now, re-scan this token next time */
    p->pending_rescan = 1;
    p->rescan_pos = p->tok_pos;
    p->tok = T_MUL;
    p->prev_end = 0;
    p->prev_func = 0;
  }
}

static void next_token(Parser *p) {
  if (p->pending_rescan) {
    p->pending_rescan = 0;
    p->pos = p->rescan_pos;
    p->tok = T_END; p->prev_func = 0;
    next(p);
    return;
  }
  next(p);
}

static cplx expression(Parser *p);
static cplx unary(Parser *p);
/* keep a real value's imaginary part +0 (never -0) so branch cuts behave: ln(-1) = +i*pi */
static cplx nz(cplx v) { double im = cimag(v); return im == 0.0 ? CMPLX(creal(v), 0.0) : v; }

static cplx call_function(Parser *p, const psc_function *f, int name_pos) {
  /* current token is '(' */
  next_token(p);
  int base = p->arg_top, n = 0;
  if (p->tok != T_RP) {
    for (;;) {
      cplx v = expression(p);
      if (p->st->err) { p->arg_top = base; return 0; }
      if (p->arg_top >= ARG_STACK) { fail(p, PSC_ERR_TOO_COMPLEX, p->tok_pos, "Too many arguments"); p->arg_top = base; return 0; }
      p->args[p->arg_top++] = v; n++;
      if (p->tok == T_COMMA) { next_token(p); continue; }
      break;
    }
  }
  if (p->tok != T_RP) {
    p->arg_top = base;
    if (p->tok == T_END) return fail(p, PSC_ERR_PAREN, name_pos, "Mismatched parentheses");
    return fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression");
  }
  next_token(p);
  if (n < f->min_args || (f->max_args >= 0 && n > f->max_args)) {
    char msg[120];
    if (f->min_args == f->max_args) snprintf(msg, sizeof msg, "%s needs %d argument%s", f->name, f->min_args, f->min_args == 1 ? "" : "s");
    else if (f->max_args < 0) snprintf(msg, sizeof msg, "%s needs at least %d argument%s", f->name, f->min_args, f->min_args == 1 ? "" : "s");
    else snprintf(msg, sizeof msg, "%s needs %d to %d arguments", f->name, f->min_args, f->max_args);
    p->arg_top = base;
    fail(p, PSC_ERR_ARGS, name_pos, msg);
    return 0;
  }
  cplx r = f->fn(p->args + base, n, p->st);
  p->arg_top = base;
  if (p->st->err && p->st->pos < 0) p->st->pos = name_pos;
  return r;
}

static cplx postfix(Parser *p);
static cplx primary(Parser *p) {
  if (p->st->err) return 0;
  if (p->tok == T_NUM) { double v = p->num; next_token(p); return v; }
  if (p->tok == T_IMAG) { double v = p->num; next_token(p); return v * I; }
  if (p->tok == T_NAME) {
    const char *nm = p->name; size_t len = p->name_len; int pos = p->tok_pos;
    int was_radical = p->radical;
    next_token(p);
    p->cur_radical_used = was_radical;
    const psc_function *f = psc_find_function(nm, len);
    if (f) {
      if (p->tok != T_LP && (was_radical || ((len == 4 && memcmp(nm, "sqrt", 4) == 0) || (len == 4 && memcmp(nm, "cbrt", 4) == 0))) &&
          (p->tok == T_NUM || p->tok == T_IMAG || p->tok == T_NAME || p->tok == T_LP)) {
        cplx arg = postfix(p);            /* √3, √ 3, sqrt 9, ∛8 */
        if (p->st->err) return 0;
        cplx one = arg;
        cplx r = f->fn(&one, 1, p->st);
        if (p->st->err && p->st->pos < 0) p->st->pos = pos;
        return r;
      }
      if (p->tok != T_LP) {
        char msg[120]; snprintf(msg, sizeof msg, "%s needs parentheses: %s(...)", f->name, f->name);
        return fail(p, PSC_ERR_SYNTAX, pos, msg);
      }
      return call_function(p, f, pos);
    }
    if (len == 1 && nm[0] == 'i') return I;
    if (len == 3 && memcmp(nm, "Ans", 3) == 0) return psc_ans;
    const psc_constant *c = psc_find_constant(nm, len);
    if (c) return c->value;
    char msg[120]; snprintf(msg, sizeof msg, "Unknown name '%.*s'", (int)(len > 40 ? 40 : len), nm);
    return fail(p, PSC_ERR_SYNTAX, pos, msg);
  }
  if (p->tok == T_LP) {
    int open_pos = p->tok_pos;
    next_token(p);
    if (p->tok == T_RP) return fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Empty parentheses");
    cplx v = expression(p);
    if (p->st->err) return 0;
    if (p->tok != T_RP) {
      if (p->tok == T_END) return fail(p, PSC_ERR_PAREN, open_pos, "Mismatched parentheses");
      return fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression");
    }
    next_token(p);
    return v;
  }
  if (p->tok == T_RP) return fail(p, PSC_ERR_PAREN, p->tok_pos, "Mismatched parentheses");
  return fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression");
}

static cplx postfix(Parser *p) {
  cplx v = primary(p);
  while (!p->st->err) {
    if (p->tok == T_FACT) { int pos = p->tok_pos; next_token(p); v = psc_factorial(v, p->st); if (p->st->err && p->st->pos < 0) p->st->pos = pos; }
    else if (p->tok == T_SQ) { next_token(p); v = v * v; }
    else if (p->tok == T_CUBE) { next_token(p); v = v * v * v; }
    else if (p->tok == T_INV) {
      int pos = p->tok_pos; next_token(p);
      if (v == 0) return fail(p, PSC_ERR_DIV_ZERO, pos, "Cannot divide by zero");
      v = 1.0 / v;
    } else break;
  }
  return v;
}

static cplx power(Parser *p) {
  cplx base = postfix(p);
  if (p->st->err) return 0;
  if (p->tok == T_POW || p->tok == T_ANGLE) {
    TokType op = p->tok; int pos = p->tok_pos;
    next_token(p);
    cplx e = unary(p);
    if (p->st->err) return 0;
    cplx r;
    if (op == T_POW) r = psc_pow(base, e, p->st);
    else {
      if (cimag(base) != 0 || cimag(e) != 0) return fail(p, PSC_ERR_DOMAIN, pos, "Polar form needs real magnitude and angle");
      r = psc_polar(creal(base), creal(e), p->st);
    }
    if (p->st->err && p->st->pos < 0) p->st->pos = pos;
    return r;
  }
  return base;
}

static cplx unary(Parser *p) {
  if (p->st->err) return 0;
  if (++p->depth > PSC_MAX_DEPTH) return fail(p, PSC_ERR_TOO_COMPLEX, p->tok_pos, "Expression too complex");
  cplx v;
  if (p->tok == T_MINUS) { next_token(p); v = unary(p); v = nz(CMPLX(-creal(v), -cimag(v))); }
  else if (p->tok == T_PLUS) { next_token(p); v = unary(p); }
  else v = power(p);
  p->depth--;
  return v;
}

static cplx term(Parser *p) {
  cplx v = unary(p);
  while (!p->st->err && (p->tok == T_MUL || p->tok == T_DIV)) {
    TokType op = p->tok; int pos = p->tok_pos;
    next_token(p);
    cplx r = unary(p);
    if (p->st->err) return 0;
    if (op == T_MUL) v = nz(v * r);
    else {
      if (r == 0) return fail(p, PSC_ERR_DIV_ZERO, pos, "Cannot divide by zero");
      if (cimag(v) == 0 && cimag(r) == 0) v = creal(v) / creal(r);
      else v = nz(v / r);
    }
  }
  return v;
}

static cplx expression(Parser *p) {
  if (++p->depth > PSC_MAX_DEPTH) return fail(p, PSC_ERR_TOO_COMPLEX, p->tok_pos, "Expression too complex");
  cplx v = term(p);
  while (!p->st->err && (p->tok == T_PLUS || p->tok == T_MINUS)) {
    TokType op = p->tok;
    next_token(p);
    cplx r = term(p);
    if (p->st->err) return 0;
    v = nz((op == T_PLUS) ? v + r : v - r);
  }
  p->depth--;
  return v;
}

static Parser g_parser; /* large argument stack: keep it off the C stack */

cplx psc_parse(const char *expr, psc_status *st) {
  Parser *p = &g_parser;
  memset(st, 0, sizeof *st); st->pos = -1;
  p->s = expr; p->pos = 0; p->depth = 0; p->arg_top = 0; p->st = st;
  p->prev_end = 0; p->prev_func = 0; p->func_depth = 0; p->fsp = 0; p->pending_rescan = 0; p->tok = T_END; p->radical = 0;
  if (!expr) { psc_fail(st, PSC_ERR_EMPTY, "Empty expression"); st->pos = 0; return 0; }
  if (strlen(expr) > PSC_MAX_INPUT) { psc_fail(st, PSC_ERR_TOO_COMPLEX, "Expression too long"); st->pos = 0; return 0; }
  next_token(p);
  if (p->tok == T_END) { psc_fail(st, PSC_ERR_EMPTY, "Empty expression"); st->pos = 0; return 0; }
  cplx v = expression(p);
  if (!st->err && p->tok != T_END) {
    if (p->tok == T_RP) fail(p, PSC_ERR_PAREN, p->tok_pos, "Mismatched parentheses");
    else fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression");
  }
  if (!st->err) v = psc_finish(v, st);
  if (st->err && st->pos < 0) st->pos = 0;
  return st->err ? 0 : v;
}
