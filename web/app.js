// Pocket Scientific Computer - user interface (v0.1)
// All arithmetic is done by the C engine compiled to WebAssembly
// (engine/psc_engine.wasm). This file only handles input and display.

const $ = (id) => document.getElementById(id);
const exprEl = $("expr"), resultEl = $("result"), statusEl = $("status");
const app = $("app"), historyList = $("historyList"), historyEmpty = $("historyEmpty");
const HISTORY_KEY = "psc.history.v1";
const HISTORY_MAX = 100;
const OPS = ["+", "−", "×", "÷"];

let engine = null;   // { evaluate(expr) -> {ok, text, code}, version }
let expr = "";
let justEvaluated = false;
let history = loadHistory();

// ---------- engine ----------
async function initEngine() {
  try {
    // Dynamic import so a loading problem is reported in the status line
    // instead of silently stopping the whole UI module.
    const { default: createPscEngine } = await import("./engine/psc_engine.mjs");
    const M = await createPscEngine();
    const evalToString = M.cwrap("psc_eval_to_string", "string", ["string"]);
    const lastError = M.cwrap("psc_last_error", "number", []);
    const version = M.cwrap("psc_version", "string", [])();
    engine = {
      version,
      evaluate(s) { const text = evalToString(s); const code = lastError(); return { ok: code === 0, text, code }; },
    };
    window.psc = engine; // handy for testing in the browser console
    statusEl.textContent = "Engine: C \u2192 WebAssembly v" + version + (navigator.onLine === false ? " \u00b7 offline" : "");
    render();
  } catch (e) {
    statusEl.textContent = "Engine failed to load: " + e;
    statusEl.classList.add("err");
  }
}

// ---------- input ----------
function press(key) {
  if (!engine) return;
  if (key === "clear") { expr = ""; justEvaluated = false; return render(); }
  if (key === "back") {
    if (justEvaluated) { justEvaluated = false; return render(); }
    expr = expr.slice(0, -1); return render();
  }
  if (key === "=") return evaluate();
  if (justEvaluated) {
    // After "=", an operator continues from the result; anything else starts fresh.
    const last = history[0];
    expr = OPS.includes(key) && last ? last.result : "";
    justEvaluated = false;
  }
  if (expr.length >= 400) return;
  expr += key;
  render();
}

function evaluate() {
  if (!expr.trim()) return;
  const r = engine.evaluate(expr);
  if (r.ok) {
    addHistory(expr, r.text);
    justEvaluated = true;
    renderFinal(expr, r.text);
  } else {
    resultEl.textContent = r.text;
    resultEl.className = "result error";
  }
}

// ---------- rendering ----------
function render() {
  exprEl.textContent = expr;
  exprEl.scrollLeft = exprEl.scrollWidth;
  resultEl.className = "result";
  if (!expr) { resultEl.textContent = "0"; return; }
  const r = engine ? engine.evaluate(expr) : null;
  // Live preview only for complete, valid expressions; errors appear on "=".
  resultEl.textContent = r && r.ok ? "= " + r.text : "";
}
function renderFinal(e, text) {
  exprEl.textContent = e;
  resultEl.textContent = text;
  resultEl.className = "result final";
}

// ---------- history ----------
function loadHistory() {
  try { const h = JSON.parse(localStorage.getItem(HISTORY_KEY) || "[]"); return Array.isArray(h) ? h : []; }
  catch { return []; }
}
function saveHistory() { try { localStorage.setItem(HISTORY_KEY, JSON.stringify(history)); } catch {} }
function addHistory(e, result) {
  history.unshift({ expr: e, result, t: Date.now() });
  history = history.slice(0, HISTORY_MAX);
  saveHistory(); renderHistory();
}
function renderHistory() {
  historyList.textContent = "";
  for (const item of history) {
    const li = document.createElement("li");
    const be = document.createElement("button");
    be.className = "h-expr"; be.textContent = item.expr; be.title = "Edit this expression";
    be.onclick = () => { expr = item.expr; justEvaluated = false; render(); closeHistory(); };
    const br = document.createElement("button");
    br.className = "h-res"; br.textContent = "= " + item.result; br.title = "Insert this result";
    br.onclick = () => {
      if (justEvaluated) { expr = ""; justEvaluated = false; }
      const lastCh = expr.slice(-1);
      // wrap negative results in parentheses so they combine safely
      const val = item.result.startsWith("-") ? "(" + item.result + ")" : item.result;
      expr += (lastCh && /[0-9.)]/.test(lastCh) ? "×" : "") + val;
      render(); closeHistory();
    };
    li.append(be, br);
    historyList.append(li);
  }
  historyEmpty.hidden = history.length > 0;
}
function closeHistory() { app.classList.remove("history-open"); $("historyToggle").setAttribute("aria-expanded", "false"); }
$("historyToggle").onclick = () => {
  const open = app.classList.toggle("history-open");
  $("historyToggle").setAttribute("aria-expanded", String(open));
};
$("historyClear").onclick = () => { history = []; saveHistory(); renderHistory(); };
document.querySelector(".calc").addEventListener("click", () => closeHistory(), true);

// ---------- keypad + keyboard ----------
$("keys").addEventListener("click", (ev) => {
  const b = ev.target.closest("button[data-key]");
  if (b) { press(b.dataset.key); if (navigator.vibrate) navigator.vibrate(8); }
});
const KEYMAP = { "*": "×", "x": "×", "X": "×", "/": "÷", "-": "−", "+": "+", "Enter": "=", "=": "=",
  "Backspace": "back", "Escape": "clear", "Delete": "clear", ",": "." };
document.addEventListener("keydown", (ev) => {
  if (ev.ctrlKey || ev.metaKey || ev.altKey) return;
  let k = KEYMAP[ev.key] || (/^[0-9.()]$/.test(ev.key) ? ev.key : null);
  if (!k) return;
  ev.preventDefault();
  press(k);
  const btn = document.querySelector('[data-key="' + (k === "back" ? "back" : k) + '"]');
  if (btn) { btn.classList.add("pressed"); setTimeout(() => btn.classList.remove("pressed"), 100); }
});

// ---------- PWA: service worker + install button ----------
const isNativeApp = !!(window.Capacitor && window.Capacitor.isNativePlatform && window.Capacitor.isNativePlatform());
if ("serviceWorker" in navigator && !isNativeApp && location.protocol === "https:") {
  navigator.serviceWorker.register("sw.js").catch((e) => console.warn("SW registration failed", e));
}
let deferredPrompt = null;
window.addEventListener("beforeinstallprompt", (e) => { e.preventDefault(); deferredPrompt = e; $("installBtn").hidden = false; });
$("installBtn").onclick = async () => {
  if (!deferredPrompt) return;
  deferredPrompt.prompt(); await deferredPrompt.userChoice; deferredPrompt = null; $("installBtn").hidden = true;
};
window.addEventListener("appinstalled", () => { $("installBtn").hidden = true; });

renderHistory();
initEngine();
