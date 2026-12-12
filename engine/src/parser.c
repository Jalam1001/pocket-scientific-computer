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
 * There is no implicit multiplication: write 2*pi, not 2pi (the UI inserts
 * the multiplication sign for you).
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
} Parser;

static int is_digit(int c) { return c >= '0' && c <= '9'; }
static int is_alpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int fail(Parser *p, int code, int pos, const char *msg) {
  if (!p->st->err) { psc_fail(p->st, code, "%s", msg); p->st->pos = pos; }
  return 0;
}

static void next(Parser *p) {
  const unsigned char *s = (const unsigned char *)p->s;
  while (s[p->pos] == ' ' || s[p->pos] == '\t' || s[p->pos] == '\n' || s[p->pos] == '\r') p->pos++;
  p->tok_pos = p->pos;
  int c = s[p->pos];
  if (c == 0) { p->tok = T_END; return; }
  if (is_digit(c) || c == '.') {
    int start = p->pos, digits = 0;
    while (is_digit(s[p->pos])) { p->pos++; digits++; }
    if (s[p->pos] == '.') {
      p->pos++;
      while (is_digit(s[p->pos])) { p->pos++; digits++; }
      if (s[p->pos] == '.') { p->tok = T_BAD; p->tok_pos = p->pos; return; }
    }
    if (digits == 0) { p->tok = T_BAD; return; }
    if (s[p->pos] == 'e' || s[p->pos] == 'E') {
      int save = p->pos, ed = 0;
      p->pos++;
      if (s[p->pos] == '+' || s[p->pos] == '-') p->pos++;
      while (is_digit(s[p->pos])) { p->pos++; ed++; }
      if (ed == 0) { p->pos = save; } /* not an exponent: leave 'e' for the next token */
    }
    char buf[400];
    int len = p->pos - start;
    if (len >= (int)sizeof buf) { p->tok = T_BAD; return; }
    memcpy(buf, p->s + start, (size_t)len); buf[len] = 0;
    p->num = strtod(buf, NULL);
    p->tok = T_NUM;
    /* imaginary literal: 4i (not followed by more letters) */
    if (s[p->pos] == 'i' && !is_alpha(s[p->pos + 1]) && !is_digit(s[p->pos + 1])) { p->pos++; p->tok = T_IMAG; }
    return;
  }
  if (is_alpha(c)) {
    int start = p->pos;
    while (is_alpha(s[p->pos]) || is_digit(s[p->pos])) p->pos++;
    p->name = p->s + start; p->name_len = (size_t)(p->pos - start); p->tok = T_NAME;
    return;
  }
  switch (c) {
    case '+': p->pos++; p->tok = T_PLUS; return;
    case '-': p->pos++; p->tok = T_MINUS; return;
    case '*': p->pos++; p->tok = T_MUL; return;
    case '/': p->pos++; p->tok = T_DIV; return;
    case '^': p->pos++; p->tok = T_POW; return;
    case '!': p->pos++; p->tok = T_FACT; return;
    case '(': p->pos++; p->tok = T_LP; return;
    case ')': p->pos++; p->tok = T_RP; return;
    case ',': p->pos++; p->tok = T_COMMA; return;
    default: break;
  }
  const unsigned char *u = s + p->pos;
  if (u[0] == 0xC3 && u[1] == 0x97) { p->pos += 2; p->tok = T_MUL; return; }            /* × */
  if (u[0] == 0xC3 && u[1] == 0xB7) { p->pos += 2; p->tok = T_DIV; return; }            /* ÷ */
  if (u[0] == 0xC2 && u[1] == 0xB2) { p->pos += 2; p->tok = T_SQ; return; }             /* ² */
  if (u[0] == 0xC2 && u[1] == 0xB3) { p->pos += 2; p->tok = T_CUBE; return; }           /* ³ */
  if (u[0] == 0xCF && u[1] == 0x80) { p->pos += 2; p->name = "pi"; p->name_len = 2; p->tok = T_NAME; return; } /* π */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0x92) { p->pos += 3; p->tok = T_MINUS; return; } /* − */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0xA0) { p->pos += 3; p->tok = T_ANGLE; return; } /* ∠ */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0x9A) { p->pos += 3; p->name = "sqrt"; p->name_len = 4; p->tok = T_NAME; return; } /* √ */
  if (u[0] == 0xE2 && u[1] == 0x88 && u[2] == 0x9B) { p->pos += 3; p->name = "cbrt"; p->name_len = 4; p->tok = T_NAME; return; } /* ∛ */
  if (u[0] == 0xE2 && u[1] == 0x81 && u[2] == 0xBB && u[3] == 0xC2 && u[4] == 0xB9) { p->pos += 5; p->tok = T_INV; return; } /* ⁻¹ */
  p->tok = T_BAD;
}

static cplx expression(Parser *p);
static cplx unary(Parser *p);
/* keep a real value's imaginary part +0 (never -0) so branch cuts behave: ln(-1) = +i*pi */
static cplx nz(cplx v) { double im = cimag(v); return im == 0.0 ? CMPLX(creal(v), 0.0) : v; }

static cplx call_function(Parser *p, const psc_function *f, int name_pos) {
  /* current token is '(' */
  next(p);
  int base = p->arg_top, n = 0;
  if (p->tok != T_RP) {
    for (;;) {
      cplx v = expression(p);
      if (p->st->err) { p->arg_top = base; return 0; }
      if (p->arg_top >= ARG_STACK) { fail(p, PSC_ERR_TOO_COMPLEX, p->tok_pos, "Too many arguments"); p->arg_top = base; return 0; }
      p->args[p->arg_top++] = v; n++;
      if (p->tok == T_COMMA) { next(p); continue; }
      break;
    }
  }
  if (p->tok != T_RP) {
    p->arg_top = base;
    if (p->tok == T_END) return fail(p, PSC_ERR_PAREN, name_pos, "Mismatched parentheses");
    return fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression");
  }
  next(p);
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

static cplx primary(Parser *p) {
  if (p->st->err) return 0;
  if (p->tok == T_NUM) { double v = p->num; next(p); return v; }
  if (p->tok == T_IMAG) { double v = p->num; next(p); return v * I; }
  if (p->tok == T_NAME) {
    const char *nm = p->name; size_t len = p->name_len; int pos = p->tok_pos;
    next(p);
    const psc_function *f = psc_find_function(nm, len);
    if (f) {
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
    next(p);
    if (p->tok == T_RP) return fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Empty parentheses");
    cplx v = expression(p);
    if (p->st->err) return 0;
    if (p->tok != T_RP) {
      if (p->tok == T_END) return fail(p, PSC_ERR_PAREN, open_pos, "Mismatched parentheses");
      return fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression");
    }
    next(p);
    return v;
  }
  if (p->tok == T_RP) return fail(p, PSC_ERR_PAREN, p->tok_pos, "Mismatched parentheses");
  return fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression");
}

static cplx postfix(Parser *p) {
  cplx v = primary(p);
  while (!p->st->err) {
    if (p->tok == T_FACT) { int pos = p->tok_pos; next(p); v = psc_factorial(v, p->st); if (p->st->err && p->st->pos < 0) p->st->pos = pos; }
    else if (p->tok == T_SQ) { next(p); v = v * v; }
    else if (p->tok == T_CUBE) { next(p); v = v * v * v; }
    else if (p->tok == T_INV) {
      int pos = p->tok_pos; next(p);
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
    next(p);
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
  if (p->tok == T_MINUS) { next(p); v = unary(p); v = nz(CMPLX(-creal(v), -cimag(v))); }
  else if (p->tok == T_PLUS) { next(p); v = unary(p); }
  else v = power(p);
  p->depth--;
  return v;
}

static cplx term(Parser *p) {
  cplx v = unary(p);
  while (!p->st->err && (p->tok == T_MUL || p->tok == T_DIV)) {
    TokType op = p->tok; int pos = p->tok_pos;
    next(p);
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
    next(p);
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
  if (!expr) { psc_fail(st, PSC_ERR_EMPTY, "Empty expression"); st->pos = 0; return 0; }
  if (strlen(expr) > PSC_MAX_INPUT) { psc_fail(st, PSC_ERR_TOO_COMPLEX, "Expression too long"); st->pos = 0; return 0; }
  next(p);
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
