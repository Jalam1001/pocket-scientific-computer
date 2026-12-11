/* Native correctness tests for the C engine (same cases as the WASM tests). */
#include <stdio.h>
#include <string.h>
#include "psc_engine.h"
#include "test_cases.h"

int main(void) {
  int failed = 0;
  for (size_t i = 0; i < PSC_NCASES; i++) {
    const psc_case *c = &PSC_CASES[i];
    char got[96];
    double v = 0;
    int err = psc_eval(c->expr, &v, NULL);
    if (err) snprintf(got, sizeof got, "ERR:%d", err);
    else snprintf(got, sizeof got, "%s", psc_format(v));
    /* The string API must agree with the numeric API */
    const char *s = psc_eval_to_string(c->expr);
    int consistent = err ? (psc_last_error() == err && strcmp(s, psc_error_message(err)) == 0)
                         : (psc_last_error() == 0 && strcmp(s, got) == 0);
    if (strcmp(got, c->expect) != 0 || !consistent) {
      printf("FAIL  %-40.40s expected %-20s got %s\n", c->expr, c->expect, got);
      failed++;
    }
  }
  printf("native engine %s: %zu cases, %d failed\n", psc_version(), PSC_NCASES, failed);
  return failed ? 1 : 0;
}
