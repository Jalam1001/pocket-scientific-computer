"""Runs the full test-case suite inside a real browser page against a deployed
site (through window.psc, the same engine binding the UI uses) and writes a
dump for tests/compare_dumps.mjs.
usage: python3 tests/browser_cases.py <url> <dump.json>
"""
import json, subprocess, sys
from playwright.sync_api import sync_playwright
url, out = sys.argv[1], sys.argv[2]
cases = json.loads(subprocess.check_output(["node", "-e", "import('./tests/load_cases.mjs').then(m=>process.stdout.write(JSON.stringify(m.loadCases())))"]))
runner = open("tests/case_runner.js", encoding="utf8").read()
with sync_playwright() as p:
    b = p.chromium.launch()
    page = b.new_page()
    page.goto(url, wait_until="networkidle")
    page.wait_for_function("window.psc && window.psc.version", timeout=20000)
    ver = page.evaluate("window.psc.version")
    res = page.evaluate("(cases) => (" + runner + ")(window.psc, cases)", cases)
    b.close()
json.dump(res, open(out, "w"))
bad = [r for r in res if not r["ok"]]
for r in bad: print("FAIL", r["e"], r["text"], r["err"])
print("browser (%s) engine %s: %d cases, %d failed" % (url, ver, len(res), len(bad)))
sys.exit(1 if bad else 0)
