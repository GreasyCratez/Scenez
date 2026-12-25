"""art.py - the picture in the letterbox window (1072 x 232), painted by our own code.

A sky (one per mood, with its reflection in the water), a land of far mountains, mid hills and a near shore laid over it,
and one thing each sound layer lights: Pad the mountain rims, Bass the rings on the water, Air the mist, Place the lit
windows, Shimmer the stars. Each is a film strip of GLOWS frames, frame 0 empty.
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))

W, H = 1072, 232
HORIZON = 164
GLOWS = 3

# (top of sky, middle, at the horizon, sun or moon, its height as a fraction of the sky, its x, moon?)   one per mood, in order
SKIES = [
    ((74, 102, 148), (186, 154, 158), (244, 204, 160), (255, 232, 196), .68, .70, False),   # Sweet: peach morning
    ((62, 112, 160), (140, 176, 188), (246, 214, 154), (255, 240, 200), .72, .28, False),   # Hopeful: gold on blue
    ((84, 82, 124), (170, 128, 148), (232, 182, 166), (255, 222, 206), .74, .62, False),    # Tender: rose dusk
    ((48, 52, 100), (112, 100, 150), (184, 164, 196), (236, 232, 246), .34, .76, True),     # Dreamy: lilac moon
    ((24, 58, 98), (54, 122, 140), (162, 204, 184), (232, 248, 226), .40, .22, True),       # Wonder: teal dawn
    ((52, 76, 122), (168, 118, 106), (240, 168, 104), (255, 214, 150), .80, .50, False),    # Brave: amber
    ((40, 58, 98), (104, 106, 138), (206, 156, 134), (250, 206, 172), .84, .18, False),     # Longing: last light
    ((52, 68, 90), (90, 108, 128), (150, 162, 170), (214, 220, 224), .42, .66, False),      # Sad: overcast blue
    ((22, 42, 52), (52, 84, 88), (132, 142, 112), (206, 208, 164), .62, .84, False),        # Tense: green dusk
    ((18, 22, 40), (50, 40, 62), (130, 76, 76), (232, 170, 150), .72, .36, True),           # Ominous: ember horizon
    ((16, 26, 38), (42, 62, 76), (112, 136, 134), (222, 232, 214), .30, .58, True),         # Haunted: pale moon
    ((58, 62, 78), (138, 112, 92), (206, 168, 112), (244, 214, 156), .64, .12, False),      # Ancient: parchment dust
    ((60, 70, 116), (178, 116, 90), (232, 180, 112), (255, 228, 170), .76, .80, False),     # Desert: sand and indigo
    ((30, 38, 80), (92, 84, 122), (198, 168, 128), (255, 232, 180), .46, .50, False),       # Sacred: gold nave light
    ((12, 20, 44), (30, 52, 90), (84, 122, 148), (214, 232, 244), .24, .34, True),          # Weightless: deep night blue
    ((46, 70, 128), (188, 122, 112), (250, 196, 118), (255, 236, 180), .60, .50, False),    # Triumph: full sunrise
]


def lerp(a, b, t):
    return np.asarray(a, np.float32) * (1 - t)[..., None] + np.asarray(b, np.float32) * t[..., None]


def ridge(seed, base, height, rough, n=W, sharp=1.0):
    """a skyline: a few sines and a little midpoint jitter"""
    rng = np.random.default_rng(seed)
    x = np.arange(n, dtype=np.float32)
    y = np.zeros(n, np.float32)
    amp, period = 1.0, 420.0
    for _ in range(6):
        k = int(n / period) + 3
        knots = rng.random(k).astype(np.float32)
        pos = x / period
        i = pos.astype(int)
        t = pos - i
        t = t * t * (3 - 2 * t) if period > 40 else t
        y += amp * (knots[i] * (1 - t) + knots[i + 1] * t - 0.5)
        amp *= rough
        period *= 0.47
    y = (y - y.min()) / (y.max() - y.min() + 1e-6)
    return base - y ** sharp * height


FAR = ridge(4, HORIZON - 14, 108, 0.64, sharp=1.9)
MID = ridge(29, HORIZON + 3, 38, 0.42)


def sky(k):
    top, middle, low, orb, oy, ox, moon = SKIES[k]
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    # water mirrors the sky: the same colours, read upwards from the horizon
    my = np.where(yy < HORIZON, yy, HORIZON - (yy - HORIZON) * 1.9)
    t = np.clip(my / HORIZON, 0, 1)
    col = np.where((t < .55)[..., None], lerp(top, middle, np.clip(t / .55, 0, 1)), lerp(middle, low, np.clip((t - .55) / .45, 0, 1)))
    cx, cy = ox * W, oy * HORIZON
    d = np.hypot(xx - cx, my - cy)
    halo = np.exp(-(d / 130.0) ** 2) * (0.55 if not moon else 0.30)
    col += (np.asarray(orb, np.float32) - col) * halo[..., None]
    # long thin clouds, lit from below
    rng = np.random.default_rng(100 + k)
    cl = np.zeros((H, W), np.float32)
    for _ in range(9):
        a, b = rng.random() * W, 18 + rng.random() * 96
        lx, ly = 70 + rng.random() * 190, 2.0 + rng.random() * 4.5
        cl += np.exp(-(((xx - a) / lx) ** 2 + ((my - b) / ly) ** 2)) * (0.25 + 0.45 * rng.random())
    cl = np.clip(cl, 0, .65)
    tint = lerp(middle, orb, np.clip(my / HORIZON, 0, 1))
    col += (tint - col) * cl[..., None]
    # the orb itself
    r = 13.0 if moon else 19.0
    disc = np.clip(r + 0.5 - np.hypot(xx - cx, yy - cy), 0, 1) * (yy < FAR[None, :])
    col += (np.asarray(orb, np.float32) - col) * (disc * 0.96)[..., None]
    water = yy >= HORIZON
    # the water: darker, broken into streaks; the orb leaves a path on it
    shade = np.clip((yy - HORIZON) / (H - HORIZON), 0, 1)
    stream = np.asarray(Image.fromarray((rng.random((H // 2, W // 24)) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC), np.float32) / 255 - .5
    col = np.where(water[..., None], col * (0.74 - 0.34 * shade + 0.20 * stream)[..., None], col)
    path = np.exp(-((xx - cx) / (16 + 70 * shade)) ** 2) * np.clip(stream * 3.0, 0, 1) * water
    col += (np.asarray(orb, np.float32) - col) * (path * 0.75)[..., None]
    col += (rng.random((H, W)) - .5)[..., None] * 3.0
    return Image.fromarray(np.clip(col, 0, 255).astype(np.uint8), "RGB")


def shape(line, lo, colour, alpha):
    """everything between the line and `lo` as an anti-aliased layer"""
    yy = np.arange(H, dtype=np.float32)[:, None]
    cover = np.clip(yy - line[None, :] + 0.5, 0, 1) * (yy < lo)
    a = np.zeros((H, W, 4), np.float32)
    a[..., :3] = colour
    a[..., 3] = cover * alpha
    return a


def layer(a):
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")


def land():
    """the far range, the hills and the near shore, transparent wherever the sky or the water shows"""
    im = Image.new("RGBA", (W, H))
    far = shape(FAR, HORIZON, (46, 50, 72), 206)
    far[..., 3] *= np.clip(1.0 - 0.45 * (np.arange(H)[:, None] - FAR[None, :]) / 90.0, 0.45, 1)   # haze at its foot
    im.alpha_composite(layer(far))
    mid = shape(MID, HORIZON, (30, 32, 44), 238)
    im.alpha_composite(layer(mid))
    # pines along the mid hills, and their reflection
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(5)
    for x0 in (60, 210, 640, 905, 1010):
        for _ in range(16):
            x = x0 + rng.normal(0, 24)
            if not 2 <= x < W - 2:
                continue
            base, h = MID[int(x)] + 4, 8 + rng.random() * 15
            d.polygon([(x, base - h), (x - h * .24, base), (x + h * .24, base)], fill=(22, 24, 34, 244))
    top = np.asarray(im).astype(np.float32)
    mirror = top[HORIZON - 1:HORIZON - 1 - (H - HORIZON):-1].copy()
    mirror[..., 3] *= np.linspace(.42, .06, mirror.shape[0])[:, None]
    refl = np.zeros_like(top)
    refl[HORIZON:HORIZON + mirror.shape[0]] = mirror
    im.alpha_composite(layer(refl).filter(ImageFilter.GaussianBlur(1.1)))
    # the near shore: two dark points of land that frame the water
    left = np.where(np.arange(W) < 330, H - 40 * np.clip(1 - (np.arange(W) / 330.0) ** 2, 0, 1) + 3 * np.sin(np.arange(W) / 13.0), H + 5).astype(np.float32)
    u = np.clip((np.arange(W) - 800) / 272.0, 0, 1)
    right = np.where(np.arange(W) > 800, H - 30 * u ** 0.6 + 2 * np.sin(np.arange(W) / 9.0), H + 5).astype(np.float32)
    im.alpha_composite(layer(shape(np.minimum(left, right), H, (14, 14, 20), 255)))
    d = ImageDraw.Draw(im)
    for x0, n in ((40, 26), (1035, 20)):                                     # reeds
        for _ in range(n):
            x = x0 + rng.normal(0, 30)
            y = H - 16 - rng.random() * 18
            d.line([(x, H), (x + rng.normal(0, 5), y)], fill=(14, 14, 20, 255), width=2)
    d.line([(0, HORIZON), (W, HORIZON)], fill=(236, 226, 206, 46), width=1)
    return im


def strip(frames):
    w, h = frames[0].size
    out = Image.new("RGBA", (w, h * len(frames)))
    for i, f in enumerate(frames):
        out.paste(f, (0, i * h))
    return out


def scaled(im, k):
    a = np.asarray(im).astype(np.float32)
    a[..., 3] *= k
    return layer(a)


def faded(full):
    return strip([scaled(full, k / (GLOWS - 1)) for k in range(GLOWS)])


# every glow is (strip, x, y) inside the picture
def pad_glow():
    """light along the far mountains"""
    a = np.zeros((H, W, 4), np.float32)
    yy = np.arange(H, dtype=np.float32)[:, None]
    d = yy - FAR[None, :]
    edge = np.exp(-((d - 0.8) / 1.3) ** 2) * 230 + np.where(d > 0, np.exp(-d / 17.0) * 95, np.exp(d / 5.0) * 45)
    a[..., :3] = (255, 224, 178)
    a[..., 3] = np.clip(edge, 0, 235) * (yy < MID[None, :])
    box = (0, 56, W, 166)
    return faded(layer(a).crop(box)), box[0], box[1]


def bass_glow():
    """slow rings spreading on the water"""
    s = 3
    big = Image.new("RGBA", (W * s, (H - HORIZON) * s))
    d = ImageDraw.Draw(big)
    for cx, cy, n in ((536, 34, 5), (330, 18, 3), (770, 24, 3)):
        for k in range(1, n + 1):
            rx, ry = 34 * k, 6.2 * k
            d.ellipse([(cx - rx) * s, (cy - ry) * s, (cx + rx) * s, (cy + ry) * s], outline=(255, 214, 170, int(150 - 24 * k)), width=int(1.4 * s))
    full = big.resize((W, H - HORIZON), Image.LANCZOS)
    return faded(full), 0, HORIZON


def air_glow():
    """mist lying between the ranges"""
    top, h = 112, 76
    yy, xx = np.mgrid[0:h, 0:W].astype(np.float32)
    rng = np.random.default_rng(9)
    cover = np.zeros((h, W), np.float32)
    for _ in range(26):
        a, b = rng.random() * W, 26 + rng.random() * 30
        cover += np.exp(-(((xx - a) / (50 + rng.random() * 120)) ** 2 + ((yy - b) / (4 + rng.random() * 8)) ** 2)) * (.35 + .4 * rng.random())
    a = np.zeros((h, W, 4), np.float32)
    a[..., :3] = (226, 228, 232)
    a[..., 3] = np.clip(cover, 0, 1) * 96 * np.clip(np.minimum(yy, h - 1 - yy) / 12.0, 0, 1)
    return faded(layer(a)), 0, top


def place_glow():
    """lit windows on the hills, a lantern on the near shore, each with its reflection"""
    top, h = 112, H - 112
    im = Image.new("RGBA", (W, h))
    glow = Image.new("RGBA", (W, h))
    d, g = ImageDraw.Draw(im), ImageDraw.Draw(glow)
    rng = np.random.default_rng(17)
    lights = []
    for x0, n in ((150, 5), (430, 3), (720, 7), (955, 3)):
        for _ in range(n):
            x = int(x0 + rng.normal(0, 26))
            y = int(min(HORIZON - 5, MID[x] + 8 + rng.random() * 16)) - top
            lights.append((x, y, 1.6 + rng.random() * 1.2))
    for x, y, r in lights:
        g.ellipse([x - 9, y - 9, x + 9, y + 9], fill=(255, 176, 84, 130))
        d.rectangle([x - r, y - r, x + r, y + r + 1], fill=(255, 222, 150, 255))
        ry = 2 * (HORIZON - top) - y
        for k in range(5):
            if ry + k * 5 < h:
                d.line([(x - 4 + k % 2 * 2, ry + k * 5), (x + 4 - k % 2 * 2, ry + k * 5)], fill=(255, 200, 118, 190 - k * 32), width=2)
    lx, ly = 250, 200 - top
    g.ellipse([lx - 26, ly - 26, lx + 26, ly + 26], fill=(255, 166, 70, 150))
    d.line([(lx, ly + 4), (lx, h - 4)], fill=(14, 14, 20, 255), width=3)
    d.ellipse([lx - 4, ly - 5, lx + 4, ly + 5], fill=(255, 226, 150, 255))
    out = glow.filter(ImageFilter.GaussianBlur(5))
    out.alpha_composite(im)
    return faded(out), 0, top


def shimmer_glow():
    """stars: a few at first, then many, with a handful of sparkles"""
    h = 100
    frames = []
    rng = np.random.default_rng(23)
    stars = [(rng.random() * W, 4 + rng.random() ** 1.3 * (h - 10), rng.random()) for _ in range(150)]
    s = 3
    for f in range(GLOWS):
        big = Image.new("RGBA", (W * s, h * s))
        d = ImageDraw.Draw(big)
        for i, (x, y, q) in enumerate(stars[:int(len(stars) * f / (GLOWS - 1))]):
            r = 0.7 + 0.9 * q ** 3
            d.ellipse([(x - r) * s, (y - r) * s, (x + r) * s, (y + r) * s], fill=(255, 248, 232, int(120 + 135 * q)))
            if i % 17 == 3:
                L = 3 + 5 * q
                d.line([(x - L) * s, y * s, (x + L) * s, y * s], fill=(255, 246, 224, 170), width=s)
                d.line([x * s, (y - L) * s, x * s, (y + L) * s], fill=(255, 246, 224, 170), width=s)
        a = np.asarray(big.resize((W, h), Image.LANCZOS)).astype(np.float32)
        a[..., 3] *= np.clip((FAR[None, :] - 3 - np.arange(h)[:, None]) / 3.0, 0, 1)        # no stars in front of the mountains
        frames.append(layer(a))
    return strip(frames), 0, 0


def skies():
    """one finished view per mood: sky, land and the window's rounded corners"""
    ground = land()
    out = []
    for k in range(len(SKIES)):
        im = sky(k).convert("RGBA")
        im.alpha_composite(ground)
        out.append(corners(im))
    return strip([im.crop((0, 0, W, HORIZON)) for im in out]), strip([im.crop((0, HORIZON, W, H)) for im in out])


def corners(plate, radius=10):
    """the window's rounded corners belong to the land layer, which lies on top"""
    mask = Image.new("L", (W * 3, H * 3), 255)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, W * 3 - 1, H * 3 - 1], radius * 3, fill=0)
    out = Image.new("RGBA", (W, H), (20, 17, 15, 0))
    out.putalpha(mask.resize((W, H), Image.LANCZOS))
    plate.alpha_composite(out)
    return plate


def font(size):
    return ImageFont.truetype(os.path.join(HERE, "fonts", "TitilliumWeb-Bold.ttf"), size)


def now_strip(frames, steps):
    """the film strip's gates; frame k of the strip lights gate k (frame 0 none)"""
    x0, y0 = frames[0][0], frames[0][1] + 9
    w, h = frames[-1][2] - x0, frames[0][3] - 9 - y0
    out = []
    for k in range(steps):
        s = 3
        im = Image.new("RGBA", (w * s, h * s))
        d = ImageDraw.Draw(im)
        for n, (a, b, c, e) in enumerate(frames):
            lit = n + 1 == k
            d.rounded_rectangle([(a - x0 + 1) * s, (b + 9 - y0) * s, (c - x0 - 1) * s, (e - 9 - y0) * s - 1], 4 * s,
                                fill=(112, 84, 46, 255) if lit else (38, 32, 30, 255),
                                outline=(232, 196, 130, 255) if lit else (84, 72, 56, 255), width=(2 if lit else 1) * s)
        out.append(im.resize((w, h), Image.LANCZOS))
    return strip(out)


def press(w, h):
    im = Image.new("RGBA", (w, h))
    ImageDraw.Draw(im).rounded_rectangle([1, 9, w - 2, h - 10], 4, fill=(255, 236, 200, 60))
    return im


def key_words(w, h, words, down):
    s = 3
    im = Image.new("RGBA", (w * s, h * s))
    d = ImageDraw.Draw(im)
    if down:
        d.rounded_rectangle([2 * s, 2 * s, (w - 2) * s, (h - 2) * s], 8 * s, fill=(255, 226, 180, 70))
    d.text((w * s / 2, h * s / 2 + (2 * s if down else 0)), words, font=font(23 * s), fill=(246, 236, 214, 255), anchor="mm")
    return im.resize((w, h), Image.LANCZOS)


def lock_key(size, on):
    """a small padlock: open and quiet, or shut and brass"""
    s = 4
    im = Image.new("RGBA", (size * s, size * s))
    d = ImageDraw.Draw(im)
    box = [8 * s, 8 * s, (size - 8) * s, (size - 8) * s]
    d.rounded_rectangle(box, 9 * s, fill=(196, 160, 100, 255) if on else (30, 26, 24, 255),
                        outline=(232, 204, 150, 255) if on else (112, 94, 66, 255), width=int(1.6 * s))
    ink = (36, 28, 20, 255) if on else (188, 176, 154, 255)
    c, lift = size * s / 2, 0 if on else 4 * s
    d.arc([c - 8 * s, 18 * s - lift, c + 8 * s, 36 * s - lift], 180, 360, fill=ink, width=3 * s)
    d.line([(c - 8 * s + 1.4 * s, 27 * s - lift), (c - 8 * s + 1.4 * s, 33 * s - lift)], fill=ink, width=3 * s)
    d.line([(c + 8 * s - 1.4 * s, 27 * s - lift), (c + 8 * s - 1.4 * s, 33 * s if on else 28 * s - lift)], fill=ink, width=3 * s)
    d.rounded_rectangle([c - 13 * s, 31 * s, c + 13 * s, 48 * s], 3 * s, fill=ink)
    return im.resize((size, size), Image.LANCZOS)


def tile_art():
    """the Sounds mode tile: a dawn over the water"""
    im = sky(15).convert("RGBA")
    im.alpha_composite(land())
    for _, make in GLOW_MAKERS:
        s, x, y = make()
        fh = s.height // GLOWS
        im.alpha_composite(s.crop((0, (GLOWS - 1) * fh, s.width, GLOWS * fh)), (x, y))
    return im.crop((300, 0, 869, 232)).resize((1280, 521), Image.LANCZOS).convert("RGB")


GLOW_MAKERS = [("pad", pad_glow), ("bass", bass_glow), ("air", air_glow), ("place", place_glow), ("shimmer", shimmer_glow)]


if __name__ == "__main__":
    import sys
    out = sys.argv[1] if len(sys.argv) > 1 else "build"
    ground = land()
    sheet = Image.new("RGB", (W * 2, H * 4))
    for n, k in enumerate((0, 3, 6, 7, 9, 12, 14, 15)):
        im = sky(k).convert("RGBA")
        im.alpha_composite(ground)
        for _, make in GLOW_MAKERS:
            s, x, y = make()
            fh = s.height // GLOWS
            im.alpha_composite(s.crop((0, (GLOWS - 1) * fh, s.width, GLOWS * fh)), (x, y))
        sheet.paste(corners(im).convert("RGB"), (W * (n % 2), H * (n // 2)))
    sheet.save(out + "/art_sheet.png")
