#!/usr/bin/env python3
"""v0.6.1 independent-oracle check for linear algebra, ODE/PDE, transforms and signals (test time only, never shipped).
Compares build/num-results.json (written by tests/test_num.mjs) with NumPy / SciPy / SymPy / mpmath.
usage: python3 tests/oracle_num.py build/num-results.json   (needs: pip install numpy scipy sympy mpmath)"""
import json, sys, re
import numpy as np, scipy, scipy.linalg as sl, scipy.signal as ss, scipy.integrate as si, sympy as sp, mpmath as mp
R = {r["cmd"]: r for r in json.load(open(sys.argv[1] if len(sys.argv) > 1 else "build/num-results.json"))}
def mat(d): return np.array([[complex(v[0], v[1]) if isinstance(v, list) else v for v in row] for row in d])
def lst(d): return np.array(d["re"]) + 1j * np.array(d["im"])
def num_after(text, key): return float(re.search(re.escape(key) + r" = (-?[0-9.e+-]+)", text).group(1))
def close(a, b, tol): a, b = np.asarray(a), np.asarray(b); return a.shape == b.shape and np.max(np.abs(a - b)) <= tol * max(1, np.max(np.abs(b)))
t, s, x, w = sp.symbols('t s x w', real=True)
def sym_eq(text, expr):
    e = sp.sympify(text.replace('^', '**').replace('e**', 'E**'), locals={'t': t, 's': s, 'w': w, 'x': x, 'E': sp.E, 'pi': sp.pi, 'abs': sp.Abs})
    return sp.simplify(e - expr) == 0
A9 = np.array([[4, 7, 2], [3, 6, 1], [2, 5, 3]], float)
def ivp(f, y0, t1, ts=None): return si.solve_ivp(f, (0, t1), y0, method="DOP853", rtol=1e-13, atol=1e-13)
C = {
 "eig([[2,-1,0],[-1,2,-1],[0,-1,2]])": lambda r: close(mat(r["data"]["values"]).real.ravel(), np.linalg.eigvalsh([[2, -1, 0], [-1, 2, -1], [0, -1, 2]]), 1e-13) and close(np.sort(mat(r["data"]["values"]).real.ravel()), [2 - 2 ** .5, 2, 2 + 2 ** .5], 1e-13),
 "svd([[1,2],[3,4],[5,6]])": lambda r: close(mat(r["data"]["s"]).real.ravel(), np.linalg.svd([[1, 2], [3, 4], [5, 6]], compute_uv=False), 1e-13) and np.allclose(mat(r["data"]["U"]) @ np.diag(mat(r["data"]["s"]).real.ravel()) @ mat(r["data"]["V"]).T, [[1, 2], [3, 4], [5, 6]], atol=1e-13),
 "odesolve([v,-0.4*v-4*x],[x,v],t,[1,0],0,20,rk45,1e-10,e^(-t/5)*(cos(sqrt(99)*t/5)+sin(sqrt(99)*t/5)/sqrt(99)))": lambda r: close([r["data"]["ys"][0][-1], r["data"]["ys"][1][-1]], ivp(lambda t_, y: [y[1], -0.4 * y[1] - 4 * y[0]], [1, 0], 20).y[:, -1], 1e-8),
 "odesolve([x-0.5*x*y,-0.75*y+0.25*x*y],[x,y],t,[4,2],0,30,rk45,1e-10,0.25*x-0.75*ln(x)+0.5*y-ln(y))": lambda r: close([r["data"]["ys"][0][-1], r["data"]["ys"][1][-1]], ivp(lambda t_, y: [y[0] - 0.5 * y[0] * y[1], -0.75 * y[1] + 0.25 * y[0] * y[1]], [4, 2], 30).y[:, -1], 1e-7),
 "heat(1,1,0.1,sin(pi*x),x,t,50,200,e^(-pi^2*t)*sin(pi*x))": lambda r: close(r["data"]["snaps"][-1]["u"], np.exp(-np.pi ** 2 * 0.1) * np.sin(np.pi * np.array(r["data"]["x"])), 5e-4),
 "laplace(e^(-2*t)*sin(3*t),t,s)": lambda r: sym_eq(r["text"], sp.laplace_transform(sp.exp(-2 * t) * sp.sin(3 * t), t, s, noconds=True)),
 "invlaplace(3/((s+2)^2+9),s,t)": lambda r: sym_eq(r["text"], sp.inverse_laplace_transform(3 / ((s + 2) ** 2 + 9), s, sp.Symbol('t', positive=True)).subs(sp.Symbol('t', positive=True), t).subs(sp.Heaviside(t), 1)),
 "spectrum(sin(2*pi*50*t)+0.5*sin(2*pi*120*t),t,1000,1000)": lambda r: (lambda X: sorted(np.argsort(np.abs(X[:500]))[-2:].tolist()) == [50, 120] and close([p[1] for p in r["data"]["peaks"]], [2 * abs(X[50]) / 1000, 2 * abs(X[120]) / 1000], 1e-12))(np.fft.fft(np.sin(2 * np.pi * 50 * np.arange(1000) / 1000) + 0.5 * np.sin(2 * np.pi * 120 * np.arange(1000) / 1000))),
 "inv([[4,7,2],[3,6,1],[2,5,3]])": lambda r: close(mat(r["data"]["matrix"]).real, np.linalg.inv(A9), 1e-14),
 "linsolve([[4,7,2],[3,6,1],[2,5,3]],[1,2,3])": lambda r: close(mat(r["data"]["matrix"]).real.ravel(), np.linalg.solve(A9, [1, 2, 3]), 1e-14),
 "bvp(1.5*y^2,[y,yp],x,0,1,4,1,200,4/(1+x)^2)": lambda r: (lambda sol: close(r["data"]["ys"][0], sol.sol(np.array(r["data"]["x"]))[0], 3e-5))(si.solve_bvp(lambda xx, y: np.vstack([y[1], 1.5 * y[0] ** 2]), lambda ya, yb: [ya[0] - 4, yb[0] - 1], np.linspace(0, 1, 50), np.vstack([4 / (1 + np.linspace(0, 1, 50)) ** 2, -8 / (1 + np.linspace(0, 1, 50)) ** 3]), tol=1e-10)),
 "det([[1,2],[3,4]])": lambda r: abs(float(r["text"]) - np.linalg.det([[1, 2], [3, 4]])) < 1e-13,
 "rank([[1,2],[2,4]])": lambda r: int(r["text"]) == np.linalg.matrix_rank([[1, 2], [2, 4]]),
 "cond([[1,2],[3,4]])": lambda r: abs(float(r["text"]) - np.linalg.cond([[1, 2], [3, 4]])) < 1e-9,
 "pinv([[1,2],[2,4]])": lambda r: close(mat(r["data"]["matrix"]).real, np.linalg.pinv([[1, 2], [2, 4]]), 1e-13),
 "expm([[0,1],[-1,0]])": lambda r: close(mat(r["data"]["matrix"]).real, sl.expm([[0, 1], [-1, 0]]), 1e-14),
 "lstsq([[1,1],[1,2],[1,3]],[1,2,2])": lambda r: close(mat(r["data"]["matrix"]).real.ravel(), np.linalg.lstsq([[1, 1], [1, 2], [1, 3]], [1, 2, 2], rcond=None)[0], 1e-13),
 "qr([[1,2],[3,4],[5,6]])": lambda r: close(np.abs(mat(r["data"]["R"]).real), np.abs(np.linalg.qr([[1, 2], [3, 4], [5, 6]], mode="complete")[1]), 1e-13),
 "chol([[4,2],[2,3]])": lambda r: close(mat(r["data"]["L"]).real, np.linalg.cholesky([[4, 2], [2, 3]]), 1e-14),
 "lu([[1,2],[3,4]])": lambda r: close(mat(r["data"]["U"]).real, sl.lu([[1, 2], [3, 4]])[2], 1e-14),
 "eigvals([[0,-1],[1,0]])": lambda r: close(np.sort_complex(mat(r["data"]["values"]).ravel()), np.sort_complex(np.linalg.eigvals([[0, -1], [1, 0]])), 1e-13),
 "eigvals([[0,1],[-2,-3]])": lambda r: close(np.sort(mat(r["data"]["values"]).real.ravel()), np.sort(np.linalg.eigvals([[0, 1], [-2, -3]]).real), 1e-13),
 "inv([[1,i],[0,2]])": lambda r: close(mat(r["data"]["matrix"]), np.linalg.inv(np.array([[1, 1j], [0, 2]])), 1e-14),
 "mpow([[1,1],[1,0]],10)": lambda r: close(mat(r["data"]["matrix"]).real, np.linalg.matrix_power(np.array([[1, 1], [1, 0]]), 10), 0),
 "cross([1,0,0],[0,1,0])": lambda r: close(mat(r["data"]["matrix"]).real.ravel(), np.cross([1, 0, 0], [0, 1, 0]), 0),
 "odesolve(-2*y,y,t,1,0,1,rk4,0.01,e^(-2*t))": lambda r: abs(r["data"]["ys"][0][-1] - np.exp(-2)) < 1e-9,
 "odesolve(-1000*(y-cos(t)),y,t,0,0,1,bdf2,0.01)": lambda r: abs(r["data"]["ys"][0][-1] - si.solve_ivp(lambda t_, y: -1000 * (y - np.cos(t_)), (0, 1), [0], method="Radau", rtol=1e-12, atol=1e-12).y[0, -1]) < 1e-4,
 "dsolve([1,3,2],t,[0,1])": lambda r: sym_eq(r["text"], sp.dsolve(sp.Function('y')(t).diff(t, 2) + 3 * sp.Function('y')(t).diff(t) + 2 * sp.Function('y')(t), ics={sp.Function('y')(0): 0, sp.Function('y')(t).diff(t).subs(t, 0): 1}).rhs),
 "dsolve([1,2/5,4],t,[1,0])": lambda r: sym_eq(r["text"], sp.dsolve(sp.Function('y')(t).diff(t, 2) + sp.Rational(2, 5) * sp.Function('y')(t).diff(t) + 4 * sp.Function('y')(t), ics={sp.Function('y')(0): 1, sp.Function('y')(t).diff(t).subs(t, 0): 0}).rhs),
 "laplace(t^2*e^t,t,s)": lambda r: sym_eq(r["text"], sp.laplace_transform(t ** 2 * sp.exp(t), t, s, noconds=True)),
 "laplace(cos(2*t)+3,t,s)": lambda r: sym_eq(r["text"], sp.laplace_transform(sp.cos(2 * t) + 3, t, s, noconds=True)),
 "invlaplace((s+1)/(s*(s+2)^2),s,t)": lambda r: sym_eq(r["text"], sp.inverse_laplace_transform((s + 1) / (s * (s + 2) ** 2), s, sp.Symbol('t', positive=True)).subs(sp.Symbol('t', positive=True), t).subs(sp.Heaviside(t), 1)),
 "invlaplace(1/(s^2+2),s,t)": lambda r: abs(float(sp.sympify(r["text"].replace('^', '**').replace('e**', 'E**')).subs(sp.Symbol('t'), 0.7)) - float(sp.sin(sp.sqrt(2) * 0.7) / sp.sqrt(2))) < 1e-12,
 "fourier(e^(-t^2/2),t,w)": lambda r: abs(float(sp.sympify(r["text"].replace('^', '**').replace('e**', 'E**')).subs(sp.Symbol('w'), 1.3)) - si.quad(lambda tt: np.exp(-tt * tt / 2) * np.cos(1.3 * tt), -np.inf, np.inf)[0]) < 1e-9,
 "fourier(e^(-3*abs(t)),t,w)": lambda r: abs(float(sp.sympify(r["text"].replace('^', '**')).subs(sp.Symbol('w'), 1.3)) - si.quad(lambda tt: np.exp(-3 * abs(tt)) * np.cos(1.3 * tt), -np.inf, np.inf)[0]) < 1e-8,
 "ifourier(1/(w^2+4),w,t)": lambda r: abs(float(sp.sympify(r["text"].replace('^', '**').replace('e**', 'E**'), locals={'abs': sp.Abs}).subs(sp.Symbol('t'), 0.9)) - 2 * si.quad(lambda ww: 1 / (ww * ww + 4), 0, np.inf, weight='cos', wvar=0.9)[0] / (2 * np.pi)) < 1e-7,
 "fourierseries(x,x,pi,5)": lambda r: close(r["data"]["b"][1:], [2 * (-1) ** (k + 1) / k for k in range(1, 6)], 1e-10),
 "fft([1,2,3,4,0,0,0,0])": lambda r: close(lst(r["data"]["X"]), np.fft.fft([1, 2, 3, 4, 0, 0, 0, 0]), 1e-13),
 "fft([1,2,3,4,5,6])": lambda r: close(lst(r["data"]["X"]), np.fft.fft([1, 2, 3, 4, 5, 6]), 1e-13),
 "dft([1,2,3,4,5,6])": lambda r: close(lst(r["data"]["X"]), np.fft.fft([1, 2, 3, 4, 5, 6]), 1e-13),
 "ifft([10,-2+2*i,-2,-2-2*i])": lambda r: close(lst(r["data"]["X"]), np.fft.ifft([10, -2 + 2j, -2, -2 - 2j]), 1e-14),
 "convolve([1,2,3],[0,1,0.5])": lambda r: close(lst(r["data"]["y"]), np.convolve([1, 2, 3], [0, 1, 0.5]), 1e-15),
 "xcorr([1,2,3],[1,1])": lambda r: close(lst(r["data"]["y"]), np.correlate([1, 2, 3], [1, 1], "full"), 1e-15),
 "filter([1],[1,-0.5],[1,0,0,0])": lambda r: close(lst(r["data"]["y"]), ss.lfilter([1], [1, -0.5], [1, 0, 0, 0]), 1e-15),
 "fir(5,100,1000)": lambda r: close(lst(r["data"]["h"]), ss.firwin(5, 100, fs=1000, window="hamming"), 1e-12),
 "butter2(100,1000)": lambda r: close(lst(r["data"]["b"]), ss.butter(2, 100, fs=1000)[0], 1e-12) and close(lst(r["data"]["a"]), ss.butter(2, 100, fs=1000)[1], 1e-12),
 "freqz([0.2,0.2,0.2,0.2,0.2],[1],64,1000)": lambda r: close(r["data"]["ys"][0], 20 * np.log10(np.abs(ss.freqz([0.2] * 5, [1], worN=np.linspace(0, np.pi, 64))[1]) + 1e-300), 1e-9),
 "prod(1+1/k^2,k,1,inf)": lambda r: abs(float(r["text"]) - float(mp.nprod(lambda k: 1 + 1 / k ** 2, [1, mp.inf]))) <= r["err"],
 "bvp(-y,[y,yp],x,0,pi/2,0,1,100,sin(x))": lambda r: close(r["data"]["ys"][0], np.sin(r["data"]["x"]), 1e-5),
}
n = ok = 0
for cmd, f in C.items():
    r = R.get(cmd)
    if not r or not r.get("ok"): print("MISSING", cmd); n += 1; continue
    n += 1
    try: good = bool(f(r))
    except Exception as e: print("ERROR", cmd, e); good = False
    ok += good
    if not good: print("MISMATCH", cmd, (r.get("text") or "")[:120])
print("oracle-num (NumPy %s, SciPy %s, SymPy %s, mpmath %s): %d compared, %d agree, %d disagree" % (np.__version__, scipy.__version__, sp.__version__, mp.__version__, n, ok, n - ok))
sys.exit(0 if ok == n else 1)
