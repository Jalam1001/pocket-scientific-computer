// Runs the shared test cases against the compiled WebAssembly engine
// (the exact psc_engine.js + psc_engine.wasm that ship on the website,
// in the PWA and inside the APK).
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";

const here = dirname(fileURLToPath(import.meta.url));
const engineDir = resolve(here, process.argv[2] || "../web/engine");
const { default: createPscEngine } = await import(resolve(engineDir, "psc_engine.mjs"));
const M = await createPscEngine({ locateFile: (f) => resolve(engineDir, f) });
const evalToString = M.cwrap("psc_eval_to_string", "string", ["string"]);
const lastError = M.cwrap("psc_last_error", "number", []);
const version = M.cwrap("psc_version", "string", []);

const cases = JSON.parse(readFileSync(resolve(here, "cases.json"), "utf8"));
let failed = 0;
for (const c of cases) {
  const s = evalToString(c.expr);
  const e = lastError();
  const got = e ? "ERR:" + e : s;
  if (got !== c.expect) { failed++; console.log("FAIL", JSON.stringify(c.expr).slice(0, 50), "expected", c.expect, "got", got); }
}
console.log("wasm engine " + version() + ": " + cases.length + " cases, " + failed + " failed");
process.exit(failed ? 1 : 0);
