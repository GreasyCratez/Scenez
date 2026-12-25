"""panel_paint.py - the print on Scenez's charcoal panel (3x screen pixels): a projection room. Ivory lettering, brass rules.

    python tools/panel_paint.py     writes tools/chassis/print_<page>.png
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
PANEL = (48, 43, 40)
INK = (236, 228, 208)
SOFT = (188, 176, 154)
BRASS = (196, 160, 100)
RULE = (112, 94, 66)
RED = (142, 40, 42)
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=INK, anchor="lm", track=0.0, kind="semi"):
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def rr(d, box, radius, **kw):
    d.rounded_rectangle([v * S for v in box], radius=radius * S, **{k: (int(round(v * S)) if k == "width" else v) for k, v in kw.items()})


def frame(d, box, title, tab_h, size):
    x0, y0, x1, y1 = box
    rr(d, box, 8, outline=RULE, width=1.4)
    f = font(size)
    w = sum(f.getlength(c) for c in title) / S + 1.8 * (len(title) - 1)
    rr(d, (x0, y0, x0 + w + 28, y0 + tab_h), 8, fill=BRASS)
    d.rectangle([x0 * S, (y0 + 10) * S, (x0 + 10) * S, (y0 + tab_h) * S], fill=BRASS)
    d.rectangle([(x0 + w + 18) * S, y0 * S, (x0 + w + 28) * S, (y0 + 10) * S], fill=BRASS)
    text(d, x0 + 14, y0 + tab_h / 2.0 - 0.5, title, size, (36, 28, 20), "lm", 1.8)


def scale(d, x, y, radius, bipolar, steps=0):
    r = radius * G.PPU
    n = steps if 2 <= steps <= 12 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2.0 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or 2 <= steps <= 12
        centre = bipolar and n % 2 == 1 and i == n // 2
        far = r + (10 if centre else 9 if major else 7)
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r + 3.5, far)]
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=INK if major else SOFT,
               width=int((3 if centre else 2 if major else 1.4) * S))


def ground():
    """a charcoal cloth-bound panel: an even fine grain, a soft warm pool of light from above"""
    rng = np.random.default_rng(7)
    h, w = G.H * S, G.W * S
    fine = np.asarray(Image.fromarray((rng.random((h // 2, w // 2)) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC), np.float32) - 127
    y, x = np.arange(h)[:, None] / S, np.arange(w)[None, :] / S
    pool = 9.0 * np.exp(-(((x - 640) / 620.0) ** 2 + ((y - 90) / 430.0) ** 2))
    v = fine * 0.035 + pool - 3
    im = np.array(PANEL, np.float32)[None, None] + v[..., None] * np.array([1, .95, .88], np.float32)
    return Image.fromarray(np.clip(im, 0, 255).astype(np.uint8))


def sprockets(d):
    """the film strip under the picture: a black band with sprocket holes, eight gates for the chord names"""
    x0, y0, x1, y1 = G.FRAMES[0][0] - 6, G.FRAMES[0][1] - 3, G.FRAMES[-1][2] + 6, G.FRAMES[0][3] + 3
    rr(d, (x0, y0, x1, y1), 5, fill=(16, 13, 12))
    for k in range(int((x1 - x0) // 22)):
        for y in (y0 + 3, y1 - 9):
            rr(d, (x0 + 7 + 22 * k, y, x0 + 18 + 22 * k, y + 6), 2, fill=(92, 82, 66))


def scene(im, d):
    gc_mark.stamp(im, 1118 * S, 8 * S, 130 * S, INK)
    text(d, 1183, 68, "SCENEZ", 30, INK, "mm", 5.0, "black")
    px0, py0, px1, py1 = G.PICTURE
    rr(d, (px0 - 6, py0 - 6, px1 + 6, py1 + 6), 8, fill=(20, 17, 15))
    sprockets(d)
    text(d, (G.BANK[0] + G.BANK[2]) / 2, 256, "CHORDS", 22, SOFT, "mm", 2.0)


def header(im, d, page):
    gc_mark.stamp(im, 46 * S, int((G.HEADER_Y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, INK)
    x = 164 + text(d, 164, G.HEADER_Y - 1, "SCENEZ", 31, INK, "lm", 6.0, "black") + 20
    d.line([x * S, (G.HEADER_Y - 14) * S, x * S, (G.HEADER_Y + 14) * S], fill=SOFT, width=int(1.4 * S))
    text(d, x + 20, G.HEADER_Y, G.SUBTITLE[page], 22, SOFT, "lm", 0.4, "medium")
    w = text(d, G.W - 60, G.HEADER_Y, page, 22, BRASS, "rm", 3.2)
    cx = G.W - 60 - w - 30
    d.ellipse([(cx - 11) * S, (G.HEADER_Y - 11) * S, (cx + 11) * S, (G.HEADER_Y + 11) * S], outline=BRASS, width=2 * S)      # a film reel
    for k in range(3):
        a = math.tau * k / 3 - math.pi / 2
        q, r = (cx + 5.5 * math.cos(a), G.HEADER_Y + 5.5 * math.sin(a)), 2.6
        d.ellipse([(q[0] - r) * S, (q[1] - r) * S, (q[0] + r) * S, (q[1] + r) * S], fill=BRASS)
    d.line([40 * S, 57 * S, (G.W - 40) * S, 57 * S], fill=RULE, width=int(1.2 * S))


def paint(page, base):
    im = base.copy()
    d = ImageDraw.Draw(im)
    small = page == "SCENE"
    if small:
        scene(im, d)
    else:
        header(im, d, page)
    for caption, box, _ in G.columns(page):
        frame(d, box, caption, 23 if small else G.TAB_H, 17 if small else 19)
    for i, cell in G.cells(page):
        pid = panel.params[i][0]
        p = G.parts(page, cell, pid)
        par = panel.params[i]
        radius = G.KNOB_SMALL[0] if small else G.KNOB_BIG[0]
        scale(d, p["knob"][0], p["knob"][1], radius, par[3] < 0 and i != 0, len(par[7]) if par[6] == "choice" else 0)
        text(d, p["name"][0], p["name"][1], G.short(i), 22, INK, "lm", 1.2 if small else 1.4)
    im.save(os.path.join(OUT, "print_%s.png" % page.lower()))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    base = ground()
    for page in G.PAGES:
        paint(page, base)
    print("print: %d pages" % len(G.PAGES))
