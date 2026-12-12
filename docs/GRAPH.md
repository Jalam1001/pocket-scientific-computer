# GRAPH mode (v0.3)

## Using it
- Tap **GRAPH** (top bar). **CALC** goes back to the calculator.
- **EXAMPLES** loads one of 8 built-in examples. Each function row has a colour dot (tap to hide or show), a type button (**y =**, **x,y =** parametric, **r =** polar; tap to change), the expression and **×** to remove it. **+ y=f(x)**, **+ x(t),y(t)** and **+ r(θ)** add functions (up to 7).
- Type or paste expressions (long-press Paste works in the boxes; **PASTE** reads the clipboard or opens the paste dialog).
- Parameters (any free single letter other than the plot variable, plus names like theta, alpha, omega) get sliders with editable min, max and step.
- One finger pans, two fingers pinch-zoom, the mouse wheel zooms. **TRACE**: touch the graph to read coordinates on every curve. **POINTS** marks roots, extrema and intersections in view. **AUTO** autoscales, **RESET** restores the view, **⛶** is full screen, **PNG** and **CSV** export (in the Android app the export opens in a panel to long-press/copy). **RAD/DEG** sets the angle unit for graphs (default RAD).
- x, y and t/θ ranges are editable below the sliders (they accept expressions such as 2pi).

## Graph-mode names
An identifier run is split left to right: the longest known name wins (functions, multi-letter constants such as hbar, pi, Ans, and the reserved variables theta alpha beta gamma delta phi omega lambda tau), otherwise one letter is taken. Single letters are variables except **e** and **i**. So \`Asin(wx+p)\` = A·sin(w·x+p), \`Aexp(-bx)cos(wx)\` = A·exp(-b·x)·cos(w·x), \`Acos(3theta)\` = A·cos(3·θ), while \`asin(x)\` is the inverse sine. Single-letter physical constants (g c h k R F G) are variables in graph mode. \`y =\`, \`r =\`, \`f(x) =\` prefixes are accepted. The calculator keeps v0.2 behaviour (unknown names are errors).

## Numerics
- **Sampling** (C): about one base sample per pixel (720 for parametric/polar), recursively subdivided where the curve bends by more than 0.35 px (up to 12 levels). Undefined or complex values leave gaps. A jump larger than 2 px that does not shrink under up to 60 bisections is a discontinuity: the pen is lifted, so tan(x) and 1/x have no vertical connector lines.
- **Roots**: sign changes on 2000 samples, bisection to full double precision, rejecting brackets with a persistent jump (poles). Touching roots are found from extrema with |f| ≈ 0.
- **Extrema**: discrete local extrema refined by golden-section search (x accurate to about 1e-8, y to full precision).
- **Intersections**: roots of f − g.
