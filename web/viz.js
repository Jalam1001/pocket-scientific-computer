// v0.6.2 visualisation renderers (UI only). All numbers come from the C/WASM engine; this file only projects and draws them.
const hsl = (t) => "hsl(" + (240 - 240 * t) + ",80%," + (35 + 25 * t) + "%)";
export function frame(ctx, W, H, d, pad = { L: 46, R: 12, T: 18, B: 26 }) { // world -> screen for grid kinds
  const X = (v) => pad.L + (v - d.x0) / (d.x1 - d.x0) * (W - pad.L - pad.R), Y = (v) => H - pad.B - (v - d.y0) / (d.y1 - d.y0) * (H - pad.T - pad.B);
  ctx.strokeStyle = "#353b42"; ctx.lineWidth = 1; ctx.strokeRect(pad.L, pad.T, W - pad.L - pad.R, H - pad.T - pad.B); ctx.fillStyle = "#9aa4ad"; ctx.font = "10px sans-serif";
  for (let k = 0; k <= 4; k++) { const xv = d.x0 + (d.x1 - d.x0) * k / 4, yv = d.y0 + (d.y1 - d.y0) * k / 4; ctx.fillText(+xv.toPrecision(3) + "", X(xv) - 8, H - 12); ctx.fillText(+yv.toPrecision(3) + "", 2, Y(yv) + 3); }
  ctx.fillText((d.xlabel || "x") + " →   " + (d.ylabel || "y") + " ↑", W / 2 - 20, H - 2); return { X, Y };
}
export function contourLines(d, levels) { // marching squares on the engine's grid -> [{level, segs:[x1,y1,x2,y2,...]}]
  const nx = d.nx, ny = d.ny, z = d.z, gx = (i) => d.x0 + (d.x1 - d.x0) * i / (nx - 1), gy = (j) => d.y0 + (d.y1 - d.y0) * j / (ny - 1), out = [];
  for (const L of levels) { const s = [];
    for (let j = 0; j < ny - 1; j++) for (let i = 0; i < nx - 1; i++) {
      const v = [z[j * nx + i], z[j * nx + i + 1], z[(j + 1) * nx + i + 1], z[(j + 1) * nx + i]]; if (v.some((q) => q === null || !Number.isFinite(q))) continue;
      const P = [[gx(i), gy(j)], [gx(i + 1), gy(j)], [gx(i + 1), gy(j + 1)], [gx(i), gy(j + 1)]], pts = [];
      for (let e = 0; e < 4; e++) { const a = v[e], b = v[(e + 1) % 4]; if ((a < L) !== (b < L)) { const t = (L - a) / (b - a); pts.push(P[e][0] + t * (P[(e + 1) % 4][0] - P[e][0]), P[e][1] + t * (P[(e + 1) % 4][1] - P[e][1])); } }
      if (pts.length === 4) s.push(...pts); else if (pts.length === 8) s.push(...pts); }
    out.push({ level: L, segs: s }); }
  return out;
}
export function drawContour(ctx, W, H, d, levels, path) {
  const { X, Y } = frame(ctx, W, H, d); const lo = d.zmin ?? Math.min(...levels), hi = d.zmax ?? Math.max(...levels);
  contourLines(d, levels).forEach((c, k) => { ctx.strokeStyle = hsl(levels.length > 1 ? k / (levels.length - 1) : 0.5); ctx.lineWidth = 1.2; ctx.beginPath(); for (let q = 0; q < c.segs.length; q += 4) { ctx.moveTo(X(c.segs[q]), Y(c.segs[q + 1])); ctx.lineTo(X(c.segs[q + 2]), Y(c.segs[q + 3])); } ctx.stroke(); });
  if (path && path.x.length) { ctx.strokeStyle = "#ffffff"; ctx.lineWidth = 1.5; ctx.beginPath(); path.x.forEach((v, i) => (i ? ctx.lineTo(X(v), Y(path.y[i])) : ctx.moveTo(X(v), Y(path.y[i])))); ctx.stroke();
    ctx.fillStyle = "#ff8a80"; ctx.beginPath(); ctx.arc(X(path.x[0]), Y(path.y[0]), 4, 0, 7); ctx.fill(); ctx.fillStyle = "#7bd88f"; ctx.beginPath(); ctx.arc(X(path.x.at(-1)), Y(path.y.at(-1)), 4, 0, 7); ctx.fill(); }
  ctx.fillStyle = "#c9d1da"; ctx.fillText("levels " + (+lo.toPrecision(3)) + " (blue) … " + (+hi.toPrecision(3)) + " (red)" + (path ? "; path: start red → optimum green" : ""), 50, 12);
}
export function drawVfield(ctx, W, H, d) {
  const { X, Y } = frame(ctx, W, H, d); const nx = d.nx, ny = d.ny, cw = (W - 58) / (nx - 1), chh = (H - 44) / (ny - 1), L = Math.min(cw, chh) * 0.8;
  for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++) { const u = d.u[j * nx + i], v = d.v[j * nx + i]; if (u === null || v === null) continue; const m = Math.hypot(u, v); if (!m) continue;
    const x = d.x0 + (d.x1 - d.x0) * i / (nx - 1), y = d.y0 + (d.y1 - d.y0) * j / (ny - 1), sx = X(x), sy = Y(y), dx = u / m * L, dy = -v / m * L, t = d.maxnorm ? m / d.maxnorm : 0;
    ctx.strokeStyle = hsl(t); ctx.lineWidth = 1.2; ctx.beginPath(); ctx.moveTo(sx - dx / 2, sy - dy / 2); ctx.lineTo(sx + dx / 2, sy + dy / 2); const a = Math.atan2(dy, dx); ctx.lineTo(sx + dx / 2 - 4 * Math.cos(a - 0.5), sy + dy / 2 - 4 * Math.sin(a - 0.5)); ctx.moveTo(sx + dx / 2, sy + dy / 2); ctx.lineTo(sx + dx / 2 - 4 * Math.cos(a + 0.5), sy + dy / 2 - 4 * Math.sin(a + 0.5)); ctx.stroke(); }
  ctx.save(); ctx.beginPath(); ctx.rect(46, 18, W - 58, H - 44); ctx.clip();
  (d.traj || []).forEach((tr) => tr.forEach((seg) => { ctx.strokeStyle = "#f5c542"; ctx.lineWidth = 1.6; ctx.beginPath(); seg.x.forEach((v, i) => (i ? ctx.lineTo(X(v), Y(seg.y[i])) : ctx.moveTo(X(v), Y(seg.y[i])))); ctx.stroke(); }));
  ctx.restore(); ctx.fillStyle = "#c9d1da"; ctx.fillText("arrows: direction (colour = |F|, blue low … red high)" + (d.traj ? "; yellow: trajectories" : ""), 50, 12);
}
export function drawSurface(ctx, W, H, d, view) { // painter's algorithm on the engine grid; view {az, el, zoom, px, py}
  const nx = d.nx, ny = d.ny, z = d.z, zr = (d.zmax - d.zmin) || 1, ca = Math.cos(view.az), sa = Math.sin(view.az), ce = Math.cos(view.el), se = Math.sin(view.el), S = Math.min(W, H) * 0.36 * view.zoom;
  const P = (i, j, zz) => { const x = 2 * i / (nx - 1) - 1, y = 2 * j / (ny - 1) - 1, h = (zz - d.zmin) / zr * 1.2 - 0.6; const xr = x * ca - y * sa, yr = x * sa + y * ca; return [W / 2 + view.px + S * xr, H / 2 + view.py - S * (yr * se + h * ce), yr * ce - h * se]; };
  const q = []; for (let j = 0; j < ny - 1; j++) for (let i = 0; i < nx - 1; i++) { const v = [z[j * nx + i], z[j * nx + i + 1], z[(j + 1) * nx + i + 1], z[(j + 1) * nx + i]]; if (v.some((t) => t === null)) continue;
    const p = [P(i, j, v[0]), P(i + 1, j, v[1]), P(i + 1, j + 1, v[2]), P(i, j + 1, v[3])]; q.push({ p, depth: p[0][2] + p[1][2] + p[2][2] + p[3][2], t: ((v[0] + v[1] + v[2] + v[3]) / 4 - d.zmin) / zr }); }
  q.sort((a, b) => b.depth - a.depth); const t0 = performance.now();
  for (const f of q) { ctx.fillStyle = hsl(f.t); ctx.strokeStyle = "rgba(0,0,0,0.25)"; ctx.beginPath(); ctx.moveTo(f.p[0][0], f.p[0][1]); for (let k = 1; k < 4; k++) ctx.lineTo(f.p[k][0], f.p[k][1]); ctx.closePath(); ctx.fill(); ctx.stroke(); }
  const ax = [[P(0, 0, d.zmin), P(nx - 1, 0, d.zmin), d.xlabel || "x"], [P(0, 0, d.zmin), P(0, ny - 1, d.zmin), d.ylabel || "y"], [P(0, 0, d.zmin), P(0, 0, d.zmax), "z"]];
  ctx.lineWidth = 1.5; ctx.font = "11px sans-serif"; for (const [a, b, l] of ax) { ctx.strokeStyle = "#e6e9ec"; ctx.beginPath(); ctx.moveTo(a[0], a[1]); ctx.lineTo(b[0], b[1]); ctx.stroke(); ctx.fillStyle = "#e6e9ec"; ctx.fillText(l, b[0] + 3, b[1] - 3); }
  ctx.fillStyle = "#c9d1da"; ctx.fillText("z ∈ [" + (+d.zmin.toPrecision(3)) + ", " + (+d.zmax.toPrecision(3)) + "]  drag: rotate · pinch/wheel: zoom · two fingers/shift-drag: pan", 6, 12);
  return performance.now() - t0;
}
export function drawHist(ctx, W, H, h, title) {
  const n = h.counts.length, mx = Math.max(...h.counts, 1), L = 40, B = 26, T = 18, bw = (W - L - 10) / n;
  ctx.strokeStyle = "#353b42"; ctx.strokeRect(L, T, W - L - 10, H - T - B); ctx.fillStyle = "#9aa4ad"; ctx.font = "10px sans-serif";
  h.counts.forEach((c, k) => { const bh = c / mx * (H - T - B); ctx.fillStyle = "#8ecbff"; ctx.fillRect(L + k * bw + 1, H - B - bh, bw - 2, bh); });
  ctx.fillStyle = "#9aa4ad"; for (let k = 0; k <= 4; k++) { const xv = h.lo + (h.hi - h.lo) * k / 4; ctx.fillText(+xv.toPrecision(3) + "", L + (W - L - 10) * k / 4 - 8, H - 12); }
  ctx.fillText(String(mx), 4, T + 8); ctx.fillText("0", 4, H - B); ctx.fillStyle = "#c9d1da"; ctx.fillText(title || "histogram (count per bin)", L + 4, 12);
}
