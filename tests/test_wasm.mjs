// Runs every test case against the compiled WebAssembly engine (the exact
// psc_engine.mjs + psc_engine.wasm shipped on the website, in the PWA and in
// the APK) through the same JS binding the UI uses. Writes a result dump.
// usage: node tests/test_wasm.mjs [engineDir] [dumpFile]
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
import { dirname, resolve } from "node:path";
import { loadCases } from "./load_cases.mjs";

const here = dirname(fileURLToPath(import.meta.url));
const engineDir = resolve(process.cwd(), process.argv[2] || resolve(here, "../web/engine"));
const dumpFile = process.argv[3] || resolve(here, "../build/dump-wasm-node.json");
const { default: createPscEngine } = await import(pathToFileURL(resolve(engineDir, "psc_engine.mjs")).href);
const { loadEngine } = await import(pathToFileURL(resolve(here, "../web/psc-engine.js")).href);
const api = await loadEngine(createPscEngine, { locateFile: (f) => resolve(engineDir, f) });
const runCases = (0, eval)(readFileSync(resolve(here, "case_runner.js"), "utf8"));
const cases = loadCases();
const res = runCases(api, cases);
let failed = 0;
for (const r of res) if (!r.ok) { failed++; console.log("FAIL", JSON.stringify(r.e).slice(0, 40), "got", r.text, "err", r.err, "case", JSON.stringify(cases[r.i]).slice(0, 120)); }
// API checks
const checks = [];
api.evaluate("6*7"); api.storeAns(); checks.push(["Ans", api.evaluate("Ans/2").text === "21"]);
checks.push(["constants", api.constants().some((c) => c.symbol === "h" && c.unit === "J·s")]);
checks.push(["units", api.units().some((g) => g.category === "temperature")]);
checks.push(["functions", api.functions().some((f) => f.name === "nCr")]);
checks.push(["error detail", api.evaluate("foo(1)").detail === "Unknown name 'foo'"]);
for (const [n, ok] of checks) if (!ok) { failed++; console.log("FAIL api", n); }
mkdirSync(dirname(dumpFile), { recursive: true });
writeFileSync(dumpFile, JSON.stringify(res));
const v01 = res.filter((r) => r.suite === "v0.1"), v02 = res.filter((r) => r.suite === "v0.2");
console.log("wasm engine " + api.version + ": " + res.length + " cases (v0.1 regression " + v01.filter((r) => r.ok).length + "/" + v01.length +
  ", v0.2 " + v02.filter((r) => r.ok).length + "/" + v02.length + ") + " + checks.length + " API checks, " + failed + " failed");
process.exit(failed ? 1 : 0);
