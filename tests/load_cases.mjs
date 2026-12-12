// Loads v0.1 (tests/cases.json) and v0.2 (tests/cases_v02.json) cases in one normalised list.
import { readFileSync } from "node:fs";
export function loadCases() {
  const dir = new URL(".", import.meta.url);
  const v01 = JSON.parse(readFileSync(new URL("cases.json", dir), "utf8")).map((c) =>
    c.expect.startsWith("ERR:") ? { e: c.expr, err: +c.expect.slice(4), suite: "v0.1" } : { e: c.expr, x: c.expect, suite: "v0.1" });
  const v02 = JSON.parse(readFileSync(new URL("cases_v02.json", dir), "utf8")).map((c) => ({ ...c, suite: "v0.2" }));
  return [...v01, ...v02];
}
