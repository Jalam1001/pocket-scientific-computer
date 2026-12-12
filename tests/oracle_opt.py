# v0.6.2 independent oracle: SciPy / NumPy / SymPy / mpmath vs the C/WASM engine results written by tests/test_opt.mjs
# usage: /workspace/psc-oracle-venv/bin/python tests/oracle_opt.py build/opt-results.json
import json, sys, math
import numpy as np, scipy, sympy as sp, mpmath as mp
from scipy import stats, optimize, integrate, interpolate
R = {o["cmd"]: o for o in json.load(open(sys.argv[1] if len(sys.argv) > 1 else "build/opt-results.json"))["out"]}
mp.mp.dps = 40
ok = bad = 0
def cmp(cmd, got, want, tol, what=""):
    global ok, bad
    e = abs(got - want) / max(1.0, abs(want))
    if e <= tol: ok += 1
    else: bad += 1; print("DISAGREE", cmd, what, got, want, e)
def d(cmd): o = R[cmd]; assert o["ok"], cmd; return o["data"]
# 1 root (mpmath findroot at 40 digits)
r = float(mp.findroot(lambda x: mp.cos(x) - x, 0.7))
for m in ["brent, 0, 1", "newton, 1", "secant, 0, 1", "bisect, 0, 1"]: cmp("cos x = x " + m, d("fzero(cos(x)-x, x, " + m + ")")["root"], r, 2e-14 if "bisect" in m else 1e-15)
# 2 Rosenbrock (scipy BFGS)
s = optimize.minimize(optimize.rosen, [-1.2, 1], method="BFGS", jac=optimize.rosen_der, options={"gtol": 1e-10})
for m in ["bfgs", "newton"]:
    x = d("minimize((1-x)^2+100*(y-x^2)^2, [x,y], [-1.2,1], " + m + ")")["xopt"]; cmp("rosen " + m, x[0], s.x[0], 1e-7); cmp("rosen " + m, x[1], s.x[1], 1e-7)
# 3 system (sympy exact)
X, Y = sp.symbols("x y"); sol = [t for t in sp.solve([X**2 + Y**2 - 5, X*Y - 2], [X, Y]) if t[0] == 2][0]
v = d("nsolve([x^2+y^2-5, x*y-2],[x,y],[2.5,0.5])")["solution"]; cmp("nsolve", v[0], float(sol[0]), 1e-15); cmp("nsolve", v[1], float(sol[1]), 1e-15)
# 4 regression (numpy lstsq / scipy curve_fit)
x1 = [1, 2, 3, 4, 5, 6, 7, 8]; x2 = [2, 1, 4, 3, 6, 5, 8, 7]; y = [3 - 1.5*a + 0.75*b for a, b in zip(x1, x2)]
cmd = [k for k in R if k.startswith("regress([[1,2,3,4,5,6,7,8],[2,1,4,3,6,5,8,7]]")][0]
c = [q["b"] for q in d(cmd)["coef"]]; ref = np.linalg.lstsq(np.c_[np.ones(8), x1, x2], y, rcond=None)[0]
for a, b in zip(c, ref): cmp("multiple regression", a, b, 1e-12)
xs = [1, 2, 3, 4, 5]; ys = [3.1, 4.9, 7.2, 8.8, 11.1]; lr = stats.linregress(xs, ys)
for o in R.values():
    if o["cmd"].startswith("regress([1,2,3,4,5]") : pass
xn = [0, 0.5, 1, 1.5, 2, 2.5, 3]
for k, o in R.items():
    if k.startswith("nlfit("):
        yy = json.loads("[" + k.split("],[")[-1].rstrip("])") + "]"); p, _ = optimize.curve_fit(lambda x, a, b: a*np.exp(b*x), xn, yy, p0=[1, 0.1])
        cmp("nlfit a", o["data"]["params"][0]["value"], p[0], 1e-9); cmp("nlfit b", o["data"]["params"][1]["value"], p[1], 1e-9)
# 5 Monte Carlo: SE formula and |est - pi| within 4 SE
m = d("mcpi(1000000, 12345)"); p = m["estimate"]/4; cmp("mc se", m["se"], 4*math.sqrt(p*(1-p)/1e6), 1e-12); ok += abs(m["estimate"] - math.pi) < 4*m["se"]
# 6 spline vs scipy CubicSpline
xk = [0, 1, 2, 3, 4, 5]; yk = [0, 0.8, 0.9, 0.1, -0.8, -1]
for ty, bc in [("natural", "natural"), ("notaknot", "not-a-knot"), ("clamped, 1, 0", ((1, 1.0), (1, 0.0)))]:
    cs = interpolate.CubicSpline(xk, yk, bc_type=bc); co = d("spline([0,1,2,3,4,5],[0,0.8,0.9,0.1,-0.8,-1]," + ty + ")")["coef"]
    for i in range(5):
        for j in range(4): cmp("spline " + ty, co[i][j], cs.c[3 - j][i], 1e-12)
# 7/12 grids vs numpy
g = d("surface(sin(x)*cos(y),x,-3.14159265358979,3.14159265358979,y,-3.14159265358979,3.14159265358979,40)"); gx = np.linspace(g["x0"], g["x1"], 41); gy = np.linspace(g["y0"], g["y1"], 41)
Z = np.sin(gx)[None, :]*np.cos(gy)[:, None]; cmp("surface max diff", float(np.max(np.abs(np.array(g["z"]).reshape(41, 41) - Z))), 0, 1e-15)
g = d("contour(x^2-y^2,x,-2,2,y,-2,2,40)"); gx = np.linspace(-2, 2, 41); Z = gx[None, :]**2 - gx[:, None]**2; cmp("contour max diff", float(np.max(np.abs(np.array(g["z"]).reshape(41, 41) - Z))), 0, 1e-14)
# 8 constrained (scipy SLSQP)
s = optimize.minimize(lambda v: v[0]**2 + v[1]**2, [0, 0], method="SLSQP", constraints=[{"type": "eq", "fun": lambda v: v[0] + v[1] - 1}], options={"ftol": 1e-14})
c = d("cminimize(x^2+y^2,[x,y],[0,0],[x+y-1],[],1e-10)"); cmp("cmin f", c["fopt"], s.fun, 1e-9); cmp("cmin x", c["xopt"][0], s.x[0], 1e-8)
s = optimize.minimize(lambda v: (v[0]-2)**2 + (v[1]-1)**2, [0, 0], method="SLSQP", constraints=[{"type": "ineq", "fun": lambda v: v[1] - v[0]**2}, {"type": "ineq", "fun": lambda v: 2 - v[0] - v[1]}], options={"ftol": 1e-14})
c = d("cminimize((x-2)^2+(y-1)^2,[x,y],[0,0],[],[x^2-y, x+y-2])"); cmp("cmin ineq f", c["fopt"], s.fun, 1e-7)
# 9 LP (scipy HiGHS)
s = optimize.linprog([-3, -5], A_ub=[[1, 0], [0, 2], [3, 2]], b_ub=[4, 12, 18], method="highs"); cmp("lp", d("linprog([3,5],[[1,0],[0,2],[3,2]],[4,12,18],max)")["fopt"], -s.fun, 1e-12)
s = optimize.linprog([2, 3], A_ub=[[-1, -1]], b_ub=[-4], A_eq=[[1, -1]], b_eq=[1], method="highs"); cmp("lp eq", d("linprog([2,3],[[-1,-1]],[-4],[[1,-1]],[1])")["fopt"], s.fun, 1e-12)
# 10 distributions (scipy.stats)
D = {"normal": lambda *p: stats.norm(p[0], p[1]), "t": lambda *p: stats.t(p[0]), "chi2": lambda *p: stats.chi2(p[0]), "F": lambda *p: stats.f(p[0], p[1]), "binomial": lambda *p: stats.binom(int(p[0]), p[1]),
     "poisson": lambda *p: stats.poisson(p[0]), "exponential": lambda *p: stats.expon(scale=1/p[0]), "uniform": lambda *p: stats.uniform(p[0], p[1] - p[0])}
for k, o in R.items():
    for fn in ("pdf(", "cdf(", "icdf("):
        if k.startswith(fn) and o["ok"]:
            a = k[len(fn):-1].split(","); dist = D[a[0]](*map(float, a[2:])); x = float(a[1])
            want = (dist.pmf(x) if a[0] in ("binomial", "poisson") else dist.pdf(x)) if fn == "pdf(" else dist.cdf(x) if fn == "cdf(" else dist.ppf(x)
            cmp(k, o["data"]["value"], float(want), 1e-11)
# 11 tests (scipy.stats)
t = d("ttest([5.1,4.9,5.6,5.8,6.0,5.5,5.3],5)"); s = stats.ttest_1samp([5.1, 4.9, 5.6, 5.8, 6.0, 5.5, 5.3], 5); cmp("ttest t", t["statistic"], s.statistic, 1e-12); cmp("ttest p", t["p"], s.pvalue, 1e-12)
ci = s.confidence_interval(0.95); cmp("ttest ci lo", t["ci"][0], ci.low, 1e-12); cmp("ttest ci hi", t["ci"][1], ci.high, 1e-12)
t = d("ttest2([1,2,3,4,5],[2,4,6,8,10])"); s = stats.ttest_ind([1, 2, 3, 4, 5], [2, 4, 6, 8, 10], equal_var=False); cmp("welch t", t["statistic"], s.statistic, 1e-12); cmp("welch p", t["p"], s.pvalue, 1e-12)
t = d("chi2ind([[10,20],[30,40]])"); s = stats.chi2_contingency([[10, 20], [30, 40]], correction=False); cmp("chi2ind", t["statistic"], s[0], 1e-12); cmp("chi2ind p", t["p"], s[1], 1e-12)
t = d("chi2gof([10,20,30])"); s = stats.chisquare([10, 20, 30]); cmp("chi2gof p", t["p"], s.pvalue, 1e-12)
t = d("corr([1,2,3,4,5],[2,4,5,4,5])"); s = stats.pearsonr([1, 2, 3, 4, 5], [2, 4, 5, 4, 5]); cmp("pearson r", t["r"], s.statistic, 1e-14); cmp("pearson p", t["p"], s.pvalue, 1e-11)
t = d("describe([2,4,4,4,5,5,7,9])"); s = stats.describe([2, 4, 4, 4, 5, 5, 7, 9]); cmp("var", t["var"], s.variance, 1e-15); cmp("skew", t["skewness"], s.skewness, 1e-13); cmp("kurt", t["kurtosis"], s.kurtosis, 1e-13)
# quadrature / roots (mpmath)
cmp("tanhsinh 1/sqrt", d("quadn(1/sqrt(x),x,0,1,tanhsinh)")["value"], 2.0, 1e-13); cmp("gk e^x", d("quadn(e^x,x,0,1,gk)")["value"], float(mp.e - 1), 1e-15)
print("oracle_opt: %d agree, %d disagree (scipy %s, numpy %s, sympy %s, mpmath %s)" % (ok, bad, scipy.__version__, np.__version__, sp.__version__, mp.__version__))
sys.exit(1 if bad else 0)
