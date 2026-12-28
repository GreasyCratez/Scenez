"""Scenez's skin: the live picture and the controls over the six Blender plates.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview
"""
import argparse
import json
import os
import sys
from pathlib import Path
from PIL import Image, ImageDraw

here = Path(__file__).resolve().parent
sdk = Path(os.getenv("MPC_SDK", here.parents[2]))
sys.path.insert(0, str(sdk / "tools"))
from gen_ui import (  # noqa: E402
    Obj, obj, entry, component_definition as comp, action,
    knob_filmstrip_data, overlay_component, knob_overlay_data, dump_json,
)
import art, panel  # noqa: E402
import panel_geom as G  # noqa: E402
from knob_indent_line import indent_line_strip  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("params", type=Path)
ap.add_argument("out", type=Path)
ap.add_argument("--preview", type=Path, required=True)
args = ap.parse_args()
for path in (args.out, args.preview):
    path.mkdir(parents=True, exist_ok=True)

P = json.loads(args.params.read_text(encoding="utf-8"))["params"]
assert len(P) == len(panel.params) and all(p["name"] == q[1] for p, q in zip(P, panel.params)), \
    "panel.py and build/params.json disagree"

ID = panel.ID
CHASSIS = here / "chassis"
PTR = json.loads((CHASSIS / "pointer.json").read_text(encoding="utf-8"))

WARM = (238, 230, 210)
FOCUS = (196, 160, 100)
KNOB_BOX = 72
KNOB_SMALL_BOX = 52
POINTER_FRAMES = 101
VALUE_SIZE = 28

# what the previews show in the places the plugin fills in while it plays: real values, written by build/probe show
show_file = here.parent / "build/show.json"
LIVE = {int(k): v for k, v in json.loads(show_file.read_text(encoding="utf-8")).items()} if show_file.exists() else {}
SHOW = {i: v[0] for i, v in LIVE.items() if panel.LIVE0 <= i < panel.LIVE_END}
TEXT = {i: v[1] for i, v in LIVE.items() if panel.LIVE0 <= i < panel.LIVE_END}


def handle(i): return "Parameter %d" % i
def rect(*v): return " ".join(str(int(round(x))) for x in v)
def argb(c): return "ff%02x%02x%02x" % tuple(c[:3])
def norm(i): return SHOW.get(i, P[i]["default"])


assets = {}
defs = {"knob overlay": overlay_component("KnobOverlay", knob_overlay_data(False), "ff1c1a18")}
PTR_SMALL = json.loads((CHASSIS / "pointer_small.json").read_text(encoding="utf-8"))
tabs, links, touch = [], [], []
ACTS = [
    action("Mouse Down", "Q-Link", "Data", ""),
    action("Double Click", "Show Overlay", "Data", "knob overlay"),
    action("Enter Pressed", "Show Overlay", "Data", "knob overlay"),
]


def asset(name, make):
    if name not in assets:
        assets[name] = make()
    return name


def frame_of(name, frames, v):
    im = assets[name]
    h = im.height // frames
    f = min(frames - 1, max(0, int(round(v * (frames - 1)))))
    return im.crop((0, f * h, im.width, (f + 1) * h))


def shown(i):
    return TEXT.get(i, P[i]["display"])


def value_label(col, size, just="left"):
    return obj(
        ("version", 1),
        ("textStyle", obj(
            ("version", 1),
            ("font", obj(("version", 1), ("name", "Titillium Web"), ("style", "SemiBold"), ("height", float(size)))),
            ("colour", argb(col)),
            ("justification", just + " verticallyCentred"),
            ("case", "Original"),
        )),
        ("type", "Value"),
        ("handleName", "Data"),
    )


def focus(w, h, col):
    return entry(
        "focus", "Focus",
        obj(("version", 1), ("backgroundColour", "10ffffff"), ("outlineColour", argb(col)),
            ("backgroundInset", 1.0), ("outlineThickness", 2.0)),
        rect(0, 0, w, h), "No", "Show", "WhenFocussed",
    )


def film(file, frames, animated=False):
    pairs = [("version", 2), ("imageType", "FilmStrip"), ("colour", "0"),
             ("image", file), ("numFrames", frames), ("handleName", "Data")]
    if animated:
        pairs.append(("animated", True))
    return Obj(pairs)


def light(name, file, frames, i, x, y, lo, hi):
    """a film strip that is only there while its parameter is between lo and hi"""
    im = assets[file]
    w, h = im.width, im.height // frames
    e = entry(name, "Image", film(file, frames), rect(x, y, w, h), "No", "Hide", "Always",
              remap=[("Data", handle(i))], invalidating=["RangedEnabling/%d/%d/%d/%s" % (lo, hi, frames, handle(i))])
    kids.append(e)
    if round(norm(i) * (frames - 1)) >= lo:
        spot = frame_of(file, frames, norm(i))
        whole = Image.new("RGBA", fg.size)
        whole.paste(spot, (int(x), int(y)))
        fg.alpha_composite(whole)


def picture(name, file, frames, i, x, y):
    im = assets[file]
    w, h = im.width, im.height // frames
    kids.append(entry(name, "Image", film(file, frames), rect(x, y, w, h), "No", "Show", "Always",
                      remap=[("Data", handle(i))]))
    fg.alpha_composite(frame_of(file, frames, norm(i)), (int(x), int(y)))


def pointer_strip(small):
    size, ptr = (KNOB_SMALL_BOX, PTR_SMALL) if small else (KNOB_BOX, PTR)
    c = size / 2.0
    return indent_line_strip(
        size, POINTER_FRAMES, (c, c + ptr["dy"]), (ptr["rx"], 0), (0, -ptr["ry"]),
        sweep=G.SWEEP, rho=(0.16, 0.95), width=0.20, depth=1.0, paint=(74, 52, 30),
    )


def live_text(x, y, w, h, s, size, col, just="left"):
    at = {"left": (x, "lm"), "horizontallyCentred": (x + w / 2.0, "mm"), "right": (x + w, "rm")}[just]
    ImageDraw.Draw(fg).text((at[0], y + h / 2.0), s, font=art.font(int(round(size * 0.72))), fill=col, anchor=at[1])


def label(i, x, y, w, h, size, col=WARM, just="left"):
    kids.append(entry(P[i]["name"], "Label", value_label(col, size, just), rect(x, y, w, h), "No", "Show", "Always", remap=[("Data", handle(i))]))
    live_text(x, y, w, h, shown(i), size, col, just)


def cell(page, i, q, col):
    x0, y0, x1, y1 = q
    pid = panel.params[i][0]
    small = page == "SCENE"
    p = G.parts(page, q, pid)
    if p["lock"]:
        x1 = p["lock"][0] - 2
    w, h = x1 - x0, y1 - y0
    kx, ky = p["knob"]
    wx0, wy0, wx1, wy1 = p["window"]
    size = 24 if small else VALUE_SIZE
    box = KNOB_SMALL_BOX if small else KNOB_BOX
    file = asset("pointer_small.png" if small else "pointer.png", lambda: pointer_strip(small))
    text_w = wx1 - wx0 - 12
    key = "cell %d %d %d" % (w, h, text_w)
    if key not in defs:
        defs[key] = comp(
            ACTS,
            [
                focus(w, h, FOCUS),
                entry("knob", "Knob", knob_filmstrip_data(file, POINTER_FRAMES),
                      rect(kx - x0 - box / 2, ky - y0 - box / 2, box, box), "No", "Show", "Always"),
                entry("value", "Label", value_label(col, size), rect(wx0 - x0 + 7, wy0 - y0, text_w, wy1 - wy0), "No", "Show", "Always"),
            ],
            "00000000",
        )
    kids.append(entry(P[i]["name"], key, obj(("version", 1), ("handleName", "Data")),
                      rect(x0, y0, w, h), "Yes", "Hide", "Always", remap=[("Data", handle(i))]))
    touch.append((len(tabs), P[i]["name"], x0, y0, w, h))
    live_text(wx0 + 7, wy0, text_w, wy1 - wy0, shown(i), size, col)
    fg.alpha_composite(frame_of(file, POINTER_FRAMES, norm(i)), (int(kx - box / 2), int(ky - box / 2)))
    if p["lock"]:
        lx0, ly0, lx1, ly1 = p["lock"]
        lock = ID[G.LOCKED[pid]]
        button(P[lock]["name"], P[lock]["name"], ("lock.png", lambda: art.lock_key(64, False)),
               ("lock_on.png", lambda: art.lock_key(64, True)), lock, lx0, ly0, 64, 64)


def begin(name):
    global bg, fg, kids
    bg = Image.open(CHASSIS / ("plate_%s.png" % name.lower())).convert("RGBA")
    assert bg.size == (G.W, G.H)
    fg = Image.new("RGBA", bg.size)
    kids = []


def qmap(groups):
    q = {13 + c - 4 * r: v for c, col in enumerate(groups) for r, v in enumerate(col)}
    return Obj(("Q-Link %d" % n, q.get(n, -1)) for n in range(1, 17))


def finish(name, groups, boxes):
    num = len(tabs)
    _, key, sub = panel.TABS[num]
    assert panel.TABS[num][0] == name
    file = "page_%d.png" % num
    assets[file] = bg.convert("RGB")
    tabs.append(obj(
        ("version", 1),
        ("tabName", name),
        ("fnKeyIndex", key),
        ("fnKeySubIndex", sub),
        ("componentDefinition", comp([], kids, "ff302b28", bg_image=file)),
        ("qlinkBoundsData", boxes),
    ))
    links.append(obj(("Tab", key + 1), ("SubTab", sub + 1), ("Bank Direction", "Column"), ("Q-Links", qmap(groups))))
    im = bg.copy()
    im.alpha_composite(fg)
    im.convert("RGB").save(args.preview / ("%d-%s.png" % (num + 1, name)))
    if not boxes:
        return
    d = ImageDraw.Draw(im)
    for b in boxes:
        x, y, w, h = map(int, b.split())
        d.rounded_rectangle((x, y, x + w, y + h), 6, outline=(220, 60, 30), width=2)
    im.convert("RGB").save(args.preview / ("%d-%s (Q-Link frames).png" % (num + 1, name)))


def button(name, key, off, on, i, x, y, w, h, button_id=1, group=1):
    up, down = asset(off[0], off[1]), asset(on[0], on[1])
    data = obj(("version", 2), ("onImage", down), ("offImage", up), ("buttonId", button_id), ("numButtonsInGroup", group),
               ("handleName", "Data"), ("gestureBehaviour", "Instant"))
    defs[key] = comp([], [entry("button", "Button", data, rect(0, 0, w, h), "No", "Show", "Always")], "00000000")
    kids.append(entry(name, key, obj(("version", 1), ("handleName", "Data")), rect(x, y, w, h), "Yes", "Hide", "Always", remap=[("Data", handle(i))]))
    touch.append((len(tabs), name, x, y, w, h))
    fg.alpha_composite(assets[down if (group > 1 and round(norm(i) * (group - 1)) == button_id) or (group == 1 and norm(i) >= .5) else up], (int(x), int(y)))


def scene_picture():
    """the letterbox window, the film strip of coming chords and the keys beside them"""
    px0, py0, px1, py1 = G.PICTURE
    above, below = art.skies()                                   # two strips: each stays a modest size in memory
    picture("sky", asset("sky.png", lambda: above), len(art.SKIES), ID["mood"], px0, py0)
    picture("water", asset("water.png", lambda: below), len(art.SKIES), ID["mood"], px0, py0 + art.HORIZON)
    for word, make in art.GLOW_MAKERS:
        made = make()
        picture(word + " light", asset("glow_%s.png" % word, lambda: made[0]), art.GLOWS, ID["g" + word.replace("shimmer", "shim")], px0 + made[1], py0 + made[2])
    label(ID["mood"], px0 + 16, py1 - 36, 200, 32, 30, (246, 238, 220))
    label(ID["playkey"], px1 - 126, py1 - 34, 110, 30, 28, (246, 238, 220), "right")
    fx0, fy0 = G.FRAMES[0][:2]
    fw, fh = G.FRAMES[0][2] - fx0, G.FRAMES[0][3] - fy0
    span = G.FRAMES[-1][2] - fx0
    picture("now playing", asset("now.png", lambda: art.now_strip(G.FRAMES, 9)), 9, ID["now"], fx0, fy0 + 9)
    for k, (x0, y0, x1, y1) in enumerate(G.FRAMES):                 # the name first, the touch area over it
        label(ID["frame%d" % (k + 1)], x0 + 2, y0, fw - 4, fh, 24, (240, 232, 214), "horizontallyCentred")
        button("frame %d" % (k + 1), "frame %d" % (k + 1), ("none.png", lambda: Image.new("RGBA", (fw, fh))),
               ("press.png", lambda: art.press(fw, fh)), ID["jump"], x0, y0, fw, fh, k + 1, 9)
    x0, y0, x1, y1 = G.BANK
    label(ID["bank"], x0 + 6, y0 + 4, x1 - x0 - 12, y1 - y0 - 4, 24, WARM, "horizontallyCentred")
    for pid, q, words in (("newscene", G.NEW_KEY, "NEW SCENE"), ("shuffle", G.SHUFFLE_KEY, "SHUFFLE")):
        x0, y0, x1, y1 = q
        w, h = x1 - x0, y1 - y0
        button(P[ID[pid]]["name"], pid, (pid + ".png", lambda: art.key_words(w, h, words, False)),
               (pid + "_on.png", lambda: art.key_words(w, h, words, True)), ID[pid], x0, y0, w, h)


def build_page(name):
    begin(name)
    if name == "SCENE":
        scene_picture()
    groups, boxes = [], []
    for caption, (fx0, fy0, fx1, fy1), col in G.columns(name):
        for i, q in col:
            cell(name, i, q, WARM)
        groups.append([i for i, _ in col])
        top, bottom = col[0][1][1], col[-1][1][3]
        boxes.append(rect(fx0, top - 3, fx1 - fx0, bottom - top + 6))
    finish(name, groups, boxes)


for name in G.PAGES:
    build_page(name)
PROGRAM_MODE = [ids for _, ids in panel.pages["SCENE"]]
# Overlap & completeness checks
for a in range(len(touch)):
    for b in range(a + 1, len(touch)):
        ta, na, ax, ay, aw, ah = touch[a]
        tb, nb, bx, by, bw, bh = touch[b]
        if ta == tb and ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah:
            sys.exit("touch areas overlap on page %d: %s / %s" % (ta + 1, na, nb))

placed = {n for _, n, *_ in touch}
missing = [p[1] for i, p in enumerate(panel.params) if not panel.LIVE0 <= i < panel.LIVE_END and p[1] not in placed and p[0] != "jump"]
assert not missing, "not on any page: %s" % missing
assert len(tabs) == len(panel.TABS)

total = 0
for name, im in assets.items():
    im.save(args.out / name, optimize=True)
    if not name.startswith("page_"):
        total += im.width * im.height * 4
print("skin: %d images, strips unpack to %.1f MB (pages %.1f MB)" %
      (len(assets), total / 1e6, len(tabs) * 1280 * 628 * 4 / 1e6))

strings = [obj(("key", handle(p["index"])), ("value", p["choices"]))
           for p in P if p["choices"] and panel.params[p["index"]][6] == "choice"]
info = obj(("version", 1), ("type", "CompleteDescription"))
tui = obj(
    ("version", 1),
    ("componentDefinitions", obj(
        ("version", 2),
        ("importFiles", []),
        ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs.items()]),
    )),
    ("replacementStrings", strings),
    ("info", info),
    ("tabs", tabs),
)
q = obj(
    ("version", 4),
    ("info", info),
    ("Screen Mode Q-Links", obj(("version", 4), ("map", links))),
    ("Program Mode Q-Links", qmap([[k if isinstance(k, int) else ID[k] for k in col] for col in PROGRAM_MODE])),
)
for fn, data in (("TUI", obj(("pageData", tui))), ("Q-Links", q)):
    (args.out / (fn + ".json")).write_text(dump_json(data) + "\n", encoding="utf-8")
