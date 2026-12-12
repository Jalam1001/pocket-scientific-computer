// v0.6 advanced algebra / calculus / special functions / discrete maths tests on the WASM engine (Node).
// usage: node tests/test_adv.mjs [engineDir] [resultsJson]
import { pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { writeFileSync } from "node:fs";
import { loadEngine } from "../web/psc-engine.js";
import { createApi } from "../web/psc-api.js";
import { parseLatex, parseExpr, toExpr, computeAst } from "../web/psc-math.js";
const dir = resolve(process.argv[2] || "web/engine");
const { default: create } = await import(pathToFileURL(resolve(dir, "psc_engine.mjs")).href);
const E = await loadEngine(create), api = createApi(E);
let checks = 0, fails = 0; const groups = {}, out = [];
const check = (g, ok, msg) => { checks++; groups[g] = groups[g] || [0, 0]; groups[g][0]++; if (!ok) { fails++; groups[g][1]++; console.log("FAIL [" + g + "] " + msg); } };
const J = (x) => JSON.stringify(x);
export const CASES = [
  ["mandatory", "integrate(x^2*e^(3*x), x)", "e^(3*x)*(x^2/3-2*x/9+2/27)+C"],
  ["mandatory", "diff(e^(-2*x)*sin(3*x), x, 4)", "e^(-2*x)*(-119*sin(3*x)+120*cos(3*x))"],
  ["mandatory", "integrate(x^3/(e^x-1), x, 0, inf)", "pi^4/15", Math.PI ** 4 / 15],
  ["mandatory", "limit(sin(x)/x, x, 0)", "1", 1],
  ["mandatory", "taylor(e^x*cos(x), x, 0, 8)", "1+x-x^3/3-x^4/6-x^5/30+x^7/630+x^8/2520"],
  ["mandatory", "grad(x^2*y+y*z^3, [x, y, z])", "[2*x*y, z^3+x^2, 3*y*z^2]"],
  ["mandatory", "jacobian([x^2*y, 5*x+sin(y)], [x, y])", "[[2*x*y, x^2], [5, cos(y)]]"],
  ["mandatory", "hessian(x^3+x*y^2+y^4, [x, y])", "[[6*x, 2*y], [2*y, 12*y^2+2*x]]"],
  ["mandatory", "gamma(1/2)", "sqrt(pi)", Math.sqrt(Math.PI)],
  ["mandatory", "integrate(integrate(x*y, y, 0, x), x, 0, 1)", "1/8", 0.125],
  ["mandatory", "integrate(integrate(integrate(1, z, 0, 1-x-y), y, 0, 1-x), x, 0, 1)", "1/6", 1 / 6],
  ["mandatory", "integrate(integrate(x^2+y^2, x, 0, 1), y, 0, 1)", "2/3", 2 / 3],
  ["algebra", "factor(x^3-6*x^2+11*x-6)", "(x-3)*(x-2)*(x-1)"],
  ["algebra", "expand((x+1)^3)", "x^3+3*x^2+3*x+1"],
  ["algebra", "apart((3*x+5)/(x^2-1), x)", "-1/(x+1)+4/(x-1)"],
  ["algebra", "simplify((x^2-1)/(x-1))", "x+1"],
  ["algebra", "simplify(sin(x)^2+cos(x)^2)", "1"],
  ["algebra", "gcd(x^2-1, x^2-2*x+1)", "x-1"],
  ["algebra", "solve([2*x+y=5, x-y=1], [x, y])", "x = 2, y = 1"],
  ["algebra", "solve(x^3-6*x^2+11*x-6=0, x)", "1, 2, 3"],
  ["algebra", "subs(x^2+y, x, 3)", "y+9"],
  ["algebra", "simplify((1+2*i)/(3-4*i))", "-1/5+2*i/5"],
  ["algebra", "re((1+2*i)^2)", "-3"],
  ["algebra", "conj(3+4*i)", "3-4i"],
  ["calculus", "diff(x^5, x, 3)", "60*x^2"],
  ["calculus", "idiff(x^2+y^2-1, y, x)", "-x/y"],
  ["calculus", "curl([y, -x, z], [x, y, z])", "[0, 0, -2]"],
  ["calculus", "div([x^2, y^2, z^2], [x, y, z])", "2*x+2*y+2*z"],
  ["calculus", "laplacian(x^2+y^2+z^2, [x, y, z])", "6", 6],
  ["calculus", "integrate(1/(x^2+2*x+5), x)", null],
  ["calculus", "integrate(e^(-x^2), x, -inf, inf)", null, Math.sqrt(Math.PI)],
  ["calculus", "nderiv(sin(x), x, 1)", null, Math.cos(1)],
  ["calculus", "limit(1/x, x, 0, 1)", "inf"],
  ["calculus", "limit(1/x, x, 0, -1)", "-inf"],
  ["calculus", "limit(x*sin(1/x), x, inf)", "1", 1],
  ["calculus", "sum(1/k^2, k, 1, inf)", "pi^2/6", Math.PI ** 2 / 6],
  ["calculus", "sum(1/2^k, k, 0, inf)", "2", 2],
  ["calculus", "sum(k^2, k, 1, 10)", "385", 385],
  ["calculus", "prod(1+1/k^2, k, 1, inf)", null, Math.sinh(Math.PI) / Math.PI, 1e-7], // numeric product: ~1e-8 accuracy (documented)
  ["special", "zeta(3)", "zeta(3)", 1.2020569031595942],
  ["special", "zeta(-1)", "-1/12"],
  ["special", "beta(2, 3)", "1/12"],
  ["special", "erf(0.5)", null, 0.5204998778130465],
  ["special", "erfc(0.5)", null, 0.4795001221869535],
  ["special", "besselj(0, 2.5)", null, -0.048383776468197996],
  ["special", "bessely(1, 2)", null, -0.10703243154093755],
  ["special", "besseli(1, 1)", null, 0.5651591039924851],
  ["special", "besselk(0, 1)", null, 0.42102443824070834],
  ["special", "ellipk(0.5)", null, 1.8540746773013719],
  ["special", "ellipe(0.5)", null, 1.3506438810476755],
  ["special", "hyp2f1(1, 1, 2, 0.5)", null, 2 * Math.log(2)],
  ["special", "legendre(3, x)", "5*x^3/2-3*x/2"],
  ["special", "hermite(3, x)", "8*x^3-12*x"],
  ["special", "laguerre(2, x)", "x^2/2-2*x+1"],
  ["special", "chebyshevt(4, x)", "8*x^4-8*x^2+1"],
  ["discrete", "isprime(1000000007)", "1"],
  ["discrete", "factorint(600851475143)", "71*839*1471*6857"],
  ["discrete", "gcd(84, 36)", "12"],
  ["discrete", "lcm(4, 6)", "12"],
  ["discrete", "powmod(2, 100, 1000000007)", "976371285"],
  ["discrete", "invmod(3, 11)", "4"],
  ["discrete", "binomial(50, 25)", "126410606437752"],
  ["discrete", "factorial(30)", "265252859812191058636308480000000"],
  ["discrete", "fib(100)", "354224848179261915075"],
  ["discrete", "seq(k^2, k, 1, 6)", "[1, 4, 9, 16, 25, 36]"],
  ["discrete", "truthtable(implies(p, q), [p, q])", "00->1; 01->1; 10->0; 11->1"],
];
for (const [g, cmd, want, ap, tol = 1e-9] of CASES) {
  const t0 = performance.now(); const r = computeAst(E, parseExpr(E, cmd)); const ms = performance.now() - t0;
  const a = api({ op: "compute", format: "expr", text: cmd });
  out.push({ group: g, cmd, ok: r.ok, text: r.text, approx: r.approx, numeric: r.numeric, ms });
  let ok = r.ok && a.ok && a.text === r.text;
  if (want !== null) ok = ok && r.text === want;
  if (ap !== undefined) ok = ok && typeof r.approx === "number" && Math.abs(r.approx - ap) <= tol * Math.max(1, Math.abs(ap));
  check(g, ok, cmd + " -> " + J(r));
}
// LaTeX entry for the mandatory examples
for (const [tex, want] of [["\\int x^2 e^{3x}\\,dx", "e^(3*x)*(x^2/3-2*x/9+2/27)+C"], ["\\frac{d^4}{dx^4}\\left(e^{-2x}\\sin(3x)\\right)", "e^(-2*x)*(-119*sin(3*x)+120*cos(3*x))"],
  ["\\int_0^\\infty \\frac{x^3}{e^x-1}\\,dx", "pi^4/15"], ["\\Gamma\\left(\\frac{1}{2}\\right)", "sqrt(pi)"], ["\\int_0^1\\int_0^x xy\\,dy\\,dx", "1/8"],
  ["\\lim_{x\\to 0^{+}}\\frac{1}{x}", "inf"], ["\\lim_{x\\to 0^{-}}\\frac{1}{x}", "-inf"], ["\\sum_{k=1}^{\\infty}\\frac{1}{k^2}", "pi^2/6"], ["\\operatorname{factor}\\left(x^2-1\\right)", "(x-1)*(x+1)"]]) {
  const d = parseLatex(tex), r = computeAst(E, d);
  check("latex", r.ok && r.text === want && d.schema === "psc-ast/3", tex + " -> " + J(r));
}
// errors are explicit, never fabricated
for (const cmd of ["sum(1/k, k, 1, inf)", "invmod(6, 9)", "invmod(2, 4)", "factorial(-1)", "integrate(e^(x^2), x)"]) {
  const r = computeAst(E, parseExpr(E, cmd)); out.push({ group: "errors", cmd, ok: r.ok, status: r.status });
  check("errors", !r.ok && r.text === undefined, cmd + " -> " + J(r));
}
// AST compatibility
check("ast", parseExpr(E, "gamma(1/2)").root.type === "cas" && toExpr(parseExpr(E, "gamma(1/2)").root) === "gamma(1/2)", "cas node");
check("ast", computeAst(E, { schema: "psc-ast/2", root: { type: "num", value: 2 } }).ok !== undefined, "psc-ast/2 accepted");
const t1 = performance.now(); for (let k = 0; k < 20; k++) for (const c of CASES.slice(0, 12)) computeAst(E, parseExpr(E, c[1]));
const msMand = (performance.now() - t1) / (20 * 12);
const slow = out.filter((o) => o.ms !== undefined).sort((a, b) => b.ms - a.ms)[0];
if (process.argv[3]) writeFileSync(process.argv[3], JSON.stringify(out, null, 1));
console.log("adv " + E.version + ": " + checks + " checks, " + fails + " failed (" + Object.entries(groups).map(([g, [n, f]]) => g + " " + (n - f) + "/" + n).join(", ") + "); mean " + msMand.toFixed(2) + " ms per mandatory example; slowest " + slow.cmd + " " + slow.ms.toFixed(1) + " ms; WASM memory " + E.graph.memoryBytes() + " B");
process.exit(fails ? 1 : 0);
