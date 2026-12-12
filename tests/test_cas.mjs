// v0.5 computer-algebra acceptance + regression tests on the WASM engine (Node).
// usage: node tests/test_cas.mjs [engineDir]
import { pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { loadEngine } from "../web/psc-engine.js";
import { createApi } from "../web/psc-api.js";
import { parseLatex, parseExpr, toLatex, toExpr, computeAst } from "../web/psc-math.js";
const dir = resolve(process.argv[2] || "web/engine");
const { default: create } = await import(pathToFileURL(resolve(dir, "psc_engine.mjs")).href);
const E = await loadEngine(create), api = createApi(E);
let checks = 0, fails = 0; const groups = {};
const check = (g, ok, msg) => { checks++; groups[g] = groups[g] || [0, 0]; groups[g][0]++; if (!ok) { fails++; groups[g][1]++; console.log("FAIL [" + g + "] " + msg); } };
const J = (x) => JSON.stringify(x);
// The seven acceptance tests: LaTeX and standard input, through computeAst (UI path) and the JSON API.
export const ACCEPT = [
  ["d/dx (x^3+2x^2+5x)", "\\frac{d}{dx}\\left(x^3+2x^2+5x\\right)", "diff(x^3+2x^2+5x, x)", "3*x^2+4*x+5"],
  ["int_0^2 x^2", "\\int_0^2 x^2\\,dx", "integrate(x^2, x, 0, 2)", "8/3"],
  ["int_0^inf x^2/(x^2+4)^3", "\\int_0^\\infty \\frac{x^2}{(x^2+4)^3}\\,dx", "integrate(x^2/(x^2+4)^3, x, 0, inf)", "pi/128"],
  ["int_0^inf x^2 e^-2x cos 3x", "\\int_0^{\\infty} x^2 e^{-2x}\\cos(3x)\\,dx", "integrate(x^2*e^(-2x)*cos(3x), x, 0, inf)", "-92/2197"],
  ["solve cubic", "x^3-6x^2+11x-6=0", "solve(x^3-6x^2+11x-6=0, x)", "1, 2, 3"],
  ["lim sin(x)/x", "\\lim_{x\\to 0}\\frac{\\sin x}{x}", "limit(sin(x)/x, x, 0)", "1"],
  ["Maclaurin e^x order 5", "\\operatorname{taylor}\\left(e^x, x, 0, 5\\right)", "taylor(e^x, x, 0, 5)", "1+x+x^2/2+x^3/6+x^4/24+x^5/120"],
];
const approxWant = [null, 8 / 3, Math.PI / 128, -92 / 2197, null, 1, null];
ACCEPT.forEach(([name, tex, std, want], i) => {
  const a = computeAst(E, parseLatex(tex)), b = computeAst(E, parseExpr(E, std));
  const c = api({ op: "compute", format: "latex", text: tex }), d = api({ op: "compute", format: "expr", text: std });
  for (const [how, r] of [["LaTeX/UI", a], ["standard/UI", b], ["LaTeX/API", c], ["standard/API", d]])
    check("acceptance", r.ok && r.text === want && r.numeric === false, name + " [" + how + "] -> " + J(r));
  if (approxWant[i] !== null) check("acceptance", Math.abs(a.approx - approxWant[i]) < 1e-14, name + " approx " + a.approx);
});
check("acceptance", J(api({ op: "solve", format: "expr", text: "x^3-6x^2+11x-6=0", var: "x" }).roots) === J(["1", "2", "3"]), "solve op roots");
// Additional capabilities
const more = [
  ["partial derivative", "diff(x^2*y+sin(x*y), y)", (r) => r.ok && r.text === "x^2+x*cos(x*y)"],
  ["partial derivative (LaTeX)", "\\frac{\\partial}{\\partial y}\\left(x^2y+\\sin(xy)\\right)", (r) => r.ok && r.text === "x^2+x*cos(x*y)"],
  ["second derivative", "diff(x^4, x, 2)", (r) => r.ok && r.text === "12*x^2"],
  ["indefinite integral (parts)", "integrate(x*e^x, x)", (r) => r.ok && r.text === "x*e^x-e^x+C"],
  ["indefinite integral (LaTeX)", "\\int x\\cos(x)\\,dx", (r) => r.ok && r.text === "x*sin(x)+cos(x)+C"],
  ["indefinite atan", "integrate(1/(x^2+4), x)", (r) => r.ok && r.text === "atan(x/2)/2+C"],
  ["definite pi^2-4 (v0.4 example)", "\\int_0^\\pi x^2\\sin(x)\\,dx", (r) => r.ok && r.text === "pi^2-4"],
  ["improper both infinite", "integrate(1/(1+x^2), x, -inf, inf)", (r) => r.ok && r.text === "pi"],
  ["improper via antiderivative", "integrate(e^(-x), x, 0, inf)", (r) => r.ok && r.text === "1"],
  ["numerical integration with error estimate", "nintegrate(e^(-x^2), x, 0, 1)", (r) => r.ok && r.numeric && Math.abs(r.approx - 0.746824132812427) < 1e-12 && r.errorEstimate < 1e-9],
  ["symbolic fails -> numeric fallback", "integrate(sin(x)/x, x, 0, 1)", (r) => r.ok && r.numeric && Math.abs(r.approx - 0.946083070367183) < 1e-12 && r.errorEstimate >= 0],
  ["divergent integral flagged", "\\int_1^\\infty \\frac{1}{x}\\,dx", (r) => !r.ok && r.status === "divergent" && r.text === undefined && r.approx === undefined],
  ["divergent at endpoint", "integrate(1/x^2, x, 0, 1)", (r) => !r.ok && r.status === "divergent"],
  ["oscillating, not convergent", "integrate(sin(x), x, 0, inf)", (r) => !r.ok && r.status === "divergent"],
  ["unsupported: no elementary antiderivative", "\\int e^{x^2}\\,dx", (r) => !r.ok && r.status === "unsupported" && r.text === undefined],
  ["unsupported: infinite series", "\\sum_{k=1}^{\\infty}\\frac{1}{k^2}", (r) => !r.ok && r.status === "unsupported" && r.text === undefined],
  ["unsupported: matrix", "\\begin{pmatrix}1&2\\\\3&4\\end{pmatrix}", (r) => !r.ok && r.status === "unsupported"],
  ["limit 0/0 twice", "limit((1-cos(x))/x^2, x, 0)", (r) => r.ok && r.text === "1/2"],
  ["limit at infinity", "\\lim_{x\\to\\infty}x^2e^{-x}", (r) => r.ok && r.text === "0"],
  ["limit of rational at infinity", "limit((3x^2+1)/(x^2-5), x, inf)", (r) => r.ok && r.text === "3"],
  ["Taylor sin order 7", "taylor(sin(x), x, 0, 7)", (r) => r.ok && r.text === "x-x^3/6+x^5/120-x^7/5040"],
  ["Taylor about a=1", "taylor(ln(x), x, 1, 3)", (r) => r.ok && r.text === "x-1-(x-1)^2/2+(x-1)^3/3"],
  ["quadratic with complex roots", "solve(x^2+1=0, x)", (r) => r.ok && r.text === "-i, i"],
  ["quadratic irrational roots", "solve(x^2-2=0, x)", (r) => r.ok && r.text === "-sqrt(2), sqrt(2)"],
  ["non-polynomial numeric solve", "solve(cos(x)=x, x)", (r) => r.ok && r.numeric && Math.abs(r.approx[0] - 0.739085133215161) < 1e-12],
  ["finite sum", "\\sum_{k=1}^{10}k^2", (r) => r.ok && r.text === "385"],
  ["nested: 2*integral+1 (LaTeX)", "2\\int_0^1 x\\,dx+1", (r) => r.ok && r.text === "2"],
  ["not a function in the engine", "integrate(gamma(x), x, 0, 1)", (r) => !r.ok],
];
for (const [name, src, ok] of more) {
  const isTex = src.includes("\\"); let r;
  try { r = computeAst(E, isTex ? parseLatex(src) : parseExpr(E, src)); } catch (e) { r = { ok: false, threw: e.message }; }
  check("capabilities", ok(r), name + ": " + src + " -> " + J(r));
}
// Round trip: LaTeX -> AST -> computational syntax -> AST -> same result
for (const [, tex, std, want] of ACCEPT) {
  const a = parseLatex(tex).root, e = toExpr(a), b = parseExpr(E, e).root, l = toLatex(b), c = parseLatex(l).root;
  check("round-trip", computeAst(E, b).text === want && computeAst(E, c).text === want, tex + " -> " + e + " -> " + l);
}
// No code execution and robust errors
for (const src of ["integrate(", "diff(x*y)", "solve(x+y=1)", "taylor(1/x, x, 0, 3)", "limit(abs(x)/x, x, 0)", "integrate(x, x, 0)", "x^(1/0)"]) {
  let r; try { r = E.cas(src); } catch (e) { r = { ok: false, threw: String(e) }; }
  check("errors", r.ok === false && !r.threw && typeof r.detail === "string", src + " -> " + J(r));
}
// Performance and memory
const t0 = performance.now(); let peak = 0;
for (let k = 0; k < 20; k++) for (const [, , std] of ACCEPT) { const r = E.cas(toExpr(parseExpr(E, std).root)); peak = Math.max(peak, r.arenaBytes || 0); }
const ms = (performance.now() - t0) / (20 * ACCEPT.length);
check("performance", ms < 30, "mean acceptance computation " + ms.toFixed(2) + " ms");
console.log("cas " + E.version + ": " + checks + " checks, " + fails + " failed (" + Object.entries(groups).map(([g, [n, f]]) => g + " " + (n - f) + "/" + n).join(", ") + "); mean " + ms.toFixed(2) + " ms per acceptance problem; peak arena " + peak + " B of 2097152 B; WASM memory " + E.graph.memoryBytes() + " B");
process.exit(fails ? 1 : 0);
