// v0.6.1 compute worker: runs one engine command off the UI thread so long runs can be cancelled (terminate()).
import createPscEngine from "./engine/psc_engine.mjs";
let cas = null;
const ready = createPscEngine().then((M) => { cas = M.cwrap("psc_cas", "string", ["string"]); });
self.onmessage = async (e) => {
  await ready;
  const t0 = performance.now(); let r;
  try { r = JSON.parse(cas(String(e.data.cmd))); } catch (err) { r = { ok: false, status: "error", detail: String(err) }; }
  r.ms = performance.now() - t0;
  self.postMessage({ id: e.data.id, r });
};
