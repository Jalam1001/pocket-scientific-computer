"""v0.6.1 workspace browser tests + screenshots (Linear Algebra, Differential Equations, Transforms, Signals).
usage: python3 tests/work_check.py <url> [shotdir] [--offline]
"""
import sys, os
from playwright.sync_api import sync_playwright
url = sys.argv[1]
shots = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith("--") else None
offline = "--offline" in sys.argv
if shots: os.makedirs(shots, exist_ok=True)
fails = []
def check(name, ok, detail=""):
    print(("PASS " if ok else "FAIL ") + name + (" - " + str(detail)[:200] if detail != "" else ""))
    if not ok: fails.append(name)
def shot(page, name):
    if shots: page.screenshot(path=os.path.join(shots, name + ".png"))
def run_ex(page, i):
    page.evaluate("i => pscWork.load(i)", i); page.wait_for_timeout(80)
    page.click("#wRun"); page.wait_for_function("!pscWork.state.busy", timeout=30000); page.wait_for_timeout(250)
    return page.evaluate("pscWork.last")
MAND = {0: ("1-eig", lambda r: r["ok"] and "0.585786437627, 2, 3.41421356237" in r["exact"]),
        1: ("2-svd", lambda r: r["ok"] and r["errorEstimate"] < 1e-13),
        7: ("3-oscillator", lambda r: r["ok"] and r["errorEstimate"] < 1e-8),
        8: ("3b-dsolve", lambda r: r["ok"] and not r["numeric"]),
        9: ("4-lotka-volterra-phase", lambda r: r["ok"] and r["errorEstimate"] < 1e-8),
        11: ("5-heat", lambda r: r["ok"] and r["errorEstimate"] < 5e-4),
        14: ("10-bvp", lambda r: r["ok"] and r["errorEstimate"] < 3e-5),
        15: ("6-laplace", lambda r: r["ok"] and r["exact"] == "3/((s+2)^2+9)"),
        16: ("7-invlaplace", lambda r: r["ok"] and r["exact"] == "e^(-2*t)*sin(3*t)"),
        21: ("8-fft-spectrum", lambda r: r["ok"] and "50 Hz" in r["exact"] and "120 Hz" in r["exact"]),
        2: ("9a-inverse", lambda r: r["ok"] and r["errorEstimate"] < 1e-14),
        3: ("9b-linsolve", lambda r: r["ok"] and r["errorEstimate"] < 1e-14)}
with sync_playwright() as p:
    b = p.chromium.launch()
    ctx = b.new_context(viewport={"width": 412, "height": 915}, device_scale_factor=2, is_mobile=True, has_touch=True, permissions=["clipboard-read", "clipboard-write"])
    page = ctx.new_page()
    page.add_init_script("if (!navigator.clipboard) { let c = ''; Object.defineProperty(navigator, 'clipboard', {value: {readText: () => Promise.resolve(c), writeText: (t) => { c = String(t); return Promise.resolve(); }}}); }")
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(url, wait_until="load")
    page.wait_for_function("window.psc && window.psc.version && window.pscTex && window.pscWork", timeout=30000)
    check("calculator still works", page.evaluate("window.psc.evaluate('2+3*4').text") == "14")
    page.click("#workToggle"); page.wait_for_timeout(300)
    check("WORK opens from the top bar with 4 workspaces", page.is_visible("#wRun") and page.locator("[data-ws]").count() == 4 and page.inner_text("#workToggle") == "CALC")
    n = page.evaluate("pscWork.examples.length")
    for i in range(n):
        r = run_ex(page, i)
        name = page.evaluate("i => pscWork.examples[i].name", i)
        if i in MAND:
            tag, f = MAND[i]
            check("mandatory %s: %s" % (tag, name), bool(r) and f(r), r and (r.get("exact") or r.get("detail")))
            shot(page, "m" + tag)
        else:
            check("example: %s" % name, bool(r) and r["ok"], r and (r.get("exact") or r.get("detail")))
        if i == 9: check("phase-plane plot shown", page.is_visible("#wCanvas") and page.evaluate("pscWork.state.phase"))
    check("used the Web Worker", page.evaluate("!!pscWork.state.worker"))
    # CSV export and copy
    page.evaluate("pscWork.load(7)"); page.click("#wRun"); page.wait_for_function("!pscWork.state.busy"); csv = page.evaluate("pscWork.csv()")
    check("CSV export of time history", csv.startswith("t,x,xd,exact") and csv.count("\n") > 100, csv[:60])
    # cancellation of a long run
    page.evaluate("pscWork.state.tool"); page.evaluate("pscWork.load(7)")
    page.fill("[data-k=t1]", "2000000"); page.fill("[data-k=m]", "rk4") if False else None
    page.select_option("[data-k=m]", "rk4"); page.fill("[data-k=h]", "1"); page.fill("[data-k=ref]", "")
    page.fill("[data-k=t1]", "1999999"); page.fill("[data-k=h]", "1")
    page.evaluate("pscWork.load(10)"); page.fill("[data-k=t1]", "2000"); page.fill("[data-k=h]", "0.001"); page.select_option("[data-k=m]", "beuler")
    page.click("#wRun"); page.wait_for_timeout(300)
    busy = page.evaluate("pscWork.state.busy")
    page.click("#wCancel"); page.wait_for_timeout(200)
    check("long run can be cancelled (worker terminated)", busy and not page.evaluate("pscWork.state.busy") and "Cancelled" in page.inner_text("#wNote"))
    r = run_ex(page, 0); check("engine usable after cancel", r and r["ok"])
    # error reporting
    page.evaluate("pscWork.load(2)"); page.fill("[data-k=A]", "[[1,2],[2,4]]"); page.click("#wRun"); page.wait_for_function("!pscWork.state.busy"); page.wait_for_timeout(150)
    check("singular matrix reported explicitly", "singular" in page.inner_text("#wNote")); shot(page, "w-singular-error")
    for (w, h, name) in [(915, 412, "w-phone-landscape"), (800, 1280, "w-tablet-portrait"), (1280, 800, "w-tablet-landscape"), (360, 740, "w-small-phone")]:
        page.set_viewport_size({"width": w, "height": h}); run_ex(page, 9)
        check("layout %dx%d: no horizontal overflow" % (w, h), page.evaluate("document.documentElement.scrollWidth <= innerWidth + 1") and page.is_visible("#wRun"))
        shot(page, name)
    page.set_viewport_size({"width": 412, "height": 915})
    if offline:
        page.wait_for_function("navigator.serviceWorker && navigator.serviceWorker.controller", timeout=20000)
        page.wait_for_timeout(1500)
        ctx.set_offline(True)
        page.reload(wait_until="load"); page.wait_for_function("window.pscWork", timeout=20000)
        page.click("#workToggle"); r = run_ex(page, 21)
        check("offline: workspace compute (FFT spectrum) with network off", r and r["ok"] and "120 Hz" in r["exact"])
        shot(page, "w-offline")
    check("no page errors", not errors, errors[:3])
    b.close()
print("work_check: %d failed" % len(fails))
sys.exit(1 if fails else 0)
