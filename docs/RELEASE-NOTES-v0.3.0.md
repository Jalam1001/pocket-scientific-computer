# Pocket Scientific Computer v0.3.0 - graphing calculator

**v0.3.0** adds a **GRAPH** mode. The scientific calculator is unchanged.

- Cartesian y = f(x), parametric x(t), y(t) and polar r(θ), up to 7 functions in different colours, with a legend, grid and axis labels.
- Parameters such as A, w and p in Asin(wx+p) are found automatically and get sliders with editable min, max and step; graphs update live.
- Pinch-zoom and pan, mouse wheel, coordinate tracing, roots, extrema and intersections, autoscale, reset, full screen, PNG and CSV export, DEG/RAD.
- tan(x), 1/x and similar functions are drawn without vertical lines across asymptotes, with gaps where a function is undefined.
- 8 built-in examples: linear, quadratic, sinusoid, exponential decay, damped oscillation, parametric circle, polar rose, intersection.
- All maths (compilation, sampling, analysis) runs in the C engine compiled to WebAssembly and works offline. A JSON API (window.pscApi, docs/API.md) exposes it to scripts and future tools.

- Website / PWA: https://jalam1001.github.io/pocket-scientific-computer/ (tap GRAPH)
- **Android:** download PocketScientificComputer-v0.3.0.apk below. Same signing key; installs over earlier versions.

Known limitations: analysis (roots, extrema, intersections) is for y = f(x) curves; trace on parametric/polar curves snaps to the nearest drawn point; in the Android app PNG/CSV export opens in a panel to long-press or copy rather than saving a file.
