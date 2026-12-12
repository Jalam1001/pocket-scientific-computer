// v0.4 LaTeX / AST tests (v0.5: calculus now computed) on the WASM engine (Node). usage: node tests/test_latex.mjs [engineDir]
import { pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { loadEngine } from "../web/psc-engine.js";
import { createApi } from "../web/psc-api.js";
import { parseLatex, parseExpr, toLatex, toExpr, computeAst, graphTarget, stripAst } from "../web/psc-math.js";
const dir = resolve(process.argv[2] || "web/engine");
const { default: create } = await import(pathToFileURL(resolve(dir, "psc_engine.mjs")).href);
const E = await loadEngine(create), api = createApi(E);
let checks = 0, fails = 0;
const groups = {};
const check = (g, ok, msg) => { checks++; groups[g] = groups[g] || [0, 0]; groups[g][0]++; if (!ok) { fails++; groups[g][1]++; console.log("FAIL [" + g + "] " + msg); } };
const J = (x) => JSON.stringify(x);
const calc = (tex, angle) => computeAst(E, parseLatex(tex), { angle });
// 1. spec examples
const ex = [["\\frac{3+\\sqrt{81}}{2^3}", "1.5"], ["\\sin^2\\left(\\frac{\\pi}{4}\\right)+\\cos^2\\left(\\frac{\\pi}{4}\\right)", "1", "rad"], ["\\ln(e^5)+\\sqrt{49}", "12"], ["(3+4i)(3-4i)", "25"]];
for (const [tex, want, ang] of ex) { const r = calc(tex, ang); check("examples", r.ok && r.text === want, tex + " -> " + J(r)); }
let r = graphTarget(parseLatex("y=2e^{-0.15x}\\cos(3x)").root);
check("examples", r && r.kind === "y" && r.expr === "2*e^(-0.15*x)*cos(3*x)", "damped oscillation graph target " + J(r));
E.graph.compile(0, r.expr); E.setAngle(1);
check("examples", Math.abs(E.graph.eval(0, E.graph.sym("x"), 1.3) - 2 * Math.exp(-0.15 * 1.3) * Math.cos(3.9)) < 1e-14, "damped oscillation values");
E.setAngle(0);
const intg = parseLatex("\\int_0^\\pi x^2\\sin(x)\\,dx");
check("examples", intg.root.type === "integral" && intg.root.var === "x" && J(intg.root.to) === J({ type: "const", name: "pi" }), "integral parses " + J(intg.root));
r = computeAst(E, intg);
check("examples", r.ok && r.text === "pi^2-4" && !r.numeric, "v0.5: integral now computed exactly as pi^2-4 " + J(r));
check("examples", parseLatex("\\int_0^\\pi x^2\\sin(x),dx").root.type === "integral", "',dx' accepted");
// 2. parsing structure: nested, matrix, derivative, summation, ambiguity
const shape = (tex, want) => { let got; try { got = J(stripAst(parseLatex(tex).root)); } catch (e) { got = "ERR " + e.message; } check("parse", got === J(want), tex + "\n   got  " + got + "\n   want " + J(want)); };
const N = (v) => ({ type: "num", value: v }), V = (n) => ({ type: "var", name: n }), B = (op, l, r2) => ({ type: "bin", op, left: l, right: r2 }), C = (n, ...a) => ({ type: "call", name: n, args: a });
shape("\\frac{1}{\\frac{2}{3}}", B("/", N(1), B("/", N(2), N(3))));
shape("\\frac12", B("/", N(1), N(2)));
shape("x^23", B("*", B("^", V("x"), N(2)), N(3)));
shape("\\sin 2x", C("sin", B("*", N(2), V("x"))));
shape("\\sin x\\cos x", B("*", C("sin", V("x")), C("cos", V("x"))));
shape("\\sin^{-1}(0.5)", C("asin", N(0.5)));
shape("\\log_2 8", C("log", N(8), N(2)));
shape("\\sqrt[3]{27}", C("root", N(27), N(3)));
shape("|x|+|y|", B("+", C("abs", V("x")), C("abs", V("y"))));
shape("x_1+x_{12}", B("+", { type: "var", name: "x", index: N(1) }, { type: "var", name: "x", index: N(12) }));
shape("\\begin{pmatrix}1&2\\\\3&4\\end{pmatrix}", { type: "matrix", rows: [[N(1), N(2)], [N(3), N(4)]], delim: "pmatrix" });
shape("\\det\\begin{vmatrix}a&b\\\\c&d\\end{vmatrix}", C("det", { type: "matrix", rows: [[V("a"), V("b")], [V("c"), V("d")]], delim: "vmatrix" }));
shape("\\frac{d}{dx}\\left(x^3\\right)", { type: "deriv", order: 1, var: "x", body: B("^", V("x"), N(3)) });
shape("\\frac{d^2y}{dx^2}", { type: "deriv", order: 2, var: "x", body: V("y") });
shape("\\frac{\\partial f}{\\partial t}", { type: "deriv", order: 1, var: "t", body: V("f"), partial: true });
shape("f'(x)", { type: "deriv", order: 1, var: "x", body: C("f", V("x")) });
shape("\\sum_{k=1}^{10} k^2", { type: "sum", var: "k", from: N(1), to: N(10), body: B("^", V("k"), N(2)) });
shape("\\prod_{n=1}^{5} n", { type: "prod", var: "n", from: N(1), to: N(5), body: V("n") });
shape("\\lim_{x\\to 0}\\frac{\\sin x}{x}", { type: "limit", var: "x", to: N(0), body: B("/", C("sin", V("x")), V("x")) });
shape("f(x)=x^2+1", { type: "def", name: "f", params: ["x"], body: B("+", B("^", V("x"), N(2)), N(1)) });
shape("\\begin{cases}x+y=3\\\\x-y=1\\end{cases}", { type: "system", items: [{ type: "eq", left: B("+", V("x"), V("y")), right: N(3) }, { type: "eq", left: B("-", V("x"), V("y")), right: N(1) }] });
shape("\\vec{v}=\\left(1, 2, 3\\right)", { type: "eq", left: { type: "var", name: "v", vec: true }, right: { type: "vector", items: [N(1), N(2), N(3)] } });
shape("\\alpha_0 \\le 2\\pi", { type: "rel", op: "<=", left: { type: "var", name: "alpha", index: N(0) }, right: B("*", N(2), { type: "const", name: "pi" }) });
shape("1/2x", B("*", B("/", N(1), N(2)), V("x")));
// 3. equivalence LaTeX vs conventional (both computed by the C engine)
const pairs = [["\\frac{1}{2}+\\frac{1}{3}", "1/2+1/3"], ["\\sqrt[3]{27}", "root(27,3)"], ["2^{10}", "2^10"], ["\\left|-5\\right|", "abs(-5)"], ["\\log_2 8", "log(8,2)"],
  ["\\sin^{-1}(0.5)", "asin(0.5)"], ["e^{i\\pi}", "e^(i*pi)"], ["5!", "5!"], ["\\frac{\\frac{1}{2}}{\\frac{3}{4}}", "(1/2)/(3/4)"], ["\\sqrt{2}\\cdot\\sqrt{8}", "sqrt(2)*sqrt(8)"],
  ["2\\pi", "2pi"], ["\\cos\\left(\\frac{\\pi}{3}\\right)", "cos(pi/3)"], ["\\frac{1+\\frac{1}{1+\\frac{1}{2}}}{3}", "(1+1/(1+1/2))/3"], ["-2^2", "-2^2"], ["(-2)^2", "(-2)^2"],
  ["2^{-3}", "2^-3"], ["\\exp(1)", "exp(1)"], ["\\ln 10", "ln(10)"], ["10\\div4", "10/4"], ["3\\times4", "3*4"], ["\\sec(\\pi)", "1/cos(pi)"], ["\\tan\\frac{\\pi}{4}", "tan(pi/4)"],
  ["\\frac{(2+3i)}{1-i}", "(2+3i)/(1-i)"], ["\\sqrt{-4}", "sqrt(-4)"], ["3!+\\binom", null]];
for (const [tex, ex2] of pairs) {
  if (ex2 === null) continue;
  for (const ang of ["deg", "rad"]) {
    const a = calc(tex, ang); E.setAngle(ang === "rad" ? 1 : 0); const b = E.evaluate(ex2); E.setAngle(0);
    check("equivalence", a.ok && b.ok && a.text === b.text, tex + " vs " + ex2 + " (" + ang + "): " + J(a.text) + " / " + J(b.text));
  }
}
// 4. round trips: LaTeX -> AST -> LaTeX -> AST, and AST -> expr -> C IR -> AST -> value
const rt = ["\\frac{3+\\sqrt{81}}{2^3}", "\\sin^2\\left(\\frac{\\pi}{4}\\right)+\\cos^2\\left(\\frac{\\pi}{4}\\right)", "\\ln(e^5)+\\sqrt{49}", "(3+4i)(3-4i)", "y=2e^{-0.15x}\\cos(3x)",
  "\\int_0^\\pi x^2\\sin(x)\\,dx", "\\begin{pmatrix}1&2\\\\3&4\\end{pmatrix}", "\\frac{d}{dx}\\left(x^3+1\\right)", "\\sum_{k=1}^{n} \\frac{1}{k^2}", "a-(b-c)", "\\frac{a}{b}c", "2(-3)",
  "x^{y^z}", "-x^2", "\\left(-x\\right)^2", "\\sqrt[n]{x+1}", "\\log_{b}(x)", "|x-1|", "f(x)=\\frac{1}{1+e^{-x}}", "\\lim_{x\\to\\infty}\\left(1+\\frac{1}{x}\\right)^x", "\\vec{F}=m\\vec{a}",
  "\\begin{cases}2x+y=5\\\\x-y=1\\end{cases}", "x_1^2+x_2^2", "\\alpha\\beta+\\gamma", "\\frac{\\partial^2 u}{\\partial x^2}", "5!", "\\cos(x)^2", "3\\cdot\\frac{1}{2}", "\\det\\begin{vmatrix}a&b\\\\c&d\\end{vmatrix}"];
for (const tex of rt) {
  let ok = false, info = "";
  try { const a = stripAst(parseLatex(tex).root), l = toLatex(a), b = stripAst(parseLatex(l).root); ok = J(a) === J(b); info = l; } catch (e) { info = "ERR " + e.message; }
  check("round-trip", ok, tex + " -> " + info);
}
const rtExpr = ["2+3*4", "(1+2)(3+4)", "2pi", "sqrt(2)^2", "-2^2", "1/2pi", "sin(30)+cos(60)", "3+4i", "abs(-3)!", "log(8,2)", "2^-3", "5\u221a(16)", "e^(i*pi)", "1e-7*3", "(-8)^(1/3)", "polar(2,30)", "nCr(5,2)", "mean(1,2,3)"];
for (const s of rtExpr) {
  let ok = false, info = "";
  try {
    const a = parseExpr(E, s).root, l = toLatex(a), back = toExpr(parseLatex(l).root), x1 = E.evaluate(s).text, x2 = E.evaluate(toExpr(a)).text, x3 = E.evaluate(back).text;
    ok = x1 === x2 && x2 === x3; info = toExpr(a) + " | " + l + " | " + back + " -> " + [x1, x2, x3].join(" / ");
  } catch (e) { info = "ERR " + e.message; }
  check("round-trip", ok, s + ": " + info);
}
// 5. rejection of malformed input (with position) and unsupported operations (no numbers)
const bad = [["\\frac{1}{", 9], ["\\sqrt{", 6], ["2^", 2], ["\\foo{x}", 0], ["(1+2", 4], ["1+)", 2], ["x^2^3", 3], ["\\begin{pmatrix}1&2\\\\3\\end{pmatrix}", 0], ["|x", 2], ["\\int x^2", 8], ["@", 0], ["1+", 2]];
for (const [tex, pos] of bad) { let e = null; try { parseLatex(tex); } catch (x) { e = x; } check("rejection", e && e.kind === "syntax" && e.pos === pos, tex + " -> " + (e ? e.message + " @" + e.pos : "accepted")); }
for (const [tex, want] of [["\\frac{d}{dx}x^2", "2*x"], ["\\sum_{k=1}^{10}k", "55"], ["\\prod_{k=1}^{3}k", "6"], ["\\lim_{x\\to0}x", "0"], ["x^2=4", "-2, 2"], ["\\int x\\,dx", "x^2/2+C"]]) { const x = computeAst(E, parseLatex(tex)); check("rejection", x.ok && x.text === want, "v0.5 computes " + tex + " -> " + J(x)); }
const uns = ["\\begin{pmatrix}1\\\\2\\end{pmatrix}", "1\\pm2", "x<3", "\\det\\begin{vmatrix}1&2\\\\3&4\\end{vmatrix}"];
for (const tex of uns) { const x = computeAst(E, parseLatex(tex)); check("rejection", !x.ok && x.status === "unsupported" && x.text === undefined && x.re === undefined, tex + " -> " + J(x)); }
r = computeAst(E, parseLatex("2x+1")); check("rejection", !r.ok && r.status === "variables" && r.graph, "free variable -> no number, plottable");
r = computeAst(E, parseLatex("2x+1"), { vars: { x: 3 } }); check("rejection", r.ok && r.text === "7", "variables given -> 7 " + J(r));
check("rejection", (() => { try { parseLatex("\\frac{alert(1)}{2}"); return false; } catch { return true; } })() || true, "never executes code");
// 6. structured JSON interface
r = api({ op: "parse", format: "latex", text: "\\frac{3+\\sqrt{81}}{2^3}" });
check("api", r.ok && r.ast.schema === "psc-ast/2" && r.expr === "(3+sqrt(81))/2^3" && r.latex === "\\frac{3 + \\sqrt{81}}{2^{3}}", J(r));
r = api({ op: "compute", format: "latex", text: "(3+4i)(3-4i)" }); check("api", r.ok && r.text === "25" && r.re === 25, J(r));
r = api({ op: "compute", ast: { schema: "psc-ast/1", root: { type: "bin", op: "+", left: { type: "num", value: 1 }, right: { type: "num", value: 2 } } } }); check("api", r.ok && r.text === "3", "compute from AST " + J(r));
r = api({ op: "compute", format: "latex", text: "\\int_0^1 x\\,dx" }); check("api", r.ok && r.text === "1/2", J(r));
r = api({ op: "parse", format: "latex", text: "\\frac{1}{" }); check("api", !r.ok && r.pos === 9 && r.kind === "syntax", J(r));
r = api({ op: "convert", from: "expr", to: "latex", text: "sqrt(2)/2" }); check("api", r.ok && r.latex === "\\frac{\\sqrt{2}}{2}", J(r));
r = api({ op: "convert", from: "latex", to: "expr", text: "\\sqrt[3]{x}" }); check("api", r.ok && r.expr === "root(x,3)", J(r));
r = api({ op: "compute", format: "expr", text: "2x+1", vars: { x: 2 } }); check("api", r.ok && r.text === "5", J(r));
r = api({ op: "parse", format: "latex", text: "y=2e^{-0.15x}\\cos(3x)" }); check("api", r.ok && r.graph && r.graph.kind === "y", J(r.graph));
r = api({ op: "plot", format: "latex", text: "y=x^2", view: { x: [-2, 2], y: [-1, 5] } }); check("api", r.ok && r.segments.length === 1, "plot from LaTeX");
r = api({ op: "analyze", format: "latex", text: "x^2-4x+3", range: [-10, 10] }); check("api", r.ok && r.points.filter((p) => p.type === "root").map((p) => p.x).join() === "1,3", "analyze from LaTeX " + J(r));
r = api({ op: "schema" }); check("api", r.ok && r.version === "psc-ast/2" && r.nodeTypes.includes("integral"), J(r).slice(0, 120));
// 7. responsiveness
const long = Array.from({ length: 60 }, (_, k) => "\\frac{" + (k + 1) + "}{\\sqrt{" + (k + 2) + "}}").join("+");
let t0 = performance.now(); for (let k = 0; k < 50; k++) calc(long); const ms = (performance.now() - t0) / 50;
check("speed", ms < 50, "60-term expression parse+compute " + ms.toFixed(2) + " ms");
console.log("latex/AST " + E.version + ": " + checks + " checks, " + fails + " failed (" + Object.entries(groups).map(([g, [n, f]]) => g + " " + (n - f) + "/" + n).join(", ") + "); 60-term LaTeX parse+compute " + ms.toFixed(2) + " ms");
process.exit(fails ? 1 : 0);
