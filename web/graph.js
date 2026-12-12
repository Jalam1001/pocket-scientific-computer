// Pocket Scientific Computer - GRAPH mode (v0.3). UI and Canvas drawing only:
// expressions are compiled, sampled and analysed by the C/WASM engine
// (engine.graph, see psc-engine.js); this file turns the returned points into
// pixels and handles touch, mouse and keyboard input.
import { createApi } from "./psc-api.js";

const COLORS = ["#4fb3ff", "#ff7a59", "#7bd88f", "#f5c542", "#c792ea", "#ff6ec7", "#5ee0d0"];
const KINDS = { y: { k: 0, v: "x", label: "y =" }, param: { k: 1, v: "t", label: "x,y =" }, polar: { k: 2, v: "theta", label: "r =" } };
const P = (value, min, max, step) => ({ value, min, max, step });
export const EXAMPLES = [
  { name: "Linear: y = 2*x+3", funcs: [{ kind: "y", expr: "2*x+3" }], view: [-10, 10] },
  { name: "Quadratic: y = x^2-4*x+3", funcs: [{ kind: "y", expr: "x^2-4*x+3" }], view: [-3, 7] },
  { name: "Sinusoid: y = Asin(wx+p)", funcs: [{ kind: "y", expr: "Asin(wx+p)" }], params: { A: P(2, 0, 5, 0.1), w: P(1, 0, 5, 0.1), p: P(0, -3.14, 3.14, 0.01) }, view: [-10, 10] },
  { name: "Exponential decay: y = Aexp(-bx)", funcs: [{ kind: "y", expr: "Aexp(-bx)" }], params: { A: P(3, 0, 5, 0.1), b: P(0.5, 0, 3, 0.05) }, view: [-1, 10] },
  { name: "Damped oscillation: y = Aexp(-bx)cos(wx)", funcs: [{ kind: "y", expr: "Aexp(-bx)cos(wx)" }], params: { A: P(3, 0, 5, 0.1), b: P(0.2, 0, 2, 0.02), w: P(3, 0, 10, 0.1) }, view: [-1, 20] },
  { name: "Parametric circle: x = Rcos(t), y = Rsin(t)", funcs: [{ kind: "param", expr: "Rcos(t)", expr2: "Rsin(t)" }], params: { R: P(3, 0, 10, 0.1) }, view: [-6, 6] },
  { name: "Polar rose: r = Acos(3theta)", funcs: [{ kind: "polar", expr: "Acos(3theta)" }], params: { A: P(4, 0, 10, 0.1) }, view: [-6, 6] },
  { name: "Intersection: y = x^2 and y = 2*x+3", funcs: [{ kind: "y", expr: "x^2" }, { kind: "y", expr: "2*x+3" }], view: [-5, 5], points: true },
];

export function initGraph(engine, ui) {
  const G = engine.graph, $ = (id) => document.getElementById(id);
  const root = $("graph"), canvas = $("gCanvas"), ctx = canvas.getContext("2d"), plotEl = $("gPlot");
  const st = { funcs: [], params: {}, view: { x0: -10, x1: 10, y0: -7, y1: 7 }, angle: 1, trace: false, points: true, traceAt: null, t0: "0", t1: "", marks: [] };
  const metrics = { frames: [], slider: [], lastDraw: 0 };
  let nextId = 1, pending = null, sliderT = 0, lastFocus = null;

  const withAngle = (fn) => { const old = engine.getAngle(); engine.setAngle(st.angle); try { return fn(); } finally { engine.setAngle(old); } };
  const num = (s, d) => { const r = engine.evaluate(String(s)); return r.ok && r.im === 0 && Number.isFinite(r.re) ? r.re : d; };
  const fmt = (v) => (!Number.isFinite(v) ? "undef" : Math.abs(v) < 1e-12 ? "0" : String(+v.toPrecision(7)));
  const tRange = () => withAngle(() => [num(st.t0, 0), st.t1 === "" ? G.fullTurn() : num(st.t1, G.fullTurn())]);

  // ---------- model ----------
  function compileAll() {
    const syms = new Set(); let slot = 0;
    withAngle(() => {
      for (const f of st.funcs) {
        f.err = ""; f.ok = false; f.a = slot++; f.b = f.kind === "param" ? slot++ : -1;
        if (slot > 14) { f.err = "Too many functions (max 7)"; continue; }
        const r1 = G.compile(f.a, f.expr || ""), r2 = f.kind === "param" ? G.compile(f.b, f.expr2 || "") : { ok: true, symbols: [] };
        if (!r1.ok) { f.err = r1.detail + " (at " + (r1.pos + 1) + ")"; continue; }
        if (!r2.ok) { f.err = "y: " + r2.detail + " (at " + (r2.pos + 1) + ")"; continue; }
        f.ok = true; f.sym = G.sym(KINDS[f.kind].v);
        for (const s of [...r1.symbols, ...r2.symbols]) if (s !== KINDS[f.kind].v) syms.add(s);
      }
    });
    for (const s of syms) { if (!st.params[s]) st.params[s] = P(1, -10, 10, 0.1); G.set(G.sym(s), st.params[s].value); }
    st.paramOrder = [...syms];
    renderFuncs(); renderParams(); requestDraw(true);
  }
  function addFunc(kind, expr = "", expr2 = "") {
    if (st.funcs.reduce((n, f) => n + (f.kind === "param" ? 2 : 1), 0) + (kind === "param" ? 2 : 1) > 14) { ui.toast("Up to 7 functions"); return; }
    const used = new Set(st.funcs.map((f) => f.color));
    st.funcs.push({ id: nextId++, kind, expr, expr2, hidden: false, color: COLORS.find((c) => !used.has(c)) || COLORS[st.funcs.length % COLORS.length] });
    compileAll();
  }
  function setExample(i) {
    const ex = EXAMPLES[i]; if (!ex) return;
    st.funcs = []; st.params = {};
    for (const [k, v] of Object.entries(ex.params || {})) st.params[k] = { ...v };
    ex.funcs.forEach((f, j) => st.funcs.push({ id: nextId++, kind: f.kind, expr: f.expr, expr2: f.expr2 || "", hidden: false, color: COLORS[j] }));
    st.points = ex.points ?? st.points; $("gPoints").setAttribute("aria-pressed", String(st.points));
    compileAll(); resetView(ex.view);
    if (ex.funcs[0].kind === "y" && !ex.view) autoscale();
  }

  // ---------- view ----------
  function size() { const r = canvas.getBoundingClientRect(); return { w: Math.max(50, r.width), h: Math.max(50, r.height) }; }
  function resetView(xr) {
    const { w, h } = size(); let [a, b] = xr || [-10, 10]; let half = (b - a) / 2 * h / w;
    if (st.funcs.some((f) => f.kind !== "y") && half < (b - a) / 2) { half = (b - a) / 2; const c = (a + b) / 2, hw = half * w / h; a = c - hw; b = c + hw; }
    st.view = { x0: a, x1: b, y0: -half, y1: half }; st.homeX = [a, b]; syncRanges(); requestDraw(true);
  }
  function autoscale() {
    let X = null, Y = null;
    withAngle(() => {
      const [t0, t1] = tRange();
      for (const f of st.funcs) {
        if (!f.ok || f.hidden) continue;
        const k = KINDS[f.kind].k, r = k === 0 ? G.autoscale(0, f.a, -1, f.sym, st.view.x0, st.view.x1) : G.autoscale(k, f.a, f.b, f.sym, t0, t1);
        if (!r) continue;
        if (k !== 0) X = X ? [Math.min(X[0], r[0]), Math.max(X[1], r[1])] : [r[0], r[1]];
        Y = Y ? [Math.min(Y[0], r[2]), Math.max(Y[1], r[3])] : [r[2], r[3]];
      }
    });
    if (!Y) return;
    if (X) { const p = (X[1] - X[0]) * 0.1 || 1; st.view.x0 = X[0] - p; st.view.x1 = X[1] + p; }
    const p = (Y[1] - Y[0]) * 0.1 || 1; st.view.y0 = Y[0] - p; st.view.y1 = Y[1] + p;
    syncRanges(); requestDraw(true);
  }
  function syncRanges() { for (const k of ["x0", "x1", "y0", "y1"]) { const el = $("g_" + k); if (el && document.activeElement !== el) el.value = fmt(st.view[k]); } }

  // ---------- drawing ----------
  function requestDraw(analyse) { if (analyse) st.dirtyMarks = true; if (!pending) pending = requestAnimationFrame(draw); }
  function niceStep(range, px) { const raw = range / Math.max(2, px / 90), m = Math.pow(10, Math.floor(Math.log10(raw))), f = raw / m; return (f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10) * m; }
  function draw() {
    pending = null;
    const t0p = performance.now();
    const { w, h } = size(), dpr = window.devicePixelRatio || 1;
    if (canvas.width !== Math.round(w * dpr) || canvas.height !== Math.round(h * dpr)) { canvas.width = Math.round(w * dpr); canvas.height = Math.round(h * dpr); }
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    const v = st.view, sx = w / (v.x1 - v.x0), sy = h / (v.y1 - v.y0);
    const X = (x) => (x - v.x0) * sx, Y = (y) => h - (y - v.y0) * sy;
    ctx.fillStyle = "#12151a"; ctx.fillRect(0, 0, w, h);
    // grid + labels
    const gx = niceStep(v.x1 - v.x0, w), gy = niceStep(v.y1 - v.y0, h);
    ctx.lineWidth = 1; ctx.font = "11px 'PSC LCD', monospace"; ctx.fillStyle = "#8f99a3";
    ctx.strokeStyle = "#232930"; ctx.beginPath();
    for (let x = Math.ceil(v.x0 / gx) * gx; x <= v.x1; x += gx) { ctx.moveTo(Math.round(X(x)) + 0.5, 0); ctx.lineTo(Math.round(X(x)) + 0.5, h); }
    for (let y = Math.ceil(v.y0 / gy) * gy; y <= v.y1; y += gy) { ctx.moveTo(0, Math.round(Y(y)) + 0.5); ctx.lineTo(w, Math.round(Y(y)) + 0.5); }
    ctx.stroke();
    ctx.strokeStyle = "#6b7580"; ctx.beginPath();
    const ax = Math.min(Math.max(X(0), 0), w - 1), ay = Math.min(Math.max(Y(0), 0), h - 1);
    ctx.moveTo(0, Math.round(ay) + 0.5); ctx.lineTo(w, Math.round(ay) + 0.5); ctx.moveTo(Math.round(ax) + 0.5, 0); ctx.lineTo(Math.round(ax) + 0.5, h); ctx.stroke();
    ctx.textAlign = "center"; ctx.textBaseline = "top";
    const ly = ay > h - 16 ? ay - 14 : ay + 3;
    for (let x = Math.ceil(v.x0 / gx) * gx; x <= v.x1; x += gx) if (Math.abs(x) > gx / 2) ctx.fillText(fmt(+x.toPrecision(12)), X(x), ly);
    ctx.textAlign = ax > w - 40 ? "right" : "left"; ctx.textBaseline = "middle";
    const lx = ax > w - 40 ? ax - 4 : ax + 4;
    for (let y = Math.ceil(v.y0 / gy) * gy; y <= v.y1; y += gy) if (Math.abs(y) > gy / 2) ctx.fillText(fmt(+y.toPrecision(12)), lx, Y(y));
    // curves
    const [t0, t1] = tRange();
    st.samples = [];
    withAngle(() => {
      for (const f of st.funcs) {
        if (!f.ok || f.hidden) continue;
        const k = KINDS[f.kind].k;
        const d = G.plot(k, f.a, f.b, f.sym, t0, t1, v.x0, v.x1, v.y0, v.y1, w, h);
        ctx.strokeStyle = f.color; ctx.lineWidth = 2.2; ctx.lineJoin = "round"; ctx.beginPath();
        let pen = false;
        for (let i = 0; i < d.length; i += 2) {
          const x = d[i]; if (x !== x) { pen = false; continue; }
          const px = Math.max(-1e5, Math.min(1e5, X(x))), py = Math.max(-1e5, Math.min(1e5, Y(d[i + 1])));
          if (pen) ctx.lineTo(px, py); else { ctx.moveTo(px, py); pen = true; }
        }
        ctx.stroke();
        if (k !== 0) st.samples.push({ f, pts: d.slice() });
      }
    });
    // analysis markers
    if (st.points) {
      if (st.dirtyMarks) analyse();
      for (const m of st.marks) { ctx.fillStyle = m.type === "intersection" ? "#ffffff" : m.color; ctx.beginPath(); ctx.arc(X(m.x), Y(m.y), 4.5, 0, 7); ctx.fill(); ctx.strokeStyle = "#12151a"; ctx.lineWidth = 1.5; ctx.stroke(); }
    } else st.marks = [];
    st.dirtyMarks = false;
    // trace
    let read = "";
    if (st.trace && st.traceAt) {
      const tx = v.x0 + st.traceAt.px / sx, tyw = v.y1 - st.traceAt.py / sy;
      ctx.strokeStyle = "rgba(255,255,255,0.35)"; ctx.lineWidth = 1; ctx.beginPath(); ctx.moveTo(X(tx), 0); ctx.lineTo(X(tx), h); ctx.stroke();
      const parts = [];
      withAngle(() => {
        for (const f of st.funcs) {
          if (!f.ok || f.hidden) continue;
          let px, py;
          if (f.kind === "y") { px = tx; py = G.eval(f.a, f.sym, tx); }
          else {
            const s = st.samples.find((q) => q.f === f); if (!s) continue;
            let best = Infinity; for (let i = 0; i < s.pts.length; i += 2) { const dd = (X(s.pts[i]) - X(tx)) ** 2 + (Y(s.pts[i + 1]) - Y(tyw)) ** 2; if (dd < best) { best = dd; px = s.pts[i]; py = s.pts[i + 1]; } }
          }
          if (px === undefined) continue;
          if (Number.isFinite(py)) { ctx.fillStyle = f.color; ctx.beginPath(); ctx.arc(X(px), Y(py), 5, 0, 7); ctx.fill(); }
          parts.push('<span style="color:' + f.color + '">(' + fmt(px) + ", " + fmt(py) + ")</span>");
        }
      });
      read = parts.join(" ");
    }
    // legend
    ctx.font = "12px 'PSC LCD', monospace"; ctx.textAlign = "left"; ctx.textBaseline = "middle";
    let y = 14;
    for (const f of st.funcs) {
      if (f.hidden) continue;
      const label = f.kind === "param" ? "x=" + f.expr + ", y=" + f.expr2 : (f.kind === "polar" ? "r=" : "y=") + f.expr;
      const text = label.length > 42 ? label.slice(0, 41) + "…" : label;
      const tw = ctx.measureText(text).width;
      ctx.fillStyle = "rgba(18,21,26,0.8)"; ctx.fillRect(6, y - 9, tw + 26, 18);
      ctx.fillStyle = f.color; ctx.fillRect(10, y - 2, 12, 4);
      ctx.fillStyle = f.ok ? "#e6e9ec" : "#ff8a80"; ctx.fillText(text, 26, y); y += 19;
    }
    $("gRead").innerHTML = read; $("gRead").hidden = !read;
    const ms = performance.now() - t0p;
    metrics.frames.push(ms); if (metrics.frames.length > 300) metrics.frames.shift();
    metrics.lastDraw = ms;
    if (sliderT) { metrics.slider.push(performance.now() - sliderT); if (metrics.slider.length > 300) metrics.slider.shift(); sliderT = 0; }
    syncRanges();
  }
  function analyse() {
    const v = st.view, out = [];
    withAngle(() => {
      const ys = st.funcs.filter((f) => f.ok && !f.hidden && f.kind === "y");
      for (const f of ys) for (const m of G.analyze(f.a, -1, f.sym, v.x0, v.x1, 3)) out.push({ ...m, color: f.color });
      for (let i = 0; i < ys.length; i++) for (let j = i + 1; j < ys.length; j++)
        for (const m of G.analyze(ys[i].a, ys[j].a, ys[i].sym, v.x0, v.x1, 1)) out.push({ ...m, color: "#fff" });
    });
    st.marks = out;
    $("gSum").textContent = "ROOTS · EXTREMA · INTERSECTIONS (" + out.length + ")";
    const info = $("gInfo");
    const label = { root: "root", min: "min", max: "max", intersection: "∩" };
    info.innerHTML = out.length ? out.slice(0, 24).map((m) => '<span class="gm"><i style="background:' + m.color + '"></i>' + label[m.type] + " (" + fmt(m.x) + ", " + fmt(m.y) + ")</span>").join("") + (out.length > 24 ? " …" : "") : (st.funcs.some((f) => f.kind === "y") ? '<span class="gm dim">No roots, extrema or intersections in view</span>' : "");
  }

  // ---------- panels ----------
  const el = (tag, cls, text) => { const n = document.createElement(tag); if (cls) n.className = cls; if (text !== undefined) n.textContent = text; return n; };
  function exprBox(f, key, ph) {
    const t = el("textarea", "fin"); t.rows = 1; t.value = f[key]; t.placeholder = ph; t.spellcheck = false;
    t.setAttribute("autocapitalize", "off"); t.setAttribute("autocomplete", "off"); t.setAttribute("autocorrect", "off"); t.dataset.fid = f.id; t.dataset.key = key;
    const fit = () => { t.style.height = "auto"; t.style.height = Math.min(t.scrollHeight, 110) + "px"; };
    let timer = 0;
    t.addEventListener("input", () => { f[key] = t.value.replace(/[\r\n]+/g, " "); fit(); clearTimeout(timer); timer = setTimeout(() => compileKeep(t), 150); });
    t.addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); t.blur(); compileAll(); } });
    t.addEventListener("focus", () => (lastFocus = t));
    requestAnimationFrame(fit);
    return t;
  }
  function compileKeep(t) { const id = t.dataset.fid, key = t.dataset.key, pos = t.selectionStart; compileAll(); const n = document.querySelector('.fin[data-fid="' + id + '"][data-key="' + key + '"]'); if (n) { n.focus({ preventScroll: true }); try { n.setSelectionRange(pos, pos); } catch {} } }
  function renderFuncs() {
    const box = $("gFuncs"); box.textContent = "";
    for (const f of st.funcs) {
      const row = el("div", "frow" + (f.hidden ? " off" : ""));
      const sw = el("button", "fsw"); sw.style.background = f.hidden ? "transparent" : f.color; sw.style.borderColor = f.color; sw.title = f.hidden ? "Show" : "Hide"; sw.setAttribute("aria-label", (f.hidden ? "Show " : "Hide ") + "function");
      sw.onclick = () => { f.hidden = !f.hidden; renderFuncs(); requestDraw(true); };
      const kb = el("button", "fk", KINDS[f.kind].label); kb.title = "Change type (y = f(x), parametric, polar)";
      kb.onclick = () => { f.kind = f.kind === "y" ? "param" : f.kind === "param" ? "polar" : "y"; if (f.kind === "param" && !f.expr2) f.expr2 = ""; compileAll(); };
      const ins = el("div", "fins");
      ins.append(exprBox(f, "expr", f.kind === "param" ? "x(t), e.g. Rcos(t)" : f.kind === "polar" ? "r(θ), e.g. Acos(3theta)" : "f(x), e.g. Asin(wx+p)"));
      if (f.kind === "param") ins.append(exprBox(f, "expr2", "y(t), e.g. Rsin(t)"));
      if (f.err) ins.append(el("div", "ferr", f.err));
      const del = el("button", "fdel", "×"); del.title = "Remove"; del.setAttribute("aria-label", "Remove function");
      del.onclick = () => { st.funcs = st.funcs.filter((q) => q !== f); compileAll(); };
      row.append(sw, kb, ins, del); box.append(row);
    }
  }
  function renderParams() {
    const box = $("gParams"); box.textContent = "";
    for (const name of st.paramOrder || []) {
      const p = st.params[name], row = el("div", "prow");
      const lab = el("span", "pname", name), val = el("span", "pval", fmt(p.value));
      const s = el("input"); s.type = "range"; s.min = p.min; s.max = p.max; s.step = p.step; s.value = p.value; s.setAttribute("aria-label", "Parameter " + name); s.dataset.param = name;
      s.addEventListener("input", () => { sliderT = performance.now(); p.value = +s.value; G.set(G.sym(name), p.value); val.textContent = fmt(p.value); requestDraw(true); });
      const edit = (k, title) => { const i = el("input", "pnum"); i.value = p[k]; i.title = title; i.inputMode = "decimal"; i.setAttribute("aria-label", name + " " + title);
        i.onchange = () => { const v = num(i.value, p[k]); p[k] = v; if (k === "value") { G.set(G.sym(name), v); val.textContent = fmt(v); } s.min = p.min; s.max = p.max; s.step = p.step || "any"; s.value = p.value; requestDraw(true); }; return i; };
      const lims = el("div", "plims"); lims.append(edit("min", "min"), edit("max", "max"), edit("step", "step"));
      row.append(lab, val, s, lims); box.append(row);
    }
    $("gParamsHead").hidden = !(st.paramOrder || []).length;
  }

  // ---------- gestures ----------
  const ptrs = new Map(); let gest = null;
  const local = (e) => { const r = canvas.getBoundingClientRect(); return { x: e.clientX - r.left, y: e.clientY - r.top }; };
  function startGesture() {
    const pts = [...ptrs.values()], v = { ...st.view };
    if (pts.length === 1) gest = { type: st.trace ? "trace" : "pan", p0: pts[0], v };
    else if (pts.length >= 2) { const [a, b] = pts; gest = { type: "pinch", d0: Math.hypot(a.x - b.x, a.y - b.y) || 1, m0: { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 }, v }; }
  }
  canvas.addEventListener("pointerdown", (e) => { try { canvas.setPointerCapture(e.pointerId); } catch {} ptrs.set(e.pointerId, local(e)); startGesture(); if (gest && gest.type === "trace") { st.traceAt = { px: local(e).x, py: local(e).y }; requestDraw(); } });
  canvas.addEventListener("pointermove", (e) => {
    if (!ptrs.has(e.pointerId) || !gest) return;
    ptrs.set(e.pointerId, local(e));
    const { w, h } = size(), v = gest.v, pts = [...ptrs.values()];
    if (gest.type === "trace") { st.traceAt = { px: pts[0].x, py: pts[0].y }; requestDraw(); return; }
    if (gest.type === "pan") {
      const dx = (pts[0].x - gest.p0.x) * (v.x1 - v.x0) / w, dy = (pts[0].y - gest.p0.y) * (v.y1 - v.y0) / h;
      st.view = { x0: v.x0 - dx, x1: v.x1 - dx, y0: v.y0 + dy, y1: v.y1 + dy };
    } else if (gest.type === "pinch" && pts.length >= 2) {
      const [a, b] = pts, d = Math.hypot(a.x - b.x, a.y - b.y) || 1, m = { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 }, s = gest.d0 / d;
      const wx = v.x0 + gest.m0.x / w * (v.x1 - v.x0), wy = v.y1 - gest.m0.y / h * (v.y1 - v.y0);
      const nw = (v.x1 - v.x0) * s, nh = (v.y1 - v.y0) * s;
      const x0 = wx - m.x / w * nw, y1 = wy + m.y / h * nh;
      st.view = { x0, x1: x0 + nw, y0: y1 - nh, y1 };
    }
    requestDraw(true);
  });
  const up = (e) => { ptrs.delete(e.pointerId); startGesture(); };
  canvas.addEventListener("pointerup", up); canvas.addEventListener("pointercancel", up);
  canvas.addEventListener("wheel", (e) => {
    e.preventDefault();
    const { w, h } = size(), p = local(e), v = st.view, s = Math.pow(1.0015, e.deltaY);
    const wx = v.x0 + p.x / w * (v.x1 - v.x0), wy = v.y1 - p.y / h * (v.y1 - v.y0);
    st.view = { x0: wx - (wx - v.x0) * s, x1: wx + (v.x1 - wx) * s, y0: wy - (wy - v.y0) * s, y1: wy + (v.y1 - wy) * s };
    requestDraw(true);
  }, { passive: false });
  new ResizeObserver(() => requestDraw(true)).observe(plotEl);

  // ---------- export ----------
  function deliver(name, mime, dataUrl, text) {
    const native = window.Capacitor && window.Capacitor.isNativePlatform && window.Capacitor.isNativePlatform();
    if (!native) { const a = document.createElement("a"); a.href = dataUrl; a.download = name; document.body.append(a); a.click(); a.remove(); ui.toast("Saved " + name); return; }
    // Android app WebView: show the result so it can be long-pressed / copied
    const body = $("gExportBody"); body.textContent = "";
    if (mime === "image/png") { const img = el("img", "gexp-img"); img.src = dataUrl; img.alt = name; body.append(img, el("p", "note", "Long-press the image to save or share it.")); }
    else { const ta = el("textarea", "gexp-text"); ta.value = text; ta.readOnly = true; body.append(ta, el("p", "note", "Select all and copy, then paste into a spreadsheet.")); }
    $("gExport").hidden = false;
  }
  function exportPng() { draw(); deliver("psc-graph.png", "image/png", canvas.toDataURL("image/png")); }
  function csvText() {
    const rows = ["function,kind,expression,t,x,y"], [t0, t1] = tRange();
    withAngle(() => st.funcs.forEach((f, i) => {
      if (!f.ok || f.hidden) return;
      const k = KINDS[f.kind].k, d = k === 0 ? G.sample(0, f.a, -1, f.sym, st.view.x0, st.view.x1, 501) : G.sample(k, f.a, f.b, f.sym, t0, t1, 501);
      const ex = '"' + (f.kind === "param" ? f.expr + "; " + f.expr2 : f.expr).replace(/"/g, '""') + '"';
      for (let j = 0; j < d.length; j += 3) rows.push([i + 1, f.kind, ex, d[j], Number.isFinite(d[j + 1]) ? d[j + 1] : "", Number.isFinite(d[j + 2]) ? d[j + 2] : ""].join(","));
    }));
    return rows.join("\n") + "\n";
  }
  function exportCsv() { const t = csvText(); deliver("psc-graph.csv", "text/csv", "data:text/csv;charset=utf-8," + encodeURIComponent(t), t); }

  // ---------- controls ----------
  const sel = $("gExamples");
  EXAMPLES.forEach((ex, i) => { const o = el("option", null, ex.name); o.value = String(i); sel.append(o); });
  sel.onchange = () => { if (sel.value !== "") setExample(+sel.value); sel.value = ""; };
  $("gAngle").onclick = () => { st.angle = st.angle ? 0 : 1; $("gAngle").textContent = st.angle ? "RAD" : "DEG"; requestDraw(true); };
  $("gTrace").onclick = () => { st.trace = !st.trace; $("gTrace").setAttribute("aria-pressed", String(st.trace)); if (!st.trace) st.traceAt = null; else { const { w, h } = size(); st.traceAt = { px: w / 2, py: h / 2 }; } requestDraw(); };
  $("gPoints").onclick = () => { st.points = !st.points; $("gPoints").setAttribute("aria-pressed", String(st.points)); if (!st.points) $("gInfo").textContent = ""; requestDraw(true); };
  $("gAuto").onclick = autoscale;
  $("gReset").onclick = () => resetView(st.homeX);
  $("gFull").onclick = () => {
    const on = !document.getElementById("app").classList.contains("gfull");
    document.getElementById("app").classList.toggle("gfull", on);
    try { if (on && root.requestFullscreen) root.parentElement.requestFullscreen().catch(() => {}); else if (!on && document.fullscreenElement) document.exitFullscreen(); } catch {}
    requestDraw(true);
  };
  document.addEventListener("fullscreenchange", () => { if (!document.fullscreenElement) { document.getElementById("app").classList.remove("gfull"); requestDraw(true); } });
  $("gPng").onclick = exportPng; $("gCsv").onclick = exportCsv;
  $("gExportClose").onclick = () => ($("gExport").hidden = true);
  $("gAdd").onclick = () => addFunc("y"); $("gAddP").onclick = () => addFunc("param"); $("gAddR").onclick = () => addFunc("polar");
  $("gPaste").onclick = async () => {
    const put = (text) => {
      text = String(text || "").replace(/[\r\n\t]+/g, " ").trim(); if (!text) return;
      const t = lastFocus && document.body.contains(lastFocus) ? lastFocus : null;
      if (t) { const f = st.funcs.find((q) => String(q.id) === t.dataset.fid); if (f) { const s = t.selectionStart ?? t.value.length, e2 = t.selectionEnd ?? s; f[t.dataset.key] = t.value.slice(0, s) + text + t.value.slice(e2); compileAll(); return; } }
      addFunc("y", text);
    };
    const t = await ui.readClipboard();
    if (t === null) ui.openPasteDialog(put); else put(t);
  };
  for (const k of ["x0", "x1", "y0", "y1"]) $("g_" + k).addEventListener("change", (e) => { const v = num(e.target.value, st.view[k]); const nv = { ...st.view, [k]: v }; if (nv.x1 > nv.x0 && nv.y1 > nv.y0) st.view = nv; requestDraw(true); });
  $("g_t0").addEventListener("change", (e) => { st.t0 = e.target.value || "0"; requestDraw(true); });
  $("g_t1").addEventListener("change", (e) => { st.t1 = e.target.value; requestDraw(true); });

  const api = createApi(engine);
  window.pscApi = api;
  function plotFunction(g) { // from LaTeX mode: add y = f(x) or r = f(theta), fit the view when shown
    addFunc(g.kind === "polar" ? "polar" : "y", g.expr); st.pendingFit = true;
  }
  window.pscGraph = { state: st, metrics, setExample, addFunc, plotFunction, draw: () => { draw(); return metrics.lastDraw; }, csvText, autoscale, resetView, EXAMPLES };
  return {
    show() {
      root.hidden = false; if (!st.funcs.length) setExample(2);
      if (st.pendingFit) { st.pendingFit = false; requestAnimationFrame(() => { resetView(); if (st.funcs.some((f) => f.kind !== "y")) autoscale(); else { autoscale(); } }); }
      requestDraw(true);
    },
    hide() { root.hidden = true; },
  };
}
