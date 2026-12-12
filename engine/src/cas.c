/* Pocket Scientific Computer - computer algebra engine (v0.5).
 * A small, deterministic CAS written in C11 and compiled to WASM with the rest of
 * the engine. Canonical expression trees with exact rationals; symbolic
 * (partial) differentiation; rule-based integration verified numerically;
 * closed-form rules for improper integrals; adaptive Gauss-Kronrod quadrature
 * with error estimates and divergence checks; limits (substitution and
 * L'Hopital); Taylor series; polynomial and numeric equation solving.
 * No dynamic code, no allocation outside a fixed 2 MB arena, no network.
 * Entry point: const char *psc_cas(const char *command) returns JSON text. */
#include <complex.h>
#include <ctype.h>
#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

enum { K_NUM, K_FLT, K_I, K_PI, K_E, K_INF, K_UND, K_SYM, K_POW, K_MUL, K_ADD, K_FN };
enum { F_SIN, F_COS, F_TAN, F_ASIN, F_ACOS, F_ATAN, F_SINH, F_COSH, F_TANH, F_LN, F_ABS };
static const char *FNN[] = { "sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "ln", "abs" };
static const char *FNT[] = { "\\sin", "\\cos", "\\tan", "\\arcsin", "\\arccos", "\\arctan", "\\sinh", "\\cosh", "\\tanh", "\\ln", "" };

typedef struct N N;
struct N { unsigned char k, fn; int n; int64_t p, q; double f; N **a; };

#define ARENA_BYTES (2u << 20)
static unsigned char arena[ARENA_BYTES];
static size_t ap, apeak;
static jmp_buf jb;
static int errkind;
static char errmsg[300];
static void fail(int kind, const char *msg) { errkind = kind; snprintf(errmsg, sizeof errmsg, "%s", msg); longjmp(jb, 1); }
static void *al(size_t n) {
  n = (n + 7) & ~(size_t)7;
  if (ap + n > ARENA_BYTES) fail(1, "The expression grew too large for the algebra engine's memory limit");
  void *r = arena + ap; ap += n; if (ap > apeak) apeak = ap; return r;
}
static char syms[32][24];
static int nsyms;
static int symid(const char *s, int len) {
  if (len > 23) len = 23;
  for (int i = 0; i < nsyms; i++) if ((int)strlen(syms[i]) == len && !strncmp(syms[i], s, (size_t)len)) return i;
  if (nsyms >= 32) fail(1, "Too many variables");
  memcpy(syms[nsyms], s, (size_t)len); syms[nsyms][len] = 0; return nsyms++;
}
static N *mk(int k) { N *x = al(sizeof(N)); memset(x, 0, sizeof *x); x->k = (unsigned char)k; return x; }
static N *flt(double f) { N *x = mk(K_FLT); x->f = f; return x; }
static N *mkinf(int s) { N *x = mk(K_INF); x->p = s; return x; }
static N *und(void) { return mk(K_UND); }
static int64_t gcd64(int64_t a, int64_t b) { if (a < 0) a = -a; if (b < 0) b = -b; while (b) { int64_t t = a % b; a = b; b = t; } return a; }
static N *num(int64_t p, int64_t q) {
  if (q == 0) return p ? mkinf(0) : und();
  if (q < 0) { if (p == INT64_MIN || q == INT64_MIN) return flt((double)p / (double)q); p = -p; q = -q; }
  int64_t g = gcd64(p, q); if (g > 1) { p /= g; q /= g; }
  N *x = mk(K_NUM); x->p = p; x->q = q; return x;
}
static N *sym(int id) { N *x = mk(K_SYM); x->p = id; return x; }
#define ONE num(1, 1)
#define ZERO num(0, 1)
static int isnum(const N *x) { return x->k == K_NUM || x->k == K_FLT; }
static double nv(const N *x) { return x->k == K_NUM ? (double)x->p / (double)x->q : x->f; }
static int iszero(const N *x) { return (x->k == K_NUM && x->p == 0) || (x->k == K_FLT && x->f == 0); }
static int isone(const N *x) { return (x->k == K_NUM && x->p == 1 && x->q == 1) || (x->k == K_FLT && x->f == 1); }
static int isint(const N *x) { return x->k == K_NUM && x->q == 1; }
static N *nadd(N *a, N *b) {
  if (a->k == K_NUM && b->k == K_NUM) {
    int64_t g = gcd64(a->q, b->q), x, y, z, s;
    if (!__builtin_mul_overflow(a->p, b->q / g, &x) && !__builtin_mul_overflow(b->p, a->q / g, &y) && !__builtin_add_overflow(x, y, &s) && !__builtin_mul_overflow(a->q / g, b->q, &z)) return num(s, z);
  }
  return flt(nv(a) + nv(b));
}
static N *nmul(N *a, N *b) {
  if (a->k == K_NUM && b->k == K_NUM) {
    int64_t g1 = gcd64(a->p, b->q), g2 = gcd64(b->p, a->q), x, y;
    if (!g1) g1 = 1;
    if (!g2) g2 = 1;
    if (!__builtin_mul_overflow(a->p / g1, b->p / g2, &x) && !__builtin_mul_overflow(a->q / g2, b->q / g1, &y)) return num(x, y);
  }
  return flt(nv(a) * nv(b));
}
static N *numipow(N *b, int64_t k) {
  if (k < 0) { if (iszero(b)) return mkinf(0); N *r = numipow(b, -k); return r->k == K_NUM ? num(r->q, r->p) : flt(1.0 / nv(r)); }
  N *r = ONE, *x = b;
  while (k) { if (k & 1) r = nmul(r, x); k >>= 1; if (k) x = nmul(x, x); }
  return r;
}
static int iroot(int64_t n, int64_t q, int64_t *r) {
  if (n < 0 || q > 62) return 0;
  if (n < 2) { *r = n; return 1; }
  int64_t g = llround(pow((double)n, 1.0 / (double)q));
  for (int64_t c = g - 1; c <= g + 1; c++) {
    if (c < 0) continue;
    int64_t v = 1; int ok = 1;
    for (int64_t i = 0; i < q; i++) if (__builtin_mul_overflow(v, c, &v)) { ok = 0; break; }
    if (ok && v == n) { *r = c; return 1; }
  }
  return 0;
}

static N *addn(N **xs, int n);
static N *muln(N **xs, int n, int depth);
static N *pw(N *b, N *e);
static N *fnc(int f, N *x);
static N *add2(N *a, N *b) { N *v[2] = { a, b }; return addn(v, 2); }
static N *mul2(N *a, N *b) { N *v[2] = { a, b }; return muln(v, 2, 0); }
static N *mul3(N *a, N *b, N *c) { N *v[3] = { a, b, c }; return muln(v, 3, 0); }
static N *neg(N *a) { return mul2(num(-1, 1), a); }
static N *inv(N *a) { return pw(a, num(-1, 1)); }
static N *sub(N *a, N *b) { return add2(a, neg(b)); }

static int cmp(N *a, N *b) {
  if (a->k != b->k) return a->k < b->k ? -1 : 1;
  switch (a->k) {
  case K_NUM: if (a->p == b->p && a->q == b->q) return 0; return nv(a) < nv(b) ? -1 : nv(a) > nv(b) ? 1 : (a->p < b->p ? -1 : 1);
  case K_FLT: return a->f < b->f ? -1 : a->f > b->f ? 1 : 0;
  case K_SYM: return strcmp(syms[a->p], syms[b->p]);
  case K_INF: return (a->p > b->p) - (a->p < b->p);
  case K_POW: { int c = cmp(a->a[0], b->a[0]); return c ? c : cmp(a->a[1], b->a[1]); }
  case K_FN: if (a->fn != b->fn) return a->fn < b->fn ? -1 : 1; return cmp(a->a[0], b->a[0]);
  case K_ADD: case K_MUL:
    for (int i = 0; i < a->n && i < b->n; i++) { int c = cmp(a->a[i], b->a[i]); if (c) return c; }
    return (a->n > b->n) - (a->n < b->n);
  default: return 0;
  }
}
static double tdeg(N *t) {
  switch (t->k) {
  case K_SYM: return 1;
  case K_POW: return isnum(t->a[1]) ? nv(t->a[1]) * tdeg(t->a[0]) : 0.5 * tdeg(t->a[0]);
  case K_MUL: { double d = 0; for (int i = 0; i < t->n; i++) d += tdeg(t->a[i]); return d; }
  case K_ADD: { double d = 0; for (int i = 0; i < t->n; i++) { double x = tdeg(t->a[i]); if (x > d) d = x; } return d; }
  case K_FN: return tdeg(t->a[0]) > 0 ? 0.5 : 0;
  default: return 0;
  }
}
static int addord(N *a, N *b) { double x = tdeg(a), y = tdeg(b); if (x != y) return x > y ? -1 : 1; return cmp(a, b); }
static void isort(N **v, int n, int (*f)(N *, N *)) {
  for (int i = 1; i < n; i++) { N *x = v[i]; int j = i - 1; while (j >= 0 && f(v[j], x) > 0) { v[j + 1] = v[j]; j--; } v[j + 1] = x; }
}
static N *coef_of(N *t, N **rest) {
  if (t->k == K_MUL && isnum(t->a[0])) {
    if (t->n == 2) *rest = t->a[1];
    else { N *m = mk(K_MUL); m->n = t->n - 1; m->a = t->a + 1; *rest = m; }
    return t->a[0];
  }
  *rest = t; return ONE;
}
static N *mulcoef(N *c, N *t) {
  int n = t->k == K_MUL ? t->n : 1;
  N *m = mk(K_MUL); m->n = n + 1; m->a = al(sizeof(N *) * (size_t)(n + 1)); m->a[0] = c;
  if (t->k == K_MUL) memcpy(m->a + 1, t->a, sizeof(N *) * (size_t)n); else m->a[1] = t;
  return m;
}
static N *addn(N **xs, int n) {
  int cap = 0;
  for (int i = 0; i < n; i++) cap += xs[i]->k == K_ADD ? xs[i]->n : 1;
  N **t = al(sizeof(N *) * (size_t)(cap + 1)), **c = al(sizeof(N *) * (size_t)(cap + 1));
  int m = 0, undf = 0; N *ns = ZERO, *inf = NULL;
  for (int i = 0; i < n; i++) {
    int cnt = xs[i]->k == K_ADD ? xs[i]->n : 1;
    for (int j = 0; j < cnt; j++) {
      N *x = xs[i]->k == K_ADD ? xs[i]->a[j] : xs[i];
      if (isnum(x)) ns = nadd(ns, x);
      else if (x->k == K_UND) undf = 1;
      else if (x->k == K_INF) { if (!inf) inf = x; else if (inf->p != x->p || x->p == 0) undf = 1; }
      else {
        N *rest, *cf = coef_of(x, &rest); int f = -1;
        for (int k = 0; k < m; k++) if (!cmp(t[k], rest)) { f = k; break; }
        if (f >= 0) c[f] = nadd(c[f], cf); else { t[m] = rest; c[m] = cf; m++; }
      }
    }
  }
  if (undf) return und();
  if (inf) return inf;
  N **o = al(sizeof(N *) * (size_t)(m + 2)); int k = 0;
  for (int j = 0; j < m; j++) if (!iszero(c[j])) o[k++] = isone(c[j]) ? t[j] : mulcoef(c[j], t[j]);
  isort(o, k, addord);
  if (!iszero(ns) || k == 0) o[k++] = ns;
  if (k == 1) return o[0];
  N *r = mk(K_ADD); r->n = k; r->a = o; return r;
}
static N *muln(N **xs, int n, int depth) {
  int cap = 0;
  for (int i = 0; i < n; i++) cap += xs[i]->k == K_MUL ? xs[i]->n : 1;
  N **b = al(sizeof(N *) * (size_t)(cap + 1)), **e = al(sizeof(N *) * (size_t)(cap + 1));
  int m = 0, undf = 0, inf = 0, isg = 1; N *co = ONE;
  for (int i = 0; i < n; i++) {
    int cnt = xs[i]->k == K_MUL ? xs[i]->n : 1;
    for (int j = 0; j < cnt; j++) {
      N *x = xs[i]->k == K_MUL ? xs[i]->a[j] : xs[i];
      if (isnum(x)) co = nmul(co, x);
      else if (x->k == K_UND) undf = 1;
      else if (x->k == K_INF) { inf = 1; isg *= (int)x->p; }
      else {
        N *bs = x->k == K_POW ? x->a[0] : x, *ex = x->k == K_POW ? x->a[1] : ONE; int f = -1;
        for (int k = 0; k < m; k++) if (!cmp(b[k], bs)) { f = k; break; }
        if (f >= 0) e[f] = add2(e[f], ex); else { b[m] = bs; e[m] = ex; m++; }
      }
    }
  }
  if (undf) return und();
  if (iszero(co)) return inf ? und() : ZERO;
  if (inf) return mkinf(nv(co) < 0 ? -isg : isg);
  N **f = al(sizeof(N *) * (size_t)(m + 2)); int k = 0, again = 0;
  for (int j = 0; j < m; j++) {
    N *p = pw(b[j], e[j]);
    if (isnum(p)) { co = nmul(co, p); continue; }
    if (p->k == K_MUL || p->k == K_INF || p->k == K_UND) again = 1;
    f[k++] = p;
  }
  if (again && depth < 4) { f[k++] = co; return muln(f, k, depth + 1); }
  if (iszero(co)) return ZERO;
  isort(f, k, cmp);
  if (k == 0) return co;
  if (k == 1 && isone(co)) return f[0];
  N *r = mk(K_MUL);
  if (isone(co)) { r->n = k; r->a = f; }
  else { r->n = k + 1; r->a = al(sizeof(N *) * (size_t)(k + 1)); r->a[0] = co; memcpy(r->a + 1, f, sizeof(N *) * (size_t)k); }
  return r;
}
static N *mkpow(N *b, N *e) { N *x = mk(K_POW); x->n = 2; x->a = al(sizeof(N *) * 2); x->a[0] = b; x->a[1] = e; return x; }
static N *numpow(N *b, N *e) {
  int64_t p = e->p, q = e->q;
  if (q == 1) return numipow(b, p);
  if (b->p < 0) {
    if (q == 2) return mul2(pw(mk(K_I), num(p, 1)), pw(num(-b->p, b->q), e));
    if (q % 2 == 1) { N *r = numpow(num(-b->p, b->q), e); return (p % 2) ? neg(r) : r; }
    return mkpow(b, e);
  }
  int64_t rn, rd;
  if (iroot(b->p, q, &rn) && iroot(b->q, q, &rd)) return numipow(num(rn, rd), p);
  int64_t ip = p >= 0 ? p / q : -((-p + q - 1) / q), r = p - ip * q;
  if (ip != 0) return mul2(numipow(b, ip), pw(b, num(r, q)));
  if (q == 2 && p == 1) { /* pull square factors out of sqrt(n/d) */
    int64_t a = b->p, d = b->q, oa = 1, od = 1;
    for (int64_t s = 2; s < 4000 && s * s <= a; s++) while (a % (s * s) == 0) { a /= s * s; oa *= s; }
    for (int64_t s = 2; s < 4000 && s * s <= d; s++) while (d % (s * s) == 0) { d /= s * s; od *= s; }
    if (d != 1) { oa *= 1; a *= d; od *= d; d = 1; }
    if (oa != 1 || od != 1) return mul2(num(oa, od), a == 1 ? ONE : mkpow(num(a, 1), e));
  }
  return mkpow(b, e);
}
static N *pw(N *b, N *e) {
  if (b->k == K_UND || e->k == K_UND) return und();
  if (iszero(e)) return ONE;
  if (isone(e)) return b;
  if (isnum(b) && iszero(b)) {
    if (isnum(e)) return nv(e) > 0 ? ZERO : mkinf(0);
    if (e->k == K_INF) return e->p > 0 ? ZERO : mkinf(0);
    return mkpow(b, e);
  }
  if (isone(b)) return ONE;
  if (b->k == K_INF) {
    if (isnum(e)) { if (nv(e) < 0) return ZERO; int s = (int)b->p; if (s < 0 && isint(e) && e->p % 2 == 0) s = 1; return mkinf(s); }
    return und();
  }
  if (e->k == K_INF) {
    double v = isnum(b) ? nv(b) : b->k == K_E ? M_E : NAN;
    if (isnan(v) || v < 0) return und();
    if (e->p > 0) return v > 1 ? mkinf(1) : ZERO;
    if (e->p < 0) return v > 1 ? ZERO : mkinf(1);
    return und();
  }
  if (b->k == K_NUM && e->k == K_NUM) return numpow(b, e);
  if (isnum(b) && isnum(e)) return flt(pow(nv(b), nv(e)));
  if (b->k == K_E && e->k == K_FLT) return flt(exp(e->f));
  if (b->k == K_I && isint(e)) { int r = (int)(((e->p % 4) + 4) % 4); return r == 0 ? ONE : r == 1 ? mk(K_I) : r == 2 ? num(-1, 1) : neg(mk(K_I)); }
  if (b->k == K_POW && isint(e)) return pw(b->a[0], mul2(b->a[1], e));
  if (b->k == K_MUL && isint(e)) { N **v = al(sizeof(N *) * (size_t)b->n); for (int i = 0; i < b->n; i++) v[i] = pw(b->a[i], e); return muln(v, b->n, 0); }
  if (b->k == K_E && e->k == K_FN && e->fn == F_LN) return e->a[0];
  return mkpow(b, e);
}
static N *sinpi(int t) {
  t = ((t % 24) + 24) % 24;
  int s = t < 12 ? 1 : -1, u = t % 12; if (u > 6) u = 12 - u;
  N *v;
  switch (u) {
  case 0: v = ZERO; break;
  case 2: v = num(1, 2); break;
  case 3: v = mul2(num(1, 2), pw(num(2, 1), num(1, 2))); break;
  case 4: v = mul2(num(1, 2), pw(num(3, 1), num(1, 2))); break;
  case 6: v = ONE; break;
  default: return NULL;
  }
  return s < 0 ? neg(v) : v;
}
static int neglead(N *x) { return (isnum(x) && nv(x) < 0) || (x->k == K_MUL && isnum(x->a[0]) && nv(x->a[0]) < 0); }
static double fnum(int f, double x) {
  switch (f) {
  case F_SIN: return sin(x); case F_COS: return cos(x); case F_TAN: return tan(x);
  case F_ASIN: return asin(x); case F_ACOS: return acos(x); case F_ATAN: return atan(x);
  case F_SINH: return sinh(x); case F_COSH: return cosh(x); case F_TANH: return tanh(x);
  case F_LN: return x > 0 ? log(x) : x == 0 ? -INFINITY : NAN; default: return fabs(x);
  }
}
static N *fnc(int f, N *x) {
  if (x->k == K_UND) return und();
  if (x->k == K_FLT) return flt(fnum(f, x->f));
  if (x->k == K_INF) {
    switch (f) {
    case F_ATAN: return x->p ? mul2(num(x->p, 2), mk(K_PI)) : und();
    case F_LN: return x->p > 0 ? x : und();
    case F_TANH: return x->p ? num(x->p, 1) : und();
    case F_SINH: return x;
    case F_COSH: case F_ABS: return mkinf(1);
    default: return und();
    }
  }
  if (f == F_ABS && isnum(x)) return nv(x) < 0 ? neg(x) : x;
  if (neglead(x)) {
    N *m = neg(x);
    if (f == F_COS || f == F_COSH || f == F_ABS) return fnc(f, m);
    if (f != F_LN && f != F_ACOS) return neg(fnc(f, m));
  }
  if (iszero(x)) {
    if (f == F_COS || f == F_COSH) return ONE;
    if (f == F_ACOS) return mul2(num(1, 2), mk(K_PI));
    if (f == F_LN) return mkinf(-1);
    return ZERO;
  }
  if (isone(x)) {
    if (f == F_LN || f == F_ACOS) return ZERO;
    if (f == F_ASIN) return mul2(num(1, 2), mk(K_PI));
    if (f == F_ATAN) return mul2(num(1, 4), mk(K_PI));
  }
  if (f == F_LN) {
    if (x->k == K_E) return ONE;
    if (x->k == K_POW && x->a[0]->k == K_E) return x->a[1];
  }
  if (f == F_SIN || f == F_COS || f == F_TAN) {
    N *r = x->k == K_PI ? ONE : (x->k == K_MUL && x->n == 2 && x->a[0]->k == K_NUM && x->a[1]->k == K_PI) ? x->a[0] : NULL;
    if (r && 12 % r->q == 0) {
      int t = (int)((r->p % (2 * r->q)) * (12 / r->q));
      N *s = sinpi(t), *c = sinpi(t + 6);
      if (s && c) { if (f == F_SIN) return s; if (f == F_COS) return c; if (iszero(c)) return und(); return mul2(s, inv(c)); }
    }
  }
  N *n = mk(K_FN); n->fn = (unsigned char)f; n->n = 1; n->a = al(sizeof(N *)); n->a[0] = x; return n;
}

/* ---------- structure helpers ---------- */
static int has(N *e, int v) {
  if (e->k == K_SYM) return e->p == v;
  if (e->k >= K_POW) for (int i = 0; i < e->n; i++) if (has(e->a[i], v)) return 1;
  return 0;
}
static int bad(N *e) { /* contains infinity or undefined */
  if (e->k == K_INF || e->k == K_UND) return 1;
  if (e->k >= K_POW) for (int i = 0; i < e->n; i++) if (bad(e->a[i])) return 1;
  return 0;
}
static int hasany(N *e) { if (e->k == K_SYM) return 1; if (e->k >= K_POW) for (int i = 0; i < e->n; i++) if (hasany(e->a[i])) return 1; return 0; }
static double evald(N *e, int v, double x) {
  switch (e->k) {
  case K_NUM: case K_FLT: return nv(e);
  case K_PI: return M_PI;
  case K_E: return M_E;
  case K_INF: return e->p < 0 ? -INFINITY : INFINITY;
  case K_SYM: return e->p == v ? x : NAN;
  case K_ADD: { double s = 0; for (int i = 0; i < e->n; i++) s += evald(e->a[i], v, x); return s; }
  case K_MUL: { double s = 1; for (int i = 0; i < e->n; i++) s *= evald(e->a[i], v, x); return s; }
  case K_POW: {
    double b = evald(e->a[0], v, x), p = evald(e->a[1], v, x);
    if (b < 0 && e->a[1]->k == K_NUM && e->a[1]->q % 2 == 1) { double r = pow(-b, p); return (e->a[1]->p % 2) ? -r : r; }
    return pow(b, p);
  }
  case K_FN: return fnum(e->fn, evald(e->a[0], v, x));
  default: return NAN;
  }
}
static N *subst(N *e, int v, N *val) {
  if (!has(e, v)) return e;
  switch (e->k) {
  case K_SYM: return val;
  case K_ADD: case K_MUL: { N **t = al(sizeof(N *) * (size_t)e->n); for (int i = 0; i < e->n; i++) t[i] = subst(e->a[i], v, val); return e->k == K_ADD ? addn(t, e->n) : muln(t, e->n, 0); }
  case K_POW: return pw(subst(e->a[0], v, val), subst(e->a[1], v, val));
  case K_FN: return fnc(e->fn, subst(e->a[0], v, val));
  default: return e;
  }
}
static N *D(N *e, int v) {
  if (!has(e, v)) return ZERO;
  switch (e->k) {
  case K_SYM: return ONE;
  case K_ADD: { N **t = al(sizeof(N *) * (size_t)e->n); for (int i = 0; i < e->n; i++) t[i] = D(e->a[i], v); return addn(t, e->n); }
  case K_MUL: {
    N **t = al(sizeof(N *) * (size_t)e->n);
    for (int i = 0; i < e->n; i++) {
      N **f = al(sizeof(N *) * (size_t)e->n);
      for (int j = 0; j < e->n; j++) f[j] = j == i ? D(e->a[j], v) : e->a[j];
      t[i] = muln(f, e->n, 0);
    }
    return addn(t, e->n);
  }
  case K_POW: {
    N *b = e->a[0], *x = e->a[1];
    if (!has(x, v)) return mul3(x, pw(b, add2(x, num(-1, 1))), D(b, v));
    if (!has(b, v)) return mul3(e, fnc(F_LN, b), D(x, v));
    return mul2(e, add2(mul2(D(x, v), fnc(F_LN, b)), mul3(x, D(b, v), inv(b))));
  }
  case K_FN: {
    N *u = e->a[0], *g;
    switch (e->fn) {
    case F_SIN: g = fnc(F_COS, u); break;
    case F_COS: g = neg(fnc(F_SIN, u)); break;
    case F_TAN: g = pw(fnc(F_COS, u), num(-2, 1)); break;
    case F_ASIN: g = pw(sub(ONE, pw(u, num(2, 1))), num(-1, 2)); break;
    case F_ACOS: g = neg(pw(sub(ONE, pw(u, num(2, 1))), num(-1, 2))); break;
    case F_ATAN: g = inv(add2(ONE, pw(u, num(2, 1)))); break;
    case F_SINH: g = fnc(F_COSH, u); break;
    case F_COSH: g = fnc(F_SINH, u); break;
    case F_TANH: g = pw(fnc(F_COSH, u), num(-2, 1)); break;
    case F_LN: g = inv(u); break;
    default: g = mul2(u, inv(e)); break;
    }
    return mul2(g, D(u, v));
  }
  default: fail(2, "This expression cannot be differentiated"); return NULL;
  }
}
static N *expmul(N *a, N *b) {
  if (a->k == K_ADD) { N **t = al(sizeof(N *) * (size_t)a->n); for (int i = 0; i < a->n; i++) t[i] = expmul(a->a[i], b); return addn(t, a->n); }
  if (b->k == K_ADD) { N **t = al(sizeof(N *) * (size_t)b->n); for (int i = 0; i < b->n; i++) t[i] = expmul(a, b->a[i]); return addn(t, b->n); }
  return mul2(a, b);
}
static N *expand(N *e) {
  switch (e->k) {
  case K_ADD: { N **t = al(sizeof(N *) * (size_t)e->n); for (int i = 0; i < e->n; i++) t[i] = expand(e->a[i]); return addn(t, e->n); }
  case K_MUL: { N *acc = expand(e->a[0]); for (int i = 1; i < e->n; i++) acc = expmul(acc, expand(e->a[i])); return acc; }
  case K_POW: {
    N *b = expand(e->a[0]), *x = e->a[1];
    if (b->k == K_ADD && isint(x) && x->p > 1 && x->p <= 24) { N *acc = b; for (int64_t k = 1; k < x->p; k++) acc = expmul(acc, b); return acc; }
    return pw(b, x);
  }
  case K_FN: return fnc(e->fn, expand(e->a[0]));
  default: return e;
  }
}
static int polyco(N *e, int v, N **c, int maxd) {
  e = expand(e);
  for (int i = 0; i <= maxd; i++) c[i] = ZERO;
  int n = e->k == K_ADD ? e->n : 1, deg = 0;
  for (int i = 0; i < n; i++) {
    N *t = e->k == K_ADD ? e->a[i] : e, *cf = ONE; int k = 0;
    int nf = t->k == K_MUL ? t->n : 1;
    for (int j = 0; j < nf; j++) {
      N *g = t->k == K_MUL ? t->a[j] : t;
      if (!has(g, v)) cf = mul2(cf, g);
      else if (g->k == K_SYM) k += 1;
      else if (g->k == K_POW && g->a[0]->k == K_SYM && g->a[0]->p == v && isint(g->a[1]) && g->a[1]->p > 0) k += (int)g->a[1]->p;
      else return -1;
    }
    if (k > maxd) return -1;
    c[k] = add2(c[k], cf);
  }
  for (int i = maxd; i >= 0; i--) if (!iszero(c[i])) { deg = i; break; }
  return deg;
}
static int lin(N *e, int v, N **a, N **b) {
  N *c[3]; if (polyco(e, v, c, 1) != 1) return 0;
  *a = c[1]; *b = c[0]; return 1;
}

/* ---------- results ---------- */
static const char *g_method;
static char g_note[400];
static double g_err;
static int g_indef, g_numeric;
static N *g_series; static int g_svar; static N *g_sat;
static N *g_roots[48]; static int g_nroots, g_isroots, g_rootvar;
static void note(const char *s) { size_t l = strlen(g_note); if (l) { snprintf(g_note + l, sizeof g_note - l, " %s", s); } else snprintf(g_note, sizeof g_note, "%s", s); }

/* ---------- integration ---------- */
static int ispolyf(N *g, int v) { N *c[31]; return polyco(g, v, c, 30) >= 0; }
static int tabular_ok(N *g, int v) {
  N *A, *B;
  if (g->k == K_POW && (g->a[0]->k == K_E || (isnum(g->a[0]) && nv(g->a[0]) > 0)) && lin(g->a[1], v, &A, &B)) return 1;
  if (g->k == K_FN && (g->fn == F_SIN || g->fn == F_COS || g->fn == F_SINH || g->fn == F_COSH) && lin(g->a[0], v, &A, &B)) return 1;
  return 0;
}
static N *I_(N *f, int v, int dp);
static N *I_mul(N *f, int v, int dp) {
  N **cf = al(sizeof(N *) * (size_t)f->n), **dep = al(sizeof(N *) * (size_t)f->n); int nc = 0, nd = 0;
  for (int i = 0; i < f->n; i++) { if (has(f->a[i], v)) dep[nd++] = f->a[i]; else cf[nc++] = f->a[i]; }
  if (nc) { N *r = I_(muln(dep, nd, 0), v, dp + 1); return r ? mul2(muln(cf, nc, 0), r) : NULL; }
  N **pf = al(sizeof(N *) * (size_t)f->n); int np = 0; N *G = NULL; int ok = 1;
  for (int i = 0; i < f->n; i++) { if (ispolyf(f->a[i], v)) pf[np++] = f->a[i]; else if (!G) G = f->a[i]; else ok = 0; }
  if (ok && G && np) {
    N *P = muln(pf, np, 0);
    if (G->k == K_FN && G->fn == F_LN) {
      N *Pi = I_(P, v, dp + 1); if (!Pi) return NULL;
      N *rest = I_(expand(mul3(Pi, D(G->a[0], v), inv(G->a[0]))), v, dp + 1); if (!rest) return NULL;
      return sub(mul2(Pi, G), rest);
    }
    if (tabular_ok(G, v)) {
      N *Gk = G, *Pd = P, *acc = ZERO; int s = 1;
      for (int k = 0; k < 40; k++) {
        Gk = I_(Gk, v, dp + 1); if (!Gk) return NULL;
        N *term = mul2(Pd, Gk); acc = add2(acc, s > 0 ? term : neg(term));
        Pd = D(Pd, v); if (iszero(Pd)) return acc;
        s = -s;
      }
      return NULL;
    }
  }
  N *ex = expand(f);
  if (cmp(ex, f)) return I_(ex, v, dp + 1);
  return NULL;
}
static N *I_(N *f, int v, int dp) {
  if (dp > 12) return NULL;
  if (!has(f, v)) return mul2(f, sym(v));
  N *A, *B;
  switch (f->k) {
  case K_SYM: return mul2(num(1, 2), pw(f, num(2, 1)));
  case K_ADD: { N **t = al(sizeof(N *) * (size_t)f->n); for (int i = 0; i < f->n; i++) { t[i] = I_(f->a[i], v, dp + 1); if (!t[i]) return NULL; } return addn(t, f->n); }
  case K_MUL: return I_mul(f, v, dp);
  case K_POW: {
    N *b = f->a[0], *e = f->a[1];
    if (!has(e, v) && lin(b, v, &A, &B)) {
      if (isnum(e) && nv(e) == -1) return mul2(fnc(F_LN, fnc(F_ABS, b)), inv(A));
      N *e1 = add2(e, ONE); return mul3(pw(b, e1), inv(e1), inv(A));
    }
    if (!has(b, v) && lin(e, v, &A, &B)) return mul3(f, inv(fnc(F_LN, b)), inv(A));
    if (isnum(e) && (nv(e) == -1 || nv(e) == -0.5)) {
      N *c[3];
      if (polyco(b, v, c, 2) == 2 && iszero(c[1]) && isnum(c[0]) && isnum(c[2])) {
        double a2 = nv(c[2]), c0 = nv(c[0]);
        if (nv(e) == -1 && a2 > 0 && c0 > 0) return mul2(pw(mul2(c[2], c[0]), num(-1, 2)), fnc(F_ATAN, mul2(sym(v), pw(mul2(c[2], inv(c[0])), num(1, 2)))));
        if (nv(e) == -0.5 && a2 < 0 && c0 > 0) return mul2(pw(neg(c[2]), num(-1, 2)), fnc(F_ASIN, mul2(sym(v), pw(mul2(neg(c[2]), inv(c[0])), num(1, 2)))));
      }
    }
    if (isint(e) && e->p > 1) { N *ex = expand(f); if (cmp(ex, f)) return I_(ex, v, dp + 1); }
    return NULL;
  }
  case K_FN: {
    N *u = f->a[0], *r;
    if (!lin(u, v, &A, &B)) return NULL;
    switch (f->fn) {
    case F_SIN: r = neg(fnc(F_COS, u)); break;
    case F_COS: r = fnc(F_SIN, u); break;
    case F_TAN: r = neg(fnc(F_LN, fnc(F_ABS, fnc(F_COS, u)))); break;
    case F_SINH: r = fnc(F_COSH, u); break;
    case F_COSH: r = fnc(F_SINH, u); break;
    case F_TANH: r = fnc(F_LN, fnc(F_COSH, u)); break;
    case F_LN: r = sub(mul2(u, fnc(F_LN, u)), u); break;
    case F_ATAN: r = sub(mul2(u, fnc(F_ATAN, u)), mul2(num(1, 2), fnc(F_LN, add2(ONE, pw(u, num(2, 1)))))); break;
    case F_ASIN: r = add2(mul2(u, fnc(F_ASIN, u)), pw(sub(ONE, pw(u, num(2, 1))), num(1, 2))); break;
    case F_ACOS: r = sub(mul2(u, fnc(F_ACOS, u)), pw(sub(ONE, pw(u, num(2, 1))), num(1, 2))); break;
    default: return NULL;
    }
    return mul2(r, inv(A));
  }
  default: return NULL;
  }
}
static N *integ(N *f, int v) {
  N *F = I_(f, v, 0);
  if (!F) return NULL;
  if (hasany(subst(subst(F, v, ZERO), v, ZERO)) && 0) return NULL;
  N *dF = D(F, v); static const double xs[] = { 0.37, 1.13, 2.71, -0.83, 0.61, -1.9 }; int good = 0;
  for (int i = 0; i < 6; i++) {
    double a = evald(dF, v, xs[i]), b = evald(f, v, xs[i]);
    if (!isfinite(a) || !isfinite(b)) continue;
    if (fabs(a - b) > 1e-7 * (1 + fabs(b))) return NULL;
    good++;
  }
  return good >= 2 ? F : NULL;
}

/* ---------- numerical quadrature: adaptive Gauss-Kronrod 7/15 ---------- */
static N *qF; static int qV, qmode, qbad; static double qa, qb;
static double fx(double x) { double y = evald(qF, qV, x); if (!isfinite(y)) qbad = 1; return y; }
static double gq(double t) {
  double x, w;
  switch (qmode) {
  case 0: return fx(t);
  case 1: x = qa + t / (1 - t); w = 1 / ((1 - t) * (1 - t)); break;
  case 2: x = qb - (1 - t) / t; w = 1 / (t * t); break;
  default: x = t / (1 - t * t); w = (1 + t * t) / ((1 - t * t) * (1 - t * t)); break;
  }
  double y = fx(x); return y == 0 ? 0 : y * w;
}
static const double XGK[8] = { 0.991455371120812639206854697526329, 0.949107912342758524526189684047851, 0.864864423359769072789712788640926, 0.741531185599394439863864773280788, 0.586087235467691130294144845693013, 0.405845151377397166906606412076961, 0.207784955007898467600689403773245, 0.0 };
static const double WGK[8] = { 0.022935322010529224963732008058970, 0.063092092629978553290700663189204, 0.104790010322250183839876322541518, 0.140653259715525918745189590510238, 0.169004726639267902826583426598550, 0.190350578064785409913256402421014, 0.204432940075298892414161999234649, 0.209482141084727828012999174891714 };
static const double WG[4] = { 0.129484966168869693270611432679082, 0.279705391489276667901467771423780, 0.381830050505118944950369775488975, 0.417959183673469387755102040816327 };
static double gk15(double a, double b, double *err) {
  double c = (a + b) / 2, h = (b - a) / 2, fc = gq(c), rk = fc * WGK[7], rg = fc * WG[3];
  for (int j = 0; j < 7; j++) { double dx = h * XGK[j], f1 = gq(c - dx), f2 = gq(c + dx); rk += WGK[j] * (f1 + f2); if (j % 2 == 1) rg += WG[j / 2] * (f1 + f2); }
  *err = fabs((rk - rg) * h); return rk * h;
}
#define QMAX 3000
static double qlo[QMAX], qhi[QMAX], qval[QMAX], qerr[QMAX];
static int quad(double a, double b, double *res, double *err) { /* 0 ok, 1 not converged, 2 non-finite */
  int n = 1; qbad = 0;
  qlo[0] = a; qhi[0] = b; qval[0] = gk15(a, b, &qerr[0]);
  for (;;) {
    double S = 0, E = 0; int w = 0;
    for (int i = 0; i < n; i++) { S += qval[i]; E += qerr[i]; if (qerr[i] > qerr[w]) w = i; }
    *res = S; *err = E;
    if (qbad || !isfinite(S)) return 2;
    if (E <= fmax(1e-13, 1e-11 * fabs(S))) return 0;
    if (n >= QMAX - 1) return E <= fmax(1e-8, 1e-7 * fabs(S)) ? 0 : 1;
    double m = (qlo[w] + qhi[w]) / 2;
    if (!(m > qlo[w] && m < qhi[w])) return E <= fmax(1e-8, 1e-7 * fabs(S)) ? 0 : 1;
    qlo[n] = m; qhi[n] = qhi[w]; qhi[w] = m;
    qval[w] = gk15(qlo[w], qhi[w], &qerr[w]); qval[n] = gk15(qlo[n], qhi[n], &qerr[n]); n++;
  }
}
static int tail_diverges(N *f, int v, double s) { /* s = +1 for +inf, -1 for -inf */
  double m3 = 0, m6 = 0;
  for (int k = 3; k <= 6; k += 3) {
    double X = pow(10, k), m = 0, fs[3] = { 1, 1.37, 1.71 };
    for (int i = 0; i < 3; i++) { double y = fabs(evald(f, v, s * X * fs[i])) * X * fs[i]; if (!isfinite(y)) y = 1e300; if (y > m) m = y; }
    if (k == 3) m3 = m; else m6 = m;
  }
  return m6 > 1e-6 && m6 > 0.3 * m3;
}
static int end_diverges(N *f, int v, double a, double dir) {
  double y0 = evald(f, v, a);
  if (isfinite(y0)) return 0;
  double m4 = fabs(evald(f, v, a + dir * 1e-4)) * 1e-4, m8 = fabs(evald(f, v, a + dir * 1e-8)) * 1e-8;
  return !isfinite(m8) || (m8 > 1e-6 && m8 > 0.3 * m4);
}
static int numint(N *f, int v, double a, int ainf, double b, int binf, double *res, double *err) {
  qF = f; qV = v; qa = a; qb = b;
  if (!ainf && !binf) { qmode = 0; return quad(a, b, res, err); }
  if (!ainf) { qmode = 1; return quad(0, 1, res, err); }
  if (!binf) { qmode = 2; return quad(0, 1, res, err); }
  qmode = 3; return quad(-1, 1, res, err);
}

/* ---------- closed-form rules for improper integrals on [0, inf) ---------- */
static N *factn(int n) { N *r = ONE; for (int i = 2; i <= n; i++) r = nmul(r, num(i, 1)); return r; }
static N *laplace_rule(N *f, int v) {
  int n = f->k == K_MUL ? f->n : 1; N *alpha = NULL, *beta = NULL, *expc = ONE; int trig = 0;
  N **pf = al(sizeof(N *) * (size_t)(n + 1)); int np = 0; N *A, *B;
  for (int i = 0; i < n; i++) {
    N *g = f->k == K_MUL ? f->a[i] : f;
    if (!has(g, v)) pf[np++] = g;
    else if (g->k == K_POW && g->a[0]->k == K_E) {
      if (alpha || !lin(g->a[1], v, &A, &B) || A->k != K_NUM || nv(A) >= 0) return NULL;
      alpha = neg(A); expc = pw(mk(K_E), B);
    } else if (g->k == K_FN && (g->fn == F_COS || g->fn == F_SIN)) {
      if (trig || !lin(g->a[0], v, &A, &B) || A->k != K_NUM || !iszero(B)) return NULL;
      beta = A; trig = g->fn == F_COS ? 1 : 2;
    } else pf[np++] = g;
  }
  if (!alpha) return NULL;
  N *c[31]; int d = polyco(muln(pf, np, 0), v, c, 30); if (d < 0) return NULL;
  N *sre = alpha, *sim = beta ? neg(beta) : ZERO;
  N *den = add2(mul2(sre, sre), mul2(sim, sim));
  N *ire = mul2(sre, inv(den)), *iim = mul2(neg(sim), inv(den));
  N *cre = ire, *cim = iim, *rs = ZERO, *is = ZERO;
  for (int k = 0; k <= d; k++) {
    if (!iszero(c[k])) { N *w = mul2(c[k], factn(k)); rs = add2(rs, mul2(w, cre)); is = add2(is, mul2(w, cim)); }
    N *nr = sub(mul2(cre, ire), mul2(cim, iim)), *ni = add2(mul2(cre, iim), mul2(cim, ire)); cre = nr; cim = ni;
  }
  g_method = "symbolic: Laplace-transform rule";
  return mul2(expc, trig == 2 ? is : rs);
}
static N *evenrat_rule(N *f, int v) {
  int n = f->k == K_MUL ? f->n : 1; N *Q = NULL; int64_t k = 0;
  N **pf = al(sizeof(N *) * (size_t)(n + 1)); int np = 0;
  for (int i = 0; i < n; i++) {
    N *g = f->k == K_MUL ? f->a[i] : f;
    if (g->k == K_POW && has(g->a[0], v) && isint(g->a[1]) && g->a[1]->p < 0 && g->a[0]->k == K_ADD) { if (Q) return NULL; Q = g->a[0]; k = -g->a[1]->p; }
    else pf[np++] = g;
  }
  if (!Q || k > 10) return NULL;
  N *qc[3]; if (polyco(Q, v, qc, 2) != 2 || !iszero(qc[1]) || qc[0]->k != K_NUM || qc[2]->k != K_NUM || nv(qc[0]) <= 0 || nv(qc[2]) <= 0) return NULL;
  N *pc[21]; int d = polyco(muln(pf, np, 0), v, pc, 20); if (d < 0) return NULL;
  for (int i = 1; i <= d; i += 2) if (!iszero(pc[i])) return NULL;
  N *cc = mul2(qc[0], inv(qc[2])), *sum = ZERO;
  for (int m = 0; 2 * m <= d; m++) {
    if (iszero(pc[2 * m])) continue;
    if (2 * m + 1 >= 2 * k) fail(3, "The integral diverges: the integrand does not decay fast enough at infinity");
    int j = (int)k - m - 1;
    N *R = nmul(nmul(factn(2 * m), factn(2 * j)), inv(nmul(nmul(numipow(num(4, 1), m + j), nmul(factn(m), factn(j))), nmul(num(2, 1), factn((int)k - 1)))));
    sum = add2(sum, mul3(pc[2 * m], R, mul2(mk(K_PI), pw(cc, num(2 * (m - k) + 1, 2)))));
  }
  g_method = "symbolic: Beta-function rule for even rational functions";
  return mul2(pw(qc[2], num(-k, 1)), sum);
}

/* ---------- limits ---------- */
static void split_frac(N *f, N **nu, N **de) {
  int n = f->k == K_MUL ? f->n : 1; N *a = ONE, *b = ONE;
  for (int i = 0; i < n; i++) {
    N *g = f->k == K_MUL ? f->a[i] : f;
    if (g->k == K_POW && isnum(g->a[1]) && nv(g->a[1]) < 0) b = mul2(b, pw(g->a[0], neg(g->a[1])));
    else if (g->k == K_POW && neglead(g->a[1])) b = mul2(b, pw(g->a[0], neg(g->a[1])));
    else a = mul2(a, g);
  }
  *nu = a; *de = b;
}
static N *lim_(N *f, int v, N *a, int depth) {
  N *s = subst(f, v, a);
  if (!bad(s)) { if (hasany(s) || isfinite(evald(s, -1, 0))) return s; }
  if (s->k == K_INF && s->p != 0 && a->k == K_INF) return s;
  N *nu, *de; split_frac(f, &nu, &de);
  if (isone(de) || depth > 8) return NULL;
  N *ns = subst(nu, v, a), *ds = subst(de, v, a);
  int nz = iszero(ns), dz = iszero(ds), ni = ns->k == K_INF, di = ds->k == K_INF;
  if ((nz && dz) || (ni && di)) return lim_(mul2(D(nu, v), inv(D(de, v))), v, a, depth + 1);
  if (!bad(ns) && di) return ZERO;
  if (!bad(ns) && !iszero(ns) && dz) return mkinf(0);
  if (ni && !bad(ds)) return mkinf(0);
  return NULL;
}
static int g_soft;
static N *limit_at(N *f, int v, N *a) {
  N *L = lim_(f, v, a, 0);
  double av = a->k == K_INF ? 0 : evald(a, -1, 0);
  if (L && L->k == K_INF) { /* sign from both sides */
    double y1, y2;
    if (a->k == K_INF) { y1 = y2 = evald(f, v, a->p * 1e8); }
    else { y1 = evald(f, v, av + 1e-7); y2 = evald(f, v, av - 1e-7); }
    if (y1 > 0 && y2 > 0) return mkinf(1);
    if (y1 < 0 && y2 < 0) return mkinf(-1);
    return und();
  }
  if (L && !bad(L) && !hasany(L)) {
    double l = evald(L, -1, 0), y1, y2;
    if (a->k == K_INF) { y1 = evald(f, v, a->p * 1e7); y2 = evald(f, v, a->p * 1e9); if ((isfinite(y1) && fabs(y1 - l) > 1e-3 * (1 + fabs(l))) && (isfinite(y2) && fabs(y2 - l) > 1e-4 * (1 + fabs(l)))) L = NULL; }
    else { y1 = evald(f, v, av + 1e-6); y2 = evald(f, v, av - 1e-6); if ((isfinite(y1) && fabs(y1 - l) > 1e-3 * (1 + fabs(l))) || (isfinite(y2) && fabs(y2 - l) > 1e-3 * (1 + fabs(l)))) L = NULL; }
  }
  if (L) return L;
  /* numerical fallback */
  double prev = NAN, cur = NAN; int okc = 0;
  for (int k = 3; k <= 8; k++) {
    double y;
    if (a->k == K_INF) y = evald(f, v, a->p * pow(10, k));
    else { double y1 = evald(f, v, av + pow(10, -k)), y2 = evald(f, v, av - pow(10, -k)); if (fabs(y1 - y2) > 1e-6 * (1 + fabs(y1))) { okc = -1; break; } y = (y1 + y2) / 2; }
    prev = cur; cur = y;
  }
  if (okc == 0 && isfinite(cur) && isfinite(prev) && fabs(cur - prev) < 1e-7 * (1 + fabs(cur))) {
    g_numeric = 1; g_method = "numeric: evaluation approaching the point"; note("No exact form was found; this is a numerical estimate.");
    return flt(cur);
  }
  if (g_soft) return NULL;
  fail(1, "The limit could not be determined (it may not exist, or it differs from the left and the right)");
  return NULL;
}

/* ---------- definite integrals ---------- */
static N *definite(N *f, int v, N *A, N *B, int numeric_only) {
  int ainf = A->k == K_INF ? (int)A->p : 0, binf = B->k == K_INF ? (int)B->p : 0;
  if ((A->k == K_INF && !A->p) || (B->k == K_INF && !B->p) || hasany(A) || hasany(B)) fail(1, "Integration limits must be numbers or +/-infinity");
  double a = ainf ? ainf * INFINITY : evald(A, -1, 0), b = binf ? binf * INFINITY : evald(B, -1, 0);
  if (!isnan(a) && !isnan(b) && a == b) return ZERO;
  if (a > b) { N *r = definite(f, v, B, A, numeric_only); return neg(r); }
  if (ainf > 0 || binf < 0) fail(1, "Invalid integration limits");
  double In = 0, Ie = 0; int st;
  int div = (binf > 0 && tail_diverges(f, v, 1)) || (ainf < 0 && tail_diverges(f, v, -1)) || (!ainf && end_diverges(f, v, a, 1)) || (!binf && end_diverges(f, v, b, -1));
  st = numint(f, v, ainf ? 0 : a, ainf != 0, binf ? 0 : b, binf != 0, &In, &Ie);
  if (!numeric_only) {
    N *S = NULL;
    if (!ainf && iszero(A) && binf > 0) { S = laplace_rule(f, v); if (!S) S = evenrat_rule(f, v); }
    if (!S && ainf < 0 && binf > 0) { N *h = evenrat_rule(f, v); if (h) S = mul2(num(2, 1), h); }
    if (!S) {
      N *F = integ(f, v);
      if (F) {
        g_soft = 1;
        N *Fb = binf ? limit_at(F, v, B) : subst(F, v, B), *Fa = ainf ? limit_at(F, v, A) : subst(F, v, A);
        g_soft = 0;
        if (!Fb || !Fa) Fb = Fa = und();
        if ((Fb->k == K_INF || Fa->k == K_INF) && (div || st != 0)) fail(3, "The integral diverges (the antiderivative is unbounded at a limit of integration)");
        if (!bad(Fb) && !bad(Fa)) { S = sub(Fb, Fa); g_method = "symbolic: antiderivative + fundamental theorem"; }
      }
    }
    if (S && !bad(S) && !hasany(S)) {
      double sv = evald(S, -1, 0);
      if (st == 0 && !div && fabs(sv - In) <= 1e-7 * (1 + fabs(In))) { g_err = Ie; note("Verified by numerical integration."); return S; }
      if ((st != 0 || div) && g_method && strstr(g_method, "rule")) { note("Closed-form rule; the numerical check was inconclusive."); return S; }
      note("A symbolic candidate disagreed with numerical integration and was discarded.");
    }
  }
  if (div) fail(3, "The integral does not converge (the integrand does not decay fast enough at an infinite limit or blows up at an endpoint); no value is reported");
  if (st == 2) fail(3, "The integrand is not finite somewhere on the interval; the integral may diverge, so no value is reported");
  if (st != 0) fail(3, "Numerical integration did not converge (possibly divergent or strongly oscillating); no value is reported");
  g_numeric = 1; g_err = Ie; g_method = "numeric: adaptive Gauss-Kronrod 7/15";
  if (!numeric_only) note("No closed form was found, so the value is numerical.");
  return flt(In);
}

/* ---------- Taylor series ---------- */
static N *taylor(N *f, int v, N *a, int n) {
  if (n < 0 || n > 20) fail(1, "Series order must be between 0 and 20");
  N *acc = ZERO, *d = f, *xa = iszero(a) ? sym(v) : sub(sym(v), a);
  N **terms = al(sizeof(N *) * 22); int nt = 0;
  for (int k = 0; k <= n; k++) {
    N *ck = subst(d, v, a);
    if (bad(ck)) fail(1, "The function is not analytic at the expansion point, so a Taylor series does not exist there");
    ck = mul2(ck, inv(factn(k)));
    if (!iszero(ck)) { N *t = mul2(ck, pw(xa, num(k, 1))); terms[nt++] = t; acc = add2(acc, t); }
    if (k < n) d = D(d, v);
  }
  N *r = mk(K_ADD); r->n = nt; r->a = terms;
  g_series = nt > 1 ? r : NULL; g_svar = v; g_sat = a;
  g_method = "symbolic: Taylor coefficients f^(k)(a)/k!";
  return nt == 0 ? ZERO : nt == 1 ? terms[0] : r;
}

/* ---------- equation solving ---------- */
static void addroot(N *r) { if (g_nroots < 48) g_roots[g_nroots++] = r; }
static N *peval(N **c, int d, N *x) { N *r = c[d]; for (int i = d - 1; i >= 0; i--) r = add2(mul2(r, x), c[i]); return r; }
static void dk_roots(N **c, int d) {
  double complex z[40], cf[41]; double lead = nv(c[d]);
  for (int i = 0; i <= d; i++) cf[i] = nv(c[i]) / lead;
  for (int i = 0; i < d; i++) z[i] = cpow(0.4 + 0.9 * I, i);
  for (int it = 0; it < 800; it++) {
    double mv = 0;
    for (int i = 0; i < d; i++) {
      double complex p = 1, q = 1;
      for (int j = d - 1; j >= 0; j--) p = p * z[i] + cf[j];
      for (int j = 0; j < d; j++) if (j != i) q *= z[i] - z[j];
      double complex dz = p / q; z[i] -= dz; if (cabs(dz) > mv) mv = cabs(dz);
    }
    if (mv < 1e-15) break;
  }
  for (int i = 0; i < d; i++) {
    double re = creal(z[i]), im = cimag(z[i]);
    if (fabs(im) < 1e-10 * (1 + fabs(re))) addroot(flt(re));
    else addroot(add2(flt(re), mul2(flt(im), mk(K_I))));
  }
  g_numeric = 1;
}
static void solve(N *f, int v) {
  N *c[41]; int d = polyco(f, v, c, 40);
  g_isroots = 1; g_rootvar = v; g_nroots = 0;
  if (d < 0) {
    double lo = -100, step = 0.01, x0 = lo, y0 = evald(f, v, lo);
    for (int i = 1; i <= 20000; i++) {
      double x1 = lo + i * step, y1 = evald(f, v, x1);
      if (isfinite(y0) && isfinite(y1) && (y0 == 0 || y0 * y1 < 0)) {
        double l = x0, h = x1, yl = y0;
        if (y0 != 0) for (int k = 0; k < 200; k++) { double m = (l + h) / 2, ym = evald(f, v, m); if (yl * ym <= 0) h = m; else { l = m; yl = ym; } }
        double r = y0 == 0 ? x0 : (l + h) / 2;
        if (fabs(evald(f, v, r)) < 1e-6 * (1 + fabs(evald(f, v, r + 1e-3)))) addroot(flt(r));
      }
      x0 = x1; y0 = y1;
    }
    if (!g_nroots) fail(1, "No real solutions were found in [-100, 100]");
    g_numeric = 1; g_method = "numeric: sign-change scan on [-100, 100] + bisection";
    note("Other solutions may exist outside [-100, 100].");
    return;
  }
  if (d == 0) fail(1, iszero(c[0]) ? "Every value is a solution" : "The equation has no solution");
  int allq = 1; for (int i = 0; i <= d; i++) if (c[i]->k != K_NUM) allq = 0;
  g_method = "symbolic: polynomial (rational roots, quadratic formula)";
  if (allq) {
    while (d > 0 && iszero(c[0])) { addroot(ZERO); for (int i = 0; i < d; i++) c[i] = c[i + 1]; d--; }
    int64_t L = 1; for (int i = 0; i <= d; i++) { int64_t g = gcd64(L, c[i]->q); if (__builtin_mul_overflow(L / g, c[i]->q, &L)) { L = 0; break; } }
    if (L && d > 2) {
      int64_t a0 = c[0]->p * (L / c[0]->q), ad = c[d]->p * (L / c[d]->q); if (a0 < 0) a0 = -a0; if (ad < 0) ad = -ad;
      if (a0 <= 1000000000000LL && ad <= 1000000000000LL) {
        int64_t dp[600], dq[600]; int np = 0, nq = 0;
        for (int64_t i = 1; i * i <= a0 && np < 590; i++) if (a0 % i == 0) { dp[np++] = i; if (i != a0 / i) dp[np++] = a0 / i; }
        for (int64_t i = 1; i * i <= ad && nq < 590; i++) if (ad % i == 0) { dq[nq++] = i; if (i != ad / i) dq[nq++] = ad / i; }
        for (int i = 0; i < np && d > 2; i++) for (int j = 0; j < nq && d > 2; j++) for (int s = -1; s <= 1 && d > 2; s += 2) {
          N *r = num(s * dp[i], dq[j]);
          if (r->k != K_NUM || gcd64(dp[i], dq[j]) != 1) continue;
          while (d > 2) {
            N *pv = peval(c, d, r); if (!iszero(pv)) break;
            addroot(r);
            N *nc[41]; nc[d - 1] = c[d]; for (int k = d - 1; k >= 1; k--) nc[k - 1] = add2(c[k], mul2(r, nc[k]));
            for (int k = 0; k < d; k++) c[k] = nc[k];
            d--;
          }
        }
      }
    }
  }
  if (d == 1) addroot(neg(mul2(c[0], inv(c[1]))));
  else if (d == 2) {
    N *disc = sub(mul2(c[1], c[1]), mul3(num(4, 1), c[2], c[0])), *sq = pw(disc, num(1, 2)), *den = inv(mul2(num(2, 1), c[2]));
    if (iszero(disc)) { addroot(mul2(neg(c[1]), den)); addroot(mul2(neg(c[1]), den)); }
    else { addroot(mul2(sub(neg(c[1]), sq), den)); addroot(mul2(add2(neg(c[1]), sq), den)); }
  } else if (d > 2) {
    for (int i = 0; i <= d; i++) if (!isnum(c[i])) fail(2, "Solving polynomials of degree 3 or more with symbolic coefficients needs a future capability");
    dk_roots(c, d); g_method = "symbolic + numeric: rational roots, then Durand-Kerner for the rest";
  }
  /* sort real roots ascending; complex keep order */
  for (int i = 1; i < g_nroots; i++) { N *x = g_roots[i]; double xv = evald(x, -1, 0); int j = i - 1; while (j >= 0 && isfinite(xv) && isfinite(evald(g_roots[j], -1, 0)) && evald(g_roots[j], -1, 0) > xv) { g_roots[j + 1] = g_roots[j]; j--; } g_roots[j + 1] = x; }
}

/* ---------- parser for computational syntax ---------- */
static const char *ps, *ps0;
static void perr(const char *m) { char b[200]; snprintf(b, sizeof b, "%s at position %d", m, (int)(ps - ps0)); fail(1, b); }
static void ws(void) { while (*ps == ' ' || *ps == '\t' || *ps == '\n') ps++; }
static N *pexpr(void);
static N *pnum(void) {
  const char *st = ps; int64_t m = 0; int digits = 0, scale = 0, over = 0;
  while (isdigit((unsigned char)*ps)) { if (digits < 17) { m = m * 10 + (*ps - '0'); digits++; } else { over = 1; scale--; } ps++; }
  if (*ps == '.') { ps++; while (isdigit((unsigned char)*ps)) { if (digits < 17) { m = m * 10 + (*ps - '0'); digits++; scale++; } ps++; } }
  int ex = 0;
  if ((*ps == 'e' || *ps == 'E') && (isdigit((unsigned char)ps[1]) || ((ps[1] == '-' || ps[1] == '+') && isdigit((unsigned char)ps[2])))) { ps++; ex = (int)strtol(ps, (char **)&ps, 10); }
  int p10 = ex - scale;
  if (over || p10 > 18 || p10 < -18) return flt(strtod(st, NULL));
  int64_t t = 1; for (int i = 0; i < (p10 < 0 ? -p10 : p10); i++) t *= 10;
  return p10 >= 0 ? nmul(num(m, 1), num(t, 1)) : num(m, t);
}
static N *ppow(void);
static N *punary(void) { ws(); if (*ps == '-') { ps++; return neg(punary()); } if (*ps == '+') { ps++; return punary(); } return ppow(); }
static N *pterm(void) {
  N *a = punary();
  for (;;) {
    ws();
    if (*ps == '*' && ps[1] != '*') { ps++; a = mul2(a, punary()); }
    else if (*ps == '/') { ps++; a = mul2(a, inv(punary())); }
    else if (isalpha((unsigned char)*ps) || *ps == '(') a = mul2(a, ppow());
    else break;
  }
  return a;
}
static N *pexpr(void) {
  N *a = pterm();
  for (;;) { ws(); if (*ps == '+') { ps++; a = add2(a, pterm()); } else if (*ps == '-') { ps++; a = sub(a, pterm()); } else break; }
  return a;
}
static N *call(const char *name, N **a, int n, int *eq);
static N *patom(void) {
  ws();
  if (*ps == '(') { ps++; N *e = pexpr(); ws(); if (*ps != ')') perr("Missing )"); ps++; return e; }
  if (isdigit((unsigned char)*ps) || (*ps == '.' && isdigit((unsigned char)ps[1]))) return pnum();
  if (isalpha((unsigned char)*ps) || *ps == '_') {
    const char *st = ps; while (isalnum((unsigned char)*ps) || *ps == '_') ps++;
    char name[24]; int len = (int)(ps - st); if (len > 23) len = 23; memcpy(name, st, (size_t)len); name[len] = 0;
    ws();
    if (*ps == '(') {
      ps++; N *args[8]; int n = 0, eq = 0; ws();
      if (*ps != ')') for (;;) {
        if (n >= 8) perr("Too many arguments");
        N *x = pexpr(); ws();
        if (*ps == '=') { ps++; x = sub(x, pexpr()); eq = 1; ws(); }
        args[n++] = x;
        if (*ps == ',') { ps++; continue; }
        break;
      }
      if (*ps != ')') perr("Missing )");
      ps++;
      return call(name, args, n, &eq);
    }
    if (!strcmp(name, "pi")) return mk(K_PI);
    if (!strcmp(name, "e")) return mk(K_E);
    if (!strcmp(name, "i")) return mk(K_I);
    if (!strcmp(name, "inf") || !strcmp(name, "infinity") || !strcmp(name, "oo")) return mkinf(1);
    return sym(symid(name, len));
  }
  perr(*ps ? "Unexpected character" : "Unexpected end of input");
  return NULL;
}
static N *ppow(void) {
  N *b = patom(); ws();
  if (*ps == '^' || (*ps == '*' && ps[1] == '*')) { ps += *ps == '^' ? 1 : 2; return pw(b, punary()); }
  return b;
}
static int needsym(N *x) { if (x->k != K_SYM) fail(1, "Expected a variable name"); return (int)x->p; }
static int needint(N *x, int lo, int hi) { if (!isint(x) || x->p < lo || x->p > hi) fail(1, "Expected a whole number argument"); return (int)x->p; }
static const char *g_op = "simplify";
static N *call(const char *nm, N **a, int n, int *eq) {
#define ARGS(lo, hi) do { if (n < (lo) || n > (hi)) fail(1, "Wrong number of arguments"); } while (0)
  static const char *fn[] = { "sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "ln", "abs" };
  for (int i = 0; i < 11; i++) if (!strcmp(nm, fn[i])) { ARGS(1, 1); return fnc(i, a[0]); }
  if (!strcmp(nm, "arcsin")) { ARGS(1, 1); return fnc(F_ASIN, a[0]); }
  if (!strcmp(nm, "arccos")) { ARGS(1, 1); return fnc(F_ACOS, a[0]); }
  if (!strcmp(nm, "arctan")) { ARGS(1, 1); return fnc(F_ATAN, a[0]); }
  if (!strcmp(nm, "exp")) { ARGS(1, 1); return pw(mk(K_E), a[0]); }
  if (!strcmp(nm, "sqrt")) { ARGS(1, 1); return pw(a[0], num(1, 2)); }
  if (!strcmp(nm, "cbrt")) { ARGS(1, 1); return pw(a[0], num(1, 3)); }
  if (!strcmp(nm, "root")) { ARGS(2, 2); return pw(a[0], inv(a[1])); }
  if (!strcmp(nm, "log")) { ARGS(1, 2); return mul2(fnc(F_LN, a[0]), inv(fnc(F_LN, n == 2 ? a[1] : num(10, 1)))); }
  if (!strcmp(nm, "log10")) { ARGS(1, 1); return mul2(fnc(F_LN, a[0]), inv(fnc(F_LN, num(10, 1)))); }
  if (!strcmp(nm, "log2")) { ARGS(1, 1); return mul2(fnc(F_LN, a[0]), inv(fnc(F_LN, num(2, 1)))); }
  if (!strcmp(nm, "sec")) { ARGS(1, 1); return inv(fnc(F_COS, a[0])); }
  if (!strcmp(nm, "csc")) { ARGS(1, 1); return inv(fnc(F_SIN, a[0])); }
  if (!strcmp(nm, "cot")) { ARGS(1, 1); return mul2(fnc(F_COS, a[0]), inv(fnc(F_SIN, a[0]))); }
  if (!strcmp(nm, "diff")) {
    ARGS(1, 6); g_op = "diff"; g_method = "symbolic differentiation";
    N *f = a[0]; int last = -1;
    if (n == 1) { if (nsyms != 1) fail(1, "Say which variable to differentiate by"); return D(f, 0); }
    for (int i = 1; i < n; i++) {
      if (a[i]->k == K_SYM) { last = (int)a[i]->p; f = D(f, last); }
      else { int k = needint(a[i], 0, 30); if (last < 0) fail(1, "Expected a variable name"); for (int j = 1; j < k; j++) f = D(f, last); if (k == 0) fail(1, "Derivative order must be at least 1"); }
    }
    return f;
  }
  if (!strcmp(nm, "integrate") || !strcmp(nm, "int") || !strcmp(nm, "nintegrate")) {
    int num_only = nm[0] == 'n';
    if (n != 2 && n != 4) fail(1, "Use integrate(f, x) or integrate(f, x, a, b)");
    int v = needsym(a[1]); g_op = "integrate";
    if (n == 2) {
      if (num_only) fail(1, "Numerical integration needs limits: nintegrate(f, x, a, b)");
      N *F = integ(a[0], v);
      if (!F) fail(2, "No elementary antiderivative was found by the rules available in this version (future capability). A definite integral can still be computed numerically: give limits");
      g_indef = 1; g_method = "symbolic integration (verified by differentiation)"; return F;
    }
    if (has(a[0], v) == 0 && !hasany(a[0])) { /* constant integrand still fine */ }
    for (int i = 0; i < nsyms; i++) if (i != v && has(a[0], i)) fail(2, "Definite integrals with symbolic parameters need a future capability");
    return definite(a[0], v, a[2], a[3], num_only);
  }
  if (!strcmp(nm, "limit") || !strcmp(nm, "lim")) {
    ARGS(3, 3); g_op = "limit"; g_method = "symbolic: substitution / L'Hopital";
    return limit_at(a[0], needsym(a[1]), a[2]);
  }
  if (!strcmp(nm, "taylor") || !strcmp(nm, "series")) {
    ARGS(2, 4); g_op = "series";
    N *at = n >= 3 ? a[2] : ZERO; int ord = n >= 4 ? needint(a[3], 0, 20) : 5;
    if (bad(at) || hasany(at)) fail(1, "The expansion point must be a finite number");
    return taylor(a[0], needsym(a[1]), at, ord);
  }
  if (!strcmp(nm, "solve")) {
    ARGS(1, 2); g_op = "solve";
    int v = n == 2 ? needsym(a[1]) : -1;
    if (v < 0) { int cnt = 0; for (int i = 0; i < nsyms; i++) if (has(a[0], i)) { v = i; cnt++; } if (cnt != 1) fail(1, "Say which variable to solve for"); }
    for (int i = 0; i < nsyms; i++) if (i != v && has(a[0], i)) { N *c[3]; if (polyco(a[0], v, c, 2) < 0) fail(2, "Solving equations with symbolic parameters is limited to degree 2 in this version"); }
    solve(a[0], v); (void)eq; return ZERO;
  }
  if (!strcmp(nm, "sum") || !strcmp(nm, "prod") || !strcmp(nm, "product")) {
    ARGS(4, 4); int v = needsym(a[1]), isp = nm[0] == 'p'; g_op = isp ? "product" : "sum";
    if (a[2]->k == K_INF || a[3]->k == K_INF) fail(2, "Infinite series need a future capability (no value is reported)");
    if (!isint(a[2]) || !isint(a[3])) fail(1, "Summation limits must be whole numbers");
    if (a[3]->p - a[2]->p > 2000) fail(2, "Sums of more than 2000 terms need a future capability");
    N *acc = isp ? ONE : ZERO;
    for (int64_t k = a[2]->p; k <= a[3]->p; k++) { N *t = subst(a[0], v, num(k, 1)); acc = isp ? mul2(acc, t) : add2(acc, t); }
    g_method = "exact term-by-term evaluation"; return acc;
  }
  if (!strcmp(nm, "expand")) { ARGS(1, 1); g_op = "expand"; return expand(a[0]); }
  if (!strcmp(nm, "simplify")) { ARGS(1, 1); return a[0]; }
  char b[120]; snprintf(b, sizeof b, "The function '%s' is not supported by the algebra engine yet (future capability)", nm); fail(2, b);
  return NULL;
}

/* ---------- printing (computational text or LaTeX) ---------- */
typedef struct { char *b; int n, cap, tex; } Buf;
static void put(Buf *o, const char *s) { while (*s && o->n < o->cap - 1) o->b[o->n++] = *s++; o->b[o->n] = 0; }
static int prec(N *e) {
  switch (e->k) {
  case K_ADD: return 1;
  case K_MUL: return neglead(e) ? 1 : 2;
  case K_NUM: return e->p < 0 ? 1 : e->q != 1 ? 2 : 4;
  case K_FLT: return e->f < 0 ? 1 : 4;
  case K_INF: return e->p < 0 ? 1 : 4;
  case K_POW: return (isnum(e->a[1]) && nv(e->a[1]) < 0) ? 2 : 3;
  default: return 4;
  }
}
static void pr(N *e, Buf *o, int ctx);
static void prnum(N *e, Buf *o) {
  char t[64];
  if (e->k == K_FLT) { snprintf(t, sizeof t, "%.15g", e->f); put(o, t); return; }
  if (e->q == 1) { snprintf(t, sizeof t, "%lld", (long long)e->p); put(o, t); return; }
  if (o->tex) snprintf(t, sizeof t, "%s\\frac{%lld}{%lld}", e->p < 0 ? "-" : "", (long long)(e->p < 0 ? -e->p : e->p), (long long)e->q);
  else snprintf(t, sizeof t, "%lld/%lld", (long long)e->p, (long long)e->q);
  put(o, t);
}
static void prmul(N **fs, int n, Buf *o) {
  N *co = ONE; N **nu = al(sizeof(N *) * (size_t)(n + 1)), **de = al(sizeof(N *) * (size_t)(n + 1)); int nn = 0, nd = 0;
  for (int i = 0; i < n; i++) {
    N *g = fs[i];
    if (isnum(g)) co = nmul(co, g);
    else if (g->k == K_POW && isnum(g->a[1]) && nv(g->a[1]) < 0) de[nd++] = pw(g->a[0], neg(g->a[1]));
    else nu[nn++] = g;
  }
  char t[64]; int64_t cn = 1, cd = 1; double cf = 0; int isf = co->k == K_FLT;
  if (isf) { cf = co->f; if (cf < 0) { put(o, "-"); cf = -cf; } }
  else { cn = co->p; cd = co->q; if (cn < 0) { put(o, "-"); cn = -cn; } }
  int shown = 0;
  Buf *b = o;
  if (o->tex && (nd || cd != 1)) put(b, "\\frac{");
  if (isf) { snprintf(t, sizeof t, "%.15g", cf); put(b, t); shown = 1; }
  else if (cn != 1 || nn == 0) { snprintf(t, sizeof t, "%lld", (long long)cn); put(b, t); shown = 1; }
  for (int i = 0; i < nn; i++) { if (shown) put(b, o->tex ? " " : "*"); pr(nu[i], b, (nn + shown > 1 || !o->tex || !(nd || cd != 1)) ? 3 : 0); shown = 1; }
  if (nd || cd != 1) {
    int items = nd + (cd != 1);
    if (o->tex) put(b, "}{"); else { put(b, "/"); if (items > 1) put(b, "("); }
    int s2 = 0;
    if (cd != 1) { snprintf(t, sizeof t, "%lld", (long long)cd); put(b, t); s2 = 1; }
    for (int i = 0; i < nd; i++) { if (s2) put(b, o->tex ? " " : "*"); pr(de[i], b, (items > 1 || !o->tex) ? 3 : 0); s2 = 1; }
    put(b, o->tex ? "}" : (items > 1 ? ")" : ""));
  }
}
static void prsym(N *e, Buf *o) {
  static const char *gk[] = { "alpha", "beta", "gamma", "delta", "epsilon", "theta", "lambda", "mu", "phi", "omega", "tau", "sigma", "rho", "psi", "eta", "nu", "xi", "zeta", "kappa", "chi" };
  const char *s = syms[e->p];
  if (o->tex) { for (int i = 0; i < 20; i++) if (!strcmp(s, gk[i])) { put(o, "\\"); put(o, s); return; } if (strlen(s) > 1) { put(o, "\\mathrm{"); put(o, s); put(o, "}"); return; } }
  put(o, s);
}
static void pr(N *e, Buf *o, int ctx) {
  int par = prec(e) < ctx;
  if (par) put(o, o->tex ? "\\left(" : "(");
  switch (e->k) {
  case K_NUM: case K_FLT: prnum(e, o); break;
  case K_I: put(o, "i"); break;
  case K_PI: put(o, o->tex ? "\\pi" : "pi"); break;
  case K_E: put(o, "e"); break;
  case K_INF: put(o, e->p < 0 ? "-" : ""); put(o, o->tex ? "\\infty" : "inf"); break;
  case K_UND: put(o, o->tex ? "\\text{undefined}" : "undefined"); break;
  case K_SYM: prsym(e, o); break;
  case K_ADD:
    for (int i = 0; i < e->n; i++) {
      N *t = e->a[i];
      if (i == 0) { pr(t, o, 0); continue; }
      if (neglead(t)) { put(o, o->tex ? " - " : "-"); pr(neg(t), o, 2); }
      else { put(o, o->tex ? " + " : "+"); pr(t, o, 2); }
    }
    break;
  case K_MUL: prmul(e->a, e->n, o); break;
  case K_POW: {
    N *b = e->a[0], *x = e->a[1];
    if (isnum(x) && nv(x) < 0) { N *v[1] = { e }; prmul(v, 1, o); break; }
    if (x->k == K_NUM && x->p == 1 && x->q == 2) { put(o, o->tex ? "\\sqrt{" : "sqrt("); pr(b, o, 0); put(o, o->tex ? "}" : ")"); break; }
    if (o->tex && x->k == K_NUM && x->p == 1 && x->q <= 9) { char t[64]; snprintf(t, sizeof t, "\\sqrt[%lld]{", (long long)x->q); put(o, t); pr(b, o, 0); put(o, "}"); break; }
    if (o->tex && b->k == K_FN && b->fn != F_ABS && isint(x) && x->p > 0) { char t[64]; put(o, FNT[b->fn]); snprintf(t, sizeof t, "^{%lld}", (long long)x->p); put(o, t); put(o, "\\left("); pr(b->a[0], o, 0); put(o, "\\right)"); break; }
    pr(b, o, o->tex && b->k == K_FN ? 5 : 4);
    if (o->tex) { put(o, "^{"); pr(x, o, 0); put(o, "}"); }
    else { put(o, "^"); int atom = x->k == K_SYM || (x->k == K_NUM && x->q == 1 && x->p >= 0) || x->k == K_PI || x->k == K_E; if (!atom) put(o, "("); pr(x, o, 0); if (!atom) put(o, ")"); }
    break;
  }
  case K_FN:
    if (e->fn == F_ABS) { put(o, o->tex ? "\\left|" : "abs("); pr(e->a[0], o, 0); put(o, o->tex ? "\\right|" : ")"); break; }
    put(o, o->tex ? FNT[e->fn] : FNN[e->fn]); put(o, o->tex ? "\\left(" : "("); pr(e->a[0], o, 0); put(o, o->tex ? "\\right)" : ")");
    break;
  }
  if (par) put(o, o->tex ? "\\right)" : ")");
}
static void prseries(N *s, Buf *o) {
  for (int i = 0; i < s->n; i++) {
    N *t = s->a[i];
    if (i == 0) { pr(t, o, 0); continue; }
    if (neglead(t)) { put(o, o->tex ? " - " : "-"); pr(neg(t), o, 2); } else { put(o, o->tex ? " + " : "+"); pr(t, o, 2); }
  }
}

/* ---------- JSON output ---------- */
static char out[24576];
static int on;
static void oput(const char *s) { while (*s && on < (int)sizeof out - 1) out[on++] = *s++; out[on] = 0; }
static void ostr(const char *s) {
  oput("\"");
  for (; *s && on < (int)sizeof out - 8; s++) { if (*s == '"' || *s == '\\') { out[on++] = '\\'; out[on++] = *s; } else if ((unsigned char)*s < 32) out[on++] = ' '; else out[on++] = *s; }
  out[on] = 0; oput("\"");
}
static char tb[8192], lb[8192];
static void render(N *e, int series) {
  Buf t = { tb, 0, sizeof tb, 0 }, l = { lb, 0, sizeof lb, 1 }; tb[0] = lb[0] = 0;
  if (series) { prseries(e, &t); prseries(e, &l); } else { pr(e, &t, 0); pr(e, &l, 0); }
}
static void onum(double x) { char b[40]; if (isfinite(x)) snprintf(b, sizeof b, "%.17g", x); else snprintf(b, sizeof b, "null"); oput(b); }

const char *psc_cas(const char *src) {
  ap = 0; nsyms = 0; on = 0; out[0] = 0; g_method = NULL; g_note[0] = 0; g_err = -1; g_indef = g_numeric = 0; g_series = NULL; g_nroots = g_isroots = 0; g_soft = 0; g_op = "simplify";
  if (setjmp(jb)) {
    on = 0; oput("{\"ok\":false,\"status\":");
    ostr(errkind == 2 ? "unsupported" : errkind == 3 ? "divergent" : "error");
    oput(",\"op\":"); ostr(g_op); oput(",\"detail\":"); ostr(errmsg); oput("}");
    return out;
  }
  if (!src) fail(1, "No input");
  ps = ps0 = src;
  N *r = pexpr(); ws();
  if (*ps) perr("Unexpected text");
  oput("{\"ok\":true,\"op\":"); ostr(g_op);
  if (g_isroots) {
    oput(",\"roots\":["); for (int i = 0; i < g_nroots; i++) { if (i) oput(","); render(g_roots[i], 0); ostr(tb); } oput("],\"rootsLatex\":[");
    for (int i = 0; i < g_nroots; i++) { if (i) oput(","); render(g_roots[i], 0); ostr(lb); } oput("],\"approx\":[");
    for (int i = 0; i < g_nroots; i++) { if (i) oput(","); onum(evald(g_roots[i], -1, 0)); } oput("]");
    static char T[8192], L[8192]; int tn = 0, ln = 0; T[0] = L[0] = 0;
    for (int i = 0; i < g_nroots; i++) {
      render(g_roots[i], 0);
      tn += snprintf(T + tn, sizeof T - (size_t)tn, "%s%s", i ? ", " : "", tb);
      ln += snprintf(L + ln, sizeof L - (size_t)ln, "%s%s = %s", i ? ",\\quad " : "", syms[g_rootvar], lb);
      if (tn >= (int)sizeof T - 1 || ln >= (int)sizeof L - 1) break;
    }
    oput(",\"exact\":"); ostr(T); oput(",\"latex\":"); ostr(L);
    oput(",\"var\":"); ostr(syms[g_rootvar]);
  } else {
    if (r->k == K_UND) fail(1, "The result is undefined");
    render(r, g_series == r);
    if (g_indef) { strncat(tb, "+C", sizeof tb - strlen(tb) - 1); strncat(lb, " + C", sizeof lb - strlen(lb) - 1); }
    oput(",\"exact\":"); ostr(tb); oput(",\"latex\":"); ostr(lb);
    if (!hasany(r)) { oput(",\"approx\":"); double x = evald(r, -1, 0); if (r->k == K_INF) oput(r->p > 0 ? "\"Infinity\"" : r->p < 0 ? "\"-Infinity\"" : "\"ComplexInfinity\""); else onum(x); }
    if (r->k == K_INF) note(r->p ? "The value is infinite (diverges)." : "The value is infinite; the sign differs from the two sides.");
  }
  oput(",\"numeric\":"); oput(g_numeric ? "true" : "false");
  oput(",\"method\":"); ostr(g_method ? g_method : "exact simplification");
  if (g_err >= 0) { oput(",\"errorEstimate\":"); onum(g_err); }
  if (g_note[0]) { oput(",\"note\":"); ostr(g_note); }
  char b[64]; snprintf(b, sizeof b, ",\"arenaBytes\":%u}", (unsigned)ap); oput(b);
  return out;
}
