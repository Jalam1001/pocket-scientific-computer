/*
 * Pocket Scientific Computer - computational engine public API (v0.2)
 * Pure C99 (with <complex.h>), no dynamic allocation. Shared by the native
 * tests and the WebAssembly build used by the website, PWA and Android APK.
 */
#ifndef PSC_ENGINE_H
#define PSC_ENGINE_H
#ifdef __cplusplus
extern "C" {
#endif

/* Error codes (1-6 unchanged since v0.1) */
#define PSC_OK              0
#define PSC_ERR_EMPTY       1  /* nothing to evaluate                     */
#define PSC_ERR_SYNTAX      2  /* invalid expression / unknown name       */
#define PSC_ERR_PAREN       3  /* mismatched parentheses                  */
#define PSC_ERR_DIV_ZERO    4  /* division by zero                        */
#define PSC_ERR_OVERFLOW    5  /* result too large                        */
#define PSC_ERR_TOO_COMPLEX 6  /* expression too long / nested too deeply */
#define PSC_ERR_DOMAIN      7  /* math domain error (ln 0, tan 90deg ...) */
#define PSC_ERR_ARGS        8  /* wrong number of function arguments      */
#define PSC_ERR_UNIT        9  /* unknown unit or incompatible units      */

#define PSC_MAX_INPUT 4096
#define PSC_MAX_DEPTH 200

/* Settings */
#define PSC_DEG 0
#define PSC_RAD 1
#define PSC_FMT_NORM 0
#define PSC_FMT_SCI  1
#define PSC_FMT_ENG  2
#define PSC_CPLX_RECT  0
#define PSC_CPLX_POLAR 1

void psc_set_angle_mode(int mode);           /* PSC_DEG (default) or PSC_RAD  */
int  psc_get_angle_mode(void);
void psc_set_display(int fmt, int digits);   /* digits 1..15 for SCI/ENG       */
void psc_set_complex_mode(int mode);         /* rectangular (default) / polar  */

/* v0.1 API (real results only; a complex result returns PSC_ERR_DOMAIN). */
int psc_eval(const char *expr, double *out, int *err_pos);
const char *psc_format(double value);        /* NORM format, 15 significant   */
const char *psc_error_message(int code);

/* Complex evaluation. */
int psc_eval_complex(const char *expr, double *re, double *im, int *err_pos);

/* String API used by the UI: formatted result (current display settings)
 * or an error message. Query details with the functions below. */
const char *psc_eval_to_string(const char *expr);
int psc_last_error(void);
int psc_last_error_pos(void);
const char *psc_last_error_detail(void);     /* specific message, e.g. "Unknown name 'x'" */
double psc_last_re(void);
double psc_last_im(void);
void psc_store_ans(void);                    /* last successful result -> Ans */

/* Unit conversion: evaluates value_expr (must be real) and converts it. */
const char *psc_convert_to_string(const char *value_expr, const char *from, const char *to);

/* Catalogues as JSON (static buffers). */
const char *psc_constants_json(void);
const char *psc_units_json(void);
const char *psc_functions_json(void);

const char *psc_version(void);

#ifdef __cplusplus
}
#endif
#endif
