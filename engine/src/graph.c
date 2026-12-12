/*
 * Graphing support (v0.3): compiled function slots, a shared symbol table for
 * plot variables and parameters, adaptive curve sampling with discontinuity
 * detection, autoscaling and numerical analysis (roots, extrema,
 * intersections). JavaScript only draws what these functions return.
 *
 * Parameter model: every free identifier in a graph-mode expression is a
 * named symbol in one table shared by all functions (so "A" in two functions
 * is the same slider). The UI decides which symbol is the plot variable
 * (x, t or theta); the rest are parameters. Values are set with psc_sym_set.
 *
 * Results are written to a shared double buffer (psc_buf_ptr) and the
 * function returns how many records it wrote.
 */
#include "psc_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NSLOTS 16
#define BUF_DOUBLES (3 * 65536)
#define MAX_PTS 60000

cplx psc_sym_vals[PSC_MAX_SYMS];
static char sym_names[PSC_MAX_SYMS][16];
static int nsym = 0;

static psc_ins slot_code[NSLOTS][PSC_MAX_INS];
static psc_prog slots[NSLOTS];
static int slot_ok[NSLOTS];
static double buf[BUF_DOUBLES];
static psc_status gst;
static char json[4096];

int psc_sym_intern(const char *name, size_t len) {
  if (len >= sizeof sym_names[0]) len = sizeof sym_names[0] - 1;
  for (int k = 0; k < nsym; k++) if (strlen(sym_names[k]) == len && memcmp(sym_names[k], name, len) == 0) return k;
  if (nsym >= PSC_MAX_SYMS) return -1;
  memcpy(sym_names[nsym], name, len); sym_names[nsym][len] = 0;
  psc_sym_vals[nsym] = 1.0;            /* new parameters start at 1 */
  return nsym++;
}
PSC_EXPORT int psc_sym_index(const char *name) { return psc_sym_intern(name, strlen(name)); }
PSC_EXPORT void psc_sym_set(int k, double v) { if (k >= 0 && k < nsym) psc_sym_vals[k] = v; }
PSC_EXPORT double psc_sym_get(int k) { return (k >= 0 && k < nsym) ? creal(psc_sym_vals[k]) : NAN; }
PSC_EXPORT double *psc_buf_ptr(void) { return buf; }
PSC_EXPORT double psc_full_turn(void) { return psc_angle == PSC_RAD ? 2 * M_PI : 360.0; }
PSC_EXPORT int psc_graph_error(void) { return gst.err; }
PSC_EXPORT int psc_graph_error_pos(void) { return gst.err ? gst.pos : 0; }
PSC_EXPORT const char *psc_graph_error_detail(void) { return gst.err ? (gst.detail[0] ? gst.detail : psc_error_message(gst.err)) : ""; }

/* skip an optional "y =", "r =", "x =", "f(x) =" prefix (graph editor input) */
static const char *skip_lhs(const char *s, int *off) {
  const char *q = s;
  while (*q == ' ' || *q == '\t') q++;
  const char *r = q;
  if ((*r >= 'a' && *r <= 'z') || (*r >= 'A' && *r <= 'Z')) {
    while ((*r >= 'a' && *r <= 'z') || (*r >= 'A' && *r <= 'Z') || (*r >= '0' && *r <= '9')) r++;
    if (*r == '(') { r++; while (*r && *r != ')' && *r != '=') r++; if (*r == ')') r++; else r = q; }
    while (*r == ' ' || *r == '\t') r++;
    if (*r == '=' && r - q <= 12) { *off = (int)(r + 1 - s); return r + 1; }
  }
  *off = 0; return s;
}

/* Compile expr into slot. Returns 0 or an error code (details via psc_graph_error_*). */
PSC_EXPORT int psc_fx_compile(int slot, const char *expr) {
  if (slot < 0 || slot >= NSLOTS) return PSC_ERR_TOO_COMPLEX;
  slots[slot].code = slot_code[slot]; slots[slot].cap = PSC_MAX_INS;
  int off = 0; const char *body = skip_lhs(expr ? expr : "", &off);
  int e = psc_compile(body, 1, &slots[slot], &gst);
  if (e) gst.pos += off;
  slot_ok[slot] = !e;
  return e;
}
/* JSON list of the symbols (variables and parameters) a slot uses, in order of appearance. */
PSC_EXPORT const char *psc_fx_symbols(int slot) {
  size_t o = 0; int seen[PSC_MAX_SYMS] = {0}, first = 1;
  o += (size_t)snprintf(json + o, sizeof json - o, "[");
  if (slot >= 0 && slot < NSLOTS && slot_ok[slot])
    for (int k = 0; k < slots[slot].len; k++) {
      const psc_ins *in = &slots[slot].code[k];
      if (in->op == OP_SYM && !seen[in->u.sym]) { seen[in->u.sym] = 1; o += (size_t)snprintf(json + o, sizeof json - o, "%s\"%s\"", first ? "" : ",", sym_names[in->u.sym]); first = 0; }
    }
  snprintf(json + o, sizeof json - o, "]");
  return json;
}
/* Real value of slot with the current bindings; NaN when undefined or complex. */
static double fx(int slot) {
  if (!slot_ok[slot]) return NAN;
  psc_status st; st.err = 0; st.pos = -1; st.detail[0] = 0;
  cplx v = psc_run(slots[slot].code, slots[slot].len, &st);
  if (st.err || cimag(v) != 0 || !isfinite(creal(v))) return NAN;
  return creal(v);
}
static double fx_at(int slot, int sym, double t) { psc_sym_vals[sym] = t; return fx(slot); }
PSC_EXPORT double psc_fx_eval(int slot, int sym, double t) { if (slot < 0 || slot >= NSLOTS || sym < 0 || sym >= nsym) return NAN; return fx_at(slot, sym, t); }

/* ---------- curves: cartesian (kind 0), parametric (1), polar (2) ---------- */
typedef struct { int kind, a, b, sym; double x0, x1, y0, y1, sx, sy; int n; } Curve;
static Curve C;
static int point(double t, double *X, double *Y) {
  if (C.kind == 0) { *X = t; *Y = fx_at(C.a, C.sym, t); }
  else if (C.kind == 1) { *X = fx_at(C.a, C.sym, t); *Y = fx_at(C.b, C.sym, t); }
  else {
    double r = fx_at(C.a, C.sym, t), th = psc_angle == PSC_RAD ? t : t * (M_PI / 180.0);
    *X = r * cos(th); *Y = r * sin(th);
  }
  return isfinite(*X) && isfinite(*Y);
}
static void put(double x, double y) { if (C.n < MAX_PTS) { buf[2 * C.n] = x; buf[2 * C.n + 1] = y; C.n++; } }
static void pen_up(void) { if (C.n > 0 && !isnan(buf[2 * C.n - 2])) put(NAN, NAN); }
static double pxdist(double xa, double ya, double xb, double yb) { return hypot((xb - xa) * C.sx, (yb - ya) * C.sy); }
static int offside(double y) { double py = (y - C.y0) * C.sy, h = (C.y1 - C.y0) * C.sy; return py < -h ? -1 : py > 2 * h ? 1 : 0; }

/* does the jump between ta and tb persist when the interval shrinks? (pole / step) */
static int is_jump(double ta, double xa, double ya, double tb, double xb, double yb) {
  for (int k = 0; k < 60; k++) {
    double tm = 0.5 * (ta + tb), xm, ym;
    if (tm == ta || tm == tb) break;
    if (!point(tm, &xm, &ym)) return 1;
    double d1 = pxdist(xa, ya, xm, ym), d2 = pxdist(xm, ym, xb, yb);
    if (d1 >= d2) { tb = tm; xb = xm; yb = ym; } else { ta = tm; xa = xm; ya = ym; }
    if (pxdist(xa, ya, xb, yb) < 0.5) return 0;
  }
  return pxdist(xa, ya, xb, yb) >= 0.5;
}
static void seg(double ta, double xa, double ya, int va, double tb, double xb, double yb, int vb, int depth) {
  if (C.n >= MAX_PTS) return;
  if (va && vb && C.kind == 0 && offside(ya) && offside(ya) == offside(yb) && depth > 0) { put(xb, yb); return; }
  double tm = 0.5 * (ta + tb), xm, ym;
  int vm = point(tm, &xm, &ym);
  if (depth < 12) {
    int refine;
    if (va && vb && vm) {
      double dev = pxdist(0.5 * (xa + xb), 0.5 * (ya + yb), xm, ym);
      refine = dev > 0.35 || pxdist(xa, ya, xb, yb) > 24;
      if (depth >= 7 && dev <= 0.35) refine = 0;
    } else refine = va || vb || vm;
    if (refine) {
      seg(ta, xa, ya, va, tm, xm, ym, vm, depth + 1);
      seg(tm, xm, ym, vm, tb, xb, yb, vb, depth + 1);
      return;
    }
  }
  if (va && vb) {
    if (pxdist(xa, ya, xb, yb) > 2 && is_jump(ta, xa, ya, tb, xb, yb)) { pen_up(); put(xb, yb); }
    else put(xb, yb);
  } else if (vb) { pen_up(); put(xb, yb); }
  else pen_up();
}
/* Sample a curve for a w x h pixel view. Writes (x, y) pairs, NaN pairs = pen up. */
PSC_EXPORT int psc_plot(int kind, int a, int b, int sym, double t0, double t1,
                        double x0, double x1, double y0, double y1, int wpx, int hpx) {
  if (a < 0 || a >= NSLOTS || !slot_ok[a] || (kind == 1 && (b < 0 || b >= NSLOTS || !slot_ok[b])) || sym < 0 || sym >= nsym) return 0;
  C.kind = kind; C.a = a; C.b = b; C.sym = sym; C.x0 = x0; C.x1 = x1; C.y0 = y0; C.y1 = y1; C.n = 0;
  C.sx = wpx / (x1 - x0); C.sy = hpx / (y1 - y0);
  if (kind == 0) { t0 = x0; t1 = x1; }
  int n = kind == 0 ? (wpx < 100 ? 100 : wpx > 2400 ? 2400 : wpx) : 720;
  double xa, ya; int va = point(t0, &xa, &ya);
  if (va) put(xa, ya);
  for (int k = 1; k <= n; k++) {
    double tb = t0 + (t1 - t0) * k / n, xb, yb;
    int vb = point(tb, &xb, &yb);
    seg(t0 + (t1 - t0) * (k - 1) / n, xa, ya, va, tb, xb, yb, vb, 0);
    xa = xb; ya = yb; va = vb;
  }
  return C.n;
}
/* Uniform samples for CSV export: (t, x, y) triples, NaN where undefined. */
PSC_EXPORT int psc_sample(int kind, int a, int b, int sym, double t0, double t1, int n) {
  if (a < 0 || a >= NSLOTS || !slot_ok[a] || sym < 0 || sym >= nsym) return 0;
  if (n < 2) n = 2;
  if (n > 65536) n = 65536;
  C.kind = kind; C.a = a; C.b = b; C.sym = sym;
  for (int k = 0; k < n; k++) {
    double t = t0 + (t1 - t0) * k / (n - 1), X, Y;
    if (!point(t, &X, &Y)) { X = C.kind == 0 ? t : NAN; Y = NAN; }
    buf[3 * k] = t; buf[3 * k + 1] = X; buf[3 * k + 2] = Y;
  }
  return n;
}
static int cmpd(const void *p, const void *q) { double a = *(const double *)p, b = *(const double *)q; return a < b ? -1 : a > b; }
/* Robust bounding box (2nd-98th percentile of 801 samples, padded): xmin xmax ymin ymax in buf. */
PSC_EXPORT int psc_autoscale(int kind, int a, int b, int sym, double t0, double t1) {
  static double xs[801], ys[801];
  if (a < 0 || a >= NSLOTS || !slot_ok[a] || sym < 0 || sym >= nsym) return 0;
  C.kind = kind; C.a = a; C.b = b; C.sym = sym;
  int m = 0;
  for (int k = 0; k <= 800; k++) { double X, Y; if (point(t0 + (t1 - t0) * k / 800, &X, &Y)) { xs[m] = X; ys[m] = Y; m++; } }
  if (m < 2) return 0;
  qsort(xs, (size_t)m, sizeof xs[0], cmpd); qsort(ys, (size_t)m, sizeof ys[0], cmpd);
  int lo = kind == 0 ? m / 50 : 0, hi = kind == 0 ? m - 1 - m / 50 : m - 1;
  buf[0] = xs[0]; buf[1] = xs[m - 1]; buf[2] = ys[lo]; buf[3] = ys[hi];
  return 4;
}

/* ---------- analysis (cartesian) ---------- */
static int A1, A2, ASYM;
static double h(double x) { double f = fx_at(A1, ASYM, x); if (A2 < 0) return f; return f - fx_at(A2, ASYM, x); }
/* value jump persists under bisection -> discontinuity inside [a, b] */
static int vjump(double a, double fa, double b, double fb) {
  for (int k = 0; k < 80; k++) {
    double m = 0.5 * (a + b), fm = h(m);
    if (m == a || m == b) break;
    if (!isfinite(fm)) return 1;
    if (fabs(fm - fa) >= fabs(fb - fm)) { b = m; fb = fm; } else { a = m; fa = fm; }
  }
  return fabs(fb - fa) > 1e-6 * (1 + fabs(fa) + fabs(fb));
}
static double bisect_root(double a, double fa, double b) {
  for (int k = 0; k < 200; k++) {
    double m = 0.5 * (a + b);
    if (m == a || m == b) break;
    double fm = h(m);
    if (fm == 0) return m;
    if ((fm < 0) == (fa < 0)) { a = m; fa = fm; } else b = m;
  }
  return 0.5 * (a + b);
}
static double golden(double a, double b, int maximize) {
  const double g = 0.6180339887498949;
  double c = b - g * (b - a), d = a + g * (b - a);
  double fc = h(c), fd = h(d);
  if (maximize) { fc = -fc; fd = -fd; }
  for (int k = 0; k < 200 && fabs(b - a) > 1e-15 * (1 + fabs(a) + fabs(b)); k++) {
    if (fc < fd) { b = d; d = c; fd = fc; c = b - g * (b - a); fc = maximize ? -h(c) : h(c); }
    else { a = c; c = d; fc = fd; d = a + g * (b - a); fd = maximize ? -h(d) : h(d); }
  }
  return 0.5 * (a + b);
}
static int nres;
static void add(int type, double x, double y) {
  if (nres >= 300) return;
  for (int k = 0; k < nres; k++)   /* drop duplicates */
    if (buf[3 * k] == type && fabs(buf[3 * k + 1] - x) <= 1e-9 * (1 + fabs(x))) return;
  buf[3 * nres] = type; buf[3 * nres + 1] = x; buf[3 * nres + 2] = y; nres++;
}
/* what: bit 1 roots, bit 2 extrema. With slot b >= 0 the roots of f-g are the
 * intersections. Records (type, x, y): 1 root, 2 minimum, 3 maximum, 4 intersection. */
PSC_EXPORT int psc_analyze(int a, int b, int sym, double x0, double x1, int what) {
  enum { N = 2000 };
  static double xs[N + 1], ys[N + 1];
  if (a < 0 || a >= NSLOTS || !slot_ok[a] || (b >= 0 && (b >= NSLOTS || !slot_ok[b])) || sym < 0 || sym >= nsym) return 0;
  A1 = a; A2 = b; ASYM = sym; nres = 0;
  double scale = 0; int cnt = 0;
  for (int k = 0; k <= N; k++) { xs[k] = x0 + (x1 - x0) * k / N; ys[k] = h(xs[k]); if (isfinite(ys[k])) { scale += fabs(ys[k]); cnt++; } }
  scale = cnt ? scale / cnt : 1;
  int rtype = b >= 0 ? 4 : 1;
  #define YOUT(x) (b >= 0 ? fx_at(a, sym, (x)) : h(x))
  if (what & 1) {
    for (int k = 0; k <= N; k++) {
      if (!isfinite(ys[k])) continue;
      if (ys[k] == 0) { add(rtype, xs[k], YOUT(xs[k])); continue; }
      if (k < N && isfinite(ys[k + 1]) && ys[k + 1] != 0 && (ys[k] < 0) != (ys[k + 1] < 0)) {
        if (vjump(xs[k], ys[k], xs[k + 1], ys[k + 1])) continue;
        double r = bisect_root(xs[k], ys[k], xs[k + 1]);
        double fr = h(r);
        if (isfinite(fr) && fabs(fr) <= 1e-6 * (1 + fabs(ys[k]) + fabs(ys[k + 1]))) {
          double out = YOUT(r);
          if (b < 0) out = 0;
          add(rtype, r, out);
        }
      }
    }
  }
  for (int k = 1; k < N; k++) {
    double y0 = ys[k - 1], y1 = ys[k], y2 = ys[k + 1];
    if (!isfinite(y0) || !isfinite(y1) || !isfinite(y2)) continue;
    int mx = y1 > y0 && y1 >= y2, mn = y1 < y0 && y1 <= y2;
    if (!mx && !mn) continue;
    if (vjump(xs[k - 1], y0, xs[k], y1) || vjump(xs[k], y1, xs[k + 1], y2)) continue;
    double xm = golden(xs[k - 1], xs[k + 1], mx), ym = h(xm);
    if (!isfinite(ym)) continue;
    if (fabs(ym) <= 1e-9 * (1 + scale) && (what & 1)) add(rtype, xm, b >= 0 ? fx_at(a, sym, xm) : 0);  /* touching root */
    if ((what & 2) && b < 0) add(mx ? 3 : 2, xm, ym);
  }
  return nres;
}

/* IR as JSON (postfix program), for tools that want to inspect or target it. */
PSC_EXPORT const char *psc_ir_json(const char *expr, int graph) {
  static psc_ins code[PSC_MAX_INS]; static psc_prog pr = { code, 0, PSC_MAX_INS };
  static char out[32768];
  static const char *names[] = {"num", "var", "ans", "neg", "add", "sub", "mul", "div", "pow", "angle", "fact", "sq", "cube", "inv", "call"};
  psc_status st; size_t o = 0;
  int off = 0; const char *body = graph ? skip_lhs(expr ? expr : "", &off) : expr;
  if (psc_compile(body, graph, &pr, &st)) {
    snprintf(out, sizeof out, "{\"ok\":false,\"error\":%d,\"pos\":%d,\"detail\":\"%s\"}", st.err, st.pos + off, st.detail);
    return out;
  }
  o += (size_t)snprintf(out + o, sizeof out - o, "{\"ok\":true,\"form\":\"postfix\",\"code\":[");
  for (int k = 0; k < pr.len && o + 120 < sizeof out; k++) {
    const psc_ins *in = &code[k];
    o += (size_t)snprintf(out + o, sizeof out - o, "%s{\"op\":\"%s\"", k ? "," : "", names[in->op]);
    if (in->op == OP_NUM) o += (size_t)snprintf(out + o, sizeof out - o, ",\"re\":%.17g,\"im\":%.17g", creal(in->u.v), cimag(in->u.v));
    if (in->op == OP_SYM) o += (size_t)snprintf(out + o, sizeof out - o, ",\"name\":\"%s\"", sym_names[in->u.sym]);
    if (in->op == OP_CALL) o += (size_t)snprintf(out + o, sizeof out - o, ",\"fn\":\"%s\",\"n\":%d", in->u.f->name, in->n);
    o += (size_t)snprintf(out + o, sizeof out - o, ",\"pos\":%d}", in->pos + off);
  }
  snprintf(out + o, sizeof out - o, "]}");
  return out;
}
