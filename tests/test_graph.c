/* v0.3 graph engine tests (native). Same checks as tests/test_graph.mjs (WASM). */
#include "psc_engine.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define M_E_ 2.718281828459045
int psc_fx_compile(int slot, const char *expr);
const char *psc_fx_symbols(int slot);
int psc_sym_index(const char *name);
void psc_sym_set(int k, double v);
double *psc_buf_ptr(void);
double psc_fx_eval(int slot, int sym, double t);
int psc_plot(int kind, int a, int b, int sym, double t0, double t1, double x0, double x1, double y0, double y1, int w, int h);
int psc_analyze(int a, int b, int sym, double x0, double x1, int what);
int psc_autoscale(int kind, int a, int b, int sym, double t0, double t1);
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
/* roots/intersections: x within 1e-9; extrema: x within 1e-7 (golden-section limit ~sqrt(eps)), y within 1e-9 */
static int has(double *b, int n, int type, double x, double y) {
  double tx = (type == 2 || type == 3) ? 1e-7 : 1e-9;
  for (int k = 0; k < n; k++) if ((int)b[3 * k] == type && fabs(b[3 * k + 1] - x) < tx && fabs(b[3 * k + 2] - y) < 1e-9) return 1;
  return 0;
}
static int count(double *b, int n, int type) { int c = 0; for (int k = 0; k < n; k++) c += (int)b[3 * k] == type; return c; }
static int crosses(double *b, int n, double pole) {
  for (int k = 1; k < n; k++) {
    double xa = b[2 * k - 2], xb = b[2 * k];
    if (isnan(xa) || isnan(xb)) continue;
    if ((xa - pole) * (xb - pole) < 0) return 1;
  }
  return 0;
}
int main(void) {
  double *B = psc_buf_ptr();
  psc_set_angle_mode(PSC_RAD);
  int x = psc_sym_index("x"), t = psc_sym_index("t"), th = psc_sym_index("theta");
  int n;
  CHECK(psc_fx_compile(0, "y = x^2-4*x+3") == 0, "compile quadratic");
  n = psc_analyze(0, -1, x, -10, 10, 3);
  CHECK(count(B, n, 1) == 2 && has(B, n, 1, 1, 0) && has(B, n, 1, 3, 0), "roots of x^2-4x+3 at 1 and 3 (n=%d)", n);
  CHECK(count(B, n, 2) == 1 && has(B, n, 2, 2, -1) && count(B, n, 3) == 0, "vertex (2,-1)");
  psc_fx_compile(0, "x^2"); psc_fx_compile(1, "2*x+3");
  n = psc_analyze(0, 1, x, -10, 10, 1);
  CHECK(n == 2 && has(B, n, 4, -1, 1) && has(B, n, 4, 3, 9), "x^2 = 2x+3 at (-1,1) and (3,9), n=%d", n);
  psc_fx_compile(0, "sin(x)");
  n = psc_analyze(0, -1, x, 0, 2 * M_PI, 2);
  CHECK(n == 2 && has(B, n, 3, M_PI / 2, 1) && has(B, n, 2, 3 * M_PI / 2, -1), "sin extrema, n=%d", n);
  n = psc_analyze(0, -1, x, -7, 7, 1);
  CHECK(n == 5 && has(B, n, 1, 0, 0) && has(B, n, 1, M_PI, 0) && has(B, n, 1, -2 * M_PI, 0), "sin roots in [-7,7], n=%d", n);
  psc_fx_compile(0, "tan(x)");
  n = psc_analyze(0, -1, x, -5, 5, 3);
  CHECK(n == 3 && count(B, n, 1) == 3, "tan: roots 0, ±pi only, no poles or extrema reported (n=%d)", n);
  n = psc_plot(0, 0, -1, x, 0, 0, -5, 5, -10, 10, 800, 600);
  CHECK(n > 100 && !crosses(B, n, M_PI / 2) && !crosses(B, n, -M_PI / 2), "tan: no connector across ±pi/2 (n=%d)", n);
  psc_fx_compile(0, "1/x");
  n = psc_plot(0, 0, -1, x, 0, 0, -5, 5, -5, 5, 800, 600);
  CHECK(n > 100 && !crosses(B, n, 0), "1/x: no connector across 0");
  n = psc_analyze(0, -1, x, -5, 5, 3);
  CHECK(n == 0, "1/x: no roots/extrema (n=%d)", n);
  psc_fx_compile(0, "sqrt(x)");
  n = psc_plot(0, 0, -1, x, 0, 0, -5, 5, -5, 5, 800, 600);
  { int bad = 0; for (int k = 0; k < n; k++) if (!isnan(B[2 * k]) && B[2 * k] < 0) bad = 1; CHECK(!bad && n > 50, "sqrt: gap for x<0"); }
  psc_fx_compile(0, "Rcos(t)"); psc_fx_compile(1, "Rsin(t)");
  psc_sym_set(psc_sym_index("R"), 2);
  n = psc_plot(1, 0, 1, t, 0, 2 * M_PI, -3, 3, -3, 3, 600, 600);
  { double mx = 0; for (int k = 0; k < n; k++) if (!isnan(B[2 * k])) { double e = fabs(hypot(B[2 * k], B[2 * k + 1]) - 2); if (e > mx) mx = e; }
    CHECK(n > 100 && mx < 1e-12, "parametric circle radius 2 (max err %g, n=%d)", mx, n); }
  psc_fx_compile(0, "r = Acos(3theta)");
  psc_sym_set(psc_sym_index("A"), 1.5);
  n = psc_analyze(0, -1, th, -0.5, 2 * M_PI - 0.5, 2);
  { int dirs[3] = {0, 0, 0}, ok = 1;
    for (int k = 0; k < n; k++) {
      double a = B[3 * k + 1] + (B[3 * k + 2] < 0 ? M_PI : 0); double deg = fmod(a * 180 / M_PI + 360.0, 360.0);
      if (fabs(fabs(B[3 * k + 2]) - 1.5) > 1e-9) ok = 0;
      int d = (int)floor(deg / 120 + 0.5) % 3; if (fabs(deg - 120.0 * floor(deg / 120 + 0.5)) > 1e-6) ok = 0; dirs[d] = 1;
    }
    CHECK(ok && dirs[0] && dirs[1] && dirs[2] && n == 6, "polar rose r=1.5cos(3θ): 3 petals of length 1.5 at 0,120,240 deg (n=%d)", n); }
  n = psc_plot(2, 0, -1, th, 0, 2 * M_PI, -2, 2, -2, 2, 600, 600);
  { double mx = 0; for (int k = 0; k < n; k++) if (!isnan(B[2 * k])) { double r = hypot(B[2 * k], B[2 * k + 1]); if (r > mx) mx = r; }
    CHECK(fabs(mx - 1.5) < 1e-6, "rose max radius 1.5 (%g)", mx); }
  /* graph-mode tokenization */
  CHECK(psc_fx_compile(0, "Asin(wx+p)") == 0 && strcmp(psc_fx_symbols(0), "[\"A\",\"w\",\"x\",\"p\"]") == 0, "Asin(wx+p) symbols %s", psc_fx_symbols(0));
  psc_sym_set(psc_sym_index("A"), 2); psc_sym_set(psc_sym_index("w"), 3); psc_sym_set(psc_sym_index("p"), 0.5);
  CHECK(fabs(psc_fx_eval(0, x, 0.7) - 2 * sin(2.6)) < 1e-15, "Asin(wx+p) value");
  CHECK(psc_fx_compile(0, "Aexp(-bx)cos(wx)") == 0 && strcmp(psc_fx_symbols(0), "[\"A\",\"b\",\"x\",\"w\"]") == 0, "damped symbols %s", psc_fx_symbols(0));
  CHECK(psc_fx_compile(0, "Acos(3θ)") == 0 && strcmp(psc_fx_symbols(0), "[\"A\",\"theta\"]") == 0, "θ symbols %s", psc_fx_symbols(0));
  CHECK(psc_fx_compile(0, "asin(x)") == 0 && fabs(psc_fx_eval(0, x, 0.5) - asin(0.5)) < 1e-15, "asin stays inverse sine");
  CHECK(psc_fx_compile(0, "e^x + pi") == 0 && strcmp(psc_fx_symbols(0), "[\"x\"]") == 0 && fabs(psc_fx_eval(0, x, 1) - (M_E_ + M_PI)) < 1e-14, "e and pi are constants");
  CHECK(psc_fx_compile(0, "f(x) = 2*x+3") == 0 && psc_fx_eval(0, x, 2) == 7, "f(x)= prefix");
  CHECK(psc_fx_compile(0, "2*x+") != 0, "syntax error reported");
  { double v; int pos; CHECK(psc_eval("Asin(30)", &v, &pos) == PSC_ERR_SYNTAX, "calculator mode: Asin is an unknown name"); }
  psc_fx_compile(0, "x^2-4*x+3");
  CHECK(psc_autoscale(0, 0, -1, x, -10, 10) == 4 && B[2] < 0 && B[3] > 100, "autoscale y range");
  /* speed */
  psc_fx_compile(0, "Aexp(-bx)cos(wx)");
  clock_t c0 = clock(); long pts = 0;
  for (int k = 0; k < 200; k++) pts += psc_plot(0, 0, -1, x, 0, 0, -10, 10, -3, 3, 1000, 600);
  double ms = 1000.0 * (double)(clock() - c0) / CLOCKS_PER_SEC / 200;
  printf("native graph: %d checks, %d failed; plot damped oscillation 1000 px: %.3f ms (%ld points)\n", checks, fails, ms, pts / 200);
  return fails ? 1 : 0;
}
