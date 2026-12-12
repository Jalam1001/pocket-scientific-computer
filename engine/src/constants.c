/*
 * Mathematical and physical constants. SI-defining constants (2019 SI) are
 * exact; others use CODATA 2022 recommended values.
 */
#include "psc_internal.h"
#include <string.h>

static const psc_constant CONSTANTS[] = {
  {"pi",    "pi (π)",                         3.141592653589793,  "",              1},
  {"e",     "Euler's number",                 2.718281828459045,  "",              1},
  {"g",     "standard gravity",               9.80665,            "m/s²",          1},
  {"c",     "speed of light in vacuum",       299792458.0,        "m/s",           1},
  {"h",     "Planck constant",                6.62607015e-34,     "J·s",           1},
  {"hbar",  "reduced Planck constant ħ",      1.0545718176461565e-34, "J·s",       1},
  {"k",     "Boltzmann constant",             1.380649e-23,       "J/K",           1},
  {"R",     "molar gas constant",             8.31446261815324,   "J/(mol·K)",     1},
  {"NA",    "Avogadro constant",              6.02214076e23,      "1/mol",         1},
  {"qe",    "elementary charge",              1.602176634e-19,    "C",             1},
  {"F",     "Faraday constant",               96485.33212331001,  "C/mol",         1},
  {"sigma", "Stefan–Boltzmann constant",      5.670374419184429e-8, "W/(m²·K⁴)",   1},
  {"atm",   "standard atmosphere",            101325.0,           "Pa",            1},
  {"G",     "Newtonian constant of gravitation", 6.67430e-11,     "m³/(kg·s²)",    0},
  {"me",    "electron mass",                  9.1093837139e-31,   "kg",            0},
  {"mp",    "proton mass",                    1.67262192595e-27,  "kg",            0},
  {"eps0",  "vacuum electric permittivity",   8.8541878188e-12,   "F/m",           0},
  {"mu0",   "vacuum magnetic permeability",   1.25663706127e-6,   "N/A²",          0},
};
#define NCONST (int)(sizeof CONSTANTS / sizeof CONSTANTS[0])

const psc_constant *psc_find_constant(const char *name, size_t len) {
  for (int k = 0; k < NCONST; k++)
    if (strlen(CONSTANTS[k].symbol) == len && memcmp(CONSTANTS[k].symbol, name, len) == 0) return &CONSTANTS[k];
  return NULL;
}
const psc_constant *psc_constant_table(int *count) { *count = NCONST; return CONSTANTS; }
