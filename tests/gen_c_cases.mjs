// Converts the JSON test cases into a C header for the native test runner.
import { writeFileSync, mkdirSync } from "node:fs";
import { dirname } from "node:path";
import { loadCases } from "./load_cases.mjs";
const out = process.argv[2] || "build/test_cases.h";
const cases = loadCases();
const s = (v) => (v === undefined ? "NULL" : JSON.stringify(String(v)));
const num = (v) => (Number.isFinite(v) ? v.toPrecision(17) : "0");
let h = "/* generated from tests/cases*.json - do not edit */\n";
h += "typedef struct { const char *expr; int kind; const char *str; double re, im, tol; int err, angle, fmt, digits, cplx; const char *from, *to; } psc_case;\n";
h += "static const psc_case PSC_CASES[] = {\n";
for (const c of cases) {
  const kind = c.err !== undefined ? 2 : c.x !== undefined ? 0 : 1;
  let fmt = 0, digits = 10, cm = 0;
  if (c.fmt === "polar") cm = 1; else if (c.fmt) { const [m, d] = c.fmt.split(":"); fmt = m === "sci" ? 1 : 2; digits = +d; }
  h += "  {" + [s(c.e), kind, s(c.x), num(c.v ? c.v[0] : 0), num(c.v ? c.v[1] : 0), num(c.tol || 1e-12), c.err || 0,
    c.angle === "rad" ? 1 : 0, fmt, digits, cm, s(c.conv && c.conv[0]), s(c.conv && c.conv[1])].join(", ") + "},\n";
}
h += "};\n#define PSC_NCASES (sizeof(PSC_CASES)/sizeof(PSC_CASES[0]))\n";
mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, h);
console.log("wrote " + cases.length + " cases to " + out);
