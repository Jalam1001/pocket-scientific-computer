/* Native correctness tests for the C engine (same cases as the WASM tests).
 * Writes a result dump (argv[1]) for the cross-format equivalence check. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "psc_engine.h"
#include "test_cases.h"

static int close_to(double g, double e, double tol) { return e == 0 ? fabs(g) <= 1e-15 : fabs(g - e) <= tol * fabs(e); }

int main(int argc, char **argv) {
  FILE *dump = argc > 1 ? fopen(argv[1], "w") : NULL;
  int failed = 0;
  for (size_t i = 0; i < PSC_NCASES; i++) {
    const psc_case *c = &PSC_CASES[i];
    psc_set_angle_mode(c->angle); psc_set_display(c->fmt, c->digits); psc_set_complex_mode(c->cplx);
    const char *text = c->from ? psc_convert_to_string(c->expr, c->from, c->to) : psc_eval_to_string(c->expr);
    int err = psc_last_error();
    double re = psc_last_re(), im = psc_last_im();
    int ok;
    if (c->kind == 2) ok = err == c->err;
    else if (c->kind == 0) ok = err == 0 && strcmp(text, c->str) == 0;
    else ok = err == 0 && close_to(re, c->re, c->tol) && close_to(im, c->im, c->tol);
    if (!ok) {
      failed++;
      printf("FAIL  %-34.34s got %-26s err=%d (%s)", c->expr, text, err, psc_last_error_detail());
      if (c->kind == 2) printf(" expected err=%d\n", c->err);
      else if (c->kind == 0) printf(" expected %s\n", c->str);
      else printf(" expected %.17g%+.17gi\n", c->re, c->im);
    }
    if (dump) fprintf(dump, "%zu\t%s\t%d\t%.17g\t%.17g\n", i, text, err, re, im);
  }
  psc_set_angle_mode(PSC_DEG); psc_set_display(PSC_FMT_NORM, 10); psc_set_complex_mode(PSC_CPLX_RECT);
  /* v0.1 numeric API still works */
  double v = 0;
  if (psc_eval("2+3*4", &v, NULL) != 0 || v != 14) { failed++; puts("FAIL psc_eval compat"); }
  if (psc_eval("sqrt(-1)", &v, NULL) != 7) { failed++; puts("FAIL psc_eval complex -> domain"); }
  /* Ans */
  psc_eval_to_string("6*7"); psc_store_ans();
  if (strcmp(psc_eval_to_string("Ans/2"), "21") != 0) { failed++; puts("FAIL Ans"); }
  psc_eval_to_string("1/0"); psc_store_ans(); /* failed eval must not clobber Ans */
  if (strcmp(psc_eval_to_string("Ans"), "42") != 0) { failed++; puts("FAIL Ans after error"); }
  /* catalogues are well-formed enough to contain known entries */
  if (!strstr(psc_constants_json(), "\"symbol\":\"h\"") || !strstr(psc_units_json(), "\"id\":\"psi\"") || !strstr(psc_functions_json(), "\"name\":\"nCr\"")) { failed++; puts("FAIL catalogues"); }
  if (dump) fclose(dump);
  printf("native engine %s: %zu cases + 5 API checks, %d failed\n", psc_version(), PSC_NCASES, failed);
  return failed ? 1 : 0;
}
