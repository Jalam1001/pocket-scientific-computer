// Cross-format equivalence: compares result dumps from different builds/hosts
// (native C, WASM in Node, live website in a browser, WASM extracted from the APK).
// Equivalent = same error code, and numeric results within rel. 1e-12 (abs 1e-15 near 0).
// usage: node tests/compare_dumps.mjs reference.(json|tsv) other.(json|tsv) [...]
import { readFileSync } from "node:fs";
const load = (f) => {
  const t = readFileSync(f, "utf8");
  if (f.endsWith(".tsv")) return t.trim().split("\n").map((l) => { const [i, text, err, re, im] = l.split("\t"); return { i: +i, text, err: +err, re: +re, im: +im }; });
  return JSON.parse(t);
};
const close = (a, b) => (a === b) || Math.abs(a - b) <= 1e-12 * Math.max(Math.abs(a), Math.abs(b)) || Math.abs(a - b) <= 1e-15;
const [ref, ...others] = process.argv.slice(2);
const A = load(ref); let bad = 0;
for (const f of others) {
  const B = load(f); let same = 0, eq = 0, diff = 0;
  for (let k = 0; k < A.length; k++) {
    const a = A[k], b = B[k];
    if (!b) { diff++; continue; }
    if (a.text === b.text && a.err === b.err && a.re === b.re && a.im === b.im) same++;
    else if (a.err === b.err && close(a.re, b.re) && close(a.im, b.im)) { eq++; console.log("  within tolerance:", k, a.text, "|", b.text); }
    else { diff++; console.log("  DIFFERENT:", k, JSON.stringify(a), JSON.stringify(b)); }
  }
  if (B.length !== A.length) diff++;
  console.log(ref + " vs " + f + ": " + A.length + " cases, " + same + " bit-identical, " + eq + " within tolerance, " + diff + " different");
  bad += diff;
}
process.exit(bad ? 1 : 0);
