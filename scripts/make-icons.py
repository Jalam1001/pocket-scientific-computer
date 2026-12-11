"""Generates the PWA / Android launcher icons (run once; PNGs are committed)."""
from PIL import Image, ImageDraw, ImageFont
import os, sys
out = sys.argv[1] if len(sys.argv) > 1 else "web/icons"
os.makedirs(out, exist_ok=True)
def font(sz):
    for f in ["/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "DejaVuSans-Bold.ttf"]:
        try: return ImageFont.truetype(f, sz)
        except OSError: pass
    return ImageFont.load_default()
def icon(size, maskable):
    S = size * 4
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    if maskable: d.rectangle([0, 0, S, S], fill="#0f172a"); pad = int(S * 0.2)
    else: d.rounded_rectangle([0, 0, S - 1, S - 1], radius=int(S * 0.22), fill="#0f172a"); pad = int(S * 0.12)
    inner = S - 2 * pad
    # display bar
    d.rounded_rectangle([pad, pad, S - pad, pad + int(inner * 0.30)], radius=int(inner * 0.06), fill="#1e2a44")
    f = font(int(inner * 0.24))
    d.text((S - pad - int(inner * 0.06), pad + int(inner * 0.15)), "\u2211", font=f, fill="#f59e0b", anchor="rm")
    # 3x3 key grid
    g0 = pad + int(inner * 0.38); cell = (S - pad - g0) / 3; gap = cell * 0.14
    colors = ["#2b3a5c", "#2b3a5c", "#f59e0b", "#2b3a5c", "#2b3a5c", "#f59e0b", "#2b3a5c", "#2b3a5c", "#22c55e"]
    colw = inner / 3
    for i in range(9):
        r, c = divmod(i, 3)
        x0 = pad + c * colw + gap / 2; y0 = g0 + r * cell + gap / 2
        d.rounded_rectangle([x0, y0, x0 + colw - gap, y0 + cell - gap], radius=int(cell * 0.2), fill=colors[i])
    return img.resize((size, size), Image.LANCZOS)
icon(192, False).save(f"{out}/icon-192.png")
icon(512, False).save(f"{out}/icon-512.png")
icon(512, True).save(f"{out}/icon-maskable-512.png")
print("icons written to", out)
