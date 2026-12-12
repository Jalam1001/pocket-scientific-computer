// Pocket Scientific Computer - user interface (calculator; GRAPH mode in graph.js, LaTeX mode in tex.js)
// UI only: every calculation, conversion and number format is done by the C
// engine compiled to WebAssembly (engine/psc_engine.wasm via psc-engine.js).
import { loadEngine } from "./psc-engine.js";

const $ = (id) => document.getElementById(id);
const app = $("app"), exprEl = $("expr"), resultEl = $("result"), statusEl = $("status");
const historyList = $("historyList"), historyEmpty = $("historyEmpty");
const HISTORY_KEY = "psc.history.v1", SETTINGS_KEY = "psc.settings.v2", HISTORY_MAX = 100;
const OPS = ["+", "−", "×", "÷", "^"];
const FMTS = ["NORM", "SCI", "ENG"];

let engine = null;
let justEvaluated = false;
let shift = false;
let history = load(HISTORY_KEY, []);
let settings = Object.assign({ mode: "sci", angle: 0, fmt: 0, digits: 10, cplx: 0 }, load(SETTINGS_KEY, {}));

function load(key, dflt) { try { const v = JSON.parse(localStorage.getItem(key) || "null"); return v ?? dflt; } catch { return dflt; } }
function save(key, v) { try { localStorage.setItem(key, JSON.stringify(v)); } catch {} }

// ---------- engine ----------
async function initEngine() {
  try {
    const { default: createPscEngine } = await import("./engine/psc_engine.mjs");
    engine = await loadEngine(createPscEngine);
    window.psc = engine; // console + automated tests
    applySettings();
    setStatus("WASM engine v" + engine.version);
    render();
    initGraphMode();
  } catch (e) {
    setStatus("Engine failed to load: " + e, true);
  }
}
function setStatus(t) { statusEl.textContent = t; }

function applySettings() {
  engine.setAngle(settings.angle); engine.setDisplay(settings.fmt, settings.digits); engine.setComplex(settings.cplx);
  $("indAngle").textContent = settings.angle ? "RAD" : "DEG";
  $("indFmt").textContent = FMTS[settings.fmt] + (settings.fmt ? settings.digits : "");
  $("indCplx").textContent = settings.cplx ? "POLAR" : "RECT";
  $("indCplx").classList.toggle("on", !!settings.cplx);
  app.classList.toggle("basic", settings.mode === "basic");
  $("modeBtn").textContent = settings.mode === "basic" ? "SCI" : "BASIC";
  save(SETTINGS_KEY, settings);
}

// ---------- editing ----------
const expr = () => exprEl.value;
function caret() { return exprEl.selectionStart ?? exprEl.value.length; }
function setExpr(v, pos = v.length) { exprEl.value = v; exprEl.setSelectionRange(pos, pos); scrollCaret(); render(); }
function scrollCaret() { if (caret() >= exprEl.value.length) exprEl.scrollLeft = exprEl.scrollWidth; }
exprEl.addEventListener("blur", () => { exprEl.scrollLeft = exprEl.scrollWidth; });
function insert(text) {
  if (!engine) return;
  if (justEvaluated) {
    justEvaluated = false;
    // after "=": an operator continues from Ans, anything else starts fresh
    if (OPS.includes(text) || text === "²" || text === "³" || text === "⁻¹" || text === "!") setExpr("Ans");
    else setExpr("");
  }
  let v = expr(), s = exprEl.selectionStart ?? v.length, e = exprEl.selectionEnd ?? s;
  const before = v.slice(0, s);
  // no implicit multiplication in the engine: add × between 2 and π, 3 and sin(, ) and ( ...
  if (/^([A-Za-zπ√∛(]|Ans)/.test(text) && /([0-9.)πi!²³]|Ans|⁻¹)$/.test(before) && !/^E/.test(text)) text = "×" + text;
  v = before + text + v.slice(e);
  setExpr(v, s + text.length);
}
function backspace() {
  if (justEvaluated) { justEvaluated = false; render(); return; }
  let v = expr(), s = exprEl.selectionStart ?? v.length, e = exprEl.selectionEnd ?? s;
  if (s !== e) return setExpr(v.slice(0, s) + v.slice(e), s);
  if (s === 0) return;
  // delete whole function names such as "asin(" or "Ans" in one press
  const m = v.slice(0, s).match(/(a?(sin|cos|tan)h?\(|ln\(|log(10|2)?\(|exp\(|sqrt\(|cbrt\(|root\(|abs\(|mod\(|nPr\(|nCr\(|fact\(|recip\(|re\(|im\(|conj\(|arg\(|polar\(|sum\(|mean\(|median\(|varp?\(|stdevp?\(|min\(|max\(|pow\(|Ans|⁻¹)$/);
  const n = m ? m[0].length : 1;
  setExpr(v.slice(0, s - n) + v.slice(s), s - n);
}
function moveCaret(d) { const p = Math.max(0, Math.min(expr().length, caret() + d)); exprEl.setSelectionRange(p, p); exprEl.focus({ preventScroll: true }); }

function evaluate() {
  if (!engine || !expr().trim()) return;
  const r = engine.evaluate(expr());
  if (r.ok) {
    engine.storeAns();
    addHistory(expr(), r.text);
    justEvaluated = true;
    showResult(r.text, "result final", expr());
    setStatus("Ans = " + r.text);
  } else {
    resultEl.textContent = r.detail || r.text; resultEl.className = "result error"; shownResult = ""; shownSource = null;
    // report where the problem is (engine gives a UTF-8 byte offset)
    setStatus("Error at position " + (byteToCharIndex(expr(), r.pos) + 1));
  }
}
function byteToCharIndex(s, b) { let bytes = 0, i = 0; const enc = new TextEncoder(); for (const ch of s) { if (bytes >= b) break; bytes += enc.encode(ch).length; i += ch.length; } return i; }

// ---------- display fitting (v0.2.1) ----------
// shownResult keeps the full-precision text of the value on display; copy uses
// it. Fitting only changes what the LCD draws, never history, Ans or the engine.
let shownResult = "0";
let shownSource = null;       // expression that produced the displayed value
let fitting = false;

// Re-render the displayed value with d significant digits in scientific
// notation, using the engine's own formatter, then restore the user's settings.
function sciVariant(d) {
  if (!shownSource) return null;
  engine.setDisplay(1, d);
  const r = engine.evaluate(shownSource);
  engine.setDisplay(settings.fmt, settings.digits);
  return r.ok ? r.text : null;
}
function showResult(text, cls, source) {
  shownResult = text; shownSource = source;
  resultEl.className = cls;
  resultEl.textContent = cls.includes("final") ? text : "= " + text;
  fitResult();
}
function fitResult() {
  if (fitting) return;
  if (resultEl.classList.contains("error")) { resultEl.style.fontSize = ""; return; }
  fitting = true;
  try {
    const prefix = resultEl.classList.contains("final") ? "" : "= ";
    resultEl.style.fontSize = "";
    resultEl.textContent = prefix + shownResult;
    if (!resultEl.clientWidth) return;
    const base = parseFloat(getComputedStyle(resultEl).fontSize);
    const minPx = Math.max(15, base * 0.55);
    const fits = () => resultEl.scrollWidth <= resultEl.clientWidth + 0.5;
    const shrink = () => {
      if (fits()) return true;
      resultEl.style.fontSize = Math.max(minPx, base * resultEl.clientWidth / resultEl.scrollWidth * 0.98) + "px";
      return fits();
    };
    if (shrink() || !engine) return;
    // still too wide at the minimum size: show fewer digits in scientific notation
    for (let d = 10; d >= 2; d--) {
      const t = sciVariant(d);
      if (!t) continue;
      resultEl.style.fontSize = "";
      resultEl.textContent = prefix + t;
      if (shrink()) return;
    }
  } finally { fitting = false; }
}
// no MutationObserver: it would re-trigger on our own writes
// resultEl, { childList: true, characterData: true, subtree: true });
window.addEventListener("resize", fitResult);
if (document.fonts && document.fonts.ready) document.fonts.ready.then(fitResult);

function render() {
  if (!expr()) { showResult("0", "result", null); return; }
  const r = engine ? engine.evaluate(expr()) : null;
  if (r && r.ok) showResult(r.text, "result", expr()); // live preview; errors show on "="
  else { resultEl.className = "result"; resultEl.textContent = ""; shownResult = ""; shownSource = null; }
}

// ---------- history ----------
function addHistory(e, result) { history.unshift({ expr: e, result, t: Date.now() }); history = history.slice(0, HISTORY_MAX); save(HISTORY_KEY, history); renderHistory(); }
function renderHistory() {
  historyList.textContent = "";
  for (const item of history) {
    const li = document.createElement("li");
    const be = document.createElement("button"); be.className = "h-expr"; be.textContent = item.expr; be.title = "Edit this expression";
    be.onclick = () => { justEvaluated = false; setExpr(item.expr); closeHistory(); };
    const br = document.createElement("button"); br.className = "h-res"; br.textContent = "= " + item.result; br.title = "Insert this result";
    br.onclick = () => { insert(/[+\-∠]/.test(item.result) ? "(" + item.result + ")" : item.result); closeHistory(); };
    const bc = document.createElement("button"); bc.className = "h-copy"; bc.textContent = "⧉"; bc.title = "Copy"; bc.setAttribute("aria-label", "Copy " + item.expr + " = " + item.result);
    bc.onclick = () => copy(item.expr + " = " + item.result);
    const wrap = document.createElement("div"); wrap.append(be, br);
    li.append(wrap, bc); historyList.append(li);
  }
  historyEmpty.hidden = history.length > 0;
}
function closeHistory() { app.classList.remove("history-open"); $("historyToggle").setAttribute("aria-expanded", "false"); }
$("historyToggle").onclick = () => { const o = app.classList.toggle("history-open"); $("historyToggle").setAttribute("aria-expanded", String(o)); };
$("historyClose").onclick = closeHistory;
$("historyClear").onclick = () => { history = []; save(HISTORY_KEY, history); renderHistory(); };
$("calc").addEventListener("pointerdown", () => closeHistory(), true);

// ---------- copy ----------
async function copy(text) {
  try { await navigator.clipboard.writeText(text); }
  catch { const t = document.createElement("textarea"); t.value = text; document.body.append(t); t.select(); document.execCommand("copy"); t.remove(); }
  toast("Copied: " + text);
}
function toast(msg) { const t = $("toast"); t.textContent = msg; t.hidden = false; clearTimeout(toast.h); toast.h = setTimeout(() => (t.hidden = true), 1400); }
$("copyExpr").onclick = () => expr() && copy(expr());
$("copyResult").onclick = () => { if (shownResult && !resultEl.classList.contains("error")) copy(shownResult); };

// ---------- keys ----------
function press(key, shiftKey) {
  if (key === "clear") { justEvaluated = false; return setExpr(""); }
  if (key === "back") return backspace();
  if (key === "=") return evaluate();
  insert(key === "neg" ? "−" : key);
}
function setShift(on) { shift = on; app.classList.toggle("shift", on); $("shiftBtn").setAttribute("aria-pressed", String(on)); $("indShift").classList.toggle("on", on); }
document.querySelector(".pads").addEventListener("click", (ev) => {
  const b = ev.target.closest("button[data-key]");
  if (!b) return;
  const k = shift && b.dataset.shift ? b.dataset.shift : b.dataset.key;
  if (shift) setShift(false);
  press(k);
  if (navigator.vibrate) navigator.vibrate(6);
});
$("shiftBtn").onclick = () => setShift(!shift);
$("modeBtn").onclick = () => { settings.mode = settings.mode === "basic" ? "sci" : "basic"; applySettings(); };
$("angleBtn").onclick = () => { settings.angle = settings.angle ? 0 : 1; applySettings(); render(); };
$("fmtBtn").onclick = () => { settings.fmt = (settings.fmt + 1) % 3; applySettings(); render(); };
$("leftBtn").onclick = () => moveCaret(-1);
$("rightBtn").onclick = () => moveCaret(1);
// keep focus on the expression so the caret stays visible (inputmode=none: no soft keyboard)
document.querySelectorAll(".k, .ck").forEach((b) => b.addEventListener("pointerdown", (e) => e.preventDefault()));

exprEl.addEventListener("input", () => {
  const s = exprEl.selectionStart, v = exprEl.value;
  const nv = v.replace(/\*/g, "×").replace(/\//g, "÷");
  if (nv !== v) { exprEl.value = nv; exprEl.setSelectionRange(s, s); }
  justEvaluated = false; render(); scrollCaret();
});
const KEYMAP = { "*": "×", "/": "÷", "-": "−", "+": "+", "^": "^", "!": "!", ",": ",", Enter: "=", "=": "=", Backspace: "back", Escape: "clear" };
document.addEventListener("keydown", (ev) => {
  if (ev.ctrlKey || ev.metaKey || ev.altKey) return;
  if (!$("sheet").hidden) { if (ev.key === "Escape") closeSheet(); return; }
  if (!pasteDialog.hidden) { if (ev.key === "Escape") closePasteDialog(); return; }
  if (app.classList.contains("graphing") || app.classList.contains("texing")) return;
  if (ev.target !== exprEl && /^(INPUT|TEXTAREA|SELECT)$/.test(ev.target.tagName || "")) return;
  const inField = document.activeElement === exprEl;
  if (ev.key === "Enter" || ev.key === "=") { ev.preventDefault(); return evaluate(); }
  if (ev.key === "Escape") { ev.preventDefault(); return press("clear"); }
  if (inField) { if (justEvaluated && ev.key.length === 1) { justEvaluated = false; if (!"+-*/^".includes(ev.key)) setExpr(""); else setExpr("Ans"); } return; }
  const k = KEYMAP[ev.key] || (/^[0-9.()a-zA-Z]$/.test(ev.key) ? ev.key : null);
  if (!k) return;
  ev.preventDefault(); press(k);
  const btn = document.querySelector('.pads [data-key="' + CSS.escape(k) + '"]');
  if (btn) { btn.classList.add("pressed"); setTimeout(() => btn.classList.remove("pressed"), 90); }
});

// ---------- panels: constants, units, functions ----------
const sheet = $("sheet"), sheetBody = $("sheetBody");
function openSheet(title, build) { $("sheetTitle").textContent = title; sheetBody.textContent = ""; build(sheetBody); sheet.hidden = false; }
function closeSheet() { sheet.hidden = true; exprEl.focus({ preventScroll: true }); }
$("sheetClose").onclick = closeSheet;
sheet.addEventListener("click", (e) => { if (e.target === sheet) closeSheet(); });
const el = (tag, cls, text) => { const n = document.createElement(tag); if (cls) n.className = cls; if (text !== undefined) n.textContent = text; return n; };

function constantsPanel(body) {
  for (const c of engine.constants()) {
    const b = el("button", "const-row");
    const sym = el("span", "sym", c.symbol === "pi" ? "π" : c.symbol);
    const nm = el("span", "nm", c.name); if (c.exact) nm.append(el("span", "badge", "EXACT"));
    const val = el("span", "val", c.display); val.append(el("small", null, c.unit || "dimensionless"));
    b.append(sym, nm, val);
    b.onclick = () => { insert(c.symbol === "pi" ? "π" : c.symbol); closeSheet(); };
    body.append(b);
  }
  body.append(el("p", "note", "Exact = fixed by the 2019 SI definition (or mathematical); others are CODATA 2022 values. Tap to insert."));
}

function unitsPanel(body) {
  const cats = engine.units();
  const st = load("psc.units.v1", { cat: "length", from: "m", to: "ft" });
  const form = el("div", "units-form");
  const catSel = el("select"); catSel.id = "unitCat";
  for (const g of cats) { const o = el("option", null, g.category[0].toUpperCase() + g.category.slice(1)); o.value = g.category; catSel.append(o); }
  const val = el("input"); val.id = "unitVal"; val.inputMode = "decimal"; val.autocomplete = "off";
  const last = resultEl.classList.contains("final") ? shownResult : "1";
  val.value = /i|∠/.test(last) ? "1" : last;
  const fromSel = el("select"), toSel = el("select"); fromSel.id = "unitFrom"; toSel.id = "unitTo";
  const swap = el("button", "tkey", "⇄"); swap.title = "Swap units";
  const out = el("div", "units-out"); out.id = "unitOut";
  const ins = el("button", "tkey", "INSERT RESULT");
  const lab = (t, n) => { const l = el("label", null, t); l.append(n); return l; };
  const pair = el("div", "units-pair"); pair.append(lab("FROM", fromSel), swap, lab("TO", toSel));
  form.append(lab("QUANTITY", catSel), lab("VALUE (any expression)", val), pair, out, ins);
  body.append(form, el("p", "note", "Conversions are computed by the C/WASM engine. Temperature uses affine scales (°C, °F, K, °R)."));
  function fillUnits(keep) {
    const g = cats.find((c) => c.category === catSel.value) || cats[0];
    for (const s of [fromSel, toSel]) { s.textContent = ""; for (const u of g.units) { const o = el("option", null, u.label); o.value = u.id; s.append(o); } }
    fromSel.value = keep && g.units.some((u) => u.id === st.from) ? st.from : g.units[0].id;
    toSel.value = keep && g.units.some((u) => u.id === st.to) ? st.to : g.units[1].id;
  }
  function run() {
    const r = engine.convert(val.value || "0", fromSel.value, toSel.value);
    out.textContent = r.ok ? r.text : r.detail || r.text; out.className = "units-out" + (r.ok ? "" : " error");
    save("psc.units.v1", { cat: catSel.value, from: fromSel.value, to: toSel.value });
    return r;
  }
  catSel.value = cats.some((c) => c.category === st.cat) ? st.cat : cats[0].category;
  fillUnits(true); run();
  catSel.onchange = () => { fillUnits(false); run(); };
  fromSel.onchange = toSel.onchange = run; val.oninput = run;
  swap.onclick = () => { const a = fromSel.value; fromSel.value = toSel.value; toSel.value = a; run(); };
  ins.onclick = () => { const r = run(); if (r.ok) { insert(r.text.startsWith("-") ? "(" + r.text + ")" : r.text); closeSheet(); } };
}

function funcPanel(body) {
  const groups = [
    ["STATISTICS (separate values with ,)", [["mean(", "mean"], ["median(", "median"], ["var(", "var", "sample n−1"], ["varp(", "varp", "population n"],
      ["stdev(", "stdev", "sample n−1"], ["stdevp(", "stdevp", "population n"], ["sum(", "sum"], ["min(", "min"], ["max(", "max"], [",", ","]]],
    ["COMPLEX", [["i", "i"], ["∠", "∠", "r∠θ"], ["re(", "re"], ["im(", "im"], ["conj(", "conj"], ["arg(", "arg"], ["abs(", "abs", "modulus"], ["polar(", "polar", "polar(r,θ)"]]],
    ["MORE FUNCTIONS", [["root(", "root", "root(x,n)"], ["log(", "log", "log(x,b)"], ["log2(", "log2"], ["exp(", "exp"], ["fact(", "fact"], ["recip(", "recip", "1/x"], ["mod(", "mod", "mod(a,b)"], ["Ans", "Ans"]]],
  ];
  for (const [title, items] of groups) {
    const g = el("div", "fgroup"); g.append(el("h3", null, title));
    const grid = el("div", "fgrid");
    for (const [ins, label, sub] of items) { const b = el("button", "fbtn", label); if (sub) b.append(el("small", null, sub)); b.onclick = () => { insert(ins); closeSheet(); }; grid.append(b); }
    g.append(grid); body.append(g);
  }
  const g = el("div", "fgroup"); g.append(el("h3", null, "DISPLAY"));
  const grid = el("div", "fgrid");
  const opt = (label, on, fn) => { const b = el("button", "fbtn" + (on ? " on" : ""), label); b.onclick = () => { fn(); applySettings(); render(); openSheet("FUNCTIONS", funcPanel); }; grid.append(b); };
  opt("RECT a+bi", !settings.cplx, () => (settings.cplx = 0)); opt("POLAR r∠θ", !!settings.cplx, () => (settings.cplx = 1));
  opt("NORM", settings.fmt === 0, () => (settings.fmt = 0)); opt("SCI", settings.fmt === 1, () => (settings.fmt = 1)); opt("ENG", settings.fmt === 2, () => (settings.fmt = 2));
  for (const d of [4, 6, 8, 10, 12]) opt(d + " digits", settings.digits === d, () => (settings.digits = d));
  g.append(grid); body.append(g);
}
document.querySelectorAll("[data-panel]").forEach((b) => b.onclick = () => {
  if (!engine) return;
  const p = b.dataset.panel;
  if (p === "const") openSheet("CONSTANTS", constantsPanel);
  else if (p === "units") openSheet("UNIT CONVERSION", unitsPanel);
  else openSheet("FUNCTIONS", funcPanel);
});


// ---------- paste (v0.2.2) ----------
// Pasted text goes into the expression at the caret (replacing any selection);
// after "=" it replaces the previous expression. Nothing is evaluated until
// the user presses "=" or Enter. All tolerant parsing happens in the C engine.
function insertPasted(text) {
  if (!engine) return;
  text = String(text || "").replace(/[\r\n\t]+/g, " ").trim();
  if (!text) { toast("Clipboard is empty"); return; }
  if (justEvaluated) { justEvaluated = false; setExpr(""); }
  let v = expr(), s = exprEl.selectionStart ?? v.length, e = exprEl.selectionEnd ?? s;
  v = v.slice(0, s) + text + v.slice(e);
  setExpr(v, s + text.length);
  setStatus("Pasted - press = to evaluate");
  exprEl.scrollLeft = exprEl.scrollWidth;
}
// v0.2.3: if the clipboard can't be read (denied, unavailable, error), open the
// paste dialog instead. After a denial, don't ask again in this session.
let clipboardDenied = false;
async function readClipboard() {
  const cap = window.Capacitor;
  if (cap && cap.isNativePlatform && cap.isNativePlatform() && cap.Plugins && cap.Plugins.Clipboard) {
    try { const r = await cap.Plugins.Clipboard.read(); return r && typeof r.value === "string" ? r.value : ""; }
    catch (e) { return null; }
  }
  if (navigator.clipboard && navigator.clipboard.readText) {
    try { return await navigator.clipboard.readText(); } catch (e) { clipboardDenied = true; return null; }
  }
  return null;
}
$("pasteBtn").onclick = async () => {
  if (clipboardDenied) return openPasteDialog();
  const t = await readClipboard();
  if (t === null) return openPasteDialog();
  insertPasted(t);
};

// ---------- paste dialog (v0.2.3) ----------
// A normal <textarea> (no inputmode=none), so Android's long-press menu and the
// keyboard's clipboard suggestions offer Paste even when the Clipboard API is
// blocked or long-press on the LCD has no editable target.
const pasteDialog = $("pasteDialog"), pasteArea = $("pasteArea");
let pasteTarget = null;
function openPasteDialog(target) {
  if (!engine) return;
  pasteTarget = typeof target === "function" ? target : null;
  pasteArea.value = "";
  pasteDialog.hidden = false;
  pasteArea.focus({ preventScroll: true });
}
function closePasteDialog() {
  pasteDialog.hidden = true;
  pasteArea.blur();
}
$("pasteOk").onclick = () => {
  const t = pasteArea.value;
  closePasteDialog();
  if (t.trim()) { if (pasteTarget) pasteTarget(t); else insertPasted(t); }
  pasteTarget = null;
};
$("pasteCancel").onclick = closePasteDialog;
pasteDialog.addEventListener("click", (e) => { if (e.target === pasteDialog) closePasteDialog(); });
pasteArea.addEventListener("keydown", (e) => {
  if (e.key === "Escape") { e.preventDefault(); e.stopPropagation(); closePasteDialog(); }
  if (e.key === "Enter" && (e.ctrlKey || e.metaKey)) { e.preventDefault(); e.stopPropagation(); $("pasteOk").click(); }
});
// long-press (or right-click) anywhere on the LCD except the expression input
// itself opens the dialog; the expression keeps its own menu and paste event.
const displayEl = document.querySelector(".display");
displayEl.addEventListener("contextmenu", (e) => {
  if (e.target === exprEl || e.target.closest("button")) return;
  e.preventDefault();
  openPasteDialog();
});
let lpTimer = null, lpX = 0, lpY = 0;
displayEl.addEventListener("pointerdown", (e) => {
  if (e.target === exprEl || e.target.closest("button") || e.pointerType === "mouse") return;
  lpX = e.clientX; lpY = e.clientY;
  clearTimeout(lpTimer);
  lpTimer = setTimeout(() => { lpTimer = null; openPasteDialog(); }, 600);
});
const lpCancel = (e) => {
  if (!lpTimer) return;
  if (e.type === "pointermove" && Math.hypot(e.clientX - lpX, e.clientY - lpY) < 10) return;
  clearTimeout(lpTimer); lpTimer = null;
};
displayEl.addEventListener("pointermove", lpCancel);
displayEl.addEventListener("pointerup", lpCancel);
displayEl.addEventListener("pointercancel", lpCancel);
// native long-press paste, Ctrl+V and "paste" from the keyboard
exprEl.addEventListener("paste", (ev) => {
  const t = ev.clipboardData ? ev.clipboardData.getData("text/plain") || ev.clipboardData.getData("text") : "";
  if (!t) return; // let the browser handle it if no data is exposed
  ev.preventDefault();
  insertPasted(t);
});

// ---------- GRAPH mode (v0.3) and LaTeX mode (v0.4) ----------
let graphUi = null, texUi = null, workUi = null, mode = "calc";
function initGraphMode() {
  Promise.all([import("./graph.js"), import("./tex.js"), import("./work.js")]).then(([g, t, wk]) => {
    workUi = wk.initWork(engine, { copy, toast });
    graphUi = g.initGraph(engine, { readClipboard, openPasteDialog, toast });
    texUi = t.initTex(engine, { readClipboard, openPasteDialog, toast, copy,
      getAngle: () => settings.angle, setAngle: (a) => { settings.angle = a; applySettings(); render(); },
      plot: (gt) => { window.pscGraph.plotFunction(gt); setMode("graph"); } });
    if (location.hash === "#graph") setMode("graph"); else if (location.hash === "#latex") setMode("tex"); else if (location.hash === "#work") setMode("work");
  }).catch((e) => console.warn("graph/LaTeX modules failed", e));
}
function setMode(m) {
  if (!graphUi || !texUi) return;
  mode = m;
  app.classList.toggle("graphing", m === "graph"); app.classList.toggle("texing", m === "tex"); app.classList.toggle("working", m === "work");
  for (const [id, mm, label] of [["graphToggle", "graph", "GRAPH"], ["texToggle", "tex", "LaTeX"], ["workToggle", "work", "WORK"]]) { $(id).setAttribute("aria-pressed", String(m === mm)); $(id).textContent = m === mm ? "CALC" : label; }
  if (m === "graph") graphUi.show(); else { graphUi.hide(); app.classList.remove("gfull"); }
  if (m === "tex") texUi.show(); else texUi.hide();
  if (workUi) { if (m === "work") workUi.show(); else workUi.hide(); }
}
$("graphToggle").onclick = () => setMode(mode === "graph" ? "calc" : "graph");
$("texToggle").onclick = () => setMode(mode === "tex" ? "calc" : "tex");
$("workToggle").onclick = () => setMode(mode === "work" ? "calc" : "work");
window.pscSetMode = (m) => setMode(m);

// ---------- PWA ----------
const isNativeApp = !!(window.Capacitor && window.Capacitor.isNativePlatform && window.Capacitor.isNativePlatform());
if ("serviceWorker" in navigator && !isNativeApp && location.protocol === "https:") {
  navigator.serviceWorker.register("sw.js").catch((e) => console.warn("SW registration failed", e));
}
let deferredPrompt = null;
window.addEventListener("beforeinstallprompt", (e) => { e.preventDefault(); deferredPrompt = e; $("installBtn").hidden = false; });
$("installBtn").onclick = async () => { if (!deferredPrompt) return; deferredPrompt.prompt(); await deferredPrompt.userChoice; deferredPrompt = null; $("installBtn").hidden = true; };

renderHistory();
initEngine();
