// Engine load time and evaluation throughput (Node). usage: node tests/bench.mjs <engineDir> [label]
import { pathToFileURL } from "node:url";
import { resolve } from "node:path";
const dir = resolve(process.argv[2] || "web/engine"), label = process.argv[3] || dir;
const { default: create } = await import(pathToFileURL(resolve(dir, "psc_engine.mjs")).href);
const loads = [];
let M;
for (let k = 0; k < 20; k++) { const t = performance.now(); M = await create({ locateFile: (f) => resolve(dir, f) }); loads.push(performance.now() - t); }
loads.sort((a, b) => a - b);
const ev = M.cwrap("psc_eval_to_string", "string", ["string"]);
const run = (expr, n) => { for (let k = 0; k < 2000; k++) ev(expr); const t = performance.now(); for (let k = 0; k < n; k++) ev(expr); return ((performance.now() - t) / n) * 1000; };
const basic = run("(12.5+3)*4-7/2", 100000);
let sci = null;
if (ev("sin(30)") === "0.5") sci = run("sin(30)^2+sqrt(2)*ln(10)-nCr(10,3)", 100000);
console.log(label + ": load median " + loads[10].toFixed(2) + " ms; basic eval " + basic.toFixed(2) + " µs" + (sci ? "; scientific eval " + sci.toFixed(2) + " µs" : ""));
