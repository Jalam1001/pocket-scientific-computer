# Pocket Scientific Computer - programmatic interfaces (v0.3)

All mathematics runs in the C engine (compiled to WebAssembly for the website, PWA and APK). There are three layers:

1. **C API** (engine/include/psc_engine.h, engine/src/graph.c): evaluation, compiled function slots, sampling, analysis.
2. **JS binding** (web/psc-engine.js): \`engine.evaluate()\`, \`engine.graph.*\`. It only marshals numbers and strings.
3. **JSON API** (web/psc-api.js): one function, \`call(request) -> response\`, plain JSON in and out. In the app it is \`window.pscApi\`. It is the intended entry point for scripts and future AI agents.

## JSON API

Every request has an \`op\`. Every response has \`ok\`; errors give \`detail\` and, for parse errors, \`error\` (code) and \`pos\` (byte offset).

| op | request fields | response |
|---|---|---|
| \`info\` | - | version, ops, functions, constants |
| \`evaluate\` | \`expr\` (calculator syntax) | \`text\`, \`re\`, \`im\` |
| \`compile\` | \`expr\`, \`var\` (default x) | \`variables\`, \`parameters\` |
| \`ir\` | \`expr\`, \`graph\` (default true) | postfix program \`code: [{op, ...}]\` |
| \`eval\` | \`expr\`, \`at\` (number or list), \`params\`, \`var\`, \`angle\` | \`values\` (null = undefined) |
| \`sample\` | \`kind\`, \`expr\` or \`x\`,\`y\`, \`range\`, \`n\`, \`params\` | \`columns\`, \`points: [[t,x,y]]\` |
| \`plot\` | as sample plus \`view: {x:[..], y:[..]}\`, \`width\`, \`height\` | \`segments\`: polylines; breaks at discontinuities and undefined values |
| \`analyze\` | \`expr\`, \`range\`, optional \`with\` (second function), \`params\` | \`points: [{type: root|min|max|intersection, x, y}]\` |
| \`autoscale\` | as sample | \`x\`, \`y\` ranges |

\`kind\` is \`cartesian\` (variable x), \`parametric\` (x(t), y(t)) or \`polar\` (r(theta)). \`angle\` is \`"deg"\` or \`"rad"\`. \`params\` is \`{"A": 2, "w": 3}\`.

Example:

    pscApi({op: "analyze", expr: "x^2", with: "2*x+3", range: [-10, 10]})
    -> {ok: true, points: [{type: "intersection", x: -1, y: 1}, {type: "intersection", x: 3, y: 9}]}

## Expression IR

The parser compiles text into a postfix program (\`psc_prog\`): instructions \`num\`, \`var\`, \`ans\`, \`neg\`, \`add\`, \`sub\`, \`mul\`, \`div\`, \`pow\`, \`angle\`, \`fact\`, \`sq\`, \`cube\`, \`inv\`, \`call(fn, n)\`, each with the source byte offset. Calculator results are compile + run once; graphs compile once and run thousands of times with new variable values. Future front ends (LaTeX, math OCR, LLM-generated instructions) should produce the canonical text syntax or this IR (\`op: "ir"\` shows it); none is implemented in v0.3.

## C graph API (graph.c)

\`psc_fx_compile(slot, expr)\` (16 slots; graph mode), \`psc_fx_symbols(slot)\`, \`psc_sym_index(name)\`, \`psc_sym_set(k, v)\`, \`psc_fx_eval(slot, sym, t)\`,
\`psc_plot(kind, a, b, sym, t0, t1, x0, x1, y0, y1, wpx, hpx)\` (adaptive, pen-up NaN pairs), \`psc_sample(...)\`, \`psc_autoscale(...)\`, \`psc_analyze(a, b, sym, x0, x1, what)\`, \`psc_ir_json(expr, graph)\`, \`psc_full_turn()\`. Results go to a shared buffer (\`psc_buf_ptr\`).

## Parameter model

Every free identifier in a graph expression is a named symbol in one table shared by all functions (A in two functions is the same parameter). The plot variable (x, t or theta) is chosen per function; all other symbols are parameters with a value (default 1) and, in the UI, a slider with editable min, max and step.

## v0.4 ops: math AST and LaTeX

All ops take either format ("latex" or "expr") plus text, or ast (a psc-ast/1 document or node). Errors return {ok:false, detail, kind, pos}.

| op | request | response |
|---|---|---|
| parse | format, text | {ok, ast, latex, expr (null if no computational form), graph, unsupported[], variables[]} |
| compute | format+text or ast, vars?, angle? | {ok:true, status:"ok", text, latex, re, im} or {ok:false, status:"unsupported"/"variables"/"graph"/"error", detail, unsupported?} |
| convert | from ("latex"/"expr") or ast, text, to ("latex"/"expr"/"ast") | {ok, latex} / {ok, expr} / {ok, ast} |
| render | format+text or ast | {ok, latex} (canonical LaTeX for display) |
| schema | | {ok, version:"psc-ast/1", nodeTypes[], url} |
| plot, analyze, sample | format+text or ast instead of expr | same as v0.3; the function is taken from y=..., r=..., f(x)=... or a bare expression |

Example:

    pscApi.call({op:"compute", format:"latex", text:"\\frac{3+\\sqrt{81}}{2^3}"})  // {ok:true, status:"ok", text:"1.5", ...}
    pscApi.call({op:"compute", format:"latex", text:"\\int_0^\\pi x^2\\sin(x)\\,dx"}) // {ok:false, status:"unsupported", unsupported:["definite integrals"]}

The schema is in docs/AST.md and web/psc-ast-1.schema.json. No op ever evaluates input as JavaScript or Python.

## v0.5 ops: computer algebra (all computed in C/WASM by psc_cas)

| op | request | response |
|---|---|---|
| cas | text: computational syntax, e.g. "integrate(x^2, x, 0, 2)" | the raw engine JSON: {ok, op, exact, latex, approx, numeric, method, errorEstimate?, note?, roots?, arenaBytes} or {ok:false, status: "error"/"unsupported"/"divergent", detail} |
| diff | format+text or ast, var, order?, partial? | compute result |
| integrate | format+text, var, from?, to? (numbers, "inf", "-inf" or expressions) | compute result |
| nintegrate | format+text, var, from, to | compute result (numeric: true, errorEstimate) |
| limit | format+text, var, to | compute result |
| series | format+text, var, at?, order? | compute result |
| solve | format+text (equation, or an expression set to 0), var | compute result with roots[] and rootsLatex[] |

compute also accepts any AST or text containing calculus nodes, and equations in one unknown, which it solves.

- A CAS result has the form {ok:true, status:"ok", cas:true, text (exact, computational syntax), latex, approx, numeric, method, errorEstimate?, note?, roots?, expr}.
- Failures have the form {ok:false, status: "unsupported" | "divergent" | "error", detail}. A failure never includes a number.

Example:

    pscApi.call({op:"compute", format:"latex", text:"\\int_0^\\infty \\frac{x^2}{(x^2+4)^3}\\,dx"}) // text "pi/128", approx 0.02454369260617026
    pscApi.call({op:"solve", format:"expr", text:"x^3-6x^2+11x-6=0", var:"x"})                     // roots ["1","2","3"]

## v0.6: op "cas" and tool descriptions for AI tool calling
- {op: "cas", text: "<computational syntax>"} runs one command in psc_cas (C/WASM). Examples: hessian(x^3+x*y^2, [x, y]), solve([2*x+y=5, x-y=1], [x, y]), integrate(integrate(x*y, y, 0, x), x, 0, 1), gamma(1/2), factorint(600851475143), truthtable(implies(p, q), [p, q]).
- {op: "compute", format: "expr"|"latex", text} accepts the same commands. Results: {ok, text (exact, computational syntax), latex, approx, numeric, method, errorEstimate?, note?}. Failures: {ok: false, status: "error"|"unsupported"|"divergent", detail}; no value is ever fabricated.
- {op: "schema"} returns the TOOLS array (name, description, input) for deterministic tool calling by an outside assistant. The app itself uses no AI.
- Vectors and matrices use [a, b] and [[a, b], [c, d]]; one-sided limits pass a 4th argument of 1 (right) or -1 (left).
- See docs/CAPABILITIES.md for every function name.

## v0.6.1: ops linalg, ode, transform, signal (all computed in C/WASM)
Request {op, fn, args}. args are JSON values: numbers, nested arrays for vectors/matrices, and strings for expressions, symbols or complex entries ("1+2*i"). The call becomes fn(arg, ...) in the engine; unknown fn values are rejected. The {op: "schema"} TOOLS entries list every fn with its signature (machine-readable).
- linalg: det inv rank trace transpose ctranspose eig eigvals lu qr chol svd expm pinv cond norm mmul madd msub mpow linsolve lstsq dot cross eye
- ode: odesolve(F, Y, t, Y0, t0, t1, method, h_or_tol[, exact|invariant]) with method euler|heun|rk4|rk45|beuler|bdf2; dsolve([a,b,c], t, [y0, y0'][, d]); bvp(f, [y, yp], x, a, b, ya, yb, N[, exact]); heat(alpha, L, T, f0, x, t, nx, nt[, exact]); wave(c, L, T, f, g, x, t, nx, nt[, exact]); laplace2d(top, bottom, left, right, x, y, n[, exact])
- transform: laplace(f, t, s); invlaplace(F, s, t); fourier(f, t, w); ifourier(F, w, t); fourierseries(f, x, L, n)
- signal: fft(x) ifft(X) dft(x) spectrum(expr, t, fs, N) convolve(a, b) xcorr(a, b) filter(b, a, x) fir(taps, fc, fs[, highpass]) butter2(fc, fs) freqz(b, a, n, fs)
Responses: {ok, op, exact (text), latex, numeric, method, errorEstimate (residual / max error / drift), note, data}. data holds the numbers for plots and CSV: matrices (matrix, values, vectors, s, U, V, P, L, R, Q as nested arrays; complex entries as [re, im]); ODE/BVP {x, ys, labels, exact?}; PDE {x, snaps:[{t, u}]} or {n, z} grids; FFT lists {re, im}; spectra {x, ys, peaks, time}. Errors: {ok: false, status: error|unsupported|divergent, detail}. Nothing is ever fabricated.
Example: {"op":"linalg","fn":"eig","args":[[[2,-1,0],[-1,2,-1],[0,-1,2]]]}.

## v0.6.2 ops: numerics, optimize, stats, visual
Request \`{op: "numerics"|"optimize"|"stats"|"visual", fn, args}\`. The function list for each op is in \`TOOLS[].functions\`, which \`{op:"schema"}\` returns.
Example: \`{op:"optimize", fn:"linprog", args:[[3,5],[[1,0],[0,2],[3,2]],[4,12,18],"max"]}\` returns \`data.fopt = 36\`, \`data.xopt = [2, 6]\`.
Failures return \`ok:false\`, where \`status\` is \`error\` (bad input), \`unsupported\`, or \`divergent\` (nonconvergence, infeasible, unbounded or unstable), together with \`detail\`.
