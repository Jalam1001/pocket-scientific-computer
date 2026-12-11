// Fills the service worker's precache list and a content-hash version.
import { readdirSync, readFileSync, writeFileSync, statSync } from "node:fs";
import { join, relative } from "node:path";
import { createHash } from "node:crypto";
const dir = process.argv[2] || "dist";
const files = [];
(function walk(d) {
  for (const f of readdirSync(d)) {
    const p = join(d, f);
    if (statSync(p).isDirectory()) walk(p); else files.push(relative(dir, p).split("\\").join("/"));
  }
})(dir);
const assets = files.filter((f) => f !== "sw.js").sort();
const hash = createHash("sha256");
for (const f of assets) hash.update(f).update(readFileSync(join(dir, f)));
const pkg = JSON.parse(readFileSync("package.json", "utf8"));
const version = pkg.version + "-" + hash.digest("hex").slice(0, 10);
const list = ["./", ...assets.map((f) => "./" + f)];
const swPath = join(dir, "sw.js");
const sw = readFileSync(swPath, "utf8").replace("__PSC_VERSION__", version).replace("__PSC_ASSETS__", JSON.stringify(list, null, 2));
if (sw.includes("__PSC_")) throw new Error("unreplaced placeholder in sw.js");
writeFileSync(swPath, sw);
console.log("service worker " + version + " precaches " + list.length + " URLs");
