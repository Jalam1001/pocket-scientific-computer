# PSC math AST, schema psc-ast/1 (v0.4)

Every input route turns into one tree, the **AST**: conventional/Python-style expressions, LaTeX, and later OCR of photographed problems or a local language model.
The tree is plain JSON, so other tools can produce and use it without the GUI.

    input text --parse--> AST --toExpr--> canonical text --C/WASM engine--> number
                           \--toLatex--> LaTeX --KaTeX--> textbook rendering

- Parsing happens in web/psc-math.js. LaTeX is read by a recursive-descent parser written in JS. Conventional input goes through the C parser's own IR (psc_ir_json), so its rules come from the engine itself.
- Computation happens in the C/WASM engine only. computeAst turns the AST into canonical text and calls engine.evaluate. JS never does arithmetic on values.
- Presentation is toLatex followed by KaTeX, bundled locally in web/vendor/katex.
- Math input is never passed to eval, Function or Python. Only a fixed set of names is accepted. Anything else raises a MathError with a position.

Machine-readable schema: web/psc-ast-1.schema.json (JSON Schema 2020-12).

## Document

    { "schema": "psc-ast/1", "source": { "format": "latex" | "expr", "text": "..." }, "root": Node }

## Nodes

| type | fields | meaning | computed in v0.4 |
|---|---|---|---|
| num | value (number) | real literal | yes |
| const | name: pi, e, i, inf | constants (i is the imaginary unit) | yes, except inf |
| var | name, index?, vec? | variable; index for x_1, vec for vector arrow | value supplied via vars; indexed/vector no |
| ans | | previous answer | yes |
| neg | arg | unary minus | yes |
| bin | op: + - * / ^ pm, left, right | binary operator (pm is ±) | yes, except pm |
| call | name, args | function call: sin cos tan asin acos atan sinh cosh tanh asinh acosh atanh ln log (log(x,b) = log base b) exp sqrt root(x,n) cbrt abs floor ceil round sign fact nCr nPr conj re im arg det; user f, g, h | built-ins yes; det and user functions no |
| eq | left, right | equation, e.g. y = f(x) | graphable forms plot; solving no |
| def | name, params, body | function definition f(x) = ... | plots |
| rel | op: < > <= >= !=, left, right | inequality / constraint | no |
| system | items | system of equations (cases, aligned) | no |
| piecewise | pieces: [{value, cond}] | cases with conditions | no |
| vector | items | column/row vector | no |
| matrix | rows, delim | matrix (matrix, pmatrix, bmatrix, vmatrix, array) | no |
| sum, prod | var, from, to, body | big sigma / big pi | no |
| integral | var, from?, to?, body | definite or indefinite integral | no |
| deriv | order, var, body, partial? | d/dx, partial derivatives, primes | no |
| limit | var, to, body | limit | no |

Unsupported nodes are always parsed, rendered and reported as status "unsupported" with a list of names. **No number is ever produced for them.**

## Interfaces (web/psc-math.js, ES module, no DOM)

- parseLatex(text) → doc. Throws MathError {message, pos, kind}.
- parseExpr(engine, text) → doc. Accepts calculator syntax, including Python style (**, math.sqrt) and left sides y=, r=, f(x)=.
- toLatex(node) and toExpr(node) → string. toExpr throws for nodes that have no computational form.
- analyzeAst(node) → {unsupported[], freeVars[]}.
- graphTarget(node) → {kind: "y" | "polar", var, expr, params} or null.
- computeAst(engine, doc|node, {vars, angle}) → one of:
  - {ok:true, status:"ok", text, latex, re, im}
  - {ok:false, status: "unsupported" | "variables" | "graph" | "error", detail, unsupported?, graph?}

The JSON API (web/psc-api.js, window.pscApi.call) wraps the same functions. See docs/API.md: ops parse, compute, convert, render, schema, and LaTeX/AST input for plot and analyze.

## Round trip

tests/test_latex.mjs checks the following:
- LaTeX → AST → LaTeX → AST gives the same tree.
- AST → expr → AST (through the C IR) gives the same value in the engine.
- 48 LaTeX/conventional pairs evaluate to identical engine results.

## Future input routes

- OCR and local LLMs only have to emit LaTeX, conventional text or a psc-ast/1 document. Nothing downstream changes.
- Physical problem descriptions map to def/eq/system nodes with params. Those node types are already in the schema.

## psc-ast/2 (v0.5)

psc-ast/2 is a strict superset of psc-ast/1, and version-1 documents are still accepted. The schema is in web/psc-ast-2.schema.json.

- New node series {var, at, order, body}: a Taylor/Maclaurin polynomial.
- New node solve {var, eq}: solve an equation for one unknown. An eq with exactly one unknown that is not a graph form (y=, r=, f(x)=) is solved automatically.
- integral may carry numeric: true, which forces numerical integration.
- The node types deriv, integral, limit, sum (finite), prod (finite), series and solve are now **executable**.
  - computeAst serialises them to commands: diff, integrate, nintegrate, limit, taylor, solve, sum, prod.
  - The commands run in the C engine through engine.cas.
- Standard input accepts the same commands at the top level, e.g. integrate(f, x, 0, inf). In LaTeX, write \operatorname{taylor}(...) or \operatorname{solve}(...), or the textbook notation \frac{d}{dx}, \int, \lim, \sum, \prod.

## psc-ast/3 (v0.6)
- New node {type: "cas", text}: an opaque computational-syntax command (special functions, discrete maths, vector calculus, factor/apart/...) executed by the C engine. toExpr returns text; toLatex renders it as \texttt.
- limit gains an optional dir: 1 (from the right) or -1 (from the left); LaTeX a^{+} / a^{-}.
- call nodes may use the v0.6 names (gamma, zeta, besselj, ...); \Gamma( and \zeta( are read as gamma/zeta.
- Schema: web/psc-ast-3.schema.json. Documents tagged psc-ast/1 or psc-ast/2 are still accepted.

## psc-ast/4 (v0.6.1)
- cas nodes may carry fn, the head function name (for example eig, odesolve, laplace, fft), when the command is a single call. The v0.6.1 functions are all represented as cas nodes; their arguments stay in computational syntax.
- LaTeX \mathcal{L}\left\{f\right\} becomes laplace(f, t, s) and \mathcal{L}^{-1}\left\{F\right\} becomes invlaplace(F, s, t).
- Schema: web/psc-ast-4.schema.json. psc-ast/1, /2 and /3 documents are still accepted.
\n## psc-ast/5 (v0.6.2)\nSame node types as psc-ast/4. The new engine functions appear as \`cas\` nodes (\`fn\` = fzero, minimize, regress, surface, ...). Schema: web/psc-ast-5.schema.json. psc-ast/1–4 documents are still accepted.\n