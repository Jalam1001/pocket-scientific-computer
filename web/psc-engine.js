// Thin JavaScript binding to the WebAssembly engine. It only marshals strings and
// numbers; every calculation, conversion and number format happens in C/WASM.
// Used unchanged by the website, the PWA, the Android APK and the Node tests.
export async function loadEngine(createPscEngine, options = {}) {
  const t0 = (globalThis.performance || Date).now();
  const M = await createPscEngine(options);
  const w = (name, ret, args) => M.cwrap(name, ret, args);
  const evalStr = w("psc_eval_to_string", "string", ["string"]);
  const convStr = w("psc_convert_to_string", "string", ["string", "string", "string"]);
  const casStr = w("psc_cas", "string", ["string"]);
  const lastError = w("psc_last_error", "number", []);
  const lastPos = w("psc_last_error_pos", "number", []);
  const lastDetail = w("psc_last_error_detail", "string", []);
  const lastRe = w("psc_last_re", "number", []);
  const lastIm = w("psc_last_im", "number", []);
  const result = (text) => {
    const err = lastError();
    return { text, err, ok: err === 0, re: lastRe(), im: lastIm(), detail: err ? lastDetail() : "", pos: err ? lastPos() : 0 };
  };
  const api = {
    version: w("psc_version", "string", [])(),
    evaluate: (expr) => result(evalStr(expr)),
    cas: (cmd) => JSON.parse(casStr(String(cmd))), // v0.5 computer algebra (C/WASM)
    convert: (expr, from, to) => result(convStr(expr, from, to)),
    storeAns: w("psc_store_ans", null, []),
    setAngle: w("psc_set_angle_mode", null, ["number"]),
    getAngle: w("psc_get_angle_mode", "number", []),
    setDisplay: w("psc_set_display", null, ["number", "number"]),
    setComplex: w("psc_set_complex_mode", null, ["number"]),
    constants: () => JSON.parse(w("psc_constants_json", "string", [])()),
    units: () => JSON.parse(w("psc_units_json", "string", [])()),
    functions: () => JSON.parse(w("psc_functions_json", "string", [])()),
  };
  // ---- v0.3 graphing (compiled functions, sampling, analysis; all in C) ----
  const H = () => M.HEAPF64;
  const bufPtr = w("psc_buf_ptr", "number", [])() >> 3;
  const cCompile = w("psc_fx_compile", "number", ["number", "string"]);
  const cSyms = w("psc_fx_symbols", "string", ["number"]);
  const gErr = w("psc_graph_error", "number", []), gPos = w("psc_graph_error_pos", "number", []), gDetail = w("psc_graph_error_detail", "string", []);
  const cPlot = w("psc_plot", "number", Array(12).fill("number"));
  const cSample = w("psc_sample", "number", Array(7).fill("number"));
  const cAuto = w("psc_autoscale", "number", Array(6).fill("number"));
  const cAnalyze = w("psc_analyze", "number", Array(6).fill("number"));
  api.graph = {
    compile(slot, expr) {
      const e = cCompile(slot, expr);
      return e ? { ok: false, err: gErr(), pos: gPos(), detail: gDetail() } : { ok: true, symbols: JSON.parse(cSyms(slot)) };
    },
    sym: w("psc_sym_index", "number", ["string"]),
    set: w("psc_sym_set", null, ["number", "number"]),
    get: w("psc_sym_get", "number", ["number"]),
    eval: w("psc_fx_eval", "number", ["number", "number", "number"]),
    fullTurn: w("psc_full_turn", "number", []),
    plot(kind, a, b, sym, t0, t1, x0, x1, y0, y1, wpx, hpx) { const n = cPlot(kind, a, b, sym, t0, t1, x0, x1, y0, y1, wpx, hpx); return H().subarray(bufPtr, bufPtr + 2 * n); },
    sample(kind, a, b, sym, t0, t1, n) { const m = cSample(kind, a, b, sym, t0, t1, n); return H().slice(bufPtr, bufPtr + 3 * m); },
    autoscale(kind, a, b, sym, t0, t1) { return cAuto(kind, a, b, sym, t0, t1) ? Array.from(H().subarray(bufPtr, bufPtr + 4)) : null; },
    analyze(a, b, sym, x0, x1, what) {
      const n = cAnalyze(a, b, sym, x0, x1, what), h = H(), out = [], T = [null, "root", "min", "max", "intersection"];
      for (let k = 0; k < n; k++) out.push({ type: T[h[bufPtr + 3 * k]], x: h[bufPtr + 3 * k + 1], y: h[bufPtr + 3 * k + 2] });
      return out;
    },
    ir: (expr, graph) => JSON.parse(w("psc_ir_json", "string", ["string", "number"])(expr, graph ? 1 : 0)),
    memoryBytes: () => M.HEAPF64.buffer.byteLength,
  };
  api.loadMs = (globalThis.performance || Date).now() - t0;
  return api;
}
