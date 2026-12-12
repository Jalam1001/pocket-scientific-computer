"""v0.4 LaTeX mode browser tests + screenshots + responsiveness.
usage: python3 tests/latex_check.py <url> [shotdir] [--offline]
"""
import sys, os, json
from playwright.sync_api import sync_playwright
url = sys.argv[1]
shots = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith("--") else None
offline = "--offline" in sys.argv
if shots: os.makedirs(shots, exist_ok=True)
fails = []
def check(name, ok, detail=""):
    print(("PASS " if ok else "FAIL ") + name + (" - " + str(detail) if detail != "" else ""))
    if not ok: fails.append(name)
def shot(page, name):
    if shots: page.screenshot(path=os.path.join(shots, name + ".png"))
def load(page, i):
    page.evaluate("i => pscTex.load(i)", i); page.wait_for_timeout(120)
def typ(page, text):
    page.fill("#tIn", text); page.wait_for_timeout(250)
def mml(page, sel, tag):
    return page.evaluate("([s, t]) => document.querySelectorAll(s + ' .katex-mathml ' + t).length", [sel, tag])
def last(page):
    return page.evaluate("pscTex.state.last && pscTex.state.last.text")
with sync_playwright() as p:
    b = p.chromium.launch()
    ctx = b.new_context(viewport={"width": 412, "height": 915}, device_scale_factor=2, is_mobile=True, has_touch=True,
                        permissions=["clipboard-read", "clipboard-write"])
    page = ctx.new_page()
    # http on a LAN address is not a secure context: provide an in-memory clipboard when the real one is absent
    page.add_init_script("if (!navigator.clipboard) { let c = ''; Object.defineProperty(navigator, 'clipboard', {value: {readText: () => Promise.resolve(c), writeText: (t) => { c = String(t); return Promise.resolve(); }}, configurable: true}); }")
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(url, wait_until="load")
    page.wait_for_function("window.psc && window.psc.version && window.pscGraph && window.pscTex")
    check("calculator still works (2+3*4 = 14)", page.evaluate("window.psc.evaluate('2+3*4').text") == "14")
    check("KaTeX bundled locally", page.evaluate("typeof katex !== 'undefined' && [...document.querySelectorAll('script[src],link[rel=stylesheet]')].every(e => (e.src || e.href).startsWith(location.origin))"))
    page.click("#texToggle"); page.wait_for_timeout(300)
    check("LaTeX mode opens from topbar; toggle reads CALC", page.is_visible("#tIn") and not page.is_visible("#keys") and page.inner_text("#texToggle") == "CALC")
    # numeric examples from the spec
    for i, want, name in [(0, "1.5", "frac(3+sqrt81, 2^3)"), (1, "1", "sin^2+cos^2 (RAD)"), (2, "12", "ln(e^5)+sqrt49"), (3, "25", "(3+4i)(3-4i)"), (6, "0.555555555555555", "nested fraction"), (7, "6", "cbrt27 + log2 8")]:
        load(page, i); page.click("#tCalc"); page.wait_for_timeout(120)
        got = last(page)
        check("CALCULATE " + name + " = " + want, got == want and page.is_visible("#tRes"), got)
        if i == 0: shot(page, "01-latex-fraction-result")
        if i == 1: shot(page, "02-latex-trig-identity")
        if i == 3: shot(page, "03-latex-complex")
    # rendering accuracy (structure of KaTeX MathML)
    load(page, 0)
    check("render: \\frac{3+\\sqrt{81}}{2^3} -> mfrac, msqrt, msup", mml(page, "#tPrev", "mfrac") == 1 and mml(page, "#tPrev", "msqrt") == 1 and mml(page, "#tPrev", "msup") == 1)
    load(page, 6); check("render: nested fraction -> 3 mfrac", mml(page, "#tPrev", "mfrac") == 3)
    load(page, 7); check("render: nth root -> mroot", mml(page, "#tPrev", "mroot") == 1)
    load(page, 9); check("render: matrix -> mtable 2x2", mml(page, "#tPrev", "mtable") == 1 and mml(page, "#tPrev", "mtr") == 2)
    shot(page, "04-latex-matrix-render-only")
    load(page, 11); check("render: summation -> munderover with sum sign", mml(page, "#tPrev", "munderover") >= 1 and "\u2211" in page.inner_text("#tPrev .katex-mathml"))
    load(page, 10); check("render: derivative d/dx -> mfrac", mml(page, "#tPrev", "mfrac") >= 1)
    load(page, 12); check("render: cases system -> mtable", mml(page, "#tPrev", "mtable") >= 1)
    check("no KaTeX render errors", page.evaluate("document.querySelectorAll('.katex-error').length") == 0)
    # unsupported: integral renders, parses, is not computed
    load(page, 5)
    check("integral renders (\u222b present)", "\u222b" in page.inner_text("#tPrev .katex-mathml"))
    page.click("#tCalc"); page.wait_for_timeout(120)
    check("v0.5: integral computed exactly = pi^2-4", last(page) == "pi^2-4" and page.is_visible("#tRes"), last(page))
    shot(page, "05-latex-integral-exact")
    for i, name in [(9, "matrix"), (12, "system")]:
        load(page, i); page.click("#tCalc"); page.wait_for_timeout(80)
        check(name + ": unsupported notice, no value", "future capability" in page.inner_text("#tNote") and last(page) is None)
    # malformed input
    for bad in ["\\frac{1}{", "\\sqrt{", "2^", "\\foo{x}", "(1+2"]:
        typ(page, bad); page.click("#tCalc"); page.wait_for_timeout(80)
        n = page.inner_text("#tNote")
        check("malformed rejected with position: " + bad, "position" in n and last(page) is None, n.split("\n")[0])
    shot(page, "06-latex-error")
    # spacing commands and live preview
    typ(page, "2\\,\\cdot\\;3\\quad+\\!1")
    page.click("#tCalc"); page.wait_for_timeout(80)
    check("spacing commands ignored (2\\,\\cdot\\;3\\quad+\\!1 = 7)", last(page) == "7")
    page.fill("#tIn", ""); page.type("#tIn", "\\sqrt{2}", delay=10); page.wait_for_timeout(300)
    check("live preview while typing", mml(page, "#tPrev", "msqrt") == 1)
    # copy
    load(page, 0); page.click("#tCopyTex"); page.wait_for_timeout(100)
    check("COPY LaTeX", page.evaluate("navigator.clipboard.readText()") == "\\frac{3 + \\sqrt{81}}{2^{3}}")
    page.click("#tCopyExpr"); page.wait_for_timeout(100)
    check("COPY EXPR", page.evaluate("navigator.clipboard.readText()") == "(3+sqrt(81))/2^3")
    page.click("#tCalc"); page.click("#tResCopyTxt"); page.wait_for_timeout(100)
    check("copy result as text", page.evaluate("navigator.clipboard.readText()") == "1.5")
    page.click("#tResCopyTex"); page.wait_for_timeout(100)
    check("copy result as LaTeX", page.evaluate("navigator.clipboard.readText()") == "1.5")
    # paste
    page.evaluate("navigator.clipboard.writeText('\\\\frac{\\\\pi}{2}')"); page.fill("#tIn", ""); page.click("#tPaste"); page.wait_for_timeout(300)
    check("PASTE from clipboard", page.input_value("#tIn") == "\\frac{\\pi}{2}" and mml(page, "#tPrev", "mfrac") == 1)
    page.evaluate("Object.defineProperty(navigator, 'clipboard', {value: {readText: () => Promise.reject(new Error('denied')), writeText: () => Promise.resolve()}, configurable: true})")
    page.fill("#tIn", ""); page.click("#tPaste"); page.wait_for_timeout(300)
    vis = page.evaluate("[...document.querySelectorAll('.sheet')].some(s => !s.hidden)")
    check("PASTE falls back to the paste dialog when clipboard is denied", vis)
    if vis:
        page.keyboard.press("Escape"); page.wait_for_timeout(200)
        page.evaluate("[...document.querySelectorAll('.sheet')].forEach(s => s.hidden = true)")
    # v0.5 computer algebra acceptance tests in the UI, LaTeX and standard (EXPR) input
    ACC = [(16, "diff(x^3+2x^2+5x, x)", "3*x^2+4*x+5", "20-cas-derivative"), (17, "integrate(x^2, x, 0, 2)", "8/3", "21-cas-definite"),
           (18, "integrate(x^2/(x^2+4)^3, x, 0, inf)", "pi/128", "22-cas-improper-pi-128"), (19, "integrate(x^2*e^(-2x)*cos(3x), x, 0, inf)", "-92/2197", "23-cas-laplace"),
           (20, "solve(x^3-6x^2+11x-6=0, x)", "1, 2, 3", "24-cas-solve"), (21, "limit(sin(x)/x, x, 0)", "1", "25-cas-limit"),
           (22, "taylor(e^x, x, 0, 5)", "1+x+x^2/2+x^3/6+x^4/24+x^5/120", "26-cas-maclaurin")]
    for i, std, want, sh in ACC:
        load(page, i); page.click("#tCalc"); page.wait_for_timeout(150)
        check("UI LaTeX acceptance " + std + " = " + want, last(page) == want and page.is_visible("#tRes") and mml(page, "#tResMath", "math") >= 1, last(page))
        shot(page, sh)
        page.click("#tModeExpr"); typ(page, std); page.click("#tCalc"); page.wait_for_timeout(150)
        check("UI standard acceptance " + std + " = " + want, last(page) == want, last(page))
        page.click("#tModeTex"); page.wait_for_timeout(100)
    shot_after = None
    page.click("#tModeExpr"); typ(page, "diff(x^3+2x^2+5x, x)"); page.click("#tCalc"); page.wait_for_timeout(150); shot(page, "27-cas-standard-input"); page.click("#tModeTex")
    load(page, 23); page.click("#tCalc"); page.wait_for_timeout(120)
    check("UI partial derivative", last(page) == "x^2+x*cos(x*y)", last(page))
    load(page, 24); page.click("#tCalc"); page.wait_for_timeout(120)
    check("UI indefinite integral", last(page) == "e^x*(x-1)+C", last(page))
    load(page, 25); page.click("#tCalc"); page.wait_for_timeout(150)
    check("UI numerical integral shows error estimate", (last(page) or "").startswith("0.7468241328") and "error estimate" in page.inner_text("#tNote"), page.inner_text("#tNote"))
    shot(page, "28-cas-numeric-error-estimate"); page.click("#tModeTex")
    load(page, 26); page.click("#tCalc"); page.wait_for_timeout(150)
    check("UI divergent integral flagged, no value", "Divergent" in page.inner_text("#tNote") and last(page) is None and not page.is_visible("#tRes"), page.inner_text("#tNote"))
    shot(page, "29-cas-divergent")
    load(page, 27); page.click("#tCalc"); page.wait_for_timeout(150)
    check("UI unsupported case flagged, no value", "future capability" in page.inner_text("#tNote") and last(page) is None, page.inner_text("#tNote"))
    shot(page, "30-cas-unsupported")
    # v0.6 advanced examples (indices 28+)
    V6 = [(28, "e^(3*x)*(x^2/3-2*x/9+2/27)+C", "40-v06-integral-x2e3x"), (29, "e^(-2*x)*(-119*sin(3*x)+120*cos(3*x))", "41-v06-4th-derivative"),
          (30, "pi^4/15", "42-v06-bose-integral"), (31, "1+x-x^3/3-x^4/6-x^5/30+x^7/630+x^8/2520", "43-v06-taylor"), (32, "[2*x*y, z^3+x^2, 3*y*z^2]", "44-v06-gradient"),
          (33, "[[2*x*y, x^2], [5, cos(y)]]", "45-v06-jacobian"), (34, "[[6*x, 2*y], [2*y, 12*y^2+2*x]]", "46-v06-hessian"), (35, "sqrt(pi)", "47-v06-gamma-half"),
          (36, "1/8", "48-v06-double-integral"), (37, "1/6", "49-v06-triple-integral"), (38, "(x-3)*(x-2)*(x-1)", "50-v06-factor"), (39, "-1/(x+1)+4/(x-1)", "51-v06-apart"),
          (40, "x = 2, y = 1", "52-v06-system"), (41, "-1/5+2*i/5", "53-v06-complex"), (42, "besselj(0,5/2)", "54-v06-bessel"), (43, "71*839*1471*6857", "55-v06-factorint"),
          (44, "00->1; 01->1; 10->0; 11->1", "56-v06-truthtable"), (45, "pi^2/6", "57-v06-basel"), (46, "inf", "58-v06-one-sided-limit"), (47, "5*x^3/2-3*x/2", "59-v06-legendre")]
    for i, want, sh in V6:
        load(page, i); page.click("#tCalc"); page.wait_for_timeout(200)
        got = last(page)
        check("UI v0.6 example %d = %s" % (i, want), (got == want if want else (got or "").startswith("-0.0483837764")) and page.is_visible("#tRes"), got)
        shot(page, sh)
    page.click("#tModeTex"); page.wait_for_timeout(100)
    # expression mode
    page.click("#tModeExpr"); typ(page, "math.sqrt(16)+2**3"); page.click("#tCalc"); page.wait_for_timeout(80)
    check("EXPR mode, Python-style input = 12", last(page) == "12")
    page.click("#tModeTex"); page.wait_for_timeout(200)
    check("switching to LaTeX converts the input", page.input_value("#tIn") == "\\sqrt{16} + 2^{3}", page.input_value("#tIn"))
    # numerical equivalence LaTeX vs conventional
    eq = page.evaluate("""() => { const pairs = [['\\\\frac{3+\\\\sqrt{81}}{2^3}','(3+sqrt(81))/2^3'],['\\\\ln(e^5)+\\\\sqrt{49}','ln(e^5)+sqrt(49)'],['(3+4i)(3-4i)','(3+4i)(3-4i)'],['\\\\sqrt[3]{27}','cbrt(27)'],['|{-3}|^2','abs(-3)^2']];
      return pairs.every(([a, c]) => { pscTex.setMode('latex', false); document.getElementById('tIn').value = a; pscTex.calculate(); const x = pscTex.state.last && pscTex.state.last.text; return x === psc.evaluate(c).text; }); }""")
    check("LaTeX and conventional input give identical engine results", eq)
    # plot from LaTeX
    page.evaluate("pscGraph.state.funcs.length = 0")
    load(page, 4); page.click("#tPlot"); page.wait_for_timeout(800)
    fx = page.evaluate("pscGraph.state.funcs.map(f => f.expr)")
    check("PLOT y=2e^{-0.15x}cos(3x) opens graph with the right function", page.is_visible("#gCanvas") and "2*e^(-0.15*x)*cos(3*x)" in fx, fx)
    v = page.evaluate("(() => { const a = psc.getAngle ? 0 : 0; return [psc.evaluate('2*e^(-0.15*2)*cos(3*2)').text]; })()")
    shot(page, "07-graph-from-latex-damped")
    page.click("#gSum"); page.wait_for_timeout(200)
    check("analysis panel collapses", page.evaluate("!document.getElementById('gDet').open") and "(" in page.inner_text("#gSum"))
    shot(page, "08-graph-panel-collapsed")
    page.click("#gSum"); page.wait_for_timeout(100)
    check("analysis panel expands again", page.evaluate("document.getElementById('gDet').open"))
    page.click("#texToggle"); page.wait_for_timeout(200)
    load(page, 13); page.click("#tPlot"); page.wait_for_timeout(500)
    check("PLOT polar r=4cos(3theta)", any(f["kind"] == "polar" for f in page.evaluate("pscGraph.state.funcs.map(f => ({kind: f.kind}))")))
    page.click("#graphToggle"); page.wait_for_timeout(200)
    check("back to calculator from graph", page.is_visible("#keys"))
    # responsiveness
    page.click("#texToggle"); page.wait_for_timeout(200)
    long = "+".join("\\frac{%d}{\\sqrt{%d}}" % (k, k + 1) for k in range(1, 61))
    typ(page, long); page.wait_for_timeout(200)
    ms = page.evaluate("(() => { const t = performance.now(); for (let k = 0; k < 10; k++) pscTex.update(); return (performance.now() - t) / 10; })()")
    check("preview update for 60 nested terms < 50 ms", ms < 50, "%.1f ms" % ms)
    for (w, h, name) in [(915, 412, "09-latex-phone-landscape"), (800, 1280, "10-latex-tablet-portrait"), (1280, 800, "11-latex-tablet-landscape"), (360, 740, "12-latex-small-phone")]:
        page.set_viewport_size({"width": w, "height": h}); load(page, 1); page.click("#tCalc"); page.wait_for_timeout(250)
        ov = page.evaluate("document.documentElement.scrollWidth <= innerWidth + 1")
        check("layout %dx%d: no horizontal overflow, buttons visible" % (w, h), ov and page.is_visible("#tCalc") and page.is_visible("#tPlot"))
        shot(page, name)
    page.set_viewport_size({"width": 412, "height": 915})
    if offline:
        page.wait_for_function("navigator.serviceWorker && navigator.serviceWorker.controller", timeout=20000)
        page.wait_for_timeout(1500)
        ctx.set_offline(True)
        page.reload(wait_until="load"); page.wait_for_function("window.pscTex", timeout=20000)
        page.click("#texToggle"); load(page, 0); page.click("#tCalc"); page.wait_for_timeout(300)
        fonts = page.evaluate("document.fonts.check('16px KaTeX_Main')")
        check("offline: LaTeX render + compute with network off", last(page) == "1.5" and mml(page, "#tPrev", "mfrac") == 1 and fonts)
        shot(page, "13-offline-latex")
    check("no page errors", not errors, errors[:3])
    b.close()
print("latex_check: %d failed" % len(fails))
sys.exit(1 if fails else 0)
