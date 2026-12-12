// v0.6.2 numerical methods / optimization / statistics / visualization tests on the WASM engine (Node).
// usage: node tests/test_opt.mjs [engineDir] [resultsJson]
import { pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { writeFileSync } from "node:fs";
import { loadEngine } from "../web/psc-engine.js";
import { createApi, TOOLS } from "../web/psc-api.js";
import { parseLatex, parseExpr, computeAst } from "../web/psc-math.js";
import { EXAMPLES, csvColumns, texToExpr } from "../web/work.js";
const dir = resolve(process.argv[2] || "web/engine");
const { default: create } = await import(pathToFileURL(resolve(dir, "psc_engine.mjs")).href);
const t00 = performance.now(); const E = await loadEngine(create), api = createApi(E); const startMs = performance.now() - t00;
let checks = 0, fails = 0; const groups = {}, out = [], times = {};
const check = (g, ok, msg) => { checks++; groups[g] = groups[g] || [0, 0]; groups[g][0]++; if (!ok) { fails++; groups[g][1]++; console.log("FAIL [" + g + "] " + msg); } };
const J = (x) => String(JSON.stringify(x)).slice(0, 500);
const run = (cmd, key) => { const t0 = performance.now(); const r = computeAst(E, parseExpr(E, cmd)); r.ms = performance.now() - t0; if (key) times[key] = r.ms; out.push({ cmd, ok: r.ok, text: r.text, err: r.errorEstimate, data: r.data, ms: r.ms, status: r.status, detail: r.detail }); return r; };
const near = (a, b, t) => Math.abs(a - b) <= t;
const M = {};
// 1 cos x = x
for (const m of ["brent", "bisect", "newton", "secant"]) { const r = run("fzero(cos(x)-x, x, " + m + ", " + (m === "newton" ? "1" : "0, 1") + ")", m === "brent" ? "1" : null); if (m === "brent") M[1] = r;
  check("mandatory", r.ok && near(r.data.root, 0.7390851332151607, m === "bisect" ? 2e-14 : 1e-15) && r.data.residual < 2e-14, "1 cos x = x " + m + " " + J(r)); }
{ const r = run("fzero(cos(x)-x, x, newton, 1)"); check("numerics", r.ok && Math.abs(r.data.order - 2) < 0.3, "Newton observed order ~2 " + J(r.data && r.data.order)); }
// 2 Rosenbrock
for (const m of ["bfgs", "newton", "nm"]) { const r = run("minimize((1-x)^2+100*(y-x^2)^2, [x,y], [-1.2,1], " + m + (m === "nm" ? ", 1e-10, 20000" : "") + ")", m === "bfgs" ? "2" : null); if (m === "bfgs") M[2] = r;
  check("mandatory", r.ok && r.data.fopt < 1e-15 && near(r.data.xopt[0], 1, 1e-7) && near(r.data.xopt[1], 1, 1e-7), "2 Rosenbrock " + m + " " + J(r)); }
{ const r = run("minimize((1-x)^2+100*(y-x^2)^2, [x,y], [-1.2,1], gd, 1e-8, 50)"); check("errors", !r.ok && r.status === "divergent" && /No convergence/.test(r.detail), "GD nonconvergence reported " + J(r)); }
// 3 nonlinear system (x^2+y^2=5, xy=2 -> (2,1)); and circle/line x^2+y^2=1, y=x -> (1/sqrt2, 1/sqrt2)
{ const r = run("nsolve([x^2+y^2-5, x*y-2],[x,y],[2.5,0.5])", "3"); M[3] = r; check("mandatory", r.ok && near(r.data.solution[0], 2, 1e-14) && near(r.data.solution[1], 1, 1e-14) && r.data.residual < 1e-13, "3 nsolve " + J(r));
  const r2 = run("nsolve([x^2+y^2=1, y=x],[x,y],[1,0.5])"); check("mandatory", r2.ok && near(r2.data.solution[0], Math.SQRT1_2, 1e-15) && near(r2.data.solution[1], Math.SQRT1_2, 1e-15), "3 nsolve circle-line " + J(r2)); }
// 4 regression with known coefficients
{ const xs = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9], ys = xs.map((x) => 1 + 2 * x); const r = run("regress([" + xs + "],[" + ys + "])", "4a"); M[4] = [r];
  check("mandatory", r.ok && near(r.data.coef[0].b, 1, 1e-13) && near(r.data.coef[1].b, 2, 1e-13) && near(r.data.R2, 1, 1e-14), "4 linear regression exact " + J(r));
  const x1 = [1, 2, 3, 4, 5, 6, 7, 8], x2 = [2, 1, 4, 3, 6, 5, 8, 7], y = x1.map((v, i) => 3 - 1.5 * v + 0.75 * x2[i]); const rm = run("regress([[" + x1 + "],[" + x2 + "]],[" + y + "])");
  check("mandatory", rm.ok && near(rm.data.coef[0].b, 3, 1e-12) && near(rm.data.coef[1].b, -1.5, 1e-12) && near(rm.data.coef[2].b, 0.75, 1e-12), "4 multiple regression exact " + J(rm));
  const xn = [0, 0.5, 1, 1.5, 2, 2.5, 3], yn = xn.map((x) => 2 * Math.exp(0.5 * x)); const rn = run("nlfit(a*e^(b*x),x,[a,b],[1,0.1],[" + xn + "],[" + yn.map((v) => v.toPrecision(17)) + "])", "4b"); M[4].push(rn);
  check("mandatory", rn.ok && near(rn.data.params[0].value, 2, 1e-9) && near(rn.data.params[1].value, 0.5, 1e-9), "4 nonlinear regression exact " + J(rn)); }
// 5 Monte Carlo pi, seeded and reproducible
{ const r = run("mcpi(1000000, 12345)", "5"), r2 = run("mcpi(1000000, 12345)"), r3 = run("mcpi(1000000, 999)"); M[5] = r;
  check("mandatory", r.ok && Math.abs(r.data.estimate - Math.PI) < 4 * r.data.se && near(r.data.se, 0.00164, 2e-5) && r.data.estimate === r2.data.estimate && r3.data.estimate !== r.data.estimate, "5 Monte Carlo pi " + J(r)); }
// 6 cubic spline continuity
for (const ty of ["natural", "notaknot", "clamped, 1, 0"]) { const r = run("spline([0,1,2,3,4,5],[0,0.8,0.9,0.1,-0.8,-1]," + ty + ")", ty === "natural" ? "6" : null); if (ty === "natural") M[6] = r;
  const c = r.data && r.data.coef; let j1 = 0, j2 = 0; if (c) for (let i = 1; i < c.length; i++) { const [a, b, cc, d] = c[i - 1]; j1 = Math.max(j1, Math.abs(b + 2 * cc + 3 * d - c[i][1])); j2 = Math.max(j2, Math.abs(2 * cc + 6 * d - 2 * c[i][2])); }
  check("mandatory", r.ok && j1 < 1e-13 && j2 < 1e-13 && r.data.jumps[1] < 1e-13 && r.data.jumps[2] < 1e-13, "6 spline C1/C2 " + ty + " " + J([j1, j2])); }
{ const r = run("spline([0,1,2,3,4],[0,1,8,27,64],notaknot,2.5)"); check("numerics", r.ok && /S\(2\.5\) = 15\.625/.test(r.text), "not-a-knot reproduces a cubic " + J(r.text)); }
// 7 surface
{ const r = run("surface(sin(x)*cos(y),x,-3.14159265358979,3.14159265358979,y,-3.14159265358979,3.14159265358979,40)", "7"); M[7] = r; const d = r.data; let mx = 0;
  if (d) for (let j = 0; j < d.ny; j++) for (let i = 0; i < d.nx; i++) { const x = d.x0 + (d.x1 - d.x0) * i / (d.nx - 1), y = d.y0 + (d.y1 - d.y0) * j / (d.ny - 1); mx = Math.max(mx, Math.abs(d.z[j * d.nx + i] - Math.sin(x) * Math.cos(y))); }
  check("mandatory", r.ok && d.nx === 41 && d.z.length === 41 * 41 && mx < 1e-15 && d.zmax <= 1 && d.zmin >= -1, "7 surface sin x cos y " + mx); }
// 8 constrained
{ const r = run("cminimize(x^2+y^2,[x,y],[0,0],[x+y-1],[],1e-10)", "8"); M[8] = r; check("mandatory", r.ok && near(r.data.fopt, 0.5, 1e-9) && near(r.data.xopt[0], 0.5, 1e-9) && near(r.data.xopt[1], 0.5, 1e-9) && near(r.data.lambda[0], -1, 1e-6), "8 constrained " + J(r));
  const r2 = run("cminimize((x-2)^2+(y-1)^2,[x,y],[0,0],[],[x^2-y, x+y-2])"); check("mandatory", r2.ok && near(r2.data.fopt, 1, 1e-7) && near(r2.data.xopt[0], 1, 1e-7) && near(r2.data.xopt[1], 1, 1e-7), "8 constrained inequality " + J(r2)); }
// 9 LP
{ const r = run("linprog([3,5],[[1,0],[0,2],[3,2]],[4,12,18],max)", "9"); M[9] = r; check("mandatory", r.ok && r.data.fopt === 36 && r.data.xopt[0] === 2 && r.data.xopt[1] === 6, "9 LP " + J(r));
  const r2 = run("linprog([2,3],[[-1,-1]],[-4],[[1,-1]],[1])"); check("optimize", r2.ok && near(r2.data.fopt, 9.5, 1e-12) && near(r2.data.xopt[0], 2.5, 1e-12), "LP with >= and equality " + J(r2));
  const ri = run("linprog([1,1],[[1,1],[-1,-1]],[1,-3],max)"), ru = run("linprog([1,1],[[-1,0]],[-1],max)");
  check("errors", !ri.ok && /infeasible/.test(ri.detail) && !ru.ok && /unbounded/.test(ru.detail), "LP infeasible/unbounded " + J([ri.detail, ru.detail])); }
// 10 distributions vs reference values (SciPy 1.18 reference values)
const REF = [["cdf(normal,1.96,0,1)", 0.9750021048517795], ["icdf(normal,0.975,0,1)", 1.959963984540054], ["pdf(normal,0,0,1)", 0.3989422804014327], ["cdf(t,2.228,10)", 0.9749941140914443], ["icdf(t,0.975,10)", 2.2281388519649385],
  ["cdf(chi2,3.841458820694124,1)", 0.95], ["icdf(chi2,0.95,4)", 9.487729036781154], ["icdf(F,0.95,3,10)", 3.708264819046847], ["cdf(F,2,5,10)", 0.8358050491002611], ["cdf(binomial,3,10,0.5)", 0.171875], ["pdf(binomial,3,10,0.5)", 0.1171875],
  ["cdf(poisson,2,3)", 0.42319008112684353], ["pdf(poisson,2,3)", 0.22404180765538775], ["icdf(poisson,0.5,3)", 3], ["cdf(exponential,1,2)", 0.8646647167633873], ["icdf(exponential,0.5,2)", 0.34657359027997264], ["cdf(uniform,0.25,0,1)", 0.25], ["icdf(t,0.995,3)", 5.840909309733355], ["icdf(normal,1e-10,0,1)", -6.361340902404056]];
{ let worst = 0; for (const [c, v] of REF) { const r = run(c); const e = r.ok ? Math.abs(r.data.value - v) / Math.max(1, Math.abs(v)) : 1; worst = Math.max(worst, e); check("mandatory", r.ok && e < 1e-11, "10 " + c + " got " + (r.data && r.data.value) + " want " + v); } M[10] = { worst, n: REF.length }; }
// 11 CI and tests vs SciPy (stats.ttest_1samp etc.)
{ const r = run("ttest([5.1,4.9,5.6,5.8,6.0,5.5,5.3],5)", "11"); M[11] = r; check("mandatory", r.ok && near(r.data.statistic, 3.1278490197728, 1e-10) && near(r.data.p, 0.020380298573411, 1e-11) && near(r.data.ci[0], 5.0995206484811, 1e-9) && near(r.data.ci[1], 5.8147650657999, 1e-9), "11 ttest " + J(r.data));
  const w = run("ttest2([1,2,3,4,5],[2,4,6,8,10])"); check("mandatory", w.ok && near(w.data.statistic, -1.8973665961010275, 1e-12) && near(w.data.p, 0.10753119493, 1e-9), "11 welch " + J(w.data));
  const c = run("chi2ind([[10,20],[30,40]])"); check("mandatory", c.ok && near(c.data.statistic, 0.7936507936507936, 1e-13) && near(c.data.p, 0.37299848361, 1e-10), "11 chi2ind " + J(c.data));
  const ci = run("ci([1,2,3,4,5],0.95)"); check("mandatory", ci.ok && near(ci.data.ci[0], 1.0367568385224393, 1e-11), "11 ci " + J(ci.data)); }
// 12 contour + vector field of known functions
{ const r = run("contour(x^2-y^2,x,-2,2,y,-2,2,40)", "12"); const v = run("vfield(-y,x,x,-2,2,y,-2,2,10,[[1,0]],6.283185307179586)"); M[12] = [r, v]; const d = v.data; let mx = 0;
  if (d) for (let j = 0; j < d.ny; j++) for (let i = 0; i < d.nx; i++) { const x = d.x0 + (d.x1 - d.x0) * i / (d.nx - 1), y = d.y0 + (d.y1 - d.y0) * j / (d.ny - 1); mx = Math.max(mx, Math.abs(d.u[j * d.nx + i] + y), Math.abs(d.v[j * d.nx + i] - x)); }
  const tr = d && d.traj[0][1]; const rad = tr ? Math.max(...tr.x.map((x, i) => Math.abs(Math.hypot(x, tr.y[i]) - 1))) : 1;
  check("mandatory", r.ok && r.data.levels.length === 12 && near(r.data.zmax, 4, 1e-12) && near(r.data.zmin, -4, 1e-12) && v.ok && mx === 0 && rad < 1e-8, "12 contour/vfield " + J({ mx, rad })); }
// ---- core ----
const CORE = [["numerics", "proots([1,-6,11,-6])", "roots = [2, 3, 1]"], ["numerics", "quadn(1/sqrt(x),x,0,1,tanhsinh)", "2"], ["numerics", "quadn(e^x,x,0,1,gk)", "1.71828182845905"], ["numerics", "interp([0,1,2,3],[1,3,11,31],1.5)", "p(x) = x^3 + x + 1; p(1.5) = 5.875"],
  ["optimize", "fminbnd((x-2)^2+1,x,0,5,brent)", null], ["stats", "describe([2,4,4,4,5,5,7,9])", null], ["stats", "chi2gof([10,20,30])", "chi2 = 10, df = 2, p = 0.00673794699909"], ["stats", "corr([1,2,3,4,5],[2,4,5,4,5])", null], ["stats", "rng(5,42,normal,0,1)", null], ["stats", "mcint(x^2,x,0,1,100000,7)", null]];
for (const [g, c, want] of CORE) { const r = run(c); check(g, r.ok && (want === null || r.text === want), c + " -> " + J(r)); }
{ const r = run("describe([2,4,4,4,5,5,7,9])"); check("stats", r.data.mean === 5 && r.data.median === 4.5 && near(r.data.sd, 2.138089935299395, 1e-15), "describe values"); }
{ const a = run("rng(5,42,uniform)"), b = run("rng(5,42,uniform)"); check("stats", a.text === b.text, "rng reproducible"); }
// ---- errors are explicit ----
const ERR = [["fzero(x^2+1,x,bisect,0,1)", "error", /opposite signs/], ["fzero(x^2+1,x,newton,0)", "divergent", /f'\(x\) = 0/], ["nsolve([x^2+1, y],[x,y],[1,1])", "divergent", /./], ["quadn(1/x,x,-1,1,gk)", "divergent", /not finite/], ["spline([0,0,1],[1,2,3],natural)", "error", /increasing/],
  ["cdf(normal,1,0,-1)", "error", /Invalid/], ["regress([1,1,1],[1,2,3])", "error", /dependent|collinear/], ["minimize(x+y,[x,y],[0,0],bfgs)", "divergent", /No convergence/], ["fzero(cos(x)-x, x, bisect, 0, 1, 1e-14, 3)", "divergent", /No convergence/]];
for (const [c, st, re] of ERR) { const r = run(c); check("errors", !r.ok && r.status === st && re.test(r.detail), c + " -> " + J(r)); }
// ---- LaTeX, CSV, API, examples ----
check("ui", texToExpr("\\frac{1}{\\sqrt{x}}").replace(/\s/g, "") === "1/sqrt(x)", "LaTeX field -> " + texToExpr("\\frac{1}{\\sqrt{x}}"));
check("ui", JSON.stringify(csvColumns("x,y\n1,2\n3,4\n5,6\n")) === JSON.stringify([["1", "3", "5"], ["2", "4", "6"]]), "CSV import columns");
{ const d = parseLatex("\\frac{1}{\\sqrt{x}}"); check("ast", d.schema === "psc-ast/5", "schema psc-ast/5"); }
{ const sch = api({ op: "schema" }); check("api", sch.version === "psc-ast/5" && sch.url === "psc-ast-5.schema.json" && ["numerics", "optimize", "stats", "visual"].every((n) => sch.tools.some((t) => t.name === n && t.functions)), "schema tools");
  const r = api({ op: "optimize", fn: "linprog", args: [[3, 5], [[1, 0], [0, 2], [3, 2]], [4, 12, 18], "max"] }); check("api", r.ok && r.data.fopt === 36, "api linprog " + J(r));
  const r2 = api({ op: "stats", fn: "cdf", args: ["normal", 1.96, 0, 1] }); check("api", r2.ok && near(r2.data.value, 0.9750021048517795, 1e-15), "api cdf");
  const r3 = api({ op: "numerics", fn: "fzero", args: ["cos(x)-x", "x", "brent", 0, 1] }); check("api", r3.ok && near(r3.data.root, 0.7390851332151607, 1e-15), "api fzero");
  const r4 = api({ op: "stats", fn: "eval", args: [] }); check("api", !r4.ok, "api rejects unknown fn"); }
{ let bad = 0; const p3 = EXAMPLES.filter((e) => /^P3-/.test(e.name)); check("ui", p3.length === 14, "14 P3 examples"); }
// ---- performance / limits ----
const perf = {};
{ const r = run("mcpi(10000000, 1)"); perf.mcpi1e7 = r.ms; check("perf", r.ok && r.ms < 3000, "mcpi 1e7 " + r.ms); }
{ const n = 5000, xs = Array.from({ length: n }, (_, i) => i / n), ys = xs.map((x) => 1 + 2 * x + 0.1 * Math.sin(37 * x)); const r = run("regress([" + xs + "],[" + ys + "])"); perf.regress5000 = r.ms; check("perf", r.ok, "regress 5000 points " + J(r.detail)); }
{ const n = 10000, xs = Array.from({ length: n }, (_, i) => Math.sin(i)); const r = run("describe([" + xs.map((v) => v.toFixed(6)) + "])"); perf.describe10000 = r.ms; check("perf", r.ok && r.data.n === 10000, "describe 10000 " + J(r.detail)); }
{ const r = run("surface(sin(x)*cos(y),x,-3,3,y,-3,3,100)"); perf.surface101 = r.ms; check("perf", r.ok && r.data.z.length === 10201, "surface 101x101"); }
{ const A = Array.from({ length: 40 }, (_, i) => Array.from({ length: 40 }, (_, j) => (i === j ? 50 : 1 / (1 + i + j)))); const r = run("linsolve(" + JSON.stringify(A) + "," + JSON.stringify(A.map(() => 1)) + ")"); perf.linsolve40 = r.ms; check("perf", r.ok, "40x40 linsolve"); }
{ const A = Array.from({ length: 40 }, (_, i) => Array.from({ length: 40 }, (_, j) => (i === j ? 2 : Math.abs(i - j) === 1 ? -1 : 0))); const r = run("eig(" + JSON.stringify(A) + ")"); perf.eig40 = r.ms; check("perf", r.ok, "40x40 eig"); }
{ const f = Array.from({ length: 8 }, (_, i) => "-" + (i + 1) + "*y" + i).join(","), v = Array.from({ length: 8 }, (_, i) => "y" + i).join(","); const r = run("odesolve([" + f + "],[" + v + "],t,[1,1,1,1,1,1,1,1],0,10,rk45,1e-8)"); perf.ode8 = r.ms; check("perf", r.ok, "8-state ODE " + J(r.detail)); }
{ const r = run("odesolve([" + Array.from({ length: 9 }, () => "y").join(",") + "],[a,b,c,d,f,g,h,k,m],t,[1,1,1,1,1,1,1,1,1],0,1,rk4)"); check("errors", !r.ok, "9-state ODE rejected explicitly " + J(r.detail)); }
{ const r = run("minimize(" + Array.from({ length: 8 }, (_, i) => "(x" + i + "-" + (i + 1) + ")^2").join("+") + ",[" + Array.from({ length: 8 }, (_, i) => "x" + i) + "],[0,0,0,0,0,0,0,0],bfgs)"); perf.bfgs8 = r.ms; check("perf", r.ok && r.data.fopt < 1e-20, "8-variable BFGS"); }
const mand = Object.fromEntries(Object.entries(times).map(([k, v]) => [k, +v.toFixed(2)]));
console.log("opt " + E.version + ": " + checks + " checks, " + fails + " failed (" + Object.entries(groups).map(([g, [n, f]]) => g + " " + (n - f) + "/" + n).join(", ") + "); engine load " + startMs.toFixed(1) + " ms; mandatory ms " + JSON.stringify(mand) + "; perf ms " + JSON.stringify(Object.fromEntries(Object.entries(perf).map(([k, v]) => [k, +v.toFixed(1)]))) + "; WASM memory " + (E.memoryBytes ? E.memoryBytes() : 16777216) );
if (process.argv[3]) writeFileSync(process.argv[3], JSON.stringify({ out, M: Object.fromEntries(Object.entries(M).map(([k, v]) => [k, Array.isArray(v) ? v.map((q) => ({ text: q.text, err: q.errorEstimate, note: q.note })) : v.text !== undefined ? { text: v.text, err: v.errorEstimate, note: v.note } : v])), times: mand, perf, startMs }));
process.exit(fails ? 1 : 0);
