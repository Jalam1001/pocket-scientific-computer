// v0.6.1/v0.6.2 workspaces: 11 areas (calculator, algebra, calculus, linear algebra, differential equations, transforms & signals, numerical methods, optimization, statistics, discrete maths, visualization).
// UI only: builds a computational-syntax command from structured fields, runs it in the C/WASM engine
// (in a Web Worker so it can be cancelled), renders the LaTeX result with KaTeX, plots returned data and exports CSV.
import { drawContour, drawVfield, drawSurface, drawHist } from "./viz.js";
import { parseLatex, toExpr } from "./psc-math.js";
const $ = (id) => document.getElementById(id);
export function texToExpr(v) { // LaTeX in a field -> computational syntax (parsed by the existing LaTeX front end; never evaluated)
  v = String(v); if (!/\\[A-Za-z]/.test(v)) return v; const d = parseLatex(v.replace(/^\$+|\$+$/g, "")); return toExpr(d.root); }
export function csvColumns(text) { // CSV/pasted numbers -> numeric columns (text parsing only)
  const rows = String(text).split(/\r?\n/).map((l) => l.trim()).filter(Boolean).map((l) => l.split(/[,;\t ]+/).filter(Boolean));
  const num = (s) => /^[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?$/.test(s);
  const body = rows.filter((r) => r.every(num)); const nc = Math.max(0, ...body.map((r) => r.length));
  return Array.from({ length: nc }, (_, k) => body.map((r) => r[k]).filter((v) => v !== undefined)); }
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
export function matText(s) { // "1 2; 3 4" or rows on lines -> [[1,2],[3,4]] (text reshaping only, no evaluation)
  s = String(s).trim(); if (!s || s.startsWith("[")) return s;
  const rows = s.split(/[;\n]+/).map((r) => r.trim()).filter(Boolean).map((r) => r.split(/[\s,]+/).filter(Boolean));
  return rows.length === 1 ? "[" + rows[0].join(",") + "]" : "[" + rows.map((r) => "[" + r.join(",") + "]").join(",") + "]";
}
const listText = (s) => { s = String(s).trim(); return s.startsWith("[") ? s : "[" + s.split(/[\s,]+/).filter(Boolean).join(",") + "]"; };
export function odeSystem(eqText) { // lines like  x'' = -0.4*x' - 4*x   ->  states, rhs (x' -> xd, x'' -> xdd)
  const lines = String(eqText).split(/[\n;]+/).map((l) => l.trim()).filter(Boolean), eqs = [];
  for (const l of lines) { const m = /^([A-Za-z]\w*)('+)\s*=\s*(.+)$/.exec(l); if (!m) throw new Error("Write each equation as  y' = f(t, y, ...)  or  y'' = ..."); eqs.push({ v: m[1], k: m[2].length, rhs: m[3] }); }
  const name = (v, j) => v + "d".repeat(j);
  const sub = (e) => e.replace(/([A-Za-z]\w*)('+)/g, (_, v, p) => name(v, p.length));
  const states = [], rhs = [];
  for (const q of eqs) { for (let j = 0; j < q.k; j++) { states.push(name(q.v, j)); rhs.push(j < q.k - 1 ? name(q.v, j + 1) : "(" + sub(q.rhs) + ")"); } }
  return { states, rhs };
}
const T = {
  matrix: { ws: "la", label: "Matrix operation", fields: [["op", "Operation", "eig", ["eig", "eigvals", "det", "inv", "rank", "trace", "transpose", "ctranspose", "lu", "qr", "chol", "svd", "expm", "pinv", "cond", "norm", "mmul", "madd", "msub", "mpow", "linsolve", "lstsq", "dot", "cross"]], ["A", "A (rows ; or [[..],[..]])", "[[2,-1,0],[-1,2,-1],[0,-1,2]]", "area"], ["B", "B / b / power (when needed)", "", "area"]],
    build: (f) => { const two = ["mmul", "madd", "msub", "linsolve", "lstsq", "dot", "cross"].includes(f.op); if (two && !f.B.trim()) throw new Error("This operation needs B"); return f.op + "(" + matText(f.A) + (two ? ", " + matText(f.B) : f.op === "mpow" ? ", " + (f.B.trim() || "2") : "") + ")"; } },
  ivp: { ws: "de", label: "ODE initial value problem", fields: [["eq", "Equations (y' = ..., y'' = ...)", "x'' = -0.4*x' - 4*x", "area"], ["y0", "Initial values (state order shown below)", "1, 0"], ["t0", "t start", "0"], ["t1", "t end", "20"], ["m", "Method", "rk45", ["rk45", "rk4", "heun", "euler", "beuler", "bdf2"]], ["h", "Step h (fixed) or tolerance (rk45)", "1e-10"], ["ref", "Exact first state or invariant H (optional)", "e^(-t/5)*(cos(sqrt(99)*t/5)+sin(sqrt(99)*t/5)/sqrt(99))"]],
    build: (f) => { const s = odeSystem(f.eq); return "odesolve([" + s.rhs.join(", ") + "], [" + s.states.join(", ") + "], t, " + listText(f.y0) + ", " + f.t0 + ", " + f.t1 + ", " + f.m + ", " + f.h + (f.ref.trim() ? ", " + f.ref : "") + ")"; },
    hint: (f) => { try { return "States: " + odeSystem(f.eq).states.join(", ") + " (xd means x')"; } catch (e) { return e.message; } } },
  dsolve: { ws: "de", label: "Exact solution: a y'' + b y' + c y = d", fields: [["co", "Coefficients [a, b, c] or [a, b]", "1, 2/5, 4"], ["ic", "y(0), y'(0)", "1, 0"], ["d", "Constant forcing d", "0"]],
    build: (f) => "dsolve(" + listText(f.co) + ", t, " + listText(f.ic) + ", " + (f.d || "0") + ")" },
  bvp: { ws: "de", label: "Boundary value problem y'' = f(x, y, yp)", fields: [["f", "f(x, y, yp)", "1.5*y^2"], ["a", "a", "0"], ["b", "b", "1"], ["ya", "y(a)", "4"], ["yb", "y(b)", "1"], ["n", "Intervals", "200"], ["ex", "Exact y(x) (optional)", "4/(1+x)^2"]],
    build: (f) => "bvp(" + f.f + ", [y, yp], x, " + [f.a, f.b, f.ya, f.yb, f.n].join(", ") + (f.ex.trim() ? ", " + f.ex : "") + ")" },
  heat: { ws: "de", label: "Heat equation u_t = α u_xx (u = 0 at ends)", fields: [["al", "α", "1"], ["L", "Length L", "1"], ["T", "Duration T", "0.1"], ["f", "u(x, 0)", "sin(pi*x)"], ["nx", "nx", "50"], ["nt", "nt", "200"], ["ex", "Exact u(x, t) (optional)", "e^(-pi^2*t)*sin(pi*x)"]],
    build: (f) => "heat(" + [f.al, f.L, f.T, f.f, "x", "t", f.nx, f.nt].join(", ") + (f.ex.trim() ? ", " + f.ex : "") + ")" },
  wave: { ws: "de", label: "Wave equation u_tt = c² u_xx (fixed ends)", fields: [["c", "c", "1"], ["L", "Length L", "1"], ["T", "Duration T", "0.5"], ["f", "u(x, 0)", "sin(pi*x)"], ["g", "u_t(x, 0)", "0"], ["nx", "nx", "100"], ["nt", "nt", "100"], ["ex", "Exact (optional)", "sin(pi*x)*cos(pi*t)"]],
    build: (f) => "wave(" + [f.c, f.L, f.T, f.f, f.g, "x", "t", f.nx, f.nt].join(", ") + (f.ex.trim() ? ", " + f.ex : "") + ")" },
  lap2: { ws: "de", label: "Laplace equation on the unit square", fields: [["top", "u(x, 1)", "sin(pi*x)"], ["bot", "u(x, 0)", "0"], ["left", "u(0, y)", "0"], ["right", "u(1, y)", "0"], ["n", "Grid n", "40"], ["ex", "Exact (optional)", "sin(pi*x)*sinh(pi*y)/sinh(pi)"]],
    build: (f) => "laplace2d(" + [f.top, f.bot, f.left, f.right, "x", "y", f.n].join(", ") + (f.ex.trim() ? ", " + f.ex : "") + ")" },
  lap: { ws: "tr", label: "Laplace transform F(s) = L{f(t)}", fields: [["f", "f(t)", "e^(-2*t)*sin(3*t)"]], build: (f) => "laplace(" + f.f + ", t, s)" },
  ilap: { ws: "tr", label: "Inverse Laplace transform", fields: [["F", "F(s)", "3/((s+2)^2+9)"]], build: (f) => "invlaplace(" + f.F + ", s, t)" },
  four: { ws: "tr", label: "Fourier transform F(ω)", fields: [["f", "f(t)", "e^(-t^2/2)"]], build: (f) => "fourier(" + f.f + ", t, w)" },
  ifour: { ws: "tr", label: "Inverse Fourier transform f(t)", fields: [["F", "F(w)", "1/(w^2+4)"]], build: (f) => "ifourier(" + f.F + ", w, t)" },
  fser: { ws: "tr", label: "Fourier series on [-L, L]", fields: [["f", "f(x)", "x"], ["L", "L", "pi"], ["n", "Terms", "8"]], build: (f) => "fourierseries(" + f.f + ", x, " + f.L + ", " + f.n + ")" },
  spec: { ws: "sp", label: "Frequency spectrum of a signal", fields: [["x", "x(t)", "sin(2*pi*50*t)+0.5*sin(2*pi*120*t)"], ["fs", "Sampling rate (Hz)", "1000"], ["n", "Samples", "1000"]], build: (f) => "spectrum(" + f.x + ", t, " + f.fs + ", " + f.n + ")" },
  fft: { ws: "sp", label: "FFT / inverse FFT / DFT of a list", fields: [["op", "Transform", "fft", ["fft", "ifft", "dft"]], ["x", "Samples", "1, 2, 3, 4, 0, 0, 0, 0", "area"]], build: (f) => f.op + "(" + listText(f.x) + ")" },
  conv: { ws: "sp", label: "Convolution / correlation", fields: [["op", "Operation", "convolve", ["convolve", "xcorr"]], ["a", "a", "1, 2, 3"], ["b", "b", "0, 1, 0.5"]], build: (f) => f.op + "(" + listText(f.a) + ", " + listText(f.b) + ")" },
  filt: { ws: "sp", label: "Digital filter y = filter(b, a, x)", fields: [["b", "b (numerator)", "1"], ["a", "a (denominator)", "1, -0.5"], ["x", "x", "1, 0, 0, 0, 0, 0, 0, 0", "area"]], build: (f) => "filter(" + listText(f.b) + ", " + listText(f.a) + ", " + listText(f.x) + ")" },
  fir: { ws: "sp", label: "FIR design (windowed sinc)", fields: [["n", "Taps", "31"], ["fc", "Cutoff (Hz)", "100"], ["fs", "Sampling rate (Hz)", "1000"], ["t", "Type", "lowpass", ["lowpass", "highpass"]]], build: (f) => "fir(" + [f.n, f.fc, f.fs, f.t].join(", ") + ")" },
  butter: { ws: "sp", label: "2nd-order Butterworth IIR low-pass", fields: [["fc", "Cutoff (Hz)", "100"], ["fs", "Sampling rate (Hz)", "1000"]], build: (f) => "butter2(" + f.fc + ", " + f.fs + ")" },
  freqz: { ws: "sp", label: "Frequency response |H(f)|", fields: [["b", "b", "0.0674552738891, 0.134910547778, 0.0674552738891"], ["a", "a", "1, -1.14298050254, 0.412801598096"], ["n", "Points", "256"], ["fs", "Sampling rate", "1000"]], build: (f) => "freqz(" + listText(f.b) + ", " + listText(f.a) + ", " + f.n + ", " + f.fs + ")" },
  // ---- v0.6.2 ----
  calc: { ws: "calc", label: "Evaluate an expression (exact + decimal)", fields: [["e", "Expression (LaTeX or plain)", "sqrt(2)*sin(pi/4)+3^2", "area"]], build: (f) => f.e },
  simp: { ws: "cas", label: "Algebra: simplify / factor / expand / apart", fields: [["op", "Operation", "factor", ["simplify", "factor", "expand", "apart", "together", "cancel"]], ["e", "Expression", "x^3-6*x^2+11*x-6", "area"]], build: (f) => f.op + "(" + f.e + ")" },
  solve: { ws: "cas", label: "Solve an equation or system", fields: [["e", "Equation(s)", "x^2-5*x+6=0"], ["v", "Unknown(s)", "x"]], build: (f) => "solve(" + f.e + ", " + f.v + ")" },
  diff: { ws: "cal", label: "Derivative d/dx", fields: [["e", "f(x)", "x^3*sin(x)"], ["v", "Variable", "x"]], build: (f) => "diff(" + f.e + ", " + f.v + ")" },
  integ: { ws: "cal", label: "Integral (indefinite or definite)", fields: [["e", "f(x)", "x^2*e^(-x)"], ["v", "Variable", "x"], ["a", "Lower (blank = indefinite)", "0"], ["b", "Upper", "inf"]], build: (f) => "integrate(" + f.e + ", " + f.v + (f.a.trim() ? ", " + f.a + ", " + f.b : "") + ")" },
  lim: { ws: "cal", label: "Limit", fields: [["e", "f(x)", "sin(x)/x"], ["v", "Variable", "x"], ["a", "Point", "0"]], build: (f) => "limit(" + f.e + ", " + f.v + ", " + f.a + ")" },
  ser: { ws: "cal", label: "Taylor series", fields: [["e", "f(x)", "e^x*cos(x)"], ["v", "Variable", "x"], ["a", "About", "0"], ["n", "Order", "6"]], build: (f) => "series(" + [f.e, f.v, f.a, f.n].join(", ") + ")" },
  root: { ws: "num", label: "Root of f(x) = 0 (bisection / Newton / secant / Brent)", fields: [["f", "f(x)", "cos(x)-x"], ["m", "Method", "brent", ["brent", "bisect", "newton", "secant"]], ["a", "a (or x0 for Newton)", "0"], ["b", "b (or x1 for secant)", "1"], ["tol", "Tolerance", "1e-14"], ["it", "Max iterations", "100"]],
    build: (f) => "fzero(" + f.f + ", x, " + f.m + ", " + f.a + (f.m === "newton" ? "" : ", " + f.b) + ", " + f.tol + ", " + f.it + ")" },
  proots: { ws: "num", label: "Polynomial roots (all complex roots)", fields: [["c", "Coefficients a_n … a_0", "1, -6, 11, -6"]], build: (f) => "proots(" + listText(f.c) + ")" },
  nsys: { ws: "num", label: "Nonlinear system (damped Newton)", fields: [["f", "Equations (one per line, = allowed)", "x^2 + y^2 = 5\nx*y = 2", "area"], ["v", "Unknowns", "x, y"], ["x0", "Start", "2.5, 0.5"], ["tol", "Tolerance", "1e-12"]],
    build: (f) => "nsolve([" + f.f.split(/\n+/).map((s) => s.trim()).filter(Boolean).join(", ") + "], " + listText(f.v) + ", " + listText(f.x0) + ", " + f.tol + ")" },
  quad: { ws: "num", label: "Numerical integration (Gauss–Kronrod / tanh-sinh / Simpson)", fields: [["f", "f(x)", "1/sqrt(x)"], ["a", "a", "0"], ["b", "b", "1"], ["m", "Method", "tanhsinh", ["tanhsinh", "gk", "simpson"]], ["t", "Tol (or Simpson panels)", "1e-12"]], build: (f) => "quadn(" + [f.f, "x", f.a, f.b, f.m, f.t].join(", ") + ")" },
  interp: { ws: "num", label: "Polynomial interpolation", fields: [["x", "x values", "0, 1, 2, 3"], ["y", "y values", "1, 3, 11, 31"], ["x0", "Evaluate at (optional)", "1.5"]], build: (f) => "interp(" + listText(f.x) + ", " + listText(f.y) + (f.x0.trim() ? ", " + f.x0 : "") + ")", csv: ["x", "y"] },
  spline: { ws: "num", label: "Cubic spline (natural / clamped / not-a-knot)", fields: [["x", "Knots x", "0, 1, 2, 3, 4, 5"], ["y", "Values y", "0, 0.8, 0.9, 0.1, -0.8, -1"], ["t", "End conditions", "natural", ["natural", "notaknot", "clamped"]], ["s", "Clamped end slopes s0, sn", "1, 0"], ["x0", "Evaluate at (optional)", "2.5"]],
    build: (f) => "spline(" + listText(f.x) + ", " + listText(f.y) + ", " + f.t + (f.t === "clamped" ? ", " + f.s : "") + (f.x0.trim() ? ", " + f.x0 : "") + ")", csv: ["x", "y"] },
  min1: { ws: "opt", label: "1-D minimisation on [a, b]", fields: [["f", "f(x)", "x^4 - 3*x^2 + x"], ["a", "a", "0"], ["b", "b", "2"], ["m", "Method", "brent", ["brent", "golden"]]], build: (f) => "fminbnd(" + [f.f, "x", f.a, f.b, f.m].join(", ") + ")" },
  minim: { ws: "opt", label: "Unconstrained minimisation (GD / Newton / BFGS / Nelder–Mead)", fields: [["f", "f(x, y, ...)", "(1-x)^2 + 100*(y-x^2)^2", "area"], ["v", "Variables", "x, y"], ["x0", "Start", "-1.2, 1"], ["m", "Method", "bfgs", ["bfgs", "newton", "nm", "gd"]], ["tol", "Gradient tolerance", "1e-8"], ["it", "Max iterations", "1000"]],
    build: (f) => "minimize(" + f.f + ", " + listText(f.v) + ", " + listText(f.x0) + ", " + f.m + ", " + f.tol + ", " + f.it + ")" },
  cmin: { ws: "opt", label: "Constrained minimisation (augmented Lagrangian)", fields: [["f", "f", "x^2 + y^2"], ["v", "Variables", "x, y"], ["x0", "Start", "0, 0"], ["eq", "Equalities h = 0 (comma list, blank = none)", "x + y - 1"], ["ineq", "Inequalities g <= 0 (blank = none)", ""]],
    build: (f) => "cminimize(" + f.f + ", " + listText(f.v) + ", " + listText(f.x0) + ", [" + f.eq + "], [" + f.ineq + "])" },
  lp: { ws: "opt", label: "Linear programming (simplex): A x <= b, x >= 0", fields: [["s", "Sense", "max", ["max", "min"]], ["c", "Objective c", "3, 5"], ["A", "A (rows ;)", "1 0; 0 2; 3 2", "area"], ["b", "b", "4, 12, 18"]], build: (f) => "linprog(" + listText(f.c) + ", " + matText(f.A) + ", " + listText(f.b) + ", " + f.s + ")" },
  nlfit: { ws: "opt", label: "Nonlinear least squares (Levenberg–Marquardt)", fields: [["m", "Model in x", "a*e^(b*x)"], ["p", "Parameters", "a, b"], ["p0", "Start", "1, 0.1"], ["x", "x data", "0, 0.5, 1, 1.5, 2, 2.5, 3"], ["y", "y data", "2, 2.568050833, 3.297442541, 4.234000000, 5.436563657, 6.980684362, 8.963378140"]],
    build: (f) => "nlfit(" + f.m + ", x, " + listText(f.p) + ", " + listText(f.p0) + ", " + listText(f.x) + ", " + listText(f.y) + ")", csv: ["x", "y"] },
  desc: { ws: "st", label: "Descriptive statistics + histogram", fields: [["d", "Data (paste or import CSV)", "2, 4, 4, 4, 5, 5, 7, 9", "area"]], build: (f) => "describe(" + listText(f.d) + ")", csv: ["d"] },
  dist: { ws: "st", label: "Distribution pdf / cdf / quantile", fields: [["fn", "Function", "cdf", ["pdf", "cdf", "icdf"]], ["d", "Distribution", "normal", ["normal", "t", "chi2", "F", "binomial", "poisson", "exponential", "uniform"]], ["x", "x (or p for icdf)", "1.96"], ["p", "Parameters", "0, 1"]], build: (f) => f.fn + "(" + f.d + ", " + f.x + ", " + f.p + ")" },
  test: { ws: "st", label: "Hypothesis test / confidence interval", fields: [["t", "Test", "ttest", ["ttest", "ttest2", "pairedt", "ztest", "ftest", "chi2gof", "chi2ind", "ci", "corr"]], ["x", "Sample x (or observed / table)", "5.1, 4.9, 5.6, 5.8, 6.0, 5.5, 5.3", "area"], ["y", "Sample y / expected (if needed)", ""], ["k", "mu0 / level / sigma (as needed)", "5"], ["o", "Option", "two", ["two", "left", "right", "pooled", "welch"]]],
    build: (f) => { const X = f.t === "chi2ind" ? matText(f.x) : listText(f.x), Y = f.y.trim() ? listText(f.y) : "", o = f.o; switch (f.t) {
      case "ttest": return "ttest(" + X + ", " + f.k + ", " + (["pooled", "welch"].includes(o) ? "two" : o) + ")"; case "ztest": { const [m, s] = f.k.split(",").map((q) => q.trim()); if (!s) throw new Error("ztest needs mu0, sigma"); return "ztest(" + X + ", " + m + ", " + s + ")"; }
      case "ttest2": return "ttest2(" + X + ", " + Y + ", " + (o === "pooled" ? "pooled" : "welch") + ")"; case "pairedt": case "ftest": case "corr": if (!Y) throw new Error("This test needs sample y"); return f.t + "(" + X + ", " + Y + (f.t === "corr" ? "" : ", " + (["pooled", "welch"].includes(o) ? "two" : o)) + ")";
      case "chi2gof": return "chi2gof(" + X + (Y ? ", " + Y : "") + ")"; case "chi2ind": return "chi2ind(" + X + ")"; default: return "ci(" + X + ", " + (f.k || "0.95") + ")"; } }, csv: ["x", "y"] },
  reg: { ws: "st", label: "Linear / multiple regression (SE, R², p-values)", fields: [["x", "x (one column per line for multiple)", "1, 2, 3, 4, 5, 6, 7, 8", "area"], ["y", "y", "3.1, 4.9, 7.2, 8.8, 11.1, 13.0, 14.8, 17.1", "area"]],
    build: (f) => { const lines = f.x.split(/\n+/).filter((s) => s.trim()); return "regress(" + (lines.length > 1 ? "[" + lines.map(listText).join(", ") + "]" : listText(f.x)) + ", " + listText(f.y) + ")"; }, csv: ["x", "y"] },
  mc: { ws: "st", label: "Monte Carlo (π or ∫) with seeded RNG", fields: [["k", "Problem", "mcpi", ["mcpi", "mcint"]], ["f", "f(x) for ∫ (mcint)", "x^2"], ["ab", "a, b (mcint)", "0, 1"], ["n", "Samples", "1000000"], ["s", "Seed", "12345"]], build: (f) => f.k === "mcpi" ? "mcpi(" + f.n + ", " + f.s + ")" : "mcint(" + f.f + ", x, " + f.ab + ", " + f.n + ", " + f.s + ")" },
  rng: { ws: "st", label: "Random numbers (xoshiro256**, user seed)", fields: [["n", "How many", "1000"], ["s", "Seed", "42"], ["d", "Distribution", "normal", ["normal", "uniform", "exponential", "poisson"]], ["p", "Parameters", "0, 1"]], build: (f) => "rng(" + f.n + ", " + f.s + ", " + f.d + (f.p.trim() ? ", " + f.p : "") + ")" },
  ntf: { ws: "dm", label: "Number theory", fields: [["op", "Operation", "factorint", ["factorint", "isprime", "nextprime", "prime", "fib", "catalan", "factorial"]], ["n", "n", "360"]], build: (f) => f.op + "(" + f.n + ")" },
  ntf2: { ws: "dm", label: "gcd / lcm / binomial / powmod", fields: [["op", "Operation", "binomial", ["gcd", "lcm", "binomial", "powmod", "invmod"]], ["a", "Arguments", "10, 3"]], build: (f) => f.op + "(" + f.a + ")" },
  logic: { ws: "dm", label: "Truth table", fields: [["e", "Formula", "implies(and(p, q), or(p, r))"], ["v", "Variables", "p, q, r"]], build: (f) => "truthtable(" + f.e + ", " + listText(f.v) + ")" },
  surf: { ws: "vis", label: "3D surface z = f(x, y)", fields: [["f", "f(x, y) (a = slider)", "sin(x)*cos(y)"], ["xr", "x range", "-3.14159, 3.14159"], ["yr", "y range", "-3.14159, 3.14159"], ["n", "Grid", "40"], ["a", "Parameter a", "1", ["range", 0, 3, 0.1]]], build: (f) => "surface(" + subA(f.f, f.a) + ", x, " + f.xr + ", y, " + f.yr + ", " + f.n + ")" },
  cont: { ws: "vis", label: "Contour plot of f(x, y)", fields: [["f", "f(x, y) (a = slider)", "x^2 - y^2 + a*x*y"], ["xr", "x range", "-2, 2"], ["yr", "y range", "-2, 2"], ["n", "Grid", "60"], ["a", "Parameter a", "0", ["range", -2, 2, 0.1]]], build: (f) => "contour(" + subA(f.f, f.a) + ", x, " + f.xr + ", y, " + f.yr + ", " + f.n + ")" },
  vf: { ws: "vis", label: "Vector field / phase portrait", fields: [["P", "dx/dt = P(x, y)", "y"], ["Q", "dy/dt = Q(x, y)", "-sin(x) - a*y"], ["xr", "x range", "-6, 6"], ["yr", "y range", "-3, 3"], ["n", "Arrows per side", "20"], ["s", "Trajectory starts [[x, y], …] (optional)", "[[0,1],[0,2],[0,2.5],[-6,2.2]]"], ["T", "Trajectory time", "12"], ["a", "Parameter a", "0.2", ["range", 0, 1, 0.05]]],
    build: (f) => "vfield(" + subA(f.P, f.a) + ", " + subA(f.Q, f.a) + ", x, " + f.xr + ", y, " + f.yr + ", " + f.n + (f.s.trim() ? ", " + f.s + ", " + f.T : "") + ")" },
  vdist: { ws: "vis", label: "Probability distribution plot", fields: [["d", "Distribution", "t", ["normal", "t", "chi2", "F", "binomial", "poisson", "exponential", "uniform"]], ["p", "Parameters", "5"], ["x", "Mark x", "2"]], build: (f) => "cdf(" + f.d + ", " + f.x + ", " + f.p + ")" },
};
const subA = (e, a) => String(e).replace(/(^|[^A-Za-z_0-9])a(?![A-Za-z_0-9(])/g, (m, p) => p + "(" + (+a) + ")"); // slider value substituted as text (no evaluation)
export const WS = { calc: "CALCULATOR", cas: "ALGEBRA", cal: "CALCULUS", la: "LINEAR ALGEBRA", de: "DIFFERENTIAL EQ.", tr: "TRANSFORMS", sp: "SIGNALS", num: "NUMERICAL", opt: "OPTIMIZATION", st: "STATISTICS", dm: "DISCRETE", vis: "VISUALIZATION" };
export const EXAMPLES = [
  { ws: "la", name: "1. Eigenvalues of [[2,-1,0],[-1,2,-1],[0,-1,2]]", tool: "matrix", f: { op: "eig", A: "[[2,-1,0],[-1,2,-1],[0,-1,2]]", B: "" } },
  { ws: "la", name: "2. SVD of a 3×2 matrix + reconstruction", tool: "matrix", f: { op: "svd", A: "[[1,2],[3,4],[5,6]]", B: "" } },
  { ws: "la", name: "9a. Matrix inverse + residual", tool: "matrix", f: { op: "inv", A: "[[4,7,2],[3,6,1],[2,5,3]]", B: "" } },
  { ws: "la", name: "9b. Linear system Ax = b + residual", tool: "matrix", f: { op: "linsolve", A: "[[4,7,2],[3,6,1],[2,5,3]]", B: "[1,2,3]" } },
  { ws: "la", name: "Least squares line fit", tool: "matrix", f: { op: "lstsq", A: "[[1,1],[1,2],[1,3],[1,4]]", B: "[6,5,7,10]" } },
  { ws: "la", name: "Complex matrix inverse", tool: "matrix", f: { op: "inv", A: "[[1,i],[-i,3]]", B: "" } },
  { ws: "la", name: "Matrix exponential (rotation)", tool: "matrix", f: { op: "expm", A: "[[0,1],[-1,0]]", B: "" } },
  { ws: "de", name: "3. Damped oscillator x''+0.4x'+4x=0 vs exact", tool: "ivp", f: {} },
  { ws: "de", name: "3b. Damped oscillator exact (dsolve)", tool: "dsolve", f: {} },
  { ws: "de", name: "4. Lotka–Volterra predator–prey (phase plane, invariant)", tool: "ivp", f: { eq: "x' = x - 0.5*x*y\ny' = -0.75*y + 0.25*x*y", y0: "4, 2", t0: "0", t1: "30", m: "rk45", h: "1e-10", ref: "0.25*x-0.75*ln(x)+0.5*y-ln(y)" }, phase: true },
  { ws: "de", name: "Stiff: y' = -1000(y - cos t), backward Euler", tool: "ivp", f: { eq: "y' = -1000*(y - cos(t))", y0: "0", t0: "0", t1: "1", m: "beuler", h: "0.01", ref: "" } },
  { ws: "de", name: "5. Heat equation vs e^(-π²t) sin πx", tool: "heat", f: {} },
  { ws: "de", name: "Wave equation vs sin πx cos πt", tool: "wave", f: {} },
  { ws: "de", name: "Laplace equation (unit square)", tool: "lap2", f: {} },
  { ws: "de", name: "10. Nonlinear BVP y''=1.5y², exact 4/(1+x)²", tool: "bvp", f: {} },
  { ws: "tr", name: "6. Laplace of e^(-2t) sin 3t", tool: "lap", f: {} },
  { ws: "tr", name: "7. Inverse Laplace of 3/((s+2)²+9)", tool: "ilap", f: {} },
  { ws: "tr", name: "Inverse Laplace, repeated pole", tool: "ilap", f: { F: "(s+1)/(s*(s+2)^2)" } },
  { ws: "tr", name: "Fourier transform of a Gaussian", tool: "four", f: {} },
  { ws: "tr", name: "Inverse Fourier of 1/(ω²+4)", tool: "ifour", f: {} },
  { ws: "tr", name: "Fourier series of a sawtooth", tool: "fser", f: {} },
  { ws: "sp", name: "8. FFT spectrum: 50 Hz + 120 Hz", tool: "spec", f: {} },
  { ws: "sp", name: "FFT of 8 samples", tool: "fft", f: {} },
  { ws: "sp", name: "Convolution", tool: "conv", f: {} },
  { ws: "sp", name: "IIR filter impulse response", tool: "filt", f: {} },
  { ws: "sp", name: "FIR low-pass design", tool: "fir", f: {} },
  { ws: "sp", name: "Butterworth low-pass + response", tool: "freqz", f: {} },
  // ---- v0.6.2 mandatory verifications (P3-1 … P3-12) and more ----
  { ws: "num", name: "P3-1. Solve cos x = x (Brent)", tool: "root", f: {} },
  { ws: "opt", name: "P3-2. Rosenbrock minimum (BFGS, path on contours)", tool: "minim", f: {} },
  { ws: "num", name: "P3-3. Nonlinear system x²+y²=5, xy=2 → (2, 1)", tool: "nsys", f: {} },
  { ws: "st", name: "P3-4a. Linear regression y = 1 + 2x (known coefficients)", tool: "reg", f: { x: "0, 1, 2, 3, 4, 5, 6, 7, 8, 9", y: "1, 3, 5, 7, 9, 11, 13, 15, 17, 19" } },
  { ws: "opt", name: "P3-4b. Nonlinear fit y = 2 e^(0.5x) (known coefficients)", tool: "nlfit", f: {} },
  { ws: "st", name: "P3-5. Monte Carlo π (seed 12345, 10⁶ samples)", tool: "mc", f: {} },
  { ws: "num", name: "P3-6. Cubic spline + C1/C2 continuity check", tool: "spline", f: {} },
  { ws: "vis", name: "P3-7. 3D surface z = sin x cos y", tool: "surf", f: {} },
  { ws: "opt", name: "P3-8. Constrained: min x²+y² s.t. x+y=1 → 0.5 at (0.5, 0.5)", tool: "cmin", f: {} },
  { ws: "opt", name: "P3-9. Linear program max 3x+5y → 36 at (2, 6)", tool: "lp", f: {} },
  { ws: "st", name: "P3-10. Normal cdf(1.96) = 0.9750021", tool: "dist", f: {} },
  { ws: "st", name: "P3-11. One-sample t test + 95% CI", tool: "test", f: {} },
  { ws: "vis", name: "P3-12a. Contour plot x² − y² (saddle)", tool: "cont", f: {} },
  { ws: "vis", name: "P3-12b. Vector field + phase portrait (damped pendulum)", tool: "vf", f: {} },
  { ws: "vis", name: "Rotation field (-y, x) with circles", tool: "vf", f: { P: "-y", Q: "x", xr: "-2, 2", yr: "-2, 2", n: "16", s: "[[0.5,0],[1,0],[1.5,0]]", T: "6.3", a: "0" } },
  { ws: "num", name: "Newton for cos x = x (quadratic order)", tool: "root", f: { m: "newton", a: "1" } },
  { ws: "num", name: "Polynomial roots x³−6x²+11x−6", tool: "proots", f: {} },
  { ws: "num", name: "∫₀¹ 1/√x dx by tanh-sinh", tool: "quad", f: {} },
  { ws: "num", name: "Interpolating cubic through 4 points", tool: "interp", f: {} },
  { ws: "opt", name: "Rosenbrock by Nelder–Mead", tool: "minim", f: { m: "nm", it: "20000" } },
  { ws: "opt", name: "Infeasible LP (reported explicitly)", tool: "lp", f: { s: "max", c: "1, 1", A: "1 1; -1 -1", b: "1, -3" } },
  { ws: "opt", name: "1-D minimum of x⁴−3x²+x", tool: "min1", f: {} },
  { ws: "st", name: "Descriptive statistics", tool: "desc", f: {} },
  { ws: "st", name: "Chi-square test of independence", tool: "test", f: { t: "chi2ind", x: "10 20; 30 40", y: "", k: "", o: "two" } },
  { ws: "st", name: "Welch two-sample t test", tool: "test", f: { t: "ttest2", x: "1, 2, 3, 4, 5", y: "2, 4, 6, 8, 10", k: "", o: "welch" } },
  { ws: "st", name: "1000 seeded normal samples", tool: "rng", f: {} },
  { ws: "vis", name: "t distribution (5 df)", tool: "vdist", f: {} },
  { ws: "calc", name: "Exact evaluation", tool: "calc", f: {} },
  { ws: "cas", name: "Factor a cubic", tool: "simp", f: {} },
  { ws: "cas", name: "Solve a quadratic", tool: "solve", f: {} },
  { ws: "cal", name: "Derivative", tool: "diff", f: {} },
  { ws: "cal", name: "Improper integral ∫₀^∞ x² e^(-x) dx", tool: "integ", f: {} },
  { ws: "cal", name: "Limit sin x / x", tool: "lim", f: {} },
  { ws: "cal", name: "Taylor series", tool: "ser", f: {} },
  { ws: "dm", name: "Prime factorisation", tool: "ntf", f: {} },
  { ws: "dm", name: "Binomial coefficient", tool: "ntf2", f: {} },
  { ws: "dm", name: "Truth table", tool: "logic", f: {} },
];
export function initWork(engine, ui) {
  const st = { ws: "la", tool: "matrix", last: null, phase: false, worker: null, busy: false, id: 0 };
  const root = $("work"), form = $("wForm"), sel = $("wEx"), toolSel = $("wTool"), note = $("wNote"), res = $("wResMath"), cmdEl = $("wCmd"), cv = $("wCanvas");
  const render = (el, tex) => { if (window.katex) window.katex.render(tex, el, { displayMode: true, throwOnError: false, strict: "ignore" }); else el.textContent = tex; };
  function setWs(w) { st.ws = w; for (const b of root.querySelectorAll("[data-ws]")) b.setAttribute("aria-pressed", String(b.dataset.ws === w));
    toolSel.innerHTML = ""; for (const [k, t] of Object.entries(T)) if (t.ws === w) { const o = document.createElement("option"); o.value = k; o.textContent = t.label; toolSel.append(o); }
    sel.innerHTML = '<option value="">EXAMPLES ▾</option>'; EXAMPLES.forEach((e, i) => { if (e.ws === w) { const o = document.createElement("option"); o.value = String(i); o.textContent = e.name; sel.append(o); } });
    setTool(toolSel.value); }
  function setTool(k, vals = {}) { st.tool = k; toolSel.value = k; const t = T[k]; form.innerHTML = "";
    for (const [id, label, def, kind] of t.fields) { const v = vals[id] ?? def; const lab = document.createElement("label"); lab.className = "wf"; lab.innerHTML = "<span>" + esc(label) + "</span>";
      let inp; if (Array.isArray(kind) && kind[0] === "range") { inp = document.createElement("input"); inp.type = "range"; inp.min = kind[1]; inp.max = kind[2]; inp.step = kind[3]; inp.value = v; const out = document.createElement("b"); out.textContent = " = " + v; lab.firstChild.append(out);
        inp.addEventListener("input", () => { out.textContent = " = " + inp.value; clearTimeout(st.slT); st.slT = setTimeout(() => { if (!st.busy) run(); }, 120); }); }
      else if (Array.isArray(kind)) { inp = document.createElement("select"); for (const o of kind) { const op = document.createElement("option"); op.value = op.textContent = o; inp.append(op); } inp.value = v; }
      else { inp = document.createElement(kind === "area" ? "textarea" : "input"); if (kind === "area") inp.rows = 2; inp.value = v; inp.spellcheck = false; inp.autocapitalize = "off"; }
      inp.dataset.k = id; inp.addEventListener("input", hint); lab.append(inp); form.append(lab); }
    if (t.csv) { const b = document.createElement("button"); b.className = "tkey small"; b.id = "wCsvIn"; b.textContent = "IMPORT CSV"; b.type = "button"; const fi = document.createElement("input"); fi.type = "file"; fi.accept = ".csv,.txt,text/csv,text/plain"; fi.hidden = true;
      fi.onchange = async () => { const file = fi.files && fi.files[0]; if (!file) return; const cols = csvColumns(await file.text()); t.csv.forEach((k, i) => { const el = form.querySelector('[data-k="' + k + '"]'); if (el && cols[i]) el.value = cols[i].join(", "); }); setNote("info", "Imported " + cols.length + " numeric column(s), " + (cols[0] || []).length + " rows from " + esc(file.name) + "."); hint(); };
      b.onclick = () => fi.click(); form.append(b, fi); }
    hint(); }
  const fields = () => { const f = {}; for (const el of form.querySelectorAll("[data-k]")) f[el.dataset.k] = el.tagName === "SELECT" || el.type === "range" ? el.value : texToExpr(el.value); return f; };
  function hint() { const t = T[st.tool]; let c = ""; try { c = t.build(fields()); } catch (e) { c = "⚠ " + e.message; } cmdEl.textContent = c; $("wHint").textContent = t.hint ? t.hint(fields()) : ""; }
  function setNote(cls, html) { note.className = "tnote " + cls; note.innerHTML = html; }
  function getWorker() { if (st.worker) return st.worker; try { st.worker = new Worker(new URL("./num-worker.js", import.meta.url), { type: "module" }); } catch { st.worker = null; } return st.worker; }
  function exec(cmd) { return new Promise((resolve) => { const w = getWorker(); const t0 = performance.now();
    if (!w) { const r = engine.cas(cmd); r.ms = performance.now() - t0; resolve(r); return; }
    const id = ++st.id; st.pending = resolve; const to = setTimeout(() => {}, 0); clearTimeout(to);
    w.onmessage = (e) => { if (e.data.id === id) { st.pending = null; resolve(e.data.r); } };
    w.onerror = () => { st.worker = null; const r = engine.cas(cmd); r.ms = performance.now() - t0; st.pending = null; resolve(r); };
    w.postMessage({ id, cmd }); }); }
  async function run() { if (st.busy) return; let cmd; try { cmd = T[st.tool].build(fields()); } catch (e) { setNote("err", "✖ " + esc(e.message)); return; }
    st.busy = true; $("wRun").disabled = true; $("wCancel").hidden = false; setNote("info", "Computing… (CANCEL stops it)");
    const r = await exec(cmd); st.busy = false; $("wRun").disabled = false; $("wCancel").hidden = true; if (!r) return; show(r, cmd); }
  function cancel() { if (st.worker) { st.worker.terminate(); st.worker = null; } st.busy = false; $("wRun").disabled = false; $("wCancel").hidden = true; if (st.pending) { const p = st.pending; st.pending = null; p(null); } setNote("warn", "⚠ Cancelled. No result."); }
  function show(r, cmd) { st.last = { ...r, cmd }; window.pscWork.last = st.last;
    if (!r.ok) { $("wRes").hidden = true; drawData(null); setNote(r.status === "unsupported" ? "warn" : "err", (r.status === "unsupported" ? "⚠ Not supported: " : r.status === "divergent" ? "⚠ " : "✖ ") + esc(r.detail)); return; }
    $("wRes").hidden = false; render(res, r.latex);
    setNote(r.numeric ? "info" : "ok", (r.numeric ? "≈ Numerical result. " : "✔ Exact result. ") + "<b>Method:</b> " + esc(r.method || "") + ". " + (r.note ? esc(r.note) + " " : "") + (typeof r.errorEstimate === "number" ? "Error/residual: " + r.errorEstimate.toExponential(2) + ". " : "") + "Time " + (r.ms ?? 0).toFixed(1) + " ms.");
    drawData(r.data || null); }
  function series(d) { // -> {xlabel, x, ys:[{name, y, dash}]}
    if (!d) return null;
    if (d.kind === "opt") return { xlabel: d.xlabel, x: d.x, ys: [{ name: d.labels[1], y: d.ys[1] }] };
    if (d.kind === "scatter" || d.kind === "regress") { const xs = d.px, lo = Math.min(...xs), hi = Math.max(...xs); return d.kind === "regress" ? { xlabel: "observed y (points: fitted vs observed)", x: [lo, hi], ys: [{ name: "fitted = observed", y: [lo, hi], dash: true }] } : { xlabel: "x", x: [lo, hi], ys: [] }; }
    if (d.x && d.ys) { const ys = d.ys.map((y, i) => ({ name: (d.labels || [])[i] || "y" + i, y })); if (d.exact) ys.push({ name: "exact", y: d.exact, dash: true }); if (d.ref !== undefined) ys.push({ name: "π", y: d.x.map(() => d.ref), dash: true }); if (d.kind === "dist" && d.discrete) ys[0].stem = true;
      if (st.phase && d.kind === "ode" && d.ys.length >= 2) return { xlabel: d.labels[0], ylabel: d.labels[1], x: d.ys[0], ys: [{ name: d.labels[1] + " vs " + d.labels[0], y: d.ys[1] }] };
      return { xlabel: d.xlabel || "x", x: d.x, ys }; }
    if (d.snaps) return { xlabel: d.xlabel, x: d.x, ys: d.snaps.map((s) => ({ name: "t=" + (+s.t.toPrecision(3)), y: s.u })).concat(d.exact ? [{ name: "exact (t=T)", y: d.exact, dash: true }] : []) };
    const L = d.X || d.y || d.h || d.b; if (L && L.re) { const n = L.re.length, x = Array.from({ length: n }, (_, i) => i); return { xlabel: "index", x, ys: [{ name: "Re", y: L.re, stem: true }].concat(L.im.some((v) => v) ? [{ name: "Im", y: L.im, stem: true }, { name: "|·|", y: L.re.map((v, i) => Math.hypot(v, L.im[i])), dash: true }] : []) }; }
    if (d.values && d.values.length) return null;
    return null; }
  const COLORS = ["#f5c542", "#8ecbff", "#7bd88f", "#ff8a80", "#c792ea", "#ffb86c", "#4dd0e1", "#e6e9ec"];
  function drawData(d) { const box = $("wPlotBox"); const ctx = cv.getContext("2d"); st.plotted = d;
    $("wPhase").hidden = !(d && d.kind === "ode" && d.ys && d.ys.length >= 2); $("wTime").hidden = !(d && d.time);
    const special = d && (["surface", "contour", "vfield"].includes(d.kind) || ((d.kind === "stats" || d.kind === "test") && d.hist));
    if (!d || (!special && !series(d) && d.kind !== "grid")) { box.hidden = true; $("wCsv").disabled = !d; return; }
    box.hidden = false; $("wCsv").disabled = false;
    const W = cv.clientWidth || 600, H = cv.clientHeight || 280, dpr = window.devicePixelRatio || 1; cv.width = W * dpr; cv.height = H * dpr; ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.fillStyle = "#14171a"; ctx.fillRect(0, 0, W, H); st.trace = null; let OX = 0;
    if (d.kind === "surface") { st.view = st.view || { az: -0.6, el: 0.55, zoom: 1, px: 0, py: 0 }; st.renderMs = drawSurface(ctx, W, H, d, st.view); return; }
    if (d.kind === "contour") { drawContour(ctx, W, H, d, d.levels); return; }
    if (d.kind === "vfield") { drawVfield(ctx, W, H, d); return; }
    if ((d.kind === "stats" || d.kind === "test") && d.hist) { drawHist(ctx, W, H, d.hist, d.kind === "test" ? "data histogram" : null); return; }
    if (d.kind === "opt" && d.grid) { const g = d.grid; let lo = Infinity, hi = -Infinity; for (const v of g.z) if (Number.isFinite(v)) { lo = Math.min(lo, v); hi = Math.max(hi, v); }
      const levels = Array.from({ length: 14 }, (_, k) => lo + (hi - lo) * Math.pow((k + 1) / 15, 3)); OX = Math.round(W * 0.56);
      drawContour(ctx, OX, H, { ...g, zmin: lo, zmax: hi, xlabel: "x1", ylabel: "x2" }, levels, { x: d.px, y: d.py }); }
    if (d.kind === "grid") { const n = d.n, z = d.z; let lo = Infinity, hi = -Infinity; for (const v of z) { if (v < lo) lo = v; if (v > hi) hi = v; } const s = Math.min(W - 60, H - 20) / (n + 1);
      for (let j = 0; j <= n; j++) for (let i = 0; i <= n; i++) { const t = hi > lo ? (z[j * (n + 1) + i] - lo) / (hi - lo) : 0; ctx.fillStyle = "hsl(" + (240 - 240 * t) + ",80%," + (30 + 25 * t) + "%)"; ctx.fillRect(30 + i * s, H - 10 - (j + 1) * s, s + 0.5, s + 0.5); }
      ctx.fillStyle = "#c9d1da"; ctx.font = "11px sans-serif"; ctx.fillText("u: " + lo.toPrecision(3) + " (blue) … " + hi.toPrecision(3) + " (red); x →, y ↑", 34, 14); return; }
    let S = series(d); if (st.timeView && d.time) S = { xlabel: "t (s)", x: d.time.x, ys: [{ name: "x(t)", y: d.time.y }] };
    let x0 = Infinity, x1 = -Infinity, y0 = Infinity, y1 = -Infinity;
    for (const v of S.x) { if (v < x0) x0 = v; if (v > x1) x1 = v; } for (const s of S.ys) for (const v of s.y) if (Number.isFinite(v)) { if (v < y0) y0 = v; if (v > y1) y1 = v; }
    const pts = d.px && d.py && d.kind !== "opt" ? d.px.map((v, i) => [v, d.py[i]]) : null; if (pts) for (const [a, b] of pts) { x0 = Math.min(x0, a); x1 = Math.max(x1, a); y0 = Math.min(y0, b); y1 = Math.max(y1, b); }
    if (y0 === y1) { y0 -= 1; y1 += 1; } if (x0 === x1) { x0 -= 1; x1 += 1; } const py = (y1 - y0) * 0.06; y0 -= py; y1 += py;
    const L = OX + 46, R = 10, TT = 18, B = 26, X = (v) => L + (v - x0) / (x1 - x0) * (W - L - R), Y = (v) => H - B - (v - y0) / (y1 - y0) * (H - TT - B);
    ctx.strokeStyle = "#353b42"; ctx.lineWidth = 1; ctx.strokeRect(L, TT, W - L - R, H - TT - B); ctx.fillStyle = "#9aa4ad"; ctx.font = "10px sans-serif";
    for (let k = 0; k <= 4; k++) { const yv = y0 + (y1 - y0) * k / 4, xv = x0 + (x1 - x0) * k / 4; ctx.fillText(+yv.toPrecision(3) + "", OX + 2, Y(yv) + 3); ctx.fillText(+xv.toPrecision(3) + "", X(xv) - 10, H - 12); }
    ctx.fillText(S.xlabel + (S.ylabel ? "  (vertical: " + S.ylabel + ")" : ""), W / 2 - 30, H - 2);
    if (y0 < 0 && y1 > 0) { ctx.strokeStyle = "#2a3036"; ctx.beginPath(); ctx.moveTo(L, Y(0)); ctx.lineTo(W - R, Y(0)); ctx.stroke(); }
    S.ys.forEach((s, i) => { ctx.strokeStyle = COLORS[i % 8]; ctx.lineWidth = 1.6; ctx.setLineDash(s.dash ? [5, 4] : []); ctx.beginPath();
      if (s.stem) { s.y.forEach((v, k) => { ctx.moveTo(X(S.x[k]), Y(Math.max(y0, Math.min(0, y1)))); ctx.lineTo(X(S.x[k]), Y(v)); }); }
      else { let pen = false; s.y.forEach((v, k) => { if (!Number.isFinite(v)) { pen = false; return; } if (pen) ctx.lineTo(X(S.x[k]), Y(v)); else { ctx.moveTo(X(S.x[k]), Y(v)); pen = true; } }); }
      ctx.stroke(); ctx.setLineDash([]); ctx.fillStyle = COLORS[i % 8]; ctx.fillText(s.name, L + 6 + i * 70, TT - 5); });
    if (pts) { ctx.fillStyle = "#ff8a80"; for (const [a, b] of pts) { ctx.beginPath(); ctx.arc(X(a), Y(b), 3, 0, 7); ctx.fill(); } }
    if (d.kind === "dist" && Number.isFinite(d.mark)) { ctx.strokeStyle = "#ffffff"; ctx.setLineDash([3, 3]); ctx.beginPath(); ctx.moveTo(X(d.mark), TT); ctx.lineTo(X(d.mark), H - B); ctx.stroke(); ctx.setLineDash([]); }
    st.trace = { S, X, Y, x0, x1, L, R, W, H, TT, B };
  }
  function traceAt(px) { const t = st.trace; if (!t || !t.S.x.length) return; const v = t.x0 + (px - t.L) / (t.W - t.L - t.R) * (t.x1 - t.x0); let k = 0, best = Infinity; t.S.x.forEach((q, i) => { const e = Math.abs(q - v); if (e < best) { best = e; k = i; } });
    drawData(st.plotted); const tt = st.trace || t, ctx = cv.getContext("2d"); ctx.strokeStyle = "#e6e9ec"; ctx.setLineDash([2, 3]); ctx.beginPath(); ctx.moveTo(tt.X(tt.S.x[k]), tt.TT); ctx.lineTo(tt.X(tt.S.x[k]), tt.H - tt.B); ctx.stroke(); ctx.setLineDash([]);
    const txt = tt.S.xlabel.split(" ")[0] + " = " + (+tt.S.x[k].toPrecision(6)) + "  " + tt.S.ys.map((s) => s.name + " = " + (Number.isFinite(s.y[k]) ? +s.y[k].toPrecision(6) : "—")).join("  "); ctx.font = "11px sans-serif"; const wd = ctx.measureText(txt).width + 8;
    ctx.fillStyle = "rgba(20,23,26,0.9)"; ctx.fillRect(tt.L + 2, tt.TT + 2, wd, 16); ctx.fillStyle = "#f5c542"; ctx.fillText(txt, tt.L + 6, tt.TT + 14); st.traceText = txt; }
  const ptrs = new Map();
  cv.addEventListener("pointerdown", (e) => { ptrs.set(e.pointerId, { x: e.clientX, y: e.clientY }); try { cv.setPointerCapture(e.pointerId); } catch {} });
  const endPtr = (e) => ptrs.delete(e.pointerId); cv.addEventListener("pointerup", endPtr); cv.addEventListener("pointercancel", endPtr);
  cv.addEventListener("pointermove", (e) => { const d = st.plotted; const r = cv.getBoundingClientRect();
    if (d && d.kind === "surface" && ptrs.has(e.pointerId)) { const p = ptrs.get(e.pointerId), dx = e.clientX - p.x, dy = e.clientY - p.y, v = st.view;
      if (ptrs.size >= 2) { const o = [...ptrs.entries()].find(([k]) => k !== e.pointerId)[1], d0 = Math.hypot(p.x - o.x, p.y - o.y), d1 = Math.hypot(e.clientX - o.x, e.clientY - o.y); if (d0 > 0) v.zoom = Math.min(6, Math.max(0.3, v.zoom * d1 / d0)); v.px += dx / 2; v.py += dy / 2; }
      else if (e.shiftKey) { v.px += dx; v.py += dy; } else { v.az += dx * 0.01; v.el = Math.min(1.5, Math.max(-0.2, v.el + dy * 0.01)); }
      ptrs.set(e.pointerId, { x: e.clientX, y: e.clientY }); drawData(d); e.preventDefault(); return; }
    if (st.trace) traceAt(e.clientX - r.left); });
  cv.addEventListener("wheel", (e) => { const d = st.plotted; if (d && d.kind === "surface") { st.view.zoom = Math.min(6, Math.max(0.3, st.view.zoom * (e.deltaY < 0 ? 1.1 : 0.9))); drawData(d); e.preventDefault(); } }, { passive: false });
  function png() { try { const a = document.createElement("a"); a.href = cv.toDataURL("image/png"); a.download = "psc-" + st.tool + ".png"; a.click(); } catch {} }
  function csv() { const d = st.plotted; if (!d) return "";
    if (d.kind === "surface" || d.kind === "contour") { const rows = [(d.xlabel || "x") + "," + (d.ylabel || "y") + ",z"]; for (let j = 0; j < d.ny; j++) for (let i = 0; i < d.nx; i++) rows.push((d.x0 + (d.x1 - d.x0) * i / (d.nx - 1)) + "," + (d.y0 + (d.y1 - d.y0) * j / (d.ny - 1)) + "," + d.z[j * d.nx + i]); return rows.join("\n"); }
    if (d.kind === "vfield") { const rows = ["x,y,u,v"]; for (let j = 0; j < d.ny; j++) for (let i = 0; i < d.nx; i++) rows.push((d.x0 + (d.x1 - d.x0) * i / (d.nx - 1)) + "," + (d.y0 + (d.y1 - d.y0) * j / (d.ny - 1)) + "," + d.u[j * d.nx + i] + "," + d.v[j * d.nx + i]); return rows.join("\n"); }
    if (d.data) return "value\n" + d.data.join("\n");
    if (d.kind === "opt") return "iteration,f,progress\n" + d.x.map((v, i) => v + "," + d.ys[0][i] + "," + d.ys[1][i]).join("\n") + (d.px ? "\n# path x1,x2\n" + d.px.map((v, i) => v + "," + d.py[i]).join("\n") : "");
    if ((d.kind === "scatter" || d.kind === "regress" || d.kind === "fit") && d.px) { const pts = "# data x,y\n" + d.px.map((v, i) => v + "," + d.py[i]).join("\n"); if (d.kind !== "fit" || !d.ys) return pts; const S = series(d); return [[S.xlabel].concat(S.ys.map((s) => s.name)).join(",")].concat(S.x.map((v, k) => [v].concat(S.ys.map((s) => s.y[k])).join(","))).join("\n") + "\n" + pts; }
    if (d.kind === "grid") { const n = d.n, rows = ["x,y,u"]; for (let j = 0; j <= n; j++) for (let i = 0; i <= n; i++) rows.push(i / n + "," + j / n + "," + d.z[j * (n + 1) + i]); return rows.join("\n"); }
    const keys = ["matrix", "values", "vectors", "s", "U", "V", "P", "L", "R", "Q"]; for (const k of keys) if (d[k]) { return keys.filter((q) => d[q]).map((q) => "# " + q + "\n" + d[q].map((r) => (Array.isArray(r) ? r : [r]).map((v) => Array.isArray(v) ? v[0] + (v[1] < 0 ? "" : "+") + v[1] + "i" : v).join(",")).join("\n")).join("\n"); }
    const S = series(d) || { x: [], ys: [] }; const rows = [[S.xlabel || "x"].concat(S.ys.map((s) => s.name)).join(",")]; S.x.forEach((v, k) => rows.push([v].concat(S.ys.map((s) => s.y[k])).join(","))); return rows.join("\n"); }
  function download() { const text = csv(); if (!text) return; ui.copy(text); try { const a = document.createElement("a"); a.href = URL.createObjectURL(new Blob([text], { type: "text/csv" })); a.download = "psc-" + st.tool + ".csv"; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 2000); } catch {} }
  for (const b of root.querySelectorAll("[data-ws]")) b.onclick = () => setWs(b.dataset.ws);
  toolSel.onchange = () => setTool(toolSel.value);
  sel.onchange = () => { if (sel.value !== "") load(+sel.value); sel.value = ""; };
  function load(i) { const e = EXAMPLES[i]; if (!e) return; if (e.ws !== st.ws) setWs(e.ws); st.phase = !!e.phase; $("wPhase").setAttribute("aria-pressed", String(st.phase)); st.timeView = false; setTool(e.tool, e.f); }
  $("wPng").onclick = png; $("wRun").onclick = run; $("wCancel").onclick = cancel; $("wCsv").onclick = download;
  $("wCopyTex").onclick = () => st.last && ui.copy(st.last.latex || ""); $("wCopyTxt").onclick = () => st.last && ui.copy(st.last.exact || ""); $("wCopyCmd").onclick = () => ui.copy(cmdEl.textContent);
  $("wPhase").onclick = () => { st.phase = !st.phase; $("wPhase").setAttribute("aria-pressed", String(st.phase)); drawData(st.plotted); };
  $("wTime").onclick = () => { st.timeView = !st.timeView; $("wTime").setAttribute("aria-pressed", String(st.timeView)); drawData(st.plotted); };
  window.addEventListener("resize", () => { if (!root.hidden && st.plotted) drawData(st.plotted); });
  window.pscWork = { state: st, load, run, examples: EXAMPLES, tools: T, setWs, cancel, csv, png, traceAt, last: null, exec };
  let inited = false;
  return { show() { root.hidden = false; if (!inited) { inited = true; setWs("la"); load(0); } }, hide() { root.hidden = true; } };
}
