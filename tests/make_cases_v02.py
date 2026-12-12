"""Generates tests/cases_v02.json. Expected values come from Python's own
math/cmath/statistics (an independent implementation) or exact analytical
values. Each case: e=expression, and one of
  v=[re, im] numeric (relative tolerance tol, default 1e-12; absolute 1e-15 when 0)
  x="exact display string"
  err=error code
optional: angle="rad" (default deg), fmt="sci:5"|"eng:6"|"polar", conv=[from,to]
"""
import math, cmath, json, statistics as S
D = math.pi / 180
cases = []
def v(e, val, tol=None, **kw):
    z = complex(val)
    c = {"e": e, "v": [z.real, z.imag]}
    if tol: c["tol"] = tol
    c.update(kw); cases.append(c)
def x(e, s, **kw): c = {"e": e, "x": s}; c.update(kw); cases.append(c)
def err(e, code, **kw): c = {"e": e, "err": code}; c.update(kw); cases.append(c)

# --- trigonometry, degrees (default) ---
v("sin(30)", 0.5); x("sin(90)", "1"); x("sin(180)", "0"); x("cos(90)", "0"); x("cos(180)", "-1")
v("cos(60)", 0.5); v("tan(45)", 1); v("tan(-45)", -1); v("sin(-30)", -0.5); v("sin(390)", 0.5)
x("tan(180)", "0"); err("tan(90)", 7); err("tan(-270)", 7); v("sin(1)", math.sin(D))
v("asin(0.5)", 30); v("acos(0.5)", 60); v("atan(1)", 45); v("acos(-1)", 180); v("asin(1)", 90)
v("asin(2)", cmath.asin(2) / D, tol=1e-10)
v("sin(30)^2+cos(30)^2", 1)
# --- trigonometry, radians ---
v("sin(pi/6)", 0.5, angle="rad"); v("cos(pi)", -1, angle="rad"); x("sin(pi)", "0", angle="rad")
v("tan(pi/4)", 1, angle="rad"); v("atan(1)", math.pi / 4, angle="rad"); v("asin(1)", math.pi / 2, angle="rad")
v("sin(1)", math.sin(1), angle="rad"); v("cos(2.5)", math.cos(2.5), angle="rad"); v("tan(1e-10)", 1e-10, angle="rad")
v("sin(1+i)", cmath.sin(1 + 1j), angle="rad"); v("acos(2)", cmath.acos(2), angle="rad", tol=1e-10)
# --- hyperbolic ---
v("sinh(1)", math.sinh(1)); v("cosh(0)", 1); v("tanh(0.5)", math.tanh(0.5)); v("cosh(2)", math.cosh(2))
v("asinh(1)", math.asinh(1)); v("acosh(2)", math.acosh(2)); v("atanh(0.5)", math.atanh(0.5))
err("atanh(1)", 7); err("atanh(-1)", 7); v("acosh(0.5)", cmath.acosh(0.5)); v("atanh(2)", cmath.atanh(2), tol=1e-10)
v("cosh(1)^2-sinh(1)^2", 1, tol=1e-14)
# --- logarithms / exponential ---
v("ln(e)", 1); x("ln(1)", "0"); v("log(1000)", 3); v("log(8,2)", 3); v("log(0.001)", -3); v("log(2,10)", math.log10(2))
v("log(81,3)", 4); v("log10(50)", math.log10(50)); v("log2(1024)", 10); err("ln(0)", 7); err("log(0)", 7); err("log(8,1)", 7)
v("ln(-1)", complex(0, math.pi)); v("exp(1)", math.e); v("exp(0)", 1); err("exp(710)", 5); v("ln(exp(2))", 2)
v("exp(-745)", math.exp(-745), tol=1e-3); v("e^2", math.e ** 2); v("exp(i*pi)", -1 + 0j)
# --- powers and roots ---
v("2^10", 1024); v("2^3^2", 512); v("-2^2", -4); v("(-2)^2", 4); v("2^-1", 0.5); v("2^0.5", math.sqrt(2))
v("0^0", 1); err("0^-1", 4); v("sqrt(16)", 4); v("sqrt(2)", math.sqrt(2)); v("sqrt(-4)", 2j); v("√(9)", 3)
v("cbrt(27)", 3); v("cbrt(-8)", -2); v("∛(64)", 4); v("root(32,5)", 2); v("root(-32,5)", -2); v("root(16,4)", 2)
err("root(16,0)", 7); v("(-8)^(1/3)", complex(1, math.sqrt(3)), tol=1e-12); v("3²", 9); v("2³", 8); v("4⁻¹", 0.25)
err("0⁻¹", 4); v("10^-3", 0.001); v("pow(2,8)", 256); v("1.0001^10000", 1.0001 ** 10000, tol=1e-10)
err("10^400", 5); v("(1+i)^2", 2j); v("i^2", -1)
# --- factorial, permutations, combinations ---
x("0!", "1"); x("5!", "120"); x("3!!", "720"); x("-3!", "-6"); v("170!", math.factorial(170), tol=1e-13)
err("171!", 5); err("(-1)!", 7); v("2.5!", math.gamma(3.5)); v("fact(10)", 3628800); err("i!", 7)
x("nPr(5,2)", "20"); x("nCr(5,2)", "10"); x("nCr(52,5)", "2598960"); err("nCr(5,6)", 7); err("nCr(5.5,2)", 7)
err("nPr(-1,0)", 7); v("nCr(1000,500)", math.comb(1000, 500), tol=1e-12); x("nPr(10,0)", "1"); x("nCr(10,0)", "1")
x("nCr(60,30)", "1.18264581564861e+17")
# --- abs, mod, reciprocal ---
v("abs(-5)", 5); v("abs(3+4i)", 5); v("abs(-2.5)", 2.5); v("mod(10,3)", 1); v("mod(-10,3)", 2); v("mod(10,-3)", -2)
v("mod(5.5,2)", 1.5); err("mod(1,0)", 4); err("mod(i,2)", 7); v("recip(4)", 0.25); err("recip(0)", 4); v("recip(2i)", -0.5j)
# --- scientific / engineering notation: input ---
v("1.5E3", 1500); v("2E-3", 0.002); v("6.02214076E23", 6.02214076e23); v("1e-300*1e-10", 1e-310, tol=1e-6)
# --- display formats ---
x("123456", "1.2346e+5", fmt="sci:5"); x("0.000123", "1.23e-4", fmt="sci:3"); x("1", "1.000e+0", fmt="sci:4")
x("12345", "12.345e+3", fmt="eng:6"); x("0.00012", "120e-6", fmt="eng:6"); x("1234567", "1.23457e+6", fmt="eng:6")
x("42", "42", fmt="eng:6"); x("999999", "1e+6", fmt="eng:3"); x("-0.0047", "-4.7e-3", fmt="eng:4")
x("1/3", "0.333333333333333"); x("2^60", "1.15292150460685e+18")
# --- complex arithmetic and representations ---
x("i*i", "-1"); x("(1+2i)*(3-i)", "5+5i"); v("(1+2i)/(3-4i)", (1 + 2j) / (3 - 4j)); x("(2+3i)-(1+i)", "1+2i")
x("conj(3+4i)", "3-4i"); v("re(3+4i)", 3); v("im(3+4i)", 4); v("arg(1+i)", 45); v("arg(-1)", 180); v("arg(i)", math.pi / 2, angle="rad")
err("arg(0)", 7); x("2∠90", "2i"); v("2∠30", complex(math.sqrt(3), 1)); v("polar(2,30)", complex(math.sqrt(3), 1))
v("1∠(pi/4)", cmath.rect(1, math.pi / 4), angle="rad"); x("sqrt(-1)", "i"); x("-i", "-i"); x("2-i", "2-i")
x("1+i", "1.4142135623731∠45", fmt="polar"); x("3+4i", "5∠53.130102354156", fmt="polar"); x("-2", "-2", fmt="polar")
x("3+4i", "5∠0.927295218001612", fmt="polar", angle="rad")
v("(3+4i)*(3-4i)", 25); v("exp(i*pi/2)", 1j); v("(1+i)^(1+i)", (1 + 1j) ** (1 + 1j), tol=1e-12); v("sqrt(3+4i)", 2 + 1j)
v("ln(i)", complex(0, math.pi / 2)); v("cos(i)", cmath.cos(1j), angle="rad"); err("2i∠30", 7)
# --- statistics ---
data = [2, 4, 4, 4, 5, 5, 7, 9]; ds = ",".join(map(str, data))
v("mean(1,2,3,4)", 2.5); v("median(3,1,2)", 2); v("median(4,1,3,2)", 2.5)
v("var(%s)" % ds, S.variance(data)); v("varp(%s)" % ds, S.pvariance(data)); v("stdev(%s)" % ds, S.stdev(data)); v("stdevp(%s)" % ds, 2)
v("sum(1,2,3)", 6); v("min(3,1,2)", 1); v("max(3,1,2)", 3); err("var(5)", 7); err("stdev(5)", 7); x("varp(5)", "0")
err("mean()", 8); err("mean(1,2i)", 7); v("mean(1,2,3)*2", 4); v("mean(1e9+1,1e9+2,1e9+3)", 1e9 + 2)
v("var(1e9+1,1e9+2,1e9+3)", 1.0, tol=1e-9); v("sum(1,i)", 1 + 1j)
# --- constants ---
v("pi", math.pi); v("π", math.pi); v("e", math.e); v("g", 9.80665); v("c", 299792458); v("h", 6.62607015e-34)
v("k", 1.380649e-23); v("R", 8.31446261815324); v("NA", 6.02214076e23); v("NA*k", 8.31446261815324, tol=1e-15)
v("qe", 1.602176634e-19); v("hbar", 6.62607015e-34 / (2 * math.pi)); v("2*pi", 2 * math.pi); v("Ans", 0)
# --- nesting and precedence ---
v("2+3*sin(30)^2", 2.75); v("sqrt(3^2+4^2)", 5); v("2*(3+4)^2/7", 14); v("cos(acos(0.3))", 0.3, tol=1e-14)
v("-sqrt(4)", -2); v("ln(e^3)/3", 1); v("((2+3)*(4-1))^2", 225); v("nCr(5,2)!", 3628800); v("-(2^2)!", -24)
v("abs(sin(-30))*4", 2); v("log(sqrt(10^4))", 2); v("2^-2^2", 2 ** -4); v("1+2∠90", 1 + 2j)
# --- invalid input ---
err("sin()", 8); err("sin(1,2)", 8); err("sin 30", 2); err("foo(1)", 2); v("pi(2)", 2 * math.pi); err("nCr(5)", 8)
err("log(1,2,3)", 8); err("1∠", 2); err("2^", 2); v("3!4", 24); v("2pi", 2 * math.pi); err("sin(", 2); err("sqrt", 2)
err("1,2", 2); err("E5", 2); v("Ans(1)", 0)
# --- unit conversions (value expression in e, conv=[from,to]) ---
def cv(val, f, t, exp_, tol=None):
    # conversions are reported to 12 significant digits
    c = {"e": str(val), "conv": [f, t], "v": [exp_, 0], "tol": tol or 1e-11}
    cases.append(c)
def cverr(val, f, t, code): cases.append({"e": str(val), "conv": [f, t], "err": code})
cv(1, "mi", "km", 1.609344); cv(1, "in", "cm", 2.54); cv(1, "ft", "m", 0.3048); cv(1, "nmi", "m", 1852); cv(1, "ly", "au", 9460730472580800 / 149597870700)
cv(1, "acre", "m2", 4046.8564224); cv(1, "ha", "acre", 1e4 / 4046.8564224); cv(1, "mi2", "km2", 2.589988110336)
cv(1, "gal", "L", 3.785411784); cv(1, "ft3", "L", 28.316846592); cv(1, "galuk", "gal", 4.54609 / 3.785411784)
cv(1, "lb", "kg", 0.45359237); cv(1, "kg", "lb", 1 / 0.45359237); cv(16, "oz", "lb", 1); cv(1, "t", "tonus", 1000 / 907.18474)
cv(1, "h", "s", 3600); cv(1, "yr", "d", 365.25); cv(90, "min", "h", 1.5)
cv(100, "C", "F", 212); cv(32, "F", "C", 0); cv(0, "C", "K", 273.15); cv(-40, "C", "F", -40); cv(0, "K", "F", -459.67)
cv(491.67, "Ra", "K", 273.15); cv(37, "C", "F", 98.6, tol=1e-13); x("1", "33.8", conv=["C", "F"]) if False else cases.append({"e": "1", "conv": ["C", "F"], "x": "33.8"})
cv(60, "mph", "km/h", 96.56064); cv(100, "km/h", "m/s", 100 / 3.6); cv(1, "kn", "km/h", 1.852)
cv(1, "g0", "m/s2", 9.80665); cv(1, "g0", "ft/s2", 9.80665 / 0.3048)
cv(1, "lbf", "N", 4.4482216152605); cv(1, "kgf", "N", 9.80665); cv(1, "N", "dyn", 1e5)
cv(1, "atm", "psi", 101325 / 6894.757293168361); cv(1, "bar", "kPa", 100); cv(760, "torr", "atm", 1); cv(1, "atm", "mmHg", 101325 / 133.322387415)
cv(1, "kWh", "J", 3.6e6); cv(1, "kcal", "kJ", 4.184); cv(1, "eV", "J", 1.602176634e-19); cv(1, "BTU", "J", 1055.05585262)
cv(1, "hp", "W", 745.6998715822702); cv(1, "kW", "PS", 1000 / 735.49875)
cv(1, "kHz", "Hz", 1000); cv(60, "rpm", "Hz", 1)
cv(180, "deg", "rad", math.pi); cv(1, "rev", "deg", 360); cv(100, "grad", "deg", 90); cv(1, "deg", "arcsec", 3600)
cv("2*pi", "rad", "rev", 1)
cverr(1, "m", "kg", 9); cverr(1, "m", "foo", 9); cverr("1+i", "m", "ft", 9); cverr("1/0", "m", "ft", 4)


# --- v0.2.2: tolerant input and implied multiplication ---
v("2pi", 2 * math.pi); v("2π", 2 * math.pi); v("2 pi", 2 * math.pi); v("3(4+1)", 15); v("(1+2)(3+4)", 21)
v("2sin(30)", 1); v("2√3", 2 * math.sqrt(3)); v("2sqrt(3)", 2 * math.sqrt(3)); v("√3", math.sqrt(3)); v("√ 16", 4)
v("sqrt 9", 3); v("∛8", 2); v("cbrt 27", 3); v("√3^2", 3); v("(1+2)π", 3 * math.pi); v("π(2)", 2 * math.pi)
v("2(3)(4)", 24); v("3!4", 24); v("(2)3", 6); v("2i", 2j); v("3i(1+i)", 3j * (1 + 1j)); v("2Ans", 0)
x("1/2pi", "1.5707963267949"); x("1/2(3+1)", "2"); x("6/2(1+2)", "9"); v("2pi^2", 2 * math.pi ** 2)
v("-2pi", -2 * math.pi); v("2^-1pi", 0.5 * math.pi)
# operators
v("2**10", 1024); v("2**3**2", 512); v("2**-1", 0.5); v("3·4", 12); v("3∗4", 12); v("3⋅4", 12); v("12∕4", 3)
v("5−3", 2); v("5–3", 2); v("5—3", 2); v("5‐3", 2); v("-3*-2", 6)
# prefixes, names
v("math.sin(30)", 0.5); v("math.sqrt(16)", 4); v("cmath.sqrt(16)", 4); v("np.pi", math.pi); v("numpy.e", math.e)
v("Math.cos(60)", 0.5); v("math.pi*2", 2 * math.pi); v("math.log(1000)", 3); v("math.log10(100)", 2); err("math.", 2)
# whitespace, newlines, trailing =, full-width
v("1 +\n2", 3); v("  ( 2 + 3 )\t* 4 \n", 20); x("2+3=", "5"); x("2+3 = ", "5"); err("2=3", 2)
v("１２＋３×２", 18); v("（１＋２）＾３", 27); v("１．５×２", 3); v("２（３＋１）", 8)
v("1\u00a0+\u00a02", 3)
# thousands separators
v("1,234.5+0.5", 1235); v("1,234,567", 1234567); v("12,345", 12345); v("1,234.5*2", 2469)
x("max(1,234)", "234"); x("mean(1,234)", "117.5"); v("2(1,000)", 2000); err("1,23", 2); err("1,2345", 2)
v("1 234", 234)  # space between digits is implied multiplication: 1*234
# errors point at the offending character
err("2 + $", 2); err("abc", 2); err("#", 2); err("@3", 2); err("√", 2); err("2 +", 2)

json.dump(cases, open("tests/cases_v02.json", "w"), indent=0, ensure_ascii=False)
print(len(cases), "cases")
