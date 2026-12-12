"""v0.3 GRAPH mode browser tests + screenshots + performance.
usage: python3 tests/graph_check.py <url> [shotdir] [--offline]
"""
import sys, os, json, base64, struct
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
def ex(page, i):
    page.select_option("#gExamples", str(i)); page.wait_for_timeout(250)
def touch(page, kind, pid, x, y):
    page.dispatch_event("#gCanvas", kind, {"pointerId": pid, "pointerType": "touch", "clientX": x, "clientY": y, "isPrimary": pid == 1, "bubbles": True})
with sync_playwright() as p:
    b = p.chromium.launch()
    ctx = b.new_context(viewport={"width": 412, "height": 915}, device_scale_factor=2, is_mobile=True, has_touch=True, accept_downloads=True,
                        permissions=["clipboard-read", "clipboard-write"])
    page = ctx.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(url, wait_until="load")
    page.wait_for_function("window.psc && window.psc.version && window.pscGraph")
    check("calculator still works (2+3*4 = 14)", page.evaluate("window.psc.evaluate('2+3*4').text") == "14")
    page.click("#graphToggle"); page.wait_for_timeout(400)
    check("GRAPH mode visible", page.is_visible("#gCanvas") and not page.is_visible(".keys"))
    st = lambda: page.evaluate("JSON.parse(JSON.stringify({funcs: pscGraph.state.funcs.map(f=>({kind:f.kind,expr:f.expr,expr2:f.expr2,ok:f.ok,err:f.err})), params: pscGraph.state.paramOrder, view: pscGraph.state.view, marks: pscGraph.state.marks}))")
    # examples
    names = page.evaluate("pscGraph.EXAMPLES.map(e=>e.name)")
    check("8 built-in examples", len(names) == 8, len(names))
    ex(page, 2); s = st()
    check("sinusoid: sliders A, w, p detected", s["params"] == ["A", "w", "p"] and page.locator(".prow").count() == 3, s["params"])
    shot(page, "phone-portrait-sinusoid-sliders")
    # slider update correctness + latency
    page.evaluate("""() => { const s = document.querySelector('.prow input[type=range]'); s.value = '4'; s.dispatchEvent(new Event('input', {bubbles:true})); }""")
    page.wait_for_timeout(100)
    yv = page.evaluate("(() => { const G = psc.graph; const f = pscGraph.state.funcs[0]; psc.setAngle(1); const v = G.eval(f.a, G.sym('x'), Math.PI/2); psc.setAngle(0); return v; })()")
    check("slider A=4 updates the curve (y(pi/2)=4 sin(pi/2)=4)", abs(yv - 4) < 1e-12, yv)
    lat = page.evaluate("""async () => { const s = document.querySelectorAll('.prow input[type=range]')[1]; const out = [];
      for (let k = 0; k < 30; k++) { const t0 = performance.now(); s.value = String(0.5 + k * 0.1); s.dispatchEvent(new Event('input', {bubbles:true}));
        await new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r))); out.push(performance.now() - t0); }
      const m = pscGraph.metrics.slider.slice(-30); return { frame: out.reduce((a,b)=>a+b)/out.length, work: m.reduce((a,b)=>a+b,0)/m.length }; }""")
    check("slider update latency measured", lat["work"] < 50, "input->drawn %.2f ms (engine+draw), %.1f ms to next displayed frame" % (lat["work"], lat["frame"]))
    # quadratic: analysis points
    ex(page, 1); page.wait_for_timeout(150); s = st()
    pts = {(m["type"], round(m["x"], 6), round(m["y"], 9)) for m in s["marks"]}
    check("quadratic: roots 1, 3 and vertex (2,-1) marked", ("root", 1.0, 0.0) in pts and ("root", 3.0, 0.0) in pts and ("min", 2.0, -1.0) in pts, pts)
    ex(page, 7); page.wait_for_timeout(150); s = st()
    inter = sorted(round(m["x"], 9) for m in s["marks"] if m["type"] == "intersection")
    check("intersection example: x = -1 and 3", inter == [-1.0, 3.0], inter)
    shot(page, "phone-portrait-intersection")
    # trace
    ex(page, 1)
    page.click("#gTrace"); page.wait_for_timeout(100)
    box = page.locator("#gCanvas").bounding_box()
    touch(page, "pointerdown", 1, box["x"] + box["width"] * 0.5, box["y"] + 50)
    touch(page, "pointerup", 1, box["x"] + box["width"] * 0.5, box["y"] + 50)
    page.wait_for_timeout(150)
    rd = page.inner_text("#gRead")
    import re as _re
    nums = [float(v) for v in _re.findall(r"-?[0-9.]+(?:e-?[0-9]+)?", rd)]
    check("trace shows coordinates on the curve", len(nums) == 2 and abs(nums[1] - (nums[0] ** 2 - 4 * nums[0] + 3)) < 1e-5 and abs(nums[0] - 2) < 0.1, rd)
    shot(page, "phone-portrait-trace")
    page.click("#gTrace")
    # pan
    v0 = st()["view"]
    touch(page, "pointerdown", 1, box["x"] + 200, box["y"] + 200); touch(page, "pointermove", 1, box["x"] + 100, box["y"] + 200); touch(page, "pointerup", 1, box["x"] + 100, box["y"] + 200)
    page.wait_for_timeout(100); v1 = st()["view"]
    dx = (v1["x0"] - v0["x0"]); exp_dx = 100 * (v0["x1"] - v0["x0"]) / box["width"]
    check("one-finger pan moves the view", abs(dx - exp_dx) < 1e-9 * (1 + abs(exp_dx)) and abs(v1["y0"] - v0["y0"]) < 1e-9, "dx %.6f expected %.6f" % (dx, exp_dx))
    # pinch
    cx, cy = box["x"] + box["width"] / 2, box["y"] + box["height"] / 2
    touch(page, "pointerdown", 1, cx - 50, cy); touch(page, "pointerdown", 2, cx + 50, cy)
    touch(page, "pointermove", 2, cx + 150, cy); touch(page, "pointermove", 1, cx - 150, cy)
    touch(page, "pointerup", 1, cx - 150, cy); touch(page, "pointerup", 2, cx + 150, cy)
    page.wait_for_timeout(100); v2 = st()["view"]
    ratio = (v1["x1"] - v1["x0"]) / (v2["x1"] - v2["x0"])
    check("two-finger pinch zooms in 3x", abs(ratio - 3) < 1e-6, ratio)
    page.mouse.move(cx, cy); page.mouse.wheel(0, 300); page.wait_for_timeout(100); v3 = st()["view"]
    check("mouse wheel zooms out", (v3["x1"] - v3["x0"]) > (v2["x1"] - v2["x0"]))
    page.click("#gReset"); page.wait_for_timeout(100)
    # discontinuities drawn without connectors (engine output used by the renderer)
    nocross = page.evaluate("""() => { const G = psc.graph; G.compile(13, 'tan(x)'); const x = G.sym('x'); psc.setAngle(1); const d = G.plot(0, 13, -1, x, 0, 0, -5, 5, -10, 10, 400, 600); let bad = 0;
       for (let i = 2; i < d.length; i += 2) if (d[i] === d[i] && d[i-2] === d[i-2] && (d[i-2]-Math.PI/2)*(d[i]-Math.PI/2) < 0) bad++; psc.setAngle(0); return bad; }""")
    check("tan(x): no connector across the asymptote", nocross == 0, nocross)
    # paste: typed / pasted expression into a function
    page.click("#gAdd"); page.wait_for_timeout(100)
    page.evaluate("navigator.clipboard.writeText('Aexp(-bx)cos(wx)')") if False else None
    page.evaluate("""() => { const t = [...document.querySelectorAll('.fin')].pop(); t.focus(); const dt = new DataTransfer(); dt.setData('text/plain', '3sin(x)'); t.dispatchEvent(new ClipboardEvent('paste', {clipboardData: dt, bubbles: true, cancelable: true})); }""")
    page.keyboard.type("3sin(x)") if page.evaluate("[...document.querySelectorAll('.fin')].pop().value") == "" else None
    page.wait_for_timeout(400)
    s = st()
    check("expression pasted/typed into a new function compiles", s["funcs"][-1]["expr"] == "3sin(x)" and s["funcs"][-1]["ok"], s["funcs"][-1])
    page.evaluate("""() => { window.Capacitor = undefined; Object.defineProperty(navigator, 'clipboard', { configurable: true, value: { readText: async () => { throw new Error('denied'); }, writeText: async () => {} } }); }""")
    page.click("#gPaste"); page.wait_for_timeout(200)
    check("graph PASTE with blocked clipboard opens the paste dialog", page.is_visible("#pasteDialog"))
    page.fill("#pasteArea", "x^2 − 1"); page.click("#pasteOk"); page.wait_for_timeout(300)
    s = st()
    check("paste dialog text goes into the focused function", any(f["expr"].endswith("x^2 − 1") for f in s["funcs"]), [f["expr"] for f in s["funcs"]])
    # exports
    ex(page, 0)
    with page.expect_download() as dl: page.click("#gPng")
    pth = dl.value.path(); data = open(pth, "rb").read()
    w, h = struct.unpack(">II", data[16:24])
    cw = page.evaluate("document.getElementById('gCanvas').width")
    check("PNG export: valid PNG of the canvas size", data[:8] == b"\x89PNG\r\n\x1a\n" and w == cw, "%dx%d, %d bytes" % (w, h, len(data)))
    with page.expect_download() as dl: page.click("#gCsv")
    csv = open(dl.value.path(), encoding="utf8").read().strip().split("\n")
    rows = [r.split(",") for r in csv[1:]]
    okcsv = csv[0] == "function,kind,expression,t,x,y" and len(rows) == 501 and all(abs(float(r[5]) - (2 * float(r[4]) + 3)) < 1e-12 for r in rows)
    check("CSV export: 501 rows of y = 2x+3", okcsv, "%d rows" % len(rows))
    # rotation
    page.set_viewport_size({"width": 915, "height": 412}); page.wait_for_timeout(400)
    cb = page.locator("#gCanvas").bounding_box()
    over = page.evaluate("document.documentElement.scrollWidth > window.innerWidth || document.documentElement.scrollHeight > window.innerHeight + 1")
    check("landscape: plot beside the panel, no overflow", cb["width"] > 450 and not over, cb)
    ex(page, 6); page.wait_for_timeout(200); shot(page, "phone-landscape-polar-rose")
    page.set_viewport_size({"width": 412, "height": 915}); page.wait_for_timeout(300)
    cb = page.locator("#gCanvas").bounding_box()
    check("back to portrait: canvas resized", cb["width"] < 412 and cb["height"] > 250, cb)
    shot(page, "phone-portrait-polar-rose")
    ex(page, 5); page.wait_for_timeout(200); shot(page, "phone-portrait-parametric-circle")
    ex(page, 4); page.wait_for_timeout(200); shot(page, "phone-portrait-damped-oscillation")
    page.click("#gFull"); page.wait_for_timeout(300)
    check("fullscreen hides the side panel", not page.is_visible(".gside")); shot(page, "phone-portrait-fullscreen")
    page.click("#gFull"); page.wait_for_timeout(200)
    # performance
    perf = page.evaluate("""() => { const res = {}; const G = pscGraph;
      for (const n of [1, 4, 7]) { G.setExample(2); for (let k = 1; k < n; k++) G.addFunc('y', (k+1) + 'sin(' + k + 'x)+cos(x)/' + k);
        const t = []; for (let k = 0; k < 20; k++) t.push(G.draw()); t.sort((a,b)=>a-b); res['frame_ms_' + n + '_functions'] = +t[10].toFixed(2); }
      res.wasm_memory_bytes = psc.graph.memoryBytes(); if (performance.memory) res.js_heap_used_bytes = performance.memory.usedJSHeapSize; return res; }""")
    check("render performance measured", perf["frame_ms_7_functions"] < 100, json.dumps(perf))
    # tablet
    page.set_viewport_size({"width": 800, "height": 1280}); page.wait_for_timeout(300); ex(page, 4); page.wait_for_timeout(200); shot(page, "tablet-portrait-damped-oscillation")
    page.set_viewport_size({"width": 1280, "height": 800}); page.wait_for_timeout(300); ex(page, 2); page.wait_for_timeout(200); shot(page, "tablet-landscape-sinusoid")
    page.click("#graphToggle"); page.wait_for_timeout(200)
    check("CALC returns to the calculator", page.is_visible(".keys"))
    check("JSON API available (window.pscApi)", page.evaluate("pscApi({op:'analyze', expr:'x^2-4*x+3', range:[-10,10]}).points.length") == 3)
    check("no page errors", not errors, errors)
    if offline:
        page.wait_for_function("navigator.serviceWorker && navigator.serviceWorker.controller", timeout=20000)
        ctx.set_offline(True)
        page.reload(wait_until="load"); page.wait_for_function("window.psc && window.psc.version && window.pscGraph")
        page.click("#graphToggle"); page.wait_for_timeout(400); ex(page, 6)
        n = page.evaluate("pscGraph.state.funcs[0].ok && pscGraph.draw() >= 0")
        check("offline: app and graphing work with the network off", n and page.evaluate("psc.evaluate('2^10').text") == "1024")
        ctx.set_offline(False)
    b.close()
print("%d failure(s)" % len(fails))
sys.exit(1 if fails else 0)
