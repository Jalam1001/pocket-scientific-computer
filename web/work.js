// v0.6.1 workspaces: Linear Algebra, Differential Equations, Integral Transforms, Signal Processing.
// UI only: builds a computational-syntax command from structured fields, runs it in the C/WASM engine
// (in a Web Worker so it can be cancelled), renders the LaTeX result with KaTeX, plots returned data and exports CSV.
const $ = (id) => document.getElementById(id);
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
};
export const WS = { la: "LINEAR ALGEBRA", de: "DIFFERENTIAL EQ.", tr: "TRANSFORMS", sp: "SIGNALS" };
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
      let inp; if (Array.isArray(kind)) { inp = document.createElement("select"); for (const o of kind) { const op = document.createElement("option"); op.value = op.textContent = o; inp.append(op); } inp.value = v; }
      else { inp = document.createElement(kind === "area" ? "textarea" : "input"); if (kind === "area") inp.rows = 2; inp.value = v; inp.spellcheck = false; inp.autocapitalize = "off"; }
      inp.dataset.k = id; inp.oninput = hint; lab.append(inp); form.append(lab); }
    hint(); }
  const fields = () => { const f = {}; for (const el of form.querySelectorAll("[data-k]")) f[el.dataset.k] = el.value; return f; };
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
    if (d.x && d.ys) { const ys = d.ys.map((y, i) => ({ name: (d.labels || [])[i] || "y" + i, y })); if (d.exact) ys.push({ name: "exact", y: d.exact, dash: true });
      if (st.phase && d.kind === "ode" && d.ys.length >= 2) return { xlabel: d.labels[0], ylabel: d.labels[1], x: d.ys[0], ys: [{ name: d.labels[1] + " vs " + d.labels[0], y: d.ys[1] }] };
      return { xlabel: d.xlabel || "x", x: d.x, ys }; }
    if (d.snaps) return { xlabel: d.xlabel, x: d.x, ys: d.snaps.map((s) => ({ name: "t=" + (+s.t.toPrecision(3)), y: s.u })).concat(d.exact ? [{ name: "exact (t=T)", y: d.exact, dash: true }] : []) };
    const L = d.X || d.y || d.h || d.b; if (L && L.re) { const n = L.re.length, x = Array.from({ length: n }, (_, i) => i); return { xlabel: "index", x, ys: [{ name: "Re", y: L.re, stem: true }].concat(L.im.some((v) => v) ? [{ name: "Im", y: L.im, stem: true }, { name: "|·|", y: L.re.map((v, i) => Math.hypot(v, L.im[i])), dash: true }] : []) }; }
    if (d.values && d.values.length) return null;
    return null; }
  const COLORS = ["#f5c542", "#8ecbff", "#7bd88f", "#ff8a80", "#c792ea", "#ffb86c", "#4dd0e1", "#e6e9ec"];
  function drawData(d) { const box = $("wPlotBox"); const ctx = cv.getContext("2d"); st.plotted = d;
    $("wPhase").hidden = !(d && d.kind === "ode" && d.ys && d.ys.length >= 2); $("wTime").hidden = !(d && d.time);
    if (!d || (!series(d) && d.kind !== "grid")) { box.hidden = true; $("wCsv").disabled = !d; return; }
    box.hidden = false; $("wCsv").disabled = false;
    const W = cv.clientWidth || 600, H = cv.clientHeight || 280, dpr = window.devicePixelRatio || 1; cv.width = W * dpr; cv.height = H * dpr; ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.fillStyle = "#14171a"; ctx.fillRect(0, 0, W, H);
    if (d.kind === "grid") { const n = d.n, z = d.z; let lo = Infinity, hi = -Infinity; for (const v of z) { if (v < lo) lo = v; if (v > hi) hi = v; } const s = Math.min(W - 60, H - 20) / (n + 1);
      for (let j = 0; j <= n; j++) for (let i = 0; i <= n; i++) { const t = hi > lo ? (z[j * (n + 1) + i] - lo) / (hi - lo) : 0; ctx.fillStyle = "hsl(" + (240 - 240 * t) + ",80%," + (30 + 25 * t) + "%)"; ctx.fillRect(30 + i * s, H - 10 - (j + 1) * s, s + 0.5, s + 0.5); }
      ctx.fillStyle = "#c9d1da"; ctx.font = "11px sans-serif"; ctx.fillText("u: " + lo.toPrecision(3) + " (blue) … " + hi.toPrecision(3) + " (red); x →, y ↑", 34, 14); return; }
    let S = series(d); if (st.timeView && d.time) S = { xlabel: "t (s)", x: d.time.x, ys: [{ name: "x(t)", y: d.time.y }] };
    let x0 = Infinity, x1 = -Infinity, y0 = Infinity, y1 = -Infinity;
    for (const v of S.x) { if (v < x0) x0 = v; if (v > x1) x1 = v; } for (const s of S.ys) for (const v of s.y) if (Number.isFinite(v)) { if (v < y0) y0 = v; if (v > y1) y1 = v; }
    if (y0 === y1) { y0 -= 1; y1 += 1; } if (x0 === x1) { x0 -= 1; x1 += 1; } const py = (y1 - y0) * 0.06; y0 -= py; y1 += py;
    const L = 46, R = 10, TT = 18, B = 26, X = (v) => L + (v - x0) / (x1 - x0) * (W - L - R), Y = (v) => H - B - (v - y0) / (y1 - y0) * (H - TT - B);
    ctx.strokeStyle = "#353b42"; ctx.lineWidth = 1; ctx.strokeRect(L, TT, W - L - R, H - TT - B); ctx.fillStyle = "#9aa4ad"; ctx.font = "10px sans-serif";
    for (let k = 0; k <= 4; k++) { const yv = y0 + (y1 - y0) * k / 4, xv = x0 + (x1 - x0) * k / 4; ctx.fillText(+yv.toPrecision(3) + "", 2, Y(yv) + 3); ctx.fillText(+xv.toPrecision(3) + "", X(xv) - 10, H - 12); }
    ctx.fillText(S.xlabel + (S.ylabel ? "  (vertical: " + S.ylabel + ")" : ""), W / 2 - 30, H - 2);
    if (y0 < 0 && y1 > 0) { ctx.strokeStyle = "#2a3036"; ctx.beginPath(); ctx.moveTo(L, Y(0)); ctx.lineTo(W - R, Y(0)); ctx.stroke(); }
    S.ys.forEach((s, i) => { ctx.strokeStyle = COLORS[i % 8]; ctx.lineWidth = 1.6; ctx.setLineDash(s.dash ? [5, 4] : []); ctx.beginPath();
      if (s.stem) { s.y.forEach((v, k) => { ctx.moveTo(X(S.x[k]), Y(Math.max(y0, Math.min(0, y1)))); ctx.lineTo(X(S.x[k]), Y(v)); }); }
      else { let pen = false; s.y.forEach((v, k) => { if (!Number.isFinite(v)) { pen = false; return; } if (pen) ctx.lineTo(X(S.x[k]), Y(v)); else { ctx.moveTo(X(S.x[k]), Y(v)); pen = true; } }); }
      ctx.stroke(); ctx.setLineDash([]); ctx.fillStyle = COLORS[i % 8]; ctx.fillText(s.name, L + 6 + i * 70, TT - 5); });
  }
  function csv() { const d = st.plotted; if (!d) return "";
    if (d.kind === "grid") { const n = d.n, rows = ["x,y,u"]; for (let j = 0; j <= n; j++) for (let i = 0; i <= n; i++) rows.push(i / n + "," + j / n + "," + d.z[j * (n + 1) + i]); return rows.join("\n"); }
    const keys = ["matrix", "values", "vectors", "s", "U", "V", "P", "L", "R", "Q"]; for (const k of keys) if (d[k]) { return keys.filter((q) => d[q]).map((q) => "# " + q + "\n" + d[q].map((r) => (Array.isArray(r) ? r : [r]).map((v) => Array.isArray(v) ? v[0] + (v[1] < 0 ? "" : "+") + v[1] + "i" : v).join(",")).join("\n")).join("\n"); }
    const S = series(d) || { x: [], ys: [] }; const rows = [[S.xlabel || "x"].concat(S.ys.map((s) => s.name)).join(",")]; S.x.forEach((v, k) => rows.push([v].concat(S.ys.map((s) => s.y[k])).join(","))); return rows.join("\n"); }
  function download() { const text = csv(); if (!text) return; ui.copy(text); try { const a = document.createElement("a"); a.href = URL.createObjectURL(new Blob([text], { type: "text/csv" })); a.download = "psc-" + st.tool + ".csv"; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 2000); } catch {} }
  for (const b of root.querySelectorAll("[data-ws]")) b.onclick = () => setWs(b.dataset.ws);
  toolSel.onchange = () => setTool(toolSel.value);
  sel.onchange = () => { if (sel.value !== "") load(+sel.value); sel.value = ""; };
  function load(i) { const e = EXAMPLES[i]; if (!e) return; if (e.ws !== st.ws) setWs(e.ws); st.phase = !!e.phase; $("wPhase").setAttribute("aria-pressed", String(st.phase)); st.timeView = false; setTool(e.tool, e.f); }
  $("wRun").onclick = run; $("wCancel").onclick = cancel; $("wCsv").onclick = download;
  $("wCopyTex").onclick = () => st.last && ui.copy(st.last.latex || ""); $("wCopyTxt").onclick = () => st.last && ui.copy(st.last.exact || ""); $("wCopyCmd").onclick = () => ui.copy(cmdEl.textContent);
  $("wPhase").onclick = () => { st.phase = !st.phase; $("wPhase").setAttribute("aria-pressed", String(st.phase)); drawData(st.plotted); };
  $("wTime").onclick = () => { st.timeView = !st.timeView; $("wTime").setAttribute("aria-pressed", String(st.timeView)); drawData(st.plotted); };
  window.addEventListener("resize", () => { if (!root.hidden && st.plotted) drawData(st.plotted); });
  window.pscWork = { state: st, load, run, examples: EXAMPLES, tools: T, setWs, cancel, csv, last: null, exec };
  let inited = false;
  return { show() { root.hidden = false; if (!inited) { inited = true; setWs("la"); load(0); } }, hide() { root.hidden = true; } };
}
