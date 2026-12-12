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
 * Unicode spellings accepted: × ÷ − π √ ∛ ∠ ² ³ ⁻¹ θ
 *
 * v0.3: the parser no longer evaluates while parsing. It compiles the input to
 * a postfix (RPN) program (psc_prog, see psc_internal.h) and psc_run()
 * evaluates it with the current variable bindings. Calculator results are
 * compile + run once; graphs compile once and run many times. Instructions are
 * emitted at exactly the moment the old evaluator computed them, so when
 * compilation fails, running the emitted prefix reproduces v0.2's
 * "first error wins" order bit for bit.
 *
 * Graph mode (graph != 0) adds variables. An identifier run (letters/digits)
 * is split left to right: at each position the longest known name wins
 * (function names, multi-letter constants such as hbar or NA, pi, Ans and the
 * reserved variable names theta alpha beta gamma delta phi omega lambda tau);
 * otherwise one letter is taken. A single letter is a variable, except e
 * (Euler's number) and i (imaginary unit). So Asin(wx+p) = A*sin(w*x+p),
 * Aexp(-bx)cos(wx) = A*exp(-b*x)*cos(w*x), Acos(3theta) = A*cos(3*theta),
 * and asin(x) stays the inverse sine. Single-letter physical constants
 * (g c h k R F G) are variables in graph mode. Calculator mode is unchanged:
 * an unknown name is an error.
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
  int graph;             /* graph mode: free identifiers become variables */
  psc_prog *prog;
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

static const char *RESERVED_VARS[] = {"theta", "alpha", "beta", "gamma", "delta", "phi", "omega", "lambda", "tau"};
int psc_is_reserved_var(const char *nm, size_t len) {
  for (size_t k = 0; k < sizeof RESERVED_VARS / sizeof RESERVED_VARS[0]; k++)
    if (strlen(RESERVED_VARS[k]) == len && memcmp(RESERVED_VARS[k], nm, len) == 0) return 1;
  return 0;
}
/* graph mode: length of the first name inside an identifier run */
static size_t graph_name_len(const char *nm, size_t len) {
  size_t best = 0;
  for (size_t L = len; L >= 2; L--) {
    if (psc_find_function(nm, L) || psc_is_reserved_var(nm, L) || (L == 2 && memcmp(nm, "pi", 2) == 0) ||
        (L == 3 && memcmp(nm, "Ans", 3) == 0) || psc_find_constant(nm, L)) { best = L; break; }
  }
  if (!best) best = 1;
  return best;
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
    if (p->graph && !(s[p->pos] == '.' && is_alpha(s[p->pos + 1]))) {
      size_t m = graph_name_len(p->name, p->name_len);
      p->name_len = m; p->pos = start + (int)m;
    }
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
  if (u[0] == 0xCE && u[1] == 0xB8) { p->pos += 2; p->name = "theta"; p->name_len = 5; p->tok = T_NAME; return; } /* θ */
  if (u[0] == 0xCF && u[1] == 0x86) { p->pos += 2; p->name = "phi"; p->name_len = 3; p->tok = T_NAME; return; } /* φ */
  if (u[0] == 0xCF && u[1] == 0x89) { p->pos += 2; p->name = "omega"; p->name_len = 5; p->tok = T_NAME; return; } /* ω */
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

static void expression(Parser *p);
static void unary(Parser *p);
static void postfix(Parser *p);

static void emit(Parser *p, int op, int pos) {
  psc_prog *g = p->prog;
  if (p->st->err) return;
  if (g->len >= g->cap) { fail(p, PSC_ERR_TOO_COMPLEX, pos, "Expression too complex"); return; }
  psc_ins *in = &g->code[g->len++];
  in->op = (unsigned char)op; in->n = 0; in->pos = pos; in->u.v = 0;
}
static void emit_num(Parser *p, cplx v, int pos) { emit(p, OP_NUM, pos); if (!p->st->err) p->prog->code[p->prog->len - 1].u.v = v; }

static void call_function(Parser *p, const psc_function *f, int name_pos) {
  /* current token is '(' */
  next_token(p);
  int n = 0;
  if (p->tok != T_RP) {
    for (;;) {
      expression(p);
      if (p->st->err) return;
      if (n >= 255) { fail(p, PSC_ERR_TOO_COMPLEX, p->tok_pos, "Too many arguments"); return; }
      n++;
      if (p->tok == T_COMMA) { next_token(p); continue; }
      break;
    }
  }
  if (p->tok != T_RP) {
    if (p->tok == T_END) { fail(p, PSC_ERR_PAREN, name_pos, "Mismatched parentheses"); return; }
    fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression"); return;
  }
  next_token(p);
  if (n < f->min_args || (f->max_args >= 0 && n > f->max_args)) {
    char msg[120];
    if (f->min_args == f->max_args) snprintf(msg, sizeof msg, "%s needs %d argument%s", f->name, f->min_args, f->min_args == 1 ? "" : "s");
    else if (f->max_args < 0) snprintf(msg, sizeof msg, "%s needs at least %d argument%s", f->name, f->min_args, f->min_args == 1 ? "" : "s");
    else snprintf(msg, sizeof msg, "%s needs %d to %d arguments", f->name, f->min_args, f->max_args);
    fail(p, PSC_ERR_ARGS, name_pos, msg);
    return;
  }
  emit(p, OP_CALL, name_pos);
  if (!p->st->err) { p->prog->code[p->prog->len - 1].u.f = f; p->prog->code[p->prog->len - 1].n = (unsigned char)n; }
}

static void primary(Parser *p) {
  if (p->st->err) return;
  if (p->tok == T_NUM) { double v = p->num; int pos = p->tok_pos; next_token(p); emit_num(p, v, pos); return; }
  if (p->tok == T_IMAG) { double v = p->num; int pos = p->tok_pos; next_token(p); emit_num(p, v * I, pos); return; }
  if (p->tok == T_NAME) {
    const char *nm = p->name; size_t len = p->name_len; int pos = p->tok_pos;
    int was_radical = p->radical;
    next_token(p);
    p->cur_radical_used = was_radical;
    const psc_function *f = psc_find_function(nm, len);
    if (f) {
      if (p->tok != T_LP && (was_radical || ((len == 4 && memcmp(nm, "sqrt", 4) == 0) || (len == 4 && memcmp(nm, "cbrt", 4) == 0))) &&
          (p->tok == T_NUM || p->tok == T_IMAG || p->tok == T_NAME || p->tok == T_LP)) {
        postfix(p);            /* √3, √ 3, sqrt 9, ∛8 */
        if (p->st->err) return;
        emit(p, OP_CALL, pos);
        if (!p->st->err) { p->prog->code[p->prog->len - 1].u.f = f; p->prog->code[p->prog->len - 1].n = 1; }
        return;
      }
      if (p->tok != T_LP) {
        char msg[120]; snprintf(msg, sizeof msg, "%s needs parentheses: %s(...)", f->name, f->name);
        fail(p, PSC_ERR_SYNTAX, pos, msg); return;
      }
      call_function(p, f, pos); return;
    }
    if (len == 1 && nm[0] == 'i') { emit_num(p, I, pos); return; }
    if (len == 3 && memcmp(nm, "Ans", 3) == 0) { emit(p, OP_ANS, pos); return; }
    if (p->graph && ((len == 1 && nm[0] != 'e') || psc_is_reserved_var(nm, len))) {
      int k = psc_sym_intern(nm, len);
      if (k < 0) { fail(p, PSC_ERR_TOO_COMPLEX, pos, "Too many variables"); return; }
      emit(p, OP_SYM, pos);
      if (!p->st->err) p->prog->code[p->prog->len - 1].u.sym = k;
      return;
    }
    const psc_constant *c = psc_find_constant(nm, len);
    if (c) { emit_num(p, c->value, pos); return; }
    char msg[120]; snprintf(msg, sizeof msg, "Unknown name '%.*s'", (int)(len > 40 ? 40 : len), nm);
    fail(p, PSC_ERR_SYNTAX, pos, msg); return;
  }
  if (p->tok == T_LP) {
    int open_pos = p->tok_pos;
    next_token(p);
    if (p->tok == T_RP) { fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Empty parentheses"); return; }
    expression(p);
    if (p->st->err) return;
    if (p->tok != T_RP) {
      if (p->tok == T_END) { fail(p, PSC_ERR_PAREN, open_pos, "Mismatched parentheses"); return; }
      fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression"); return;
    }
    next_token(p);
    return;
  }
  if (p->tok == T_RP) { fail(p, PSC_ERR_PAREN, p->tok_pos, "Mismatched parentheses"); return; }
  fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression");
}

static void postfix(Parser *p) {
  primary(p);
  while (!p->st->err) {
    if (p->tok == T_FACT) { int pos = p->tok_pos; next_token(p); emit(p, OP_FACT, pos); }
    else if (p->tok == T_SQ) { int pos = p->tok_pos; next_token(p); emit(p, OP_SQ, pos); }
    else if (p->tok == T_CUBE) { int pos = p->tok_pos; next_token(p); emit(p, OP_CUBE, pos); }
    else if (p->tok == T_INV) { int pos = p->tok_pos; next_token(p); emit(p, OP_INV, pos); }
    else break;
  }
}

static void power(Parser *p) {
  postfix(p);
  if (p->st->err) return;
  if (p->tok == T_POW || p->tok == T_ANGLE) {
    TokType op = p->tok; int pos = p->tok_pos;
    next_token(p);
    unary(p);
    if (p->st->err) return;
    emit(p, op == T_POW ? OP_POW : OP_ANGLE, pos);
  }
}

static void unary(Parser *p) {
  if (p->st->err) return;
  if (++p->depth > PSC_MAX_DEPTH) { fail(p, PSC_ERR_TOO_COMPLEX, p->tok_pos, "Expression too complex"); return; }
  if (p->tok == T_MINUS) { int pos = p->tok_pos; next_token(p); unary(p); emit(p, OP_NEG, pos); }
  else if (p->tok == T_PLUS) { next_token(p); unary(p); }
  else power(p);
  p->depth--;
}

static void term(Parser *p) {
  unary(p);
  while (!p->st->err && (p->tok == T_MUL || p->tok == T_DIV)) {
    TokType op = p->tok; int pos = p->tok_pos;
    next_token(p);
    unary(p);
    if (p->st->err) return;
    emit(p, op == T_MUL ? OP_MUL : OP_DIV, pos);
  }
}

static void expression(Parser *p) {
  if (++p->depth > PSC_MAX_DEPTH) { fail(p, PSC_ERR_TOO_COMPLEX, p->tok_pos, "Expression too complex"); return; }
  term(p);
  while (!p->st->err && (p->tok == T_PLUS || p->tok == T_MINUS)) {
    TokType op = p->tok; int pos = p->tok_pos;
    next_token(p);
    term(p);
    if (p->st->err) return;
    emit(p, op == T_PLUS ? OP_ADD : OP_SUB, pos);
  }
  p->depth--;
}

/* ---------- evaluation of a compiled program ---------- */
static cplx g_stack[PSC_MAX_INS + 8];
/* keep a real value's imaginary part +0 (never -0) so branch cuts behave: ln(-1) = +i*pi */
static cplx nz(cplx v) { double im = cimag(v); return im == 0.0 ? CMPLX(creal(v), 0.0) : v; }
#define RFAIL(code, where, msg) do { if (!st->err) { psc_fail(st, code, "%s", msg); st->pos = (where); } return 0; } while (0)

cplx psc_run(const psc_ins *code, int len, psc_status *st) {
  cplx *sp = g_stack; /* points one past the top */
  for (int k = 0; k < len; k++) {
    const psc_ins *in = &code[k];
    switch (in->op) {
      case OP_NUM: *sp++ = in->u.v; break;
      case OP_SYM: *sp++ = psc_sym_vals[in->u.sym]; break;
      case OP_ANS: *sp++ = psc_ans; break;
      case OP_NEG: { cplx v = sp[-1]; sp[-1] = nz(CMPLX(-creal(v), -cimag(v))); break; }
      case OP_ADD: sp--; sp[-1] = nz(sp[-1] + sp[0]); break;
      case OP_SUB: sp--; sp[-1] = nz(sp[-1] - sp[0]); break;
      case OP_MUL: sp--; sp[-1] = nz(sp[-1] * sp[0]); break;
      case OP_DIV: {
        sp--; cplx v = sp[-1], r = sp[0];
        if (r == 0) RFAIL(PSC_ERR_DIV_ZERO, in->pos, "Cannot divide by zero");
        if (cimag(v) == 0 && cimag(r) == 0) sp[-1] = creal(v) / creal(r); else sp[-1] = nz(v / r);
        break;
      }
      case OP_POW: sp--; sp[-1] = psc_pow(sp[-1], sp[0], st); if (st->err) { if (st->pos < 0) st->pos = in->pos; return 0; } break;
      case OP_ANGLE: {
        sp--; cplx b = sp[-1], e = sp[0];
        if (cimag(b) != 0 || cimag(e) != 0) RFAIL(PSC_ERR_DOMAIN, in->pos, "Polar form needs real magnitude and angle");
        sp[-1] = psc_polar(creal(b), creal(e), st);
        if (st->err) { if (st->pos < 0) st->pos = in->pos; return 0; }
        break;
      }
      case OP_FACT: sp[-1] = psc_factorial(sp[-1], st); if (st->err) { if (st->pos < 0) st->pos = in->pos; return 0; } break;
      case OP_SQ: sp[-1] = sp[-1] * sp[-1]; break;
      case OP_CUBE: sp[-1] = sp[-1] * sp[-1] * sp[-1]; break;
      case OP_INV: if (sp[-1] == 0) RFAIL(PSC_ERR_DIV_ZERO, in->pos, "Cannot divide by zero"); sp[-1] = 1.0 / sp[-1]; break;
      case OP_CALL: {
        int n = in->n; sp -= n;
        cplx r = in->u.f->fn(sp, n, st);
        if (st->err) { if (st->pos < 0) st->pos = in->pos; return 0; }
        *sp++ = r;
        break;
      }
      default: RFAIL(PSC_ERR_SYNTAX, in->pos, "Invalid program");
    }
  }
  return sp > g_stack ? sp[-1] : 0;
}

static Parser g_parser;

int psc_compile(const char *expr, int graph, psc_prog *prog, psc_status *st) {
  Parser *p = &g_parser;
  memset(st, 0, sizeof *st); st->pos = -1;
  prog->len = 0;
  p->s = expr; p->pos = 0; p->depth = 0; p->arg_top = 0; p->st = st; p->prog = prog; p->graph = graph;
  p->prev_end = 0; p->prev_func = 0; p->func_depth = 0; p->fsp = 0; p->pending_rescan = 0; p->tok = T_END; p->radical = 0;
  if (!expr) { psc_fail(st, PSC_ERR_EMPTY, "Empty expression"); st->pos = 0; return st->err; }
  if (strlen(expr) > PSC_MAX_INPUT) { psc_fail(st, PSC_ERR_TOO_COMPLEX, "Expression too long"); st->pos = 0; return st->err; }
  next_token(p);
  if (p->tok == T_END) { psc_fail(st, PSC_ERR_EMPTY, "Empty expression"); st->pos = 0; return st->err; }
  expression(p);
  if (!st->err && p->tok != T_END) {
    if (p->tok == T_RP) fail(p, PSC_ERR_PAREN, p->tok_pos, "Mismatched parentheses");
    else fail(p, PSC_ERR_SYNTAX, p->tok_pos, "Invalid expression");
  }
  if (st->err && st->pos < 0) st->pos = 0;
  return st->err;
}

static psc_ins g_calc_code[PSC_MAX_INS];
static psc_prog g_calc = { g_calc_code, 0, PSC_MAX_INS };

cplx psc_parse(const char *expr, psc_status *st) {
  if (psc_compile(expr, 0, &g_calc, st)) {
    /* v0.2 evaluated while parsing: an error raised by an operation that ran
       before the syntax error was found wins. Re-run the emitted prefix. */
    if (st->err == PSC_ERR_SYNTAX || st->err == PSC_ERR_PAREN || st->err == PSC_ERR_ARGS || st->err == PSC_ERR_TOO_COMPLEX) {
      psc_status rs; memset(&rs, 0, sizeof rs); rs.pos = -1;
      psc_run(g_calc.code, g_calc.len, &rs);
      if (rs.err) { if (rs.pos < 0) rs.pos = 0; *st = rs; }
    }
    return 0;
  }
  cplx v = psc_run(g_calc.code, g_calc.len, st);
  if (!st->err) v = psc_finish(v, st);
  if (st->err && st->pos < 0) st->pos = 0;
  return st->err ? 0 : v;
}
