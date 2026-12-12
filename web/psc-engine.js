// Thin JavaScript binding to the WebAssembly engine. It only marshals strings and
// numbers; every calculation, conversion and number format happens in C/WASM.
// Used unchanged by the website, the PWA, the Android APK and the Node tests.
export async function loadEngine(createPscEngine, options = {}) {
  const t0 = (globalThis.performance || Date).now();
  const M = await createPscEngine(options);
  const w = (name, ret, args) => M.cwrap(name, ret, args);
  const evalStr = w("psc_eval_to_string", "string", ["string"]);
  const convStr = w("psc_convert_to_string", "string", ["string", "string", "string"]);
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
  api.loadMs = (globalThis.performance || Date).now() - t0;
  return api;
}
