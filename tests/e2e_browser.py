"""Headless-browser check of the web app: clicks the keypad, verifies the
results come from the WebAssembly engine, checks history, errors, and
(for https URLs) that the PWA keeps working offline.

usage: python3 tests/e2e_browser.py <url> [--offline] [--shots DIR]
needs: pip install playwright && playwright install chromium
"""
import json
import sys, os
from playwright.sync_api import sync_playwright

url = sys.argv[1]
offline = "--offline" in sys.argv
shots = sys.argv[sys.argv.index("--shots") + 1] if "--shots" in sys.argv else None
failures = []

def check(name, cond, detail=""):
    print(("PASS " if cond else "FAIL ") + name + (" - " + detail if detail else ""))
    if not cond: failures.append(name)

def tap(page, seq):
    for k in seq:
        page.click('[data-key="%s"]' % k)

with sync_playwright() as p:
    launch = {"headless": True}
    if os.environ.get("PSC_CHROME"):
        launch["executable_path"] = os.environ["PSC_CHROME"]
    browser = p.chromium.launch(**launch)
    ctx = browser.new_context(viewport={"width": 412, "height": 915}, device_scale_factor=2, is_mobile=True, has_touch=True)
    page = ctx.new_page()
    wasm_requests = []
    page.on("request", lambda r: wasm_requests.append(r.url) if r.url.endswith(".wasm") else None)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("console", lambda m: print("  [console.%s] %s" % (m.type, m.text)) if m.type in ("error", "warning") else None)
    page.on("requestfailed", lambda r: print("  [requestfailed] %s %s" % (r.url, r.failure)))
    if url.startswith("dir:"):
        # serve a local build directory through request interception (no local web server needed)
        import mimetypes
        root = url[4:]
        types = {"mjs": "text/javascript", "js": "text/javascript", "wasm": "application/wasm", "woff2": "font/woff2", "webmanifest": "application/manifest+json"}
        def serve(route):
            path = route.request.url.split("psc.local/", 1)[1].split("?")[0] or "index.html"
            f = os.path.join(root, path)
            if not os.path.isfile(f): return route.fulfill(status=404, body="not found")
            route.fulfill(status=200, body=open(f, "rb").read(), headers={"content-type": types.get(f.rsplit(".", 1)[-1]) or mimetypes.guess_type(f)[0] or "application/octet-stream"})
        ctx.route("https://psc.local/**", serve)
        url = "https://psc.local/"
    page.goto(url, wait_until="networkidle")
    try:
        page.wait_for_function("window.psc && window.psc.version", timeout=15000)
    except Exception:
        print("engine did not load; status line:", page.inner_text("#status"), "| page errors:", errors, "| wasm:", wasm_requests)
        raise
    check("engine loaded via WebAssembly", any(u.endswith("psc_engine.wasm") for u in wasm_requests), str(wasm_requests))
    check("engine version", page.evaluate("window.psc.version") == json.load(open("package.json"))["version"])

    tap(page, ["1", "2", "+", "3", "×", "4", "="])
    check("12+3×4 = 24", page.inner_text("#result") == "24", page.inner_text("#result"))
    tap(page, ["clear", "(", "−", "2", ".", "5", ")", "×", "(", "4", "+", "−", "1", ")", "="])
    check("(−2.5)×(4+−1) = -7.5", page.inner_text("#result") == "-7.5", page.inner_text("#result"))
    tap(page, ["clear", "7", "÷", "0", "="])
    check("7÷0 shows divide-by-zero error", "divide by zero" in page.inner_text("#result"), page.inner_text("#result"))
    tap(page, ["clear", "(", "1", "+", "2", "="])
    check("(1+2 shows parentheses error", "parentheses" in page.inner_text("#result").lower(), page.inner_text("#result"))
    tap(page, ["back", "back", "back", "back", "back", "8", "+", "1", "back", "2", "="])
    check("backspace then 8+2 = 10", page.inner_text("#result") == "10", page.inner_text("#result"))
    tap(page, ["+", "5", "="])
    check("continue from result 10+5 = 15", page.inner_text("#result") == "15", page.inner_text("#result"))
    tap(page, ["0", ".", "1", "+", "0", ".", "2", "="])
    check("0.1+0.2 = 0.3", page.inner_text("#result") == "0.3", page.inner_text("#result"))
    items = page.locator("#historyList li").count()
    check("history has 5 entries", items == 5, str(items))
    page.keyboard.type("6*7")
    page.keyboard.press("Enter")
    check("keyboard 6*7 = 42", page.inner_text("#result") == "42", page.inner_text("#result"))
    page.reload(wait_until="networkidle")
    page.wait_for_function("window.psc && window.psc.version")
    check("history persists after reload", page.locator("#historyList li").count() == 6)
    # --- v0.2 scientific features through the UI ---
    def res(): return page.inner_text("#result")
    tap(page, ["clear", "sin(", "3", "0", ")", "="])
    check("sin(30) in DEG = 0.5", res() == "0.5", res())
    page.click("#angleBtn")
    check("DRG toggles indicator to RAD", page.inner_text("#indAngle") == "RAD")
    tap(page, ["clear", "cos(", "π", ")", "="])
    check("cos(π) in RAD = -1", res() == "-1", res())
    page.click("#angleBtn")
    tap(page, ["clear"]); page.click("#shiftBtn"); tap(page, ["sin("])  # SHIFT+sin -> asin(
    tap(page, ["1", ")", "="])
    check("SHIFT sin -> asin(1) = 90", res() == "90" and "asin(1)" in page.input_value("#expr"), page.input_value("#expr") + " " + res())
    tap(page, ["clear", "2", "π", "="])
    check("auto × : 2π = 6.28318530717959", res() == "6.28318530717959", page.input_value("#expr") + " " + res())
    tap(page, ["clear", "5", "!", "÷", "nCr(", "5", ",", "2", ")", "="])
    check("5!÷nCr(5,2) = 12", res() == "12", res())
    tap(page, ["clear", "(", "1", "+", "i", ")", "×", "(", "1", "−", "i", ")", "="])
    check("(1+i)×(1−i) = 2", res() == "2", res())
    tap(page, ["clear", "√(", "−", "4", ")", "="])
    check("√(−4) = 2i", res() == "2i", res())
    tap(page, ["clear", "Ans", "×", "2", "="])
    check("Ans reuse: Ans×2 = 4i", res() == "4i", res())
    page.click('[data-panel="const"]'); page.click(".const-row >> text=Planck constant")
    tap(page, ["="])
    check("constants panel inserts h", res() == "6.62607015e-34", res())
    page.click('[data-panel="units"]')
    page.select_option("#unitCat", "temperature"); page.select_option("#unitFrom", "C"); page.select_option("#unitTo", "F")
    page.fill("#unitVal", "100")
    check("units panel 100 °C = 212 °F", page.inner_text("#unitOut") == "212", page.inner_text("#unitOut"))
    page.click("#sheetClose")
    tap(page, ["clear", "log(", "0", ")", "="])
    check("clear error message for log(0)", "zero" in res().lower(), res())
    tap(page, ["clear"]); page.click('[data-panel="func"]'); page.click(".fbtn >> text=mean"); page.keyboard.type("2,4,9)"); page.keyboard.press("Enter")
    check("FUNC panel mean(2,4,9) = 5", res() == "5", page.input_value("#expr") + " " + res())
    if shots:
        os.makedirs(shots, exist_ok=True)
        tap(page, ["clear", "sin(", "3", "0", ")", "+", "√(", "2", ")", "×", "π"])
        page.screenshot(path=shots + "/v02-phone-portrait-412x915.png")
        page.click('[data-panel="units"]'); page.wait_for_timeout(200)
        page.screenshot(path=shots + "/v02-phone-units-panel.png"); page.click("#sheetClose")
        page.click('[data-panel="const"]'); page.wait_for_timeout(200)
        page.screenshot(path=shots + "/v02-phone-constants-panel.png"); page.click("#sheetClose")
        page.click("#historyToggle"); page.wait_for_timeout(300)
        page.screenshot(path=shots + "/v02-phone-history.png"); page.click("#historyClose"); page.wait_for_timeout(250)
        page.set_viewport_size({"width": 800, "height": 1280}); page.wait_for_timeout(300)
        page.screenshot(path=shots + "/v02-tablet-portrait-800x1280.png")
        page.set_viewport_size({"width": 1280, "height": 800}); page.wait_for_timeout(300)
        page.screenshot(path=shots + "/v02-tablet-landscape-1280x800.png")
        page.set_viewport_size({"width": 915, "height": 412}); page.wait_for_timeout(300)
        page.screenshot(path=shots + "/v02-phone-landscape-915x412.png")
        page.set_viewport_size({"width": 412, "height": 915}); page.wait_for_timeout(200)
        page.click("#modeBtn"); page.wait_for_timeout(200)
        page.screenshot(path=shots + "/v02-phone-basic-mode.png"); page.click("#modeBtn")

    if offline:
        page.evaluate("navigator.serviceWorker.ready.then(() => true)")
        page.wait_for_timeout(1500)  # let the install step finish precaching
        page.reload(wait_until="networkidle")
        check("service worker controls the page", page.evaluate("!!navigator.serviceWorker.controller"))
        cached = page.evaluate("caches.keys().then(ks => Promise.all(ks.map(k => caches.open(k).then(c => c.keys())))).then(a => a.flat().map(r => r.url))")
        check("service worker cached the .wasm engine", any(u.endswith("psc_engine.wasm") for u in cached), "%d cached URLs" % len(cached))
        ctx.set_offline(True)
        page.reload(wait_until="load")
        page.wait_for_function("window.psc && window.psc.version", timeout=15000)
        page.click('[data-key="clear"]')
        tap(page, ["9", "×", "9", "="])
        check("works offline (service worker): 9×9 = 81", page.inner_text("#result") == "81", page.inner_text("#result"))
        man = page.evaluate("fetch('manifest.webmanifest').then(r=>r.json())")
        check("manifest readable offline", man.get("display") == "standalone")
    check("no page errors", not errors, "; ".join(errors))
    browser.close()

print("%d failure(s)" % len(failures))
sys.exit(1 if failures else 0)
