/*
 * Unit conversion. Each unit maps to the SI base unit of its category:
 *   SI = (value + offset) * factor        value = SI / factor - offset
 * offset is non-zero only for temperature (affine scales).
 * US customary volumes; international foot/pound; thermochemical calorie;
 * International Table BTU; mechanical horsepower; Julian year.
 */
#include "psc_internal.h"
#include <math.h>
#include <string.h>

typedef struct { const char *id, *label, *category; double factor, offset; } unit_t;

static const unit_t UNITS[] = {
  /* length (m) */
  {"m", "metre (m)", "length", 1, 0}, {"km", "kilometre (km)", "length", 1000, 0}, {"cm", "centimetre (cm)", "length", 0.01, 0},
  {"mm", "millimetre (mm)", "length", 0.001, 0}, {"um", "micrometre (µm)", "length", 1e-6, 0}, {"nm", "nanometre (nm)", "length", 1e-9, 0},
  {"in", "inch (in)", "length", 0.0254, 0}, {"ft", "foot (ft)", "length", 0.3048, 0}, {"yd", "yard (yd)", "length", 0.9144, 0},
  {"mi", "mile (mi)", "length", 1609.344, 0}, {"nmi", "nautical mile (nmi)", "length", 1852, 0},
  {"au", "astronomical unit (au)", "length", 149597870700.0, 0}, {"ly", "light-year (ly)", "length", 9460730472580800.0, 0},
  /* area (m²) */
  {"m2", "square metre (m²)", "area", 1, 0}, {"km2", "square kilometre (km²)", "area", 1e6, 0}, {"cm2", "square centimetre (cm²)", "area", 1e-4, 0},
  {"mm2", "square millimetre (mm²)", "area", 1e-6, 0}, {"ha", "hectare (ha)", "area", 1e4, 0}, {"acre", "acre", "area", 4046.8564224, 0},
  {"ft2", "square foot (ft²)", "area", 0.09290304, 0}, {"in2", "square inch (in²)", "area", 0.00064516, 0},
  {"yd2", "square yard (yd²)", "area", 0.83612736, 0}, {"mi2", "square mile (mi²)", "area", 2589988.110336, 0},
  /* volume (m³) */
  {"m3", "cubic metre (m³)", "volume", 1, 0}, {"L", "litre (L)", "volume", 0.001, 0}, {"mL", "millilitre (mL)", "volume", 1e-6, 0},
  {"cm3", "cubic centimetre (cm³)", "volume", 1e-6, 0}, {"ft3", "cubic foot (ft³)", "volume", 0.028316846592, 0},
  {"in3", "cubic inch (in³)", "volume", 1.6387064e-5, 0}, {"gal", "US gallon (gal)", "volume", 3.785411784e-3, 0},
  {"qt", "US quart (qt)", "volume", 9.46352946e-4, 0}, {"floz", "US fluid ounce (fl oz)", "volume", 2.95735295625e-5, 0},
  {"galuk", "imperial gallon (gal UK)", "volume", 4.54609e-3, 0},
  /* mass (kg) */
  {"kg", "kilogram (kg)", "mass", 1, 0}, {"g", "gram (g)", "mass", 0.001, 0}, {"mg", "milligram (mg)", "mass", 1e-6, 0},
  {"t", "tonne (t)", "mass", 1000, 0}, {"lb", "pound (lb)", "mass", 0.45359237, 0}, {"oz", "ounce (oz)", "mass", 0.028349523125, 0},
  {"st", "stone (st)", "mass", 6.35029318, 0}, {"slug", "slug", "mass", 14.593902937206364, 0}, {"tonus", "US short ton", "mass", 907.18474, 0},
  /* time (s) */
  {"s", "second (s)", "time", 1, 0}, {"ms", "millisecond (ms)", "time", 1e-3, 0}, {"us", "microsecond (µs)", "time", 1e-6, 0},
  {"min", "minute (min)", "time", 60, 0}, {"h", "hour (h)", "time", 3600, 0}, {"d", "day (d)", "time", 86400, 0},
  {"wk", "week (wk)", "time", 604800, 0}, {"yr", "Julian year (yr)", "time", 31557600, 0},
  /* temperature (K) - affine */
  {"K", "kelvin (K)", "temperature", 1, 0}, {"C", "degree Celsius (°C)", "temperature", 1, 273.15},
  {"F", "degree Fahrenheit (°F)", "temperature", 5.0 / 9.0, 459.67}, {"Ra", "degree Rankine (°R)", "temperature", 5.0 / 9.0, 0},
  /* velocity (m/s) */
  {"m/s", "metre per second (m/s)", "velocity", 1, 0}, {"km/h", "kilometre per hour (km/h)", "velocity", 1 / 3.6, 0},
  {"mph", "mile per hour (mph)", "velocity", 0.44704, 0}, {"ft/s", "foot per second (ft/s)", "velocity", 0.3048, 0},
  {"kn", "knot (kn)", "velocity", 1852.0 / 3600.0, 0},
  /* acceleration (m/s²) */
  {"m/s2", "metre per second squared (m/s²)", "acceleration", 1, 0}, {"ft/s2", "foot per second squared (ft/s²)", "acceleration", 0.3048, 0},
  {"g0", "standard gravity (g)", "acceleration", 9.80665, 0}, {"Gal", "gal (cm/s²)", "acceleration", 0.01, 0},
  /* force (N) */
  {"N", "newton (N)", "force", 1, 0}, {"kN", "kilonewton (kN)", "force", 1000, 0}, {"dyn", "dyne (dyn)", "force", 1e-5, 0},
  {"lbf", "pound-force (lbf)", "force", 4.4482216152605, 0}, {"kgf", "kilogram-force (kgf)", "force", 9.80665, 0},
  /* pressure (Pa) */
  {"Pa", "pascal (Pa)", "pressure", 1, 0}, {"kPa", "kilopascal (kPa)", "pressure", 1000, 0}, {"MPa", "megapascal (MPa)", "pressure", 1e6, 0},
  {"bar", "bar", "pressure", 1e5, 0}, {"atm", "standard atmosphere (atm)", "pressure", 101325, 0},
  {"psi", "pound per square inch (psi)", "pressure", 6894.757293168361, 0}, {"mmHg", "millimetre of mercury (mmHg)", "pressure", 133.322387415, 0},
  {"inHg", "inch of mercury (inHg)", "pressure", 3386.388640341, 0}, {"torr", "torr", "pressure", 101325.0 / 760.0, 0},
  /* energy (J) */
  {"J", "joule (J)", "energy", 1, 0}, {"kJ", "kilojoule (kJ)", "energy", 1000, 0}, {"MJ", "megajoule (MJ)", "energy", 1e6, 0},
  {"cal", "calorie (cal, thermochemical)", "energy", 4.184, 0}, {"kcal", "kilocalorie (kcal)", "energy", 4184, 0},
  {"Wh", "watt-hour (Wh)", "energy", 3600, 0}, {"kWh", "kilowatt-hour (kWh)", "energy", 3.6e6, 0},
  {"eV", "electronvolt (eV)", "energy", 1.602176634e-19, 0}, {"BTU", "British thermal unit (BTU, IT)", "energy", 1055.05585262, 0},
  {"ftlbf", "foot-pound force (ft·lbf)", "energy", 1.3558179483314004, 0}, {"erg", "erg", "energy", 1e-7, 0},
  /* power (W) */
  {"W", "watt (W)", "power", 1, 0}, {"kW", "kilowatt (kW)", "power", 1000, 0}, {"MW", "megawatt (MW)", "power", 1e6, 0},
  {"hp", "horsepower (hp, mechanical)", "power", 745.6998715822702, 0}, {"PS", "metric horsepower (PS)", "power", 735.49875, 0},
  {"BTU/h", "BTU per hour (BTU/h)", "power", 0.2930710701722222, 0},
  /* frequency (Hz) */
  {"Hz", "hertz (Hz)", "frequency", 1, 0}, {"kHz", "kilohertz (kHz)", "frequency", 1e3, 0}, {"MHz", "megahertz (MHz)", "frequency", 1e6, 0},
  {"GHz", "gigahertz (GHz)", "frequency", 1e9, 0}, {"rpm", "revolutions per minute (rpm)", "frequency", 1.0 / 60.0, 0},
  /* angle (rad) */
  {"rad", "radian (rad)", "angle", 1, 0}, {"deg", "degree (°)", "angle", M_PI / 180.0, 0}, {"grad", "gradian (grad)", "angle", M_PI / 200.0, 0},
  {"arcmin", "arcminute (′)", "angle", M_PI / 10800.0, 0}, {"arcsec", "arcsecond (″)", "angle", M_PI / 648000.0, 0}, {"rev", "revolution (rev)", "angle", 2 * M_PI, 0},
};
#define NUNITS (int)(sizeof UNITS / sizeof UNITS[0])

static const unit_t *find_unit(const char *id) {
  for (int k = 0; k < NUNITS; k++) if (strcmp(UNITS[k].id, id) == 0) return &UNITS[k];
  return NULL;
}

int psc_convert(double v, const char *from, const char *to, double *out, psc_status *st) {
  const unit_t *a = find_unit(from ? from : ""), *b = find_unit(to ? to : "");
  if (!a || !b) { psc_fail(st, PSC_ERR_UNIT, "Unknown unit '%s'", !a ? (from ? from : "") : (to ? to : "")); return st->err; }
  if (strcmp(a->category, b->category) != 0) { psc_fail(st, PSC_ERR_UNIT, "Cannot convert %s to %s", a->category, b->category); return st->err; }
  if (a == b) { *out = v; return 0; }
  double si = (v + a->offset) * a->factor;
  double r = si / b->factor - b->offset;
  if (fabs(r) < 1e-12 * (fabs(v) + fabs(a->offset) + 1) && (a->offset || b->offset)) r = 0; /* e.g. 32 F -> 0 C */
  if (!isfinite(r)) { psc_fail(st, PSC_ERR_OVERFLOW, "Result too large"); return st->err; }
  *out = r == 0 ? 0.0 : r;
  return 0;
}

/* JSON catalogue for the UI (built once) */
#include <stdio.h>
const char *psc_units_json_impl(char *buf, size_t n) {
  size_t o = 0; const char *cat = NULL;
  o += (size_t)snprintf(buf + o, n - o, "[");
  for (int k = 0; k < NUNITS && o < n; k++) {
    if (!cat || strcmp(cat, UNITS[k].category) != 0) {
      if (cat) o += (size_t)snprintf(buf + o, n - o, "]},");
      cat = UNITS[k].category;
      o += (size_t)snprintf(buf + o, n - o, "{\"category\":\"%s\",\"units\":[", cat);
    } else o += (size_t)snprintf(buf + o, n - o, ",");
    o += (size_t)snprintf(buf + o, n - o, "{\"id\":\"%s\",\"label\":\"%s\"}", UNITS[k].id, UNITS[k].label);
  }
  if (o < n) snprintf(buf + o, n - o, "]}]");
  return buf;
}
