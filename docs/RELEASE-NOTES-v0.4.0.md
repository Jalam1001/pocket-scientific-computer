# Pocket Scientific Computer v0.4.0: LaTeX mode

- **LaTeX mode.** Tap LaTeX in the top bar. You get:
  - Multiline input, with live textbook rendering while you type or paste (KaTeX is bundled, so it works fully offline).
  - CALCULATE and PLOT.
  - PASTE, COPY LaTeX and COPY EXPR. The result can also be copied as LaTeX or as text.
  - An EXPR switch for conventional or Python-style input. Switching converts what you typed.
  - A shared DEG/RAD setting.
  - 16 editable examples.
- **One math representation** (psc-ast/1) for every input route, with a JSON schema. See docs/AST.md, docs/LATEX.md and docs/API.md (new ops: parse, compute, convert, render, schema).
- **Honest limits.** Integrals, derivatives, sums, products, limits, matrices, vectors, systems and inequalities are recognised and rendered. Computing them is reported as needing a future capability, and no number is shown.
- All numbers still come from the C/WASM engine. Math input is never executed as code.
- GRAPH: the roots/extrema/intersections panel is collapsible. PLOT from LaTeX opens the graph with the function and fits the view.
- Calculator and graph behaviour are unchanged: the v0.1–v0.3 regression suites pass.
- The APK upgrades over earlier installs (versionCode 7).
