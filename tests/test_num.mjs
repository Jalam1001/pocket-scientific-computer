// v0.6.1 linear algebra / differential equations / transforms / signal tests on the WASM engine (Node).
// usage: node tests/test_num.mjs [engineDir] [resultsJson]
import { pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { writeFileSync } from "node:fs";
import { loadEngine } from "../web/psc-engine.js";
import { createApi, TOOLS } from "../web/psc-api.js";
import { parseLatex, parseExpr, computeAst } from "../web/psc-math.js";
import { odeSystem, matText } from "../web/work.js";
const dir = resolve(process.argv[2] || "web/engine");
const { default: create } = await import(pathToFileURL(resolve(dir, "psc_engine.mjs")).href);
const E = await loadEngine(create), api = createApi(E);
let checks = 0, fails = 0; const groups = {}, out = [];
const check = (g, ok, msg) => { checks++; groups[g] = groups[g] || [0, 0]; groups[g][0]++; if (!ok) { fails++; groups[g][1]++; console.log("FAIL [" + g + "] " + msg); } };
const J = (x) => JSON.stringify(x).slice(0, 400);
const run = (cmd) => { const t0 = performance.now(); const r = computeAst(E, parseExpr(E, cmd)); r.ms = performance.now() - t0; out.push({ cmd, ok: r.ok, text: r.text, numeric: r.numeric, err: r.errorEstimate, data: r.data, ms: r.ms, status: r.status }); return r; };
const S2 = Math.SQRT2;
// ---- the ten mandatory verifications ----
const M = {};
{ const r = run("eig([[2,-1,0],[-1,2,-1],[0,-1,2]])"); const v = r.data && r.data.values.map((x) => x[0]); M[1] = r;
  check("mandatory", r.ok && v && Math.abs(v[0] - (2 - S2)) < 1e-12 && Math.abs(v[1] - 2) < 1e-12 && Math.abs(v[2] - (2 + S2)) < 1e-12 && r.errorEstimate < 1e-12, "1 eig " + J(r)); }
{ const r = run("svd([[1,2],[3,4],[5,6]])"); M[2] = r; check("mandatory", r.ok && r.errorEstimate < 1e-13 && Math.abs(r.data.s[0][0] - 9.525518091565107) < 1e-12 && Math.abs(r.data.s[1][0] - 0.5143005806586441) < 1e-12, "2 svd " + J(r)); }
{ const r = run("odesolve([v,-0.4*v-4*x],[x,v],t,[1,0],0,20,rk45,1e-10,e^(-t/5)*(cos(sqrt(99)*t/5)+sin(sqrt(99)*t/5)/sqrt(99)))"); M[3] = r; check("mandatory", r.ok && r.errorEstimate < 1e-8, "3 oscillator " + J(r));
  const r4 = run("odesolve([v,-0.4*v-4*x],[x,v],t,[1,0],0,20,rk4,0.01,e^(-t/5)*(cos(sqrt(99)*t/5)+sin(sqrt(99)*t/5)/sqrt(99)))"); check("mandatory", r4.ok && r4.errorEstimate < 1e-6, "3 oscillator rk4 " + J(r4));
  const d = run("dsolve([1,2/5,4],t,[1,0])"); check("mandatory", d.ok && !d.numeric && d.text === "e^(-t/5)*(sqrt(11)*sin(3*t*sqrt(11)/5)/33+cos(3*t*sqrt(11)/5))", "3 dsolve " + J(d)); }
{ const r = run("odesolve([x-0.5*x*y,-0.75*y+0.25*x*y],[x,y],t,[4,2],0,30,rk45,1e-10,0.25*x-0.75*ln(x)+0.5*y-ln(y))"); M[4] = r; check("mandatory", r.ok && r.errorEstimate < 1e-8 && r.data.ys.length === 2, "4 Lotka-Volterra " + J(r)); }
{ const r = run("heat(1,1,0.1,sin(pi*x),x,t,50,200,e^(-pi^2*t)*sin(pi*x))"); M[5] = r; check("mandatory", r.ok && r.errorEstimate < 5e-4, "5 heat " + J(r));
  const r2 = run("heat(1,1,0.1,sin(pi*x),x,t,100,400,e^(-pi^2*t)*sin(pi*x))"); check("mandatory", r2.ok && r2.errorEstimate < r.errorEstimate / 3, "5 heat convergence " + J(r2)); }
{ const r = run("laplace(e^(-2*t)*sin(3*t),t,s)"); M[6] = r; check("mandatory", r.ok && r.text === "3/((s+2)^2+9)" && !r.numeric, "6 laplace " + J(r)); }
{ const r = run("invlaplace(3/((s+2)^2+9),s,t)"); M[7] = r; check("mandatory", r.ok && r.text === "e^(-2*t)*sin(3*t)" && !r.numeric, "7 invlaplace " + J(r)); }
{ const r = run("spectrum(sin(2*pi*50*t)+0.5*sin(2*pi*120*t),t,1000,1000)"); M[8] = r; const p = r.data && r.data.peaks;
  check("mandatory", r.ok && p.length === 2 && p[0][0] === 50 && Math.abs(p[0][1] - 1) < 1e-12 && p[1][0] === 120 && Math.abs(p[1][1] - 0.5) < 1e-12, "8 spectrum " + J(r)); }
{ const r = run("inv([[4,7,2],[3,6,1],[2,5,3]])"); const r2 = run("linsolve([[4,7,2],[3,6,1],[2,5,3]],[1,2,3])"); M[9] = [r, r2];
  check("mandatory", r.ok && r.errorEstimate < 1e-14 && Math.abs(r.data.matrix[0][0] - 13 / 9) < 1e-14, "9 inverse " + J(r));
  check("mandatory", r2.ok && r2.errorEstimate < 1e-14 && Math.abs(r2.data.matrix[0][0] + 8 / 3) < 1e-14 && Math.abs(r2.data.matrix[1][0] - 5 / 3) < 1e-14, "9 linsolve " + J(r2)); }
{ const r = run("bvp(1.5*y^2,[y,yp],x,0,1,4,1,200,4/(1+x)^2)"); M[10] = r; check("mandatory", r.ok && r.errorEstimate < 3e-5, "10 bvp " + J(r));
  const r2 = run("bvp(1.5*y^2,[y,yp],x,0,1,4,1,400,4/(1+x)^2)"); check("mandatory", r2.ok && Math.abs(r.errorEstimate / r2.errorEstimate - 4) < 0.3, "10 bvp O(h^2) convergence " + J(r2)); }
// ---- core of each area ----
const CORE = [
  ["linalg", "det([[1,2],[3,4]])", "-2"], ["linalg", "rank([[1,2],[2,4]])", "1"], ["linalg", "trace([[1,2],[3,4]])", "5"], ["linalg", "transpose([[1,2,3]])", "[1, 2, 3]"],
  ["linalg", "ctranspose([[1+i,2]])", "[1-1i, 2]"], ["linalg", "inv([[1,i],[0,2]])", "[[1, -0.5i], [0, 0.5]]"], ["linalg", "mmul([[1,2],[3,4]],[[5],[6]])", "[17, 39]"], ["linalg", "mpow([[1,1],[1,0]],10)", "[[89, 55], [55, 34]]"],
  ["linalg", "dot([1,2,3],[4,5,6])", "32"], ["linalg", "cross([1,0,0],[0,1,0])", "[0, 0, 1]"], ["linalg", "norm([3,4])", "5"], ["linalg", "chol([[4,2],[2,3]])", "L = [[2, 0], [1, 1.41421356237]]"],
  ["linalg", "lu([[1,2],[3,4]])", "P = [[0, 1], [1, 0]]; L = [[1, 0], [0.333333333333, 1]]; U = [[3, 4], [0, 0.666666666667]]"], ["linalg", "pinv([[1,2],[2,4]])", "[[0.04, 0.08], [0.08, 0.16]]"],
  ["linalg", "expm([[0,1],[-1,0]])", "[[0.540302305868, 0.841470984808], [-0.841470984808, 0.540302305868]]"], ["linalg", "eigvals([[0,-1],[1,0]])", "eigenvalues = [-1i, 1i]"],
  ["linalg", "eigvals([[0,1],[-2,-3]])", "eigenvalues = [-2, -1]"], ["linalg", "lstsq([[1,1],[1,2],[1,3]],[1,2,2])", "x = [0.666666666667, 0.5]"], ["linalg", "qr([[1,2],[3,4],[5,6]])", null], ["linalg", "cond([[1,2],[3,4]])", "14.9330343737"],
  ["ode", "odesolve(-2*y,y,t,1,0,1,euler,0.001,e^(-2*t))", null, 5e-4], ["ode", "odesolve(-2*y,y,t,1,0,1,heun,0.01,e^(-2*t))", null, 5e-5], ["ode", "odesolve(-2*y,y,t,1,0,1,rk4,0.01,e^(-2*t))", null, 1e-9],
  ["ode", "odesolve(-1000*(y-cos(t)),y,t,0,0,1,beuler,0.01)", null], ["ode", "odesolve(-1000*(y-cos(t)),y,t,0,0,1,bdf2,0.01)", null], ["ode", "dsolve([1,3,2],t,[0,1])", "e^(-t)-e^(-2*t)"], ["ode", "dsolve([1,2,1],t,[1,0])", "e^(-t)*(t+1)"],
  ["ode", "dsolve([2,4],t,[1],8)", "-e^(-2*t)+2"], ["ode", "bvp(-y,[y,yp],x,0,pi/2,0,1,100,sin(x))", null, 1e-5], ["ode", "wave(1,1,0.5,sin(pi*x),0,x,t,100,100,sin(pi*x)*cos(pi*t))", null, 1e-4],
  ["ode", "laplace2d(sin(pi*x),0,0,0,x,y,40,sin(pi*x)*sinh(pi*y)/sinh(pi))", null, 5e-4],
  ["transform", "laplace(t^2*e^t,t,s)", "2/(s-1)^3"], ["transform", "laplace(cos(2*t)+3,t,s)", "3/s+s/(s^2+4)"], ["transform", "invlaplace((s+1)/(s*(s+2)^2),s,t)", "t*e^(-2*t)/2-e^(-2*t)/4+1/4"],
  ["transform", "invlaplace(1/(s^2+2),s,t)", null], ["transform", "fourier(e^(-t^2/2),t,w)", "e^(-w^2/2)*sqrt(2*pi)"], ["transform", "fourier(e^(-3*abs(t)),t,w)", "6/(w^2+9)"], ["transform", "ifourier(1/(w^2+4),w,t)", "e^(-2*abs(t))/4"],
  ["transform", "fourierseries(x,x,pi,5)", null],
  ["signal", "fft([1,2,3,4,0,0,0,0])", null], ["signal", "fft([1,2,3,4,5,6])", "[21, -3+5.19615242271i, -3+1.73205080757i, -3, -3-1.73205080757i, -3-5.19615242271i]"], ["signal", "ifft([10,-2+2*i,-2,-2-2*i])", "[1, 2, 3, 4]"],
  ["signal", "convolve([1,2,3],[0,1,0.5])", "[0, 1, 2.5, 4, 1.5]"], ["signal", "xcorr([1,2,3],[1,1])", "[1, 3, 5, 3]"], ["signal", "filter([1],[1,-0.5],[1,0,0,0])", "[1, 0.5, 0.25, 0.125]"],
  ["signal", "fir(5,100,1000)", null], ["signal", "butter2(100,1000)", null], ["signal", "freqz([0.2,0.2,0.2,0.2,0.2],[1],64,1000)", null], ["signal", "dft([1,2,3,4,5,6])", "[21, -3+5.19615242271i, -3+1.73205080757i, -3, -3-1.73205080757i, -3-5.19615242271i]"],
  ["series", "prod(1+1/k^2,k,1,inf)", null],
];
for (const [g, cmd, want, tol] of CORE) { const r = run(cmd); check(g, r.ok && (want === null || r.text === want) && (tol === undefined || r.errorEstimate < tol), cmd + " -> " + J(r)); }
{ const r = out.find((o) => o.cmd.startsWith("prod(")); const ex = Math.sinh(Math.PI) / Math.PI, v = parseFloat(r.text); check("series", Math.abs(v - ex) <= r.err && r.err < 1e-9, "infinite-product estimate honest: |err| " + Math.abs(v - ex) + " <= estimate " + r.err); }
// explicit failures (never fabricated)
for (const cmd of ["inv([[1,2],[2,4]])", "chol([[1,2],[2,1]])", "invlaplace(s^2/(s+1),s,t)", "laplace(e^(t^2),t,s)", "fourier(t,t,w)", "wave(1,1,1,sin(pi*x),0,x,t,100,10)", "odesolve(y^2,y,t,1,0,2,rk45,1e-8)", "eig([[1,2],[3,4],[5,6]])", "odesolve(a*y,y,t,1,0,1,rk4,0.1)"]) {
  const r = run(cmd); check("errors", !r.ok && r.text === undefined && r.detail, cmd + " -> " + J(r)); }
{ const r = run("odesolve(-1000*(y-cos(t)),y,t,0,0,1,euler,0.01)"); check("errors", r.ok && /instability/.test(r.note), "explicit Euler on a stiff problem is flagged " + J(r)); }
// LaTeX and AST
for (const [tex, want] of [["\\mathcal{L}\\left\\{e^{-2t}\\sin(3t)\\right\\}", "3/((s+2)^2+9)"], ["\\mathcal{L}^{-1}\\left\\{\\frac{3}{(s+2)^2+9}\\right\\}", "e^(-2*t)*sin(3*t)"], ["\\det\\begin{bmatrix}1&2\\\\3&4\\end{bmatrix}", "-2"], ["\\operatorname{trace}\\left(\\begin{bmatrix}1&2\\\\3&4\\end{bmatrix}\\right)", "5"]]) {
  const d = parseLatex(tex), r = computeAst(E, d); check("latex", r.ok && r.text === want && d.schema === "psc-ast/4", tex + " -> " + J(r)); }
check("latex", parseExpr(E, "eig([[1,2],[2,1]])").root.fn === "eig", "cas node fn");
// API + TOOLS
{ const r = api({ op: "linalg", fn: "eig", args: [[[2, -1, 0], [-1, 2, -1], [0, -1, 2]]] }); check("api", r.ok && r.data.values.length === 3, "api linalg " + J(r));
  const r2 = api({ op: "ode", fn: "odesolve", args: ["[v,-0.4*v-4*x]", "[x,v]", "t", [1, 0], 0, 10, "rk4", 0.01] }); check("api", r2.ok && r2.data.x.length > 100, "api ode " + J(r2));
  const r3 = api({ op: "transform", fn: "laplace", args: ["e^(-2*t)*sin(3*t)", "t", "s"] }); check("api", r3.ok && r3.exact === "3/((s+2)^2+9)", "api transform " + J(r3));
  const r4 = api({ op: "signal", fn: "fft", args: [[1, 0, 0, 0]] }); check("api", r4.ok && r4.exact === "[1, 1, 1, 1]", "api signal " + J(r4));
  const r5 = api({ op: "linalg", fn: "nope", args: [] }); check("api", !r5.ok, "api rejects unknown fn");
  const sch = api({ op: "schema" }); check("api", sch.version === "psc-ast/4" && ["linalg", "ode", "transform", "signal"].every((n) => sch.tools.some((t) => t.name === n && t.functions)), "TOOLS lists the new ops");
  check("api", TOOLS.length >= 8, "TOOLS"); }
// UI helpers (text reshaping only)
check("ui", matText("1 2; 3 4") === "[[1,2],[3,4]]" && odeSystem("x'' = -0.4*x' - 4*x").rhs.join("|") === "xd|(-0.4*xd - 4*x)", "matText / odeSystem");
// timing of a long run
{ const t0 = performance.now(); const r = run("odesolve([v,-0.4*v-4*x],[x,v],t,[1,0],0,200,rk4,0.0001)"); const ms = performance.now() - t0; check("perf", r.ok && ms < 5000, "2,000,000-step RK4 run in " + ms.toFixed(0) + " ms"); out.push({ cmd: "perf-rk4-2e6", ms }); }
if (process.argv[3]) writeFileSync(process.argv[3], JSON.stringify(out));
const mand = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10].map((k) => { const r = Array.isArray(M[k]) ? M[k][0] : M[k]; return k + ":" + (r.ms || 0).toFixed(1) + "ms"; }).join(" ");
console.log("num " + E.version + ": " + checks + " checks, " + fails + " failed (" + Object.entries(groups).map(([g, [n, f]]) => g + " " + (n - f) + "/" + n).join(", ") + "); mandatory times " + mand + "; long RK4 " + out.find((o) => o.cmd === "perf-rk4-2e6").ms.toFixed(0) + " ms; WASM memory " + E.graph.memoryBytes() + " B");
process.exit(fails ? 1 : 0);
