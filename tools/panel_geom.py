"""panel_geom.py - where everything sits on Scenez's six pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py), the picture (art.py) and the skin (make_skin.py)
all read this one file, so the art, the hardware and the touch areas cannot drift apart.

SCENE is its own layout (picture, film strip, four compact columns); the other five pages are four columns of four.
Camera is orthographic, tilted TILT degrees: panel rectangles stay rectangles.
"""
import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
PANEL_Z = 0.42
CHEEK = 14
SWEEP = 270.0
CAP = 0.56

# ---- SCENE -----------------------------------------------------------------------------------------------------------
PICTURE = (24, 10, 1096, 242)                              # the letterbox window (1072 x 232)
FRAMES = [(24 + 134 * i, 250, 24 + 134 * i + 128, 316) for i in range(8)]     # the film strip
BANK = (1108, 270, 1258, 314)
SIDE_X = (1108, 1258)
NEW_KEY = (1112, 92, 1254, 162)
SHUFFLE_KEY = (1112, 172, 1254, 242)
S_TOP, S_BOT = 324, 624
S_ROW0, S_PITCH, S_CELL_H = 351, 68, 64
S_COLS = [(24 + 310 * c, 24 + 310 * c + 302) for c in range(4)]
LOCKED = {"pad": "lpad", "bass": "lbass", "air": "lair", "place": "lplace", "shimmer": "lshim"}

# ---- the other pages --------------------------------------------------------------------------------------------------
HEADER_Y = 32
COL_TOP, COL_BOT = 64, 620
TAB_H = 26
ROW0, PITCH, CELL_H = 98, 129, 124
COL_X0, COL_W, COL_GAP = 40, 296, 5

ACCENT = (196, 160, 100)                                   # brass
KNOB_BIG, KNOB_SMALL = (0.32, 0.36), (0.26, 0.28)          # radius, height (world units)

PAGES = [t[0] for t in panel.TABS]
SUBTITLE = {"LAYERS": "the five layers of the scene", "MOTION": "how the scene moves",
            "CHORDS": "how the progression is written and played", "SPACE": "the room it plays in",
            "KEYS": "what your hands do"}
PREFIX = ("Shimmer ", "Melody ", "Bass ", "Echo ", "Hall ")
NAMES = {"psound": "PAD", "bsound": "BASS", "asound": "AIR", "rsound": "PLACE", "ptone": "PAD", "btone": "BASS",
         "atone": "AIR", "rtone": "PLACE", "pmove": "PAD", "bmove": "BASS", "amove": "AIR", "rmove": "PLACE",
         "pspeed": "PAD", "bspeed": "BASS", "aspeed": "AIR", "rspeed": "PLACE", "psweep": "PAD", "bsweep": "BASS",
         "asweep": "AIR", "rsweep": "PLACE", "glide": "VOICE GLIDE", "moct": "OCTAVE", "velsense": "VELOCITY",
         "bend": "BEND", "more": "MORE SOUNDS", "mecho": "MELODY ECHO", "lowkeys": "LOW KEYS", "etime": "TIME", "repeats": "REPEATS", "space": "HALL", "bway": "WAY",
         "boct": "OCTAVE", "bglide": "GLIDE", "brhythm": "RHYTHM"}


def short(i):
    pid, name = panel.params[i][:2]
    if pid in NAMES:
        return NAMES[pid]
    for pre in PREFIX:
        if name.startswith(pre) and len(name) > len(pre):
            name = name[len(pre):]
            break
    return name.upper()


def cell_rect(page, c, r):
    if page == "SCENE":
        x0, x1 = S_COLS[c]
        y = S_ROW0 + S_PITCH * r
        return (x0, y, x1, y + S_CELL_H)
    x0 = COL_X0 + (COL_W + COL_GAP) * c
    return (x0 + 5, ROW0 + PITCH * r, x0 + COL_W - 5, ROW0 + PITCH * r + CELL_H)


def parts(page, cell, pid):
    x0, y0, x1, y1 = cell
    if page == "SCENE":
        lock = (x1 - 66, y0, x1 - 2, y0 + 64) if pid in LOCKED else None
        right = x1 - 74 if lock else x1 - 8
        return dict(knob=(x0 + 38, y0 + 32), name=(x0 + 76, y0 + 14), window=(x0 + 74, y0 + 28, right, y0 + 62), lock=lock)
    return dict(knob=(x0 + 50, y0 + 66), name=(x0 + 104, y0 + 36), window=(x0 + 100, y0 + 56, x1 - 9, y0 + 98), lock=None)


def columns(page):
    """[(caption, frame, [(parameter, cell)])]"""
    out = []
    for c, (caption, ids) in enumerate(panel.pages[page]):
        if page == "SCENE":
            x0, x1 = S_COLS[c]
            frame = (x0 - 2, S_TOP, x1 + 2, S_BOT)
        else:
            x0 = COL_X0 + (COL_W + COL_GAP) * c
            frame = (x0, COL_TOP, x0 + COL_W, COL_BOT)
        out.append((caption, frame, [(i, cell_rect(page, c, r)) for r, i in enumerate(ids)]))
    return out


def cells(page):
    return [q for _, _, col in columns(page) for q in col]
