#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The RSI-1 icon, drawn once and written out everywhere it is used. Needs Pillow; run it after changing the drawing.

A song as growth rings: a beep in the middle, and each version around it wavier than the last.
  web/icons/     icon.svg, icon-192.png, icon-512.png, maskable-512.png, apple-touch-icon.png
  firmware/gen/  rsi_icon.h, 96 x 96, 16 colours: the FM-1's loading screen"""
import math
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
BG, IN, CORE, SOFT, INK, NEW, SUN = "#092a1f", "#1f6148", "#092a1f", "#a9cdb3", "#e9f8dc", "#ff7a59", "#ffd24a"
# colour, radius, how deep the waves are, how many: in a square of 512 around its middle
RINGS = [(SOFT, 76, 0, 0), (INK, 128, 11, 6), (NEW, 188, 20, 12)]
LINE, DISC, DOT = 23, 232, 30


def ring(r, deep, n, steps=720):
    for i in range(steps + 1):
        a = 2 * math.pi * i / steps
        q = r + deep * math.sin(n * a)
        yield q * math.sin(a), -q * math.cos(a)


def draw(size, scale=1.0, round_corners=False):
    k = 4                                       # drawn four times as large, then made smaller: smooth edges
    s = size * k
    f = s / 512 * scale
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0) if round_corners else BG)
    d = ImageDraw.Draw(im)
    if round_corners:
        d.rounded_rectangle((0, 0, s - 1, s - 1), s * 0.22, fill=BG)

    def disc(x, y, r, c):
        d.ellipse((s / 2 + (x - r) * f, s / 2 + (y - r) * f, s / 2 + (x + r) * f, s / 2 + (y + r) * f), fill=c)
    disc(0, 0, DISC, IN)
    for c, r, deep, n in RINGS:
        for x, y in ring(r, deep, n, 2000):
            disc(x, y, LINE / 2, c)
    disc(0, 0, DOT, SUN)
    return im.resize((size, size), Image.LANCZOS)


def svg():
    out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512">', f'<rect width="512" height="512" rx="113" fill="{BG}"/>',
           '<g transform="translate(256 256)" fill="none" stroke-width="%d" stroke-linejoin="round">' % LINE, f'<circle r="{DISC}" fill="{IN}"/>']
    for c, r, deep, n in RINGS:
        if n:
            pts = "L".join(f"{x:.1f} {y:.1f}" for x, y in list(ring(r, deep, n, n * 16))[:-1])
            out.append(f'<path d="M{pts}Z" stroke="{c}"/>')
        else:
            out.append(f'<circle r="{r}" stroke="{c}"/>')
    out += [f'<circle r="{DOT}" fill="{SUN}"/>', "</g></svg>"]
    return "\n".join(out) + "\n"


def header(size=96):
    def mix(a, b, t):                           # the colours themselves, and steps between them for smooth edges
        return [round(int(a[i:i + 2], 16) * (1 - t) + int(b[i:i + 2], 16) * t) for i in (1, 3, 5)]
    pal = [mix(c, c, 0) for c in (BG, IN, SOFT, INK, NEW, SUN)] + [mix(BG, IN, .5)]
    pal += [mix(IN, c, t) for c in (NEW, INK) for t in (.25, .5, .75)] + [mix(IN, SOFT, .5), mix(IN, SUN, .35), mix(IN, SUN, .7)]
    im = draw(size, 1.08).convert("RGB")
    px = [min(range(16), key=lambda i: sum((a - b) ** 2 for a, b in zip(pal[i], c))) for c in im.getdata()]
    c565 = [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3 for r, g, b in pal]
    b = [px[i] << 4 | px[i + 1] for i in range(0, len(px), 2)]
    t = [f"/* made by tools/gen_icon.py: the icon, {size} x {size}, two pixels a byte, left one high */", f"#define ICON_W {size}u",
         "static const uint16_t ICON_PAL[16] = {" + ", ".join(f"0x{c:04X}" for c in c565) + "};",
         f"static const uint8_t ICON_PX[{len(b)}] = {{"]
    t += ["    " + ", ".join(str(v) for v in b[i:i + size // 2]) + "," for i in range(0, len(b), size // 2)]
    return "\n".join(t) + "\n};\n"


if __name__ == "__main__":
    ic = ROOT / "web/icons"
    ic.mkdir(exist_ok=True)
    (ic / "icon.svg").write_text(svg())
    for n in (192, 512):
        draw(n, round_corners=True).save(ic / f"icon-{n}.png")
    draw(512, 0.84).save(ic / "maskable-512.png")     # all of it inside the circle that every shape of icon keeps
    draw(180, 0.96).convert("RGB").save(ic / "apple-touch-icon.png")
    (ROOT / "firmware/gen/rsi_icon.h").write_text(header())
