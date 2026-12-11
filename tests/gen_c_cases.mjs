// Converts tests/cases.json into a C header for the native test runner.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname } from "node:path";
const out = process.argv[2] || "build/test_cases.h";
const cases = JSON.parse(readFileSync(new URL("./cases.json", import.meta.url), "utf8"));
const esc = (s) => JSON.stringify(s); // JSON string escaping is valid C for our ASCII/UTF-8 data
let h = "/* generated from tests/cases.json - do not edit */\n";
h += "typedef struct { const char *expr; const char *expect; } psc_case;\n";
h += "static const psc_case PSC_CASES[] = {\n";
for (const c of cases) h += "  {" + esc(c.expr) + ", " + esc(c.expect) + "},\n";
h += "};\n#define PSC_NCASES (sizeof(PSC_CASES)/sizeof(PSC_CASES[0]))\n";
mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, h);
console.log("wrote " + cases.length + " cases to " + out);
