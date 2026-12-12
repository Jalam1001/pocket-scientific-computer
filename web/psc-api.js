// Pocket Scientific Computer - JSON-in / JSON-out API layer (v0.3, v0.4 adds parse/compute/convert/render/schema).
// A structured entry point for scripts and future AI agents: every request is
// a plain JSON object, every answer is a plain JSON object. It only marshals
// data; all mathematics runs in the C/WASM engine. See docs/API.md.
import { AST_VERSION, MathError, parseLatex, parseExpr, toLatex, toExpr, computeAst, graphTarget, analyzeAst } from "./psc-math.js";
export const NODE_TYPES = ["num", "const", "var", "ans", "neg", "bin", "call", "eq", "def", "rel", "system", "piecewise", "vector", "matrix", "sum", "prod", "integral", "deriv", "limit"];
export function createApi(engine) {
  const G = engine.graph;
  const SLOT_A = 14, SLOT_B = 15; // scratch slots reserved for API calls (the UI uses 0-13)
  const KIND = { cartesian: 0, parametric: 1, polar: 2 };
  const VAR = { cartesian: "x", parametric: "t", polar: "theta" };
  function toDoc(req) {
    if (req.ast) { const d = req.ast.root ? req.ast : { schema: AST_VERSION, root: req.ast }; if (d.schema && d.schema !== AST_VERSION) throw new MathError("Unsupported AST schema " + d.schema); return d; }
    const fmt = req.format || "expr";
    if (fmt === "latex") return parseLatex(req.text);
    if (fmt === "expr") return parseExpr(engine, req.text);
    throw new MathError("format must be latex or expr");
  }
  const safe = (f) => { try { return f(); } catch { return null; } };
  function prep(req) {
    if ((req.format || req.ast) && req.expr === undefined && req.x === undefined) {
      const g = graphTarget(toDoc(req).root);
      if (!g) throw new MathError("Not a graphable function of x, t or theta");
      req = { ...req, expr: g.expr, kind: g.kind === "polar" ? "polar" : "cartesian" };
    }
    const kind = req.kind || "cartesian";
    if (!(kind in KIND)) throw new Error("kind must be cartesian, parametric or polar");
    if (req.angle) engine.setAngle(req.angle === "rad" ? 1 : 0);
    const exprs = kind === "parametric" ? [req.x, req.y] : [req.expr];
    exprs.forEach((e, i) => { const r = G.compile(i ? SLOT_B : SLOT_A, String(e ?? "")); if (!r.ok) throw Object.assign(new Error(r.detail), { info: r }); });
    for (const [name, v] of Object.entries(req.params || {})) G.set(G.sym(name), Number(v));
    const turn = G.fullTurn();
    const t = req.t || (kind === "cartesian" ? null : [0, turn]);
    return { kind, k: KIND[kind], sym: G.sym(req.var || VAR[kind]), t };
  }
  const handlers = {
    evaluate: (req) => { const r = engine.evaluate(String(req.expr)); return r.ok ? { ok: true, text: r.text, re: r.re, im: r.im } : { ok: false, error: r.err, pos: r.pos, detail: r.detail }; },
    compile: (req) => { const r = G.compile(SLOT_A, String(req.expr)); if (!r.ok) return { ok: false, error: r.err, pos: r.pos, detail: r.detail }; const v = req.var || "x"; return { ok: true, variables: r.symbols.filter((s) => s === v), parameters: r.symbols.filter((s) => s !== v) }; },
    ir: (req) => G.ir(String(req.expr), req.graph !== false),
    eval: (req) => { const p = prep(req); const xs = Array.isArray(req.at) ? req.at : [req.at]; return { ok: true, values: xs.map((x) => { const v = G.eval(SLOT_A, p.sym, Number(x)); return Number.isFinite(v) ? v : null; }) }; },
    sample: (req) => {
      const p = prep(req); const r = req.range || p.t || [-10, 10]; const d = G.sample(p.k, SLOT_A, SLOT_B, p.sym, r[0], r[1], req.n || 201); const pts = [];
      for (let k = 0; k < d.length; k += 3) pts.push([d[k], Number.isFinite(d[k + 1]) ? d[k + 1] : null, Number.isFinite(d[k + 2]) ? d[k + 2] : null]);
      return { ok: true, columns: [p.kind === "cartesian" ? "x" : "t", "x", "y"], points: pts };
    },
    plot: (req) => {
      const p = prep(req); const v = req.view || { x: [-10, 10], y: [-10, 10] }; const t = p.t || v.x;
      const d = G.plot(p.k, SLOT_A, SLOT_B, p.sym, t[0], t[1], v.x[0], v.x[1], v.y[0], v.y[1], req.width || 800, req.height || 600);
      const segs = []; let cur = [];
      for (let k = 0; k < d.length; k += 2) { if (Number.isNaN(d[k])) { if (cur.length) segs.push(cur); cur = []; } else cur.push([d[k], d[k + 1]]); }
      if (cur.length) segs.push(cur);
      return { ok: true, segments: segs };
    },
    analyze: (req) => {
      const p = prep(req); const r = req.range || [-10, 10];
      if (p.kind !== "cartesian") return { ok: false, detail: "analysis is for cartesian functions (use kind cartesian with var theta to analyse r(theta))" };
      let b = -1;
      if (req.with !== undefined) { const c = G.compile(SLOT_B, String(req.with)); if (!c.ok) return { ok: false, error: c.err, pos: c.pos, detail: c.detail }; b = SLOT_B; }
      return { ok: true, points: G.analyze(SLOT_A, b, p.sym, r[0], r[1], b >= 0 ? 1 : 3) };
    },
    autoscale: (req) => { const p = prep(req); const r = p.t || req.range || [-10, 10]; const a = G.autoscale(p.k, SLOT_A, SLOT_B, p.sym, r[0], r[1]); return a ? { ok: true, x: [a[0], a[1]], y: [a[2], a[3]] } : { ok: false, detail: "no finite values" }; },
    parse: (req) => {
      const d = toDoc(req), a = analyzeAst(d.root);
      return { ok: true, ast: d, latex: toLatex(d.root), expr: safe(() => toExpr(d.root)), graph: graphTarget(d.root), unsupported: a.unsupported, variables: a.freeVars };
    },
    compute: (req) => computeAst(engine, toDoc(req), { vars: req.vars, angle: req.angle }),
    render: (req) => ({ ok: true, latex: toLatex(toDoc(req).root) }),
    convert: (req) => {
      const d = toDoc({ ...req, format: req.from || req.format }), out = { ok: true };
      const to = req.to || "ast";
      if (to === "latex") out.latex = toLatex(d.root); else if (to === "expr") out.expr = toExpr(d.root); else out.ast = d;
      return out;
    },
    schema: () => ({ ok: true, version: AST_VERSION, nodeTypes: NODE_TYPES, url: "psc-ast-1.schema.json" }),
    info: () => ({ ok: true, version: engine.version, ops: Object.keys(handlers), functions: engine.functions().map((f) => f.name), constants: engine.constants().map((c) => c.symbol) }),
  };
  return function call(request) {
    try {
      const req = typeof request === "string" ? JSON.parse(request) : request;
      const h = handlers[req && req.op];
      if (!h) return { ok: false, detail: "unknown op; try {\"op\":\"info\"}" };
      return h(req);
    } catch (e) { return { ok: false, detail: String(e.message || e), ...(e instanceof MathError ? { kind: e.kind, pos: e.pos } : {}), ...(e.info ? { error: e.info.err, pos: e.info.pos } : {}) }; }
  };
}
