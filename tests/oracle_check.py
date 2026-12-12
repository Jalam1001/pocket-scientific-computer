#!/usr/bin/env python3
"""v0.6 independent-oracle check (test time only, never shipped).
Compares the C/WASM engine results written by tests/test_adv.mjs against SymPy/mpmath.
usage: python3 tests/oracle_check.py build/adv-results.json   (needs: pip install sympy mpmath)"""
import json, sys, re
import sympy as sp, mpmath as mp
x, y, z, k, p, q = sp.symbols('x y z k p q')
I_, oo, pi, E = sp.I, sp.oo, sp.pi, sp.E
def V(*a): return list(a)
O = {
 "integrate(x^2*e^(3*x), x)": lambda: sp.integrate(x**2*sp.exp(3*x), x),
 "diff(e^(-2*x)*sin(3*x), x, 4)": lambda: sp.diff(sp.exp(-2*x)*sp.sin(3*x), x, 4),
 "integrate(x^3/(e^x-1), x, 0, inf)": lambda: sp.pi**4/15 if abs(mp.quad(lambda t: t**3/mp.expm1(t), [0, mp.inf]) - mp.pi**4/15) < 1e-12 else None,
 "limit(sin(x)/x, x, 0)": lambda: sp.limit(sp.sin(x)/x, x, 0),
 "taylor(e^x*cos(x), x, 0, 8)": lambda: sp.series(sp.exp(x)*sp.cos(x), x, 0, 9).removeO(),
 "grad(x^2*y+y*z^3, [x, y, z])": lambda: [sp.diff(x**2*y+y*z**3, v) for v in (x, y, z)],
 "jacobian([x^2*y, 5*x+sin(y)], [x, y])": lambda: sp.Matrix([x**2*y, 5*x+sp.sin(y)]).jacobian([x, y]).tolist(),
 "hessian(x^3+x*y^2+y^4, [x, y])": lambda: sp.hessian(x**3+x*y**2+y**4, (x, y)).tolist(),
 "gamma(1/2)": lambda: sp.gamma(sp.Rational(1, 2)),
 "integrate(integrate(x*y, y, 0, x), x, 0, 1)": lambda: sp.integrate(x*y, (y, 0, x), (x, 0, 1)),
 "integrate(integrate(integrate(1, z, 0, 1-x-y), y, 0, 1-x), x, 0, 1)": lambda: sp.integrate(1, (z, 0, 1-x-y), (y, 0, 1-x), (x, 0, 1)),
 "integrate(integrate(x^2+y^2, x, 0, 1), y, 0, 1)": lambda: sp.integrate(x**2+y**2, (x, 0, 1), (y, 0, 1)),
 "factor(x^3-6*x^2+11*x-6)": lambda: sp.factor(x**3-6*x**2+11*x-6),
 "expand((x+1)^3)": lambda: sp.expand((x+1)**3),
 "apart((3*x+5)/(x^2-1), x)": lambda: sp.apart((3*x+5)/(x**2-1), x),
 "simplify((x^2-1)/(x-1))": lambda: sp.cancel((x**2-1)/(x-1)),
 "simplify(sin(x)^2+cos(x)^2)": lambda: sp.simplify(sp.sin(x)**2+sp.cos(x)**2),
 "gcd(x^2-1, x^2-2*x+1)": lambda: sp.gcd(x**2-1, x**2-2*x+1),
 "solve([2*x+y=5, x-y=1], [x, y])": lambda: sp.solve([2*x+y-5, x-y-1], [x, y]),
 "solve(x^3-6*x^2+11*x-6=0, x)": lambda: sp.solve(x**3-6*x**2+11*x-6, x),
 "subs(x^2+y, x, 3)": lambda: (x**2+y).subs(x, 3),
 "simplify((1+2*i)/(3-4*i))": lambda: sp.simplify((1+2*sp.I)/(3-4*sp.I)),
 "re((1+2*i)^2)": lambda: sp.re((1+2*sp.I)**2),
 "conj(3+4*i)": lambda: sp.conjugate(3+4*sp.I),
 "diff(x^5, x, 3)": lambda: sp.diff(x**5, x, 3),
 "idiff(x^2+y^2-1, y, x)": lambda: sp.idiff(x**2+y**2-1, y, x),
 "curl([y, -x, z], [x, y, z])": lambda: [sp.diff(z, y)-sp.diff(-x, z), sp.diff(y, z)-sp.diff(z, x), sp.diff(-x, x)-sp.diff(y, y)],
 "div([x^2, y^2, z^2], [x, y, z])": lambda: 2*x+2*y+2*z,
 "laplacian(x^2+y^2+z^2, [x, y, z])": lambda: sum(sp.diff(x**2+y**2+z**2, v, 2) for v in (x, y, z)),
 "integrate(1/(x^2+2*x+5), x)": lambda: sp.integrate(1/(x**2+2*x+5), x),
 "integrate(e^(-x^2), x, -inf, inf)": lambda: sp.integrate(sp.exp(-x**2), (x, -oo, oo)),
 "nderiv(sin(x), x, 1)": lambda: sp.cos(1),
 "limit(1/x, x, 0, 1)": lambda: sp.limit(1/x, x, 0, '+'),
 "limit(1/x, x, 0, -1)": lambda: sp.limit(1/x, x, 0, '-'),
 "limit(x*sin(1/x), x, inf)": lambda: sp.limit(x*sp.sin(1/x), x, oo),
 "sum(1/k^2, k, 1, inf)": lambda: sp.summation(1/k**2, (k, 1, oo)),
 "sum(1/2^k, k, 0, inf)": lambda: sp.summation(1/2**k, (k, 0, oo)),
 "sum(k^2, k, 1, 10)": lambda: sp.summation(k**2, (k, 1, 10)),
 "prod(1+1/k^2, k, 1, inf)": lambda: sp.sinh(sp.pi)/sp.pi,
 "zeta(3)": lambda: sp.zeta(3), "zeta(-1)": lambda: sp.zeta(-1), "beta(2, 3)": lambda: sp.beta(2, 3),
 "erf(0.5)": lambda: sp.erf(sp.Rational(1, 2)), "erfc(0.5)": lambda: sp.erfc(sp.Rational(1, 2)),
 "besselj(0, 2.5)": lambda: mp.besselj(0, 2.5), "bessely(1, 2)": lambda: mp.bessely(1, 2), "besseli(1, 1)": lambda: mp.besseli(1, 1), "besselk(0, 1)": lambda: mp.besselk(0, 1),
 "ellipk(0.5)": lambda: mp.ellipk(0.5), "ellipe(0.5)": lambda: mp.ellipe(0.5), "hyp2f1(1, 1, 2, 0.5)": lambda: mp.hyp2f1(1, 1, 2, 0.5),
 "legendre(3, x)": lambda: sp.legendre(3, x), "hermite(3, x)": lambda: sp.hermite(3, x), "laguerre(2, x)": lambda: sp.laguerre(2, x), "chebyshevt(4, x)": lambda: sp.chebyshevt(4, x),
 "isprime(1000000007)": lambda: int(sp.isprime(1000000007)), "factorint(600851475143)": lambda: sp.Mul(*[b**e for b, e in sp.factorint(600851475143).items()], evaluate=False),
 "gcd(84, 36)": lambda: sp.gcd(84, 36), "lcm(4, 6)": lambda: sp.lcm(4, 6), "powmod(2, 100, 1000000007)": lambda: pow(2, 100, 1000000007), "invmod(3, 11)": lambda: sp.mod_inverse(3, 11),
 "binomial(50, 25)": lambda: sp.binomial(50, 25), "factorial(30)": lambda: sp.factorial(30), "fib(100)": lambda: sp.fibonacci(100), "seq(k^2, k, 1, 6)": lambda: [i*i for i in range(1, 7)],
 "truthtable(implies(p, q), [p, q])": lambda: "; ".join("%d%d->%d" % (a, b, int(bool(sp.Implies(a, b)))) for a in (0, 1) for b in (0, 1)),
}
def P(t):
    t = t.strip()
    if t.endswith("+C"): t = t[:-2]
    t = re.sub(r'(\d)i\b', r'\1*I', t)
    t = t.replace('^', '**').replace('inf', 'oo').replace('ln(', 'log(').replace('abs(', 'Abs(')
    t = re.sub(r'\be\*\*', 'E**', t); t = re.sub(r'\bi\b', 'I', t)
    if ' = ' in t:
        return [dict((sp.Symbol(a.split('=')[0].strip()), sp.sympify(a.split('=')[1])) for a in part.split(',')) for part in t.split(';')]
    if t.startswith('['): t = t.replace('[', '(').replace(']', ')')
    return sp.sympify(t, locals={'E': E, 'I': I_, 'pi': pi, 'oo': oo, 'zeta': sp.zeta, 'x': x, 'y': y, 'z': z})
def same(a, b, cmd):
    if isinstance(b, str): return a == b
    if isinstance(b, (list, tuple)) and b and isinstance(b[0], (list, tuple)): b = tuple(tuple(r) for r in b)
    elif isinstance(b, list): b = tuple(b)
    if isinstance(b, dict): b = [b]
    if isinstance(a, list) and isinstance(b, list): return all(sp.simplify(a[0][s] - b[0][s]) == 0 for s in b[0])
    if isinstance(a, tuple) and isinstance(b, tuple):
        return len(a) == len(b) and all(same(u, v, cmd) for u, v in zip(a, b))
    if sp.sympify(a) == sp.sympify(b): return True
    d = sp.simplify(sp.sympify(a) - sp.sympify(b))
    if "integrate(" in cmd and d.free_symbols and ", x)" in cmd: return sp.simplify(sp.diff(d, x)) == 0  # antiderivatives agree up to a constant
    return d == 0
res = json.load(open(sys.argv[1] if len(sys.argv) > 1 else "build/adv-results.json"))
n = ok = 0; exact_n = num_n = 0
for r in res:
    cmd = r["cmd"]
    if cmd not in O or not r.get("ok"): continue
    want = O[cmd](); n += 1; good = False
    try:
        if isinstance(want, (mp.mpf, float)) or (r.get("numeric") and not isinstance(want, (list, str))):
            wv = complex(sp.N(want, 30)) if not isinstance(want, mp.mpf) else float(want); num_n += 1
            good = abs(r["approx"] - wv.real if isinstance(wv, complex) else r["approx"] - wv) <= (1e-7 if cmd.startswith("prod") else 1e-9) * max(1, abs(wv))
        elif isinstance(want, str): exact_n += 1; good = r["text"] == want
        elif cmd.startswith("solve(x^3"): exact_n += 1; good = sorted(int(v) for v in r["text"].split(",")) == sorted(want)
        else:
            exact_n += 1; good = same(P(r["text"]), want, cmd)
            if isinstance(r.get("approx"), (int, float)) and not isinstance(want, (list, tuple, dict)):
                good = good and abs(r["approx"] - float(sp.N(want, 20))) <= 1e-12 * max(1, abs(float(sp.N(want, 20))))
    except Exception as e:
        print("ERROR", cmd, e)
    ok += good
    if not good: print("MISMATCH", cmd, "engine:", r.get("text"), "oracle:", want)
print("oracle (SymPy %s, mpmath %s): %d compared, %d agree, %d disagree (%d exact/symbolic, %d numeric)" % (sp.__version__, mp.__version__, n, ok, n - ok, exact_n, num_n))
sys.exit(0 if ok == n else 1)
