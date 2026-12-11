"""Headless-browser check of the web app: clicks the keypad, verifies the
results come from the WebAssembly engine, checks history, errors, and
(for https URLs) that the PWA keeps working offline.

usage: python3 tests/e2e_browser.py <url> [--offline] [--shots DIR]
needs: pip install playwright && playwright install chromium
"""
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
    page.goto(url, wait_until="networkidle")
    try:
        page.wait_for_function("window.psc && window.psc.version", timeout=15000)
    except Exception:
        print("engine did not load; status line:", page.inner_text("#status"), "| page errors:", errors, "| wasm:", wasm_requests)
        raise
    check("engine loaded via WebAssembly", any(u.endswith("psc_engine.wasm") for u in wasm_requests), str(wasm_requests))
    check("engine version", page.evaluate("window.psc.version") == "0.1.0")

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
    if shots:
        os.makedirs(shots, exist_ok=True)
        tap(page, ["1", "2", "5", "÷", "(", "3", "−", "0", ".", "5", ")"])
        page.screenshot(path=shots + "/phone-portrait.png")
        page.click("#historyToggle"); page.wait_for_timeout(300)
        page.screenshot(path=shots + "/phone-history.png")
        page.set_viewport_size({"width": 1280, "height": 800}); page.wait_for_timeout(300)
        page.screenshot(path=shots + "/tablet-landscape.png")
        page.set_viewport_size({"width": 915, "height": 412}); page.wait_for_timeout(300)
        page.screenshot(path=shots + "/phone-landscape.png")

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
