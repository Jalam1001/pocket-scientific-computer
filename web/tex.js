// Pocket Scientific Computer - LaTeX mode (v0.4). UI only: parsing and
// conversion live in psc-math.js (no evaluation), every number comes from the
// C/WASM engine, rendering is the locally bundled KaTeX (vendor/katex).
import { parseLatex, parseExpr, toLatex, toExpr, computeAst, graphTarget, analyzeAst, solveTarget, isCas } from "./psc-math.js";

export const TEX_EXAMPLES = [
  { name: "Fraction with root = 1.5", text: "\\frac{3+\\sqrt{81}}{2^3}" },
  { name: "sin\u00b2 + cos\u00b2 = 1 (RAD)", text: "\\sin^2\\left(\\frac{\\pi}{4}\\right)+\\cos^2\\left(\\frac{\\pi}{4}\\right)", angle: 1 },
  { name: "ln(e\u2075) + \u221a49 = 12", text: "\\ln(e^5)+\\sqrt{49}" },
  { name: "Complex: (3+4i)(3\u22124i) = 25", text: "(3+4i)(3-4i)" },
  { name: "Damped oscillation \u2192 PLOT", text: "y=2e^{-0.15x}\\cos(3x)" },
  { name: "Definite integral = \u03c0\u00b2 \u2212 4", text: "\\int_0^\\pi x^2\\sin(x)\\,dx" },
  { name: "Nested fraction", text: "\\frac{1+\\frac{1}{1+\\frac{1}{2}}}{3}" },
  { name: "nth root and log base", text: "\\sqrt[3]{27}+\\log_2 8" },
  { name: "Euler's identity", text: "e^{i\\pi}+1" },
  { name: "Matrix (render only)", text: "\\begin{pmatrix}1&2\\\\3&4\\end{pmatrix}" },
  { name: "Derivative d/dx x\u00b3", text: "\\frac{d}{dx}\\left(x^3\\right)" },
  { name: "Summation \u03a3k\u00b2 = 385", text: "\\sum_{k=1}^{10} k^2" },
  { name: "System of equations (render only)", text: "\\begin{cases}2x+y=5\\\\x-y=1\\end{cases}" },
  { name: "Polar rose \u2192 PLOT", text: "r=4\\cos(3\\theta)" },
  { name: "Logistic function \u2192 PLOT", text: "f(x)=\\frac{1}{1+e^{-x}}" },
  { name: "Python-style expression", mode: "expr", text: "math.sqrt(2)**2 + 3*(4+1)" },
  { name: "CAS: d/dx (x\u00b3+2x\u00b2+5x)", text: "\\frac{d}{dx}\\left(x^3+2x^2+5x\\right)" },
  { name: "CAS: \u222b\u2080\u00b2 x\u00b2 dx = 8/3", text: "\\int_0^2 x^2\\,dx" },
  { name: "CAS: \u222b\u2080^\u221e x\u00b2/(x\u00b2+4)\u00b3 dx = \u03c0/128", text: "\\int_0^\\infty \\frac{x^2}{(x^2+4)^3}\\,dx" },
  { name: "CAS: \u222b\u2080^\u221e x\u00b2e^{\u22122x}cos 3x dx", text: "\\int_0^{\\infty} x^2 e^{-2x}\\cos(3x)\\,dx" },
  { name: "CAS: solve x\u00b3\u22126x\u00b2+11x\u22126 = 0", text: "x^3-6x^2+11x-6=0" },
  { name: "CAS: lim sin(x)/x", text: "\\lim_{x\\to 0}\\frac{\\sin x}{x}" },
  { name: "CAS: Maclaurin series of e^x", text: "\\operatorname{taylor}\\left(e^x, x, 0, 5\\right)" },
  { name: "CAS: partial derivative \u2202/\u2202y", text: "\\frac{\\partial}{\\partial y}\\left(x^2y+\\sin(xy)\\right)" },
  { name: "CAS: indefinite \u222b x e^x dx", text: "\\int x e^x\\,dx" },
  { name: "CAS: numerical integral with error", mode: "expr", text: "nintegrate(e^(-x^2), x, 0, 1)" },
  { name: "CAS: divergent \u222b\u2081^\u221e 1/x dx", text: "\\int_1^\\infty \\frac{1}{x}\\,dx" },
  { name: "CAS: no elementary antiderivative", text: "\\int e^{x^2}\\,dx" },
  { name: "v0.6: \u222b x\u00b2e^{3x} dx", text: "\\int x^2 e^{3x}\\,dx" },
  { name: "v0.6: 4th derivative of e^{-2x}sin 3x", text: "\\frac{d^4}{dx^4}\\left(e^{-2x}\\sin(3x)\\right)" },
  { name: "v0.6: \u222b\u2080^\u221e x\u00b3/(e^x\u22121) dx = \u03c0\u2074/15", text: "\\int_0^\\infty \\frac{x^3}{e^x-1}\\,dx" },
  { name: "v0.6: Taylor e^x cos x to degree 8", mode: "expr", text: "taylor(e^x*cos(x), x, 0, 8)" },
  { name: "v0.6: gradient", mode: "expr", text: "grad(x^2*y+y*z^3, [x, y, z])" },
  { name: "v0.6: Jacobian", mode: "expr", text: "jacobian([x^2*y, 5*x+sin(y)], [x, y])" },
  { name: "v0.6: Hessian", mode: "expr", text: "hessian(x^3+x*y^2+y^4, [x, y])" },
  { name: "v0.6: \u0393(1/2) = \u221a\u03c0", text: "\\Gamma\\left(\\frac{1}{2}\\right)" },
  { name: "v0.6: double integral = 1/8", text: "\\int_0^1\\int_0^x xy\\,dy\\,dx" },
  { name: "v0.6: triple integral (tetrahedron) = 1/6", mode: "expr", text: "integrate(integrate(integrate(1, z, 0, 1-x-y), y, 0, 1-x), x, 0, 1)" },
  { name: "v0.6: factor a cubic", mode: "expr", text: "factor(x^3-6*x^2+11*x-6)" },
  { name: "v0.6: partial fractions", mode: "expr", text: "apart((3*x+5)/(x^2-1), x)" },
  { name: "v0.6: simultaneous equations", mode: "expr", text: "solve([2*x+y=5, x-y=1], [x, y])" },
  { name: "v0.6: exact complex division", mode: "expr", text: "simplify((1+2*i)/(3-4*i))" },
  { name: "v0.6: Bessel J\u2080(2.5)", mode: "expr", text: "besselj(0, 2.5)" },
  { name: "v0.6: prime factorisation", mode: "expr", text: "factorint(600851475143)" },
  { name: "v0.6: Boolean truth table", mode: "expr", text: "truthtable(implies(p, q), [p, q])" },
  { name: "v0.6: \u03a3 1/k\u00b2 = \u03c0\u00b2/6", text: "\\sum_{k=1}^{\\infty}\\frac{1}{k^2}" },
  { name: "v0.6: one-sided limit 1/x, x\u21920\u207a", text: "\\lim_{x\\to 0^{+}}\\frac{1}{x}" },
  { name: "v0.6: Legendre P\u2083(x)", mode: "expr", text: "legendre(3, x)" },
];

export function initTex(engine, ui) {
  const $ = (id) => document.getElementById(id);
  const root = $("tex"), input = $("tIn"), prev = $("tPrev"), note = $("tNote"), res = $("tRes"), resMath = $("tResMath"), syn = $("tSyn");
  const st = { mode: "latex", doc: null, error: null, last: null };
  const metrics = { updateMs: [] };
  let timer = 0;
  const katexOk = () => typeof window.katex !== "undefined";
  function render(el, latex, display = true) {
    if (katexOk()) window.katex.render(latex, el, { displayMode: display, throwOnError: false, output: "htmlAndMathml", strict: "ignore" });
    else el.textContent = latex;
  }
  function setNote(kind, html) { note.className = "tnote " + (kind || ""); note.innerHTML = html; }
  const esc = (s) => String(s).replace(/[&<>]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;" })[c]);
  function parse() {
    const text = input.value;
    if (!text.trim()) return { doc: null, error: null };
    try { return { doc: st.mode === "latex" ? parseLatex(text) : parseExpr(engine, text), error: null }; }
    catch (e) { return { doc: null, error: e }; }
  }
  function update() {
    const t0 = performance.now();
    const p = parse();
    st.doc = p.doc; st.error = p.error; st.last = null; res.hidden = true;
    if (!input.value.trim()) { prev.textContent = ""; syn.textContent = ""; setNote("", "Type or paste " + (st.mode === "latex" ? "LaTeX" : "an expression") + ". The preview shows how it is understood."); return; }
    if (p.error) {
      const pos = p.error.pos, txt = input.value;
      if (st.mode === "latex") { render(prev, txt); prev.classList.add("raw"); } else { prev.textContent = ""; }
      setNote("err", "\u2716 " + esc(p.error.message) + " (at position " + (pos + 1) + ")<br><code>" + esc(txt.slice(Math.max(0, pos - 20), pos)) + "<b>\u25b8</b>" + esc(txt.slice(pos, pos + 20)) + "</code>");
      syn.textContent = "";
    } else {
      prev.classList.remove("raw");
      const root2 = p.doc.root;
      render(prev, toLatex(root2));
      let expr = null; try { expr = toExpr(root2); } catch {}
      syn.innerHTML = expr ? "Computational syntax: <code>" + esc(expr) + "</code>" : "No computational form yet.";
      const a = analyzeAst(root2), g = graphTarget(root2);
      if (a.unsupported.length) setNote("warn", "\u26a0 Recognised. Computing " + esc(a.unsupported.join(", ")) + " needs a future capability.");
      else if (g) setNote("info", "Graphable function of " + (g.var === "theta" ? "\u03b8" : g.var) + (g.params.length ? " with parameters " + esc(g.params.join(", ")) : "") + ": press PLOT.");
      else if (solveTarget(root2)) setNote("info", "Equation in " + esc(solveTarget(root2).var) + ": press CALCULATE to solve it.");
      else if (root2.type === "eq") setNote("warn", "\u26a0 Equations with several unknowns: solving systems needs a future capability.");
      else if (isCas(root2)) setNote("ok", "Ready: press CALCULATE (computer algebra, exact where possible).");
      else setNote("ok", "Ready: press CALCULATE.");
    }
    metrics.updateMs.push(performance.now() - t0); if (metrics.updateMs.length > 200) metrics.updateMs.shift();
  }
  function calculate() {
    clearTimeout(timer); update();
    if (!st.doc) return;
    const r = computeAst(engine, st.doc);
    if (r.ok) {
      st.last = r; res.hidden = false;
      render(resMath, r.roots ? toLatex(st.doc.root.type === "solve" ? st.doc.root.eq : st.doc.root) + " \\;\\Longrightarrow\\; " + r.latex : (st.doc.root.type === "num" ? "" : toLatex(st.doc.root) + " = ") + r.latex, !(r.roots || r.op === "series"));
      if (r.cas) {
        const ap = typeof r.approx === "number" && String(r.approx) !== r.text ? " \u2248 " + Number(r.approx.toPrecision(12)) : "";
        const er = typeof r.errorEstimate === "number" && r.numeric ? " (error estimate \u00b1" + r.errorEstimate.toExponential(1) + ")" : "";
        setNote(r.numeric ? "info" : "ok", (r.numeric ? "\u2248 Numerical result" : "\u2714 Exact result") + ap + er + ". " + esc(r.method || "") + (r.note ? ". " + esc(r.note) : ""));
      } else setNote("ok", "\u2714 Computed by the C engine (" + (engine.getAngle() ? "RAD" : "DEG") + ").");
    } else if (r.status === "unsupported") setNote("warn", "\u26a0 Not computed yet: " + esc(r.unsupported.join(", ")) + ". This needs a future capability, so no value is shown.");
    else if (r.status === "graph" || (r.status === "variables" && r.graph)) setNote("info", esc(r.detail));
    else if (r.status === "divergent") setNote("warn", "\u26a0 Divergent: " + esc(r.detail));
    else setNote("err", "\u2716 " + esc(r.detail));
  }
  function plot() {
    clearTimeout(timer); update();
    if (!st.doc) return;
    const g = graphTarget(st.doc.root);
    if (!g) { setNote("warn", "\u26a0 Not graphable: PLOT needs y = f(x), r = f(\u03b8), f(x) = ... or an expression in x (single-letter parameters allowed)."); return; }
    ui.plot(g);
  }
  function insertAtCaret(text) {
    const s = input.selectionStart ?? input.value.length, e = input.selectionEnd ?? s;
    input.value = input.value.slice(0, s) + text + input.value.slice(e);
    input.setSelectionRange(s + text.length, s + text.length);
    update();
  }
  function setMode(m, convert = true) {
    if (m === st.mode) return;
    if (convert && st.doc) { try { input.value = m === "latex" ? toLatex(st.doc.root) : toExpr(st.doc.root); } catch {} }
    st.mode = m;
    $("tModeTex").setAttribute("aria-pressed", String(m === "latex")); $("tModeExpr").setAttribute("aria-pressed", String(m === "expr"));
    input.placeholder = m === "latex" ? "Type or paste LaTeX, e.g. \\frac{3+\\sqrt{81}}{2^3}" : "Type or paste an expression, e.g. (3+sqrt(81))/2^3";
    update();
  }
  function load(i) {
    const ex = TEX_EXAMPLES[i]; if (!ex) return;
    if (ex.angle !== undefined) { ui.setAngle(ex.angle); angleLabel(); }
    setMode(ex.mode || "latex", false);
    input.value = ex.text; update();
  }
  const angleLabel = () => ($("tAngle").textContent = ui.getAngle() ? "RAD" : "DEG");
  input.addEventListener("input", () => { clearTimeout(timer); timer = setTimeout(update, 120); });
  input.addEventListener("keydown", (e) => { if (e.key === "Enter" && (e.ctrlKey || e.metaKey)) { e.preventDefault(); calculate(); } });
  $("tCalc").onclick = calculate; $("tPlot").onclick = plot;
  $("tClear").onclick = () => { input.value = ""; update(); input.focus(); };
  $("tModeTex").onclick = () => setMode("latex"); $("tModeExpr").onclick = () => setMode("expr");
  $("tAngle").onclick = () => { ui.setAngle(ui.getAngle() ? 0 : 1); angleLabel(); if (st.last) calculate(); };
  $("tPaste").onclick = async () => { const t = await ui.readClipboard(); if (t === null) ui.openPasteDialog((x) => insertAtCaret(x.trim())); else insertAtCaret(String(t).trim()); };
  $("tCopyTex").onclick = () => { if (st.doc) ui.copy(toLatex(st.doc.root)); else if (input.value) ui.copy(input.value); };
  $("tCopyExpr").onclick = () => { try { if (st.doc) ui.copy(toExpr(st.doc.root)); } catch { ui.toast("No computational form: this needs a future capability"); } };
  $("tResCopyTex").onclick = () => st.last && ui.copy(st.last.latex);
  $("tResCopyTxt").onclick = () => st.last && ui.copy(st.last.text);
  const sel = $("tEx");
  TEX_EXAMPLES.forEach((ex, i) => { const o = document.createElement("option"); o.value = String(i); o.textContent = ex.name; sel.append(o); });
  sel.onchange = () => { if (sel.value !== "") load(+sel.value); sel.value = ""; };
  window.pscTex = { state: st, metrics, load, calculate, plot, setMode, examples: TEX_EXAMPLES, update };
  return {
    show() { root.hidden = false; angleLabel(); if (!input.value) load(0); else update(); },
    hide() { root.hidden = true; },
  };
}
