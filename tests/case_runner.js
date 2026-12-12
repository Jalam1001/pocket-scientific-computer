// Shared case runner. Plain function source so it can run in Node and, unchanged,
// inside a browser page (Playwright page.evaluate) against the live website.
// api: { evaluate(expr) -> {text, err, re, im}, convert(expr, from, to) -> same,
//        setAngle(0|1), setDisplay(fmt, digits), setComplex(0|1) }
(function runCases(api, cases) {
  const close = (g, e, tol) => (e === 0 ? Math.abs(g) <= 1e-15 : Math.abs(g - e) <= tol * Math.abs(e));
  const out = [];
  for (let i = 0; i < cases.length; i++) {
    const c = cases[i];
    api.setAngle(c.angle === "rad" ? 1 : 0);
    let fmt = 0, digits = 10, cm = 0;
    if (c.fmt === "polar") cm = 1;
    else if (c.fmt) { const [m, d] = c.fmt.split(":"); fmt = m === "sci" ? 1 : 2; digits = +d; }
    api.setDisplay(fmt, digits); api.setComplex(cm);
    const r = c.conv ? api.convert(c.e, c.conv[0], c.conv[1]) : api.evaluate(c.e);
    let ok;
    if (c.err !== undefined) ok = r.err === c.err;
    else if (c.x !== undefined) ok = r.err === 0 && r.text === c.x;
    else { const tol = c.tol || 1e-12; ok = r.err === 0 && close(r.re, c.v[0], tol) && close(r.im, c.v[1], tol); }
    out.push({ i, e: c.e, suite: c.suite, ok, text: r.text, err: r.err, re: r.re, im: r.im });
  }
  api.setAngle(0); api.setDisplay(0, 10); api.setComplex(0);
  return out;
})
