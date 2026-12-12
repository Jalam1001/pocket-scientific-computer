/* Internal declarations shared by the engine modules. */
#ifndef PSC_INTERNAL_H
#define PSC_INTERNAL_H
#include <complex.h>
#include <stddef.h>
#include "psc_engine.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define PSC_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define PSC_EXPORT
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef double complex cplx;
#ifndef CMPLX
#define CMPLX(x, y) ((double)(x) + I * (double)(y))
#endif

typedef struct {
  int err;
  int pos;
  char detail[160];
} psc_status;

void psc_fail(psc_status *st, int code, const char *fmt, ...);

/* settings (api.c) */
extern int psc_angle;      /* PSC_DEG / PSC_RAD */
extern int psc_fmt, psc_digits, psc_cplx_mode;
extern cplx psc_ans;

/* functions.c - registry of named functions; add new modules here */
typedef cplx (*psc_fn)(const cplx *args, int n, psc_status *st);
typedef struct {
  const char *name;
  int min_args, max_args;  /* max -1 = unlimited */
  psc_fn fn;
  const char *help;
} psc_function;
const psc_function *psc_find_function(const char *name, size_t len);
const psc_function *psc_function_table(int *count);
cplx psc_pow(cplx a, cplx b, psc_status *st);
cplx psc_factorial(cplx a, psc_status *st);
cplx psc_polar(double r, double theta, psc_status *st);
cplx psc_finish(cplx z, psc_status *st); /* overflow / nan checks */

/* constants.c */
typedef struct {
  const char *symbol, *name;
  double value;
  const char *unit;
  int exact; /* 1 = exact by SI definition / mathematical */
} psc_constant;
const psc_constant *psc_find_constant(const char *name, size_t len);
const psc_constant *psc_constant_table(int *count);

/* units.c */
int psc_convert(double v, const char *from, const char *to, double *out, psc_status *st);

/* parser.c */
cplx psc_parse(const char *expr, psc_status *st);

/* format.c */
const char *psc_format_real_mode(double v, int fmt, int digits, char *buf, size_t n);
const char *psc_format_value(cplx z, char *buf, size_t n);

/* v0.3 compiled programs (parser.c) */
#define PSC_MAX_INS 4096
enum { OP_NUM, OP_SYM, OP_ANS, OP_NEG, OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_POW, OP_ANGLE,
       OP_FACT, OP_SQ, OP_CUBE, OP_INV, OP_CALL };
typedef struct {
  unsigned char op, n;   /* opcode, argument count for OP_CALL */
  int pos;               /* byte offset in the source, for error messages */
  union { cplx v; const psc_function *f; int sym; } u;
} psc_ins;
typedef struct { psc_ins *code; int len, cap; } psc_prog;
int psc_compile(const char *expr, int graph, psc_prog *prog, psc_status *st);
cplx psc_run(const psc_ins *code, int len, psc_status *st);
int psc_is_reserved_var(const char *nm, size_t len);

/* graph.c - variable / parameter symbol table shared by all compiled functions */
#define PSC_MAX_SYMS 64
extern cplx psc_sym_vals[PSC_MAX_SYMS];
int psc_sym_intern(const char *name, size_t len);

#endif
