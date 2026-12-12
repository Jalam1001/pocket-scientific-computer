"""v0.2.2 paste tests (headless Chromium).
usage: python3 tests/paste_check.py <url> [shot.png]
Covers the PASTE key (navigator.clipboard.readText), a paste event into the
expression field (long-press / Ctrl+V path), insertion at the caret, the
status hint, error position message, and a simulated native Capacitor
clipboard (window.Capacitor.Plugins.Clipboard)."""
import sys
from playwright.sync_api import sync_playwright
url = sys.argv[1]
shot = sys.argv[2] if len(sys.argv) > 2 else None
fails = []
def check(name, ok, detail=""):
    print(("PASS " if ok else "FAIL ") + name + (" - " + str(detail) if detail else ""))
    if not ok: fails.append(name)
def dispatch_paste(page, text):
    page.evaluate("""(t) => { const dt = new DataTransfer(); dt.setData('text/plain', t);
      document.getElementById('expr').dispatchEvent(new ClipboardEvent('paste', { clipboardData: dt, bubbles: true, cancelable: true })); }""", text)
with sync_playwright() as p:
    b = p.chromium.launch()
    ctx = b.new_context(viewport={"width": 412, "height": 915}, device_scale_factor=2, is_mobile=True, has_touch=True,
                        permissions=["clipboard-read", "clipboard-write"])
    page = ctx.new_page()
    page.goto(url, wait_until="load")
    page.wait_for_function("window.psc && window.psc.version")
    check("PASTE key is visible", page.is_visible("#pasteBtn"))
    # PASTE key reads the clipboard
    page.evaluate("() => { const cb = { text: '2π + sqrt(16) =' }; window.__cb = cb; Object.defineProperty(navigator, 'clipboard', { configurable: true, value: { readText: async () => cb.text, writeText: async (t) => { cb.text = t; } } }); }")
    page.click("#pasteBtn"); page.wait_for_timeout(200)
    check("PASTE key puts clipboard text in the expression", page.input_value("#expr") == "2π + sqrt(16) =", page.input_value("#expr"))
    check("not evaluated before =", not page.evaluate("document.getElementById('result').classList.contains('final')"))
    check("status hints to press =", "press =" in page.inner_text("#status"), page.inner_text("#status"))
    page.click('[data-key="="]')
    check("= evaluates pasted '2π + sqrt(16) =' -> 10.2831853071796", page.inner_text("#result") == "10.2831853071796", page.inner_text("#result"))
    if shot: page.screenshot(path=shot)
    # paste event (long-press paste / Ctrl+V)
    page.click('[data-key="clear"]')
    dispatch_paste(page, "math.sin(30) + 3(4+1)\n")
    check("paste event inserts text", page.input_value("#expr") == "math.sin(30) + 3(4+1)", page.input_value("#expr"))
    page.keyboard.press("Enter")
    check("Enter evaluates pasted expression -> 15.5", page.inner_text("#result") == "15.5", page.inner_text("#result"))
    # paste after "=" replaces the previous expression
    dispatch_paste(page, "1,234.5*2")
    check("paste after = replaces previous expression", page.input_value("#expr") == "1,234.5*2", page.input_value("#expr"))
    page.click('[data-key="="]')
    check("thousands separator 1,234.5*2 -> 2469", page.inner_text("#result") == "2469", page.inner_text("#result"))
    # insertion at the caret
    page.click('[data-key="clear"]')
    page.evaluate("() => { const x = document.getElementById('expr'); x.value = '1+'; x.dispatchEvent(new Event('input')); x.setSelectionRange(2, 2); }")
    dispatch_paste(page, "(2+3)(4)")
    check("paste inserts at the caret", page.input_value("#expr") == "1+(2+3)(4)", page.input_value("#expr"))
    page.click('[data-key="="]')
    check("1+(2+3)(4) -> 21", page.inner_text("#result") == "21", page.inner_text("#result"))
    # error message with position
    page.click('[data-key="clear"]')
    dispatch_paste(page, "2 + $x")
    page.click('[data-key="="]')
    check("unparsable paste shows error", "Unexpected character '$'" in page.inner_text("#result"), page.inner_text("#result"))
    check("status points at the position", "position 5" in page.inner_text("#status"), page.inner_text("#status"))
    # simulated native Capacitor clipboard (APK path)
    page.click('[data-key="clear"]')
    page.evaluate("""() => { window.Capacitor = { isNativePlatform: () => true, Plugins: { Clipboard: { read: async () => ({ value: '(1+2)(3+4)', type: 'text/plain' }) } } }; }""")
    page.click("#pasteBtn"); page.wait_for_timeout(200)
    check("PASTE key uses the native Capacitor clipboard when present", page.input_value("#expr") == "(1+2)(3+4)", page.input_value("#expr"))
    # v0.2.3: blocked clipboard -> paste dialog
    page.click('[data-key="clear"]')
    page.evaluate("""() => { window.Capacitor = undefined; window.__reads = 0; navigator.clipboard.readText = async () => { window.__reads++; throw new Error('denied'); }; }""")
    page.click("#pasteBtn"); page.wait_for_timeout(200)
    check("denied clipboard opens the paste dialog", page.is_visible("#pasteDialog"))
    check("dialog textarea is focused", page.evaluate("document.activeElement && document.activeElement.id") == "pasteArea")
    check("dialog textarea has no inputmode=none (normal keyboard)", page.get_attribute("#pasteArea", "inputmode") is None)
    if shot:
        import os
        page.screenshot(path=os.path.join(os.path.dirname(shot), "phone-412x915-paste-dialog.png"))
    page.fill("#pasteArea", "3(4+1) + 2pi")
    page.click("#pasteOk"); page.wait_for_timeout(100)
    check("OK closes the dialog", not page.is_visible("#pasteDialog"))
    check("dialog text is inserted into the expression", page.input_value("#expr") == "3(4+1) + 2pi", page.input_value("#expr"))
    page.click('[data-key="="]')
    check("dialog text evaluates 3(4+1) + 2pi -> 21.2831853071796", page.inner_text("#result") == "21.2831853071796", page.inner_text("#result"))
    page.click("#pasteBtn"); page.wait_for_timeout(200)
    check("after a denial PASTE opens the dialog again", page.is_visible("#pasteDialog"))
    check("readText is not called again after a denial", page.evaluate("window.__reads") == 1, page.evaluate("window.__reads"))
    page.click("#pasteCancel")
    check("Cancel closes the dialog", not page.is_visible("#pasteDialog"))
    # long-press / right-click on the result area opens the dialog
    page.click('[data-key="clear"]')
    page.dispatch_event("#result", "contextmenu")
    page.wait_for_timeout(100)
    check("long-press on the result area opens the paste dialog", page.is_visible("#pasteDialog"))
    page.fill("#pasteArea", "\u221a16 \u00d7 1,000")
    page.click("#pasteOk")
    page.click('[data-key="="]')
    check("pasted via long-press dialog -> 4000", page.inner_text("#result") == "4000", page.inner_text("#result"))
    # touch long-press on the LCD status/indicator row
    page.dispatch_event(".lcd-ind", "pointerdown", {"pointerType": "touch", "clientX": 50, "clientY": 50})
    page.wait_for_timeout(800)
    page.dispatch_event(".lcd-ind", "pointerup", {"pointerType": "touch", "clientX": 50, "clientY": 50})
    check("touch long-press on the LCD opens the paste dialog", page.is_visible("#pasteDialog"))
    page.click("#pasteCancel")
    # result area not selectable, copying still via the copy button
    sel = page.evaluate("""() => { const g = (s) => { const c = getComputedStyle(document.querySelector(s)); return c.userSelect || c.webkitUserSelect; }; return [g('#result'), g('.result-row'), g('.lcd-ind')]; }""")
    check("result area is not selectable", all(v == "none" for v in sel), sel)
    check("copy result button still present", page.is_visible("#copyResult"))
    # empty expression line: tall enough and shows the placeholder
    page.click('[data-key="clear"]')
    h = page.evaluate("document.getElementById('expr').getBoundingClientRect().height")
    check("empty expression line is at least 44 px tall", h >= 44, h)
    check("placeholder shown when empty", page.get_attribute("#expr", "placeholder") == "Type or long-press to paste", page.get_attribute("#expr", "placeholder"))
    if shot:
        import os
        page.screenshot(path=os.path.join(os.path.dirname(shot), "phone-412x915-empty-lcd.png"))
    b.close()
print("%d failure(s)" % len(fails))
sys.exit(1 if fails else 0)
