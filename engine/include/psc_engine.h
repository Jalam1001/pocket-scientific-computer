/*
 * Pocket Scientific Computer - computational engine
 * Version 0.1: barebone arithmetic evaluator.
 *
 * Shared by every delivery format (native tests, WebAssembly for the
 * website / PWA / Android APK). Pure C99, no dynamic allocation.
 */
#ifndef PSC_ENGINE_H
#define PSC_ENGINE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Error codes returned by psc_eval / psc_last_error */
#define PSC_OK              0
#define PSC_ERR_EMPTY       1  /* nothing to evaluate               */
#define PSC_ERR_SYNTAX      2  /* invalid / incomplete expression   */
#define PSC_ERR_PAREN       3  /* mismatched parentheses            */
#define PSC_ERR_DIV_ZERO    4  /* division by zero                  */
#define PSC_ERR_OVERFLOW    5  /* result is too large (inf / nan)   */
#define PSC_ERR_TOO_COMPLEX 6  /* expression too long / too deep    */

#define PSC_MAX_INPUT 4096
#define PSC_MAX_DEPTH 200

/* Evaluate an expression. Returns PSC_OK and stores the value in *out,
 * or returns an error code. *err_pos (optional) receives the byte offset
 * of the error in the input. */
int psc_eval(const char *expr, double *out, int *err_pos);

/* Format a number for display: up to 15 significant digits, no trailing
 * zeros, no negative zero. Returns a pointer to a static buffer. */
const char *psc_format(double value);

/* Human-readable message for an error code (static string). */
const char *psc_error_message(int code);

/* Convenience entry point used by the WebAssembly UI: evaluates the
 * expression and returns either the formatted result or the error
 * message. Call psc_last_error() to tell which. Static buffer. */
const char *psc_eval_to_string(const char *expr);
int psc_last_error(void);
int psc_last_error_pos(void);

/* Engine version string, e.g. "0.1.0". */
const char *psc_version(void);

#ifdef __cplusplus
}
#endif
#endif
