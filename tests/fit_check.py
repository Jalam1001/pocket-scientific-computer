"""v0.2.1 display-fit check + screenshots.
usage: python3 tests/fit_check.py <url|dir:DIST> <shotdir>
Checks that the result text fits inside the LCD result box (no clipping) for
long results at phone and tablet sizes, and that copy keeps full precision."""
import sys, os, mimetypes
from playwright.sync_api import sync_playwright
url, shots = sys.argv[1], sys.argv[2]
os.makedirs(shots, exist_ok=True)
SIZES = [(360, 800, "phone-360x800"), (412, 915, "phone-412x915"), (800, 1280, "tablet-portrait-800x1280"),
         (1280, 800, "tablet-landscape-1280x800"), (915, 412, "phone-landscape-915x412")]
CASES = [("1div7", "1÷7"), ("2^100", "2^100"), ("sin30-sqrt2-pi", "sin(30)+√(2)×π"),
         ("complex", "(1+√(2))×(3−√(5)×i)"), ("polar", "3+4i"),
         ("long-expr", "sin(30)+cos(45)+tan(60)+√(123456789)+ln(987654321)−log(1234567890)×e^2")]
fails = []
def check(name, ok, detail=""):
    print(("PASS " if ok else "FAIL ") + name + (" - " + detail if detail else ""))
    if not ok: fails.append(name)
MEASURE = """() => { const r = document.getElementById('result'); const lcd = document.querySelector('.display');
  const rr = r.getBoundingClientRect(), lr = lcd.getBoundingClientRect(); const x = document.getElementById('expr');
  return { text: r.textContent, sw: r.scrollWidth, cw: r.clientWidth, right: rr.right, lcdRight: lr.right, fs: getComputedStyle(r).fontSize,
           exLeft: x.scrollLeft, exMax: x.scrollWidth - x.clientWidth }; }"""
with sync_playwright() as p:
    b = p.chromium.launch()
    for w, h, label in SIZES:
        ctx = b.new_context(viewport={"width": w, "height": h}, device_scale_factor=2, is_mobile=True, has_touch=True, service_workers="block",
                            permissions=["clipboard-read", "clipboard-write"])
        page = ctx.new_page()
        u = url
        if url.startswith("dir:"):
            root = url[4:]
            types = {"mjs": "text/javascript", "js": "text/javascript", "js": "text/javascript", "wasm": "application/wasm", "woff2": "font/woff2", "webmanifest": "application/manifest+json"}
            def serve(route):
                path = route.request.url.split("psc.local/", 1)[1].split("?")[0] or "index.html"
                f = os.path.join(root, path)
                if not os.path.isfile(f): return route.fulfill(status=404, body="nf")
                route.fulfill(status=200, body=open(f, "rb").read(), headers={"content-type": types.get(f.rsplit(".", 1)[-1]) or mimetypes.guess_type(f)[0] or "application/octet-stream"})
            ctx.route("https://psc.local/**", serve); u = "https://psc.local/"
        page.goto(u, wait_until="load")
        page.wait_for_function("window.psc && window.psc.version")
        page.evaluate("document.fonts.ready")
        for name, e in CASES:
            if name == "polar":
                page.evaluate("window.psc.setComplex(1)")
            page.evaluate("(e) => { const x = document.getElementById('expr'); x.value = e; x.dispatchEvent(new Event('input')); }", e)
            page.keyboard.press("Enter")
            page.wait_for_timeout(150)
            m = page.evaluate(MEASURE)
            check(f"{label} {name}: result '{m['text']}' fits", m["sw"] <= m["cw"] + 1 and m["right"] <= m["lcdRight"], "scroll %s/%s font %s" % (m["sw"], m["cw"], m["fs"]))
            if name == "long-expr" and m["exMax"] > 0:
                check(f"{label} long expression shows its tail", abs(m["exLeft"] - m["exMax"]) <= 2, "%s/%s" % (m["exLeft"], m["exMax"]))
            page.screenshot(path=shots + "/" + label + "-" + name.replace("/", "div") + ".png")
            if name == "polar":
                page.evaluate("window.psc.setComplex(0)")
        page.evaluate("() => { const x = document.getElementById('expr'); x.value = '1÷7'; x.dispatchEvent(new Event('input')); }")
        page.keyboard.press("Enter"); page.wait_for_timeout(100)
        page.click("#copyResult"); page.wait_for_timeout(100)
        clip = page.inner_text("#toast").replace("Copied: ", "")
        hist = page.evaluate("JSON.parse(localStorage.getItem('psc.history.v1'))[0].result")
        check(f"{label} copy and history keep full precision of 1/7", clip == "0.142857142857143" and hist == "0.142857142857143", f"copy={clip} history={hist}")
        ctx.close()
    b.close()
print(f"{len(fails)} failure(s)")
sys.exit(1 if fails else 0)
