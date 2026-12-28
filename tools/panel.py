"""One ordered contract for Scenez: the parameter list (order and ids are permanent once released), which page and Q-Link
column each parameter is on, and src/sz_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/sz_params.h and refreshes plugin.json
"""
import json
import pathlib

VERSION = "0.2.0"
UID = "Scnz"
DESCRIPTION = (
    "Mood soundscape synth. Pick one of 16 moods and a key and it writes the chord progression, voice-leads it and plays a "
    "landscape of five layers: pad, bass, air, place and shimmer. Hold a key to play a scene, loop it or let it evolve, "
    "find it again by its seed, tap a chord on the film strip to jump there. White keys can play the mood's chords, and "
    "the upper keys play a melody that always fits, on 42 sounds from piano and harp to guitars and drums."
)
root = pathlib.Path(__file__).resolve().parents[1]

MOODS = ["Sweet", "Hopeful", "Tender", "Dreamy", "Wonder", "Brave", "Longing", "Sad", "Tense", "Ominous", "Haunted",
         "Ancient", "Desert", "Sacred", "Weightless", "Triumph"]
NOTES = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
DURATIONS = ["1/2 Bar", "1 Bar", "2 Bars", "3 Bars", "4 Bars", "6 Bars", "8 Bars"]
MODES = ["Loop", "Evolve"]
PADS = ["Silk Strings", "Super Cloud", "Choir Ah", "Choir Oo", "Tape Strings", "Bowed Glass", "Glass Organ", "Felt Warmth",
        "Soft Square", "Reed Winds", "Crystal Air", "Deep Cello"]
BASSES = ["Sub", "Round", "Warm Saw", "Reese", "Soft Square", "Bowed Bass", "Organ Pedal", "Felt Bass", "Dark Pluck",
          "Fifth Drone", "Growl", "Hollow"]
AIRS = ["Wind", "High Wind", "Breath", "Vinyl Dust", "Rain", "Drizzle", "Sea Wash", "Room Hush", "Tape Hiss", "Camp Fire",
        "Leaves", "Night Air"]
PLACES = ["Far Bells", "Temple Bowls", "Low Drone", "Fifth Drone", "Grain Cloud", "Grain Octaves", "Distant Choir",
          "Wind Chimes", "Whale Song", "Night Crickets", "Deep Pulse", "Harp Echoes"]
SHIMMERS = ["Glass Pings", "Music Box", "Starlight", "Water Drops", "High Bells", "Harmonics", "Soft Marimba", "Crystal",
            "Chime Cascade", "Rising Arp", "Breath Notes", "Bow Sparks"]
MELODIES = ["Felt Keys", "Glass Bell", "Breath Flute", "Bowed Solo", "Soft Voice", "Music Box"]
# 0.2.0. A list of its own: a released list may never grow. "Off" = Melody Sound plays, as before. The same order as src/sz_more.h.
MORE = ["Off", "Grand Piano", "Old Upright", "Electric Piano", "Bell Piano", "Harpsichord", "Church Organ",
        "Saw Lead", "Square Lead", "Soft Lead", "Synth Pluck", "Synth Brass", "Whistle",
        "Harp", "Nylon Guitar", "Steel Guitar", "Clean Electric", "Driven Guitar", "Koto",
        "Xylophone", "Marimba", "Vibraphone", "Glockenspiel", "Tubular Bells", "Steel Drum",
        "Thumb Piano", "Violin", "String Section", "Low Cello", "Pizzicato", "Clarinet",
        "Oboe", "Pan Flute", "Tom Drums", "Hand Drums", "Kettle Drum", "Drum Kit"]
SPEEDS = ["1/2 Bar", "1 Bar", "2 Bars", "4 Bars", "8 Bars", "16 Bars", "32 Bars"]
RATES = ["Rare", "Sparse", "Calm", "Steady", "Busy", "Shower"]
PHRASES = ["2 Chords", "4 Chords", "8 Chords"]
BMOVES = ["Mood's Way", "Roots", "Smooth", "Pedal", "Walking"]
BRHYTHMS = ["Held", "Half Time", "Pulse", "Swing"]
MIXES = ["Neutral", "Dreamy", "Warm", "Edgy", "Distant"]
ETIMES = ["1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/4 D", "1/2", "1/2 D"]
KEYS = ["Auto", "Hold", "Chord", "Free"]
LOWS = ["Scene Chords", "Degrees"]
SNAPS = ["Mood", "Chord", "Off"]
WHEELS = ["Off", "Motion", "Bright", "Shimmer", "Space"]
PRESS = ["Off", "Bright", "Motion", "Swell", "Shimmer"]

pages = {}      # page -> list of columns, each (caption, [parameter indices])
params = []     # (id, name, default, lo, hi, unit, kind, choices, decimals)
refs = []


def page(label):
    global cols
    cols = pages.setdefault(label, [])


def col(caption):
    global slots
    slots = []
    cols.append((caption, slots))


def ref(id):
    refs.append((slots, len(slots), id))
    slots.append(None)


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    slots.append(len(params))
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, opts.index(index) if isinstance(index, str) else index, 0, len(opts) - 1, "", "choice", opts, 0)


page("FIRST")
col("")
add("volume", "Volume", -8.0, -40.0, 6.0, "dB", dec=1)     # parameter 0: the MPC nudges it on every load

page("SCENE")
col("MOOD")
choice("mood", "Mood", MOODS, "Sweet")
choice("root", "Root", NOTES)
add("variation", "Variation", 5, 1, 7, "", "int")
add("complexity", "Complexity", 4, 2, 4, "", "int")
col("TIME")
choice("duration", "Duration", DURATIONS, "1 Bar")
choice("mode", "Mode", MODES)
add("length", "Length", 8, 2, 16, "", "int")
add("seed", "Seed", 1, 1, 999, "", "int")
col("LAYERS")
add("pad", "Pad", 75)
add("bass", "Bass", 60)
add("air", "Air", 40)
add("place", "Place", 45)
col("FEEL")
add("shimmer", "Shimmer", 45)
add("bright", "Bright", 55)
add("motion", "Motion", 40)
add("space", "Space", 50)

page("LAYERS")
col("SOUND")
choice("psound", "Pad Sound", PADS)
choice("bsound", "Bass Sound", BASSES, "Round")
choice("asound", "Air Sound", AIRS)
choice("rsound", "Place Sound", PLACES)
col("LEVEL")
ref("pad")
ref("bass")
ref("air")
ref("place")
col("TONE")
add("ptone", "Pad Tone", 55)
add("btone", "Bass Tone", 35)
add("atone", "Air Tone", 55)
add("rtone", "Place Tone", 55)
col("MOVE")
add("pmove", "Pad Move", 40)
add("bmove", "Bass Move Amt", 15)
add("amove", "Air Move", 35)
add("rmove", "Place Move", 30)

page("MOTION")
col("SPEED")
choice("pspeed", "Pad Speed", SPEEDS, "4 Bars")
choice("bspeed", "Bass Speed", SPEEDS, "8 Bars")
choice("aspeed", "Air Speed", SPEEDS, "2 Bars")
choice("rspeed", "Place Speed", SPEEDS, "8 Bars")
col("SWEEP")
add("psweep", "Pad Sweep", 15)
add("bsweep", "Bass Sweep", 0)
add("asweep", "Air Sweep", 20)
add("rsweep", "Place Sweep", 20)
col("SHIMMER")
choice("ssound", "Shimmer Sound", SHIMMERS)
choice("srate", "Shimmer Rate", RATES, "Calm")
add("stone", "Shimmer Tone", 55)
add("sspread", "Shimmer Spread", 60)
col("BREATH")
add("swell", "Swell", 30)
add("drift", "Drift", 20)
add("gust", "Gust", 45)
add("pulse", "Pulse", 0)

page("CHORDS")
col("PATH")
choice("phrase", "Phrase", PHRASES, "4 Chords")
add("home", "Home", 70)
add("surprise", "Surprise", 15)
add("colour", "Colour", 40)
col("VOICES")
add("spread", "Spread", 50)
add("register", "Register", 0, -1, 1, "", "int")
add("glide", "Voice Glide", 0, 0, 1000, "ms")
add("suspend", "Suspend", 30)
col("TOUCH")
add("attack", "Attack", 0.6, 0.01, 8.0, "s", "log", dec=2)
add("release", "Release", 3.0, 0.1, 15.0, "s", "log", dec=1)
add("strum", "Strum", 40, 0, 600, "ms")
add("loose", "Loose", 25)
col("BASSLINE")
choice("bway", "Bass Way", BMOVES)
add("boct", "Bass Octave", 0, -1, 1, "", "int")
add("bglide", "Bass Glide", 60, 0, 800, "ms")
choice("brhythm", "Bass Rhythm", BRHYTHMS)

page("SPACE")
col("MIX")
choice("mixtype", "Mix Type", MIXES)
add("drive", "Drive", 10)
add("smooth", "Smooth", 20)
add("width", "Width", 100, 0, 150)
col("ECHO")
add("echo", "Echo", 20)
choice("etime", "Echo Time", ETIMES, "1/4 D")
add("repeats", "Repeats", 45, 0, 95)
add("etone", "Echo Tone", 45)
col("HALL")
ref("space")
add("size", "Hall Size", 70)
add("damp", "Hall Damp", 40)
add("dream", "Dream", 20)
col("OUT")
ref("volume")
add("lowcut", "Low Cut", 28, 20, 400, "Hz", "log")
add("chorus", "Chorus", 20)
add("wow", "Wow", 8)

page("KEYS")
col("PLAY")
choice("keys", "Keys", KEYS, "Hold")
choice("lowkeys", "Low Keys", LOWS)
add("split", "Split", 60, 48, 84, "", "int")
choice("snap", "Snap", SNAPS)
col("MELODY")
choice("msound", "Melody Sound", MELODIES)
ref("more")
add("mlevel", "Melody Level", 70)
add("moct", "Melody Octave", 0, -2, 2, "", "int")
# Melody Echo: its place in the list is permanent; on the panel it is in the last column
slots = []
add("mecho", "Melody Echo", 35)
col("SHAPE")
add("mattack", "Melody Attack", 0.005, 0.003, 4.0, "s", "log", dec=2)
add("mrelease", "Melody Release", 1.2, 0.03, 10.0, "s", "log", dec=2)
add("mglide", "Melody Glide", 0, 0, 1000, "ms")
add("velsense", "Velocity", 60)
col("HANDS & ECHO")
add("bend", "Bend Range", 2, 0, 12, "st", "int")
choice("wheel", "Wheel", WHEELS, "Motion")
choice("press", "Pressure", PRESS, "Bright")
ref("mecho")

# ---- touch only -----------------------------------------------------------------------------------------------------
page("TOUCH")
col("KEYS")
add("newscene", "New Scene", 0, 0, 1, "", "bool")
add("shuffle", "Shuffle", 0, 0, 1, "", "bool")
add("lpad", "Lock Pad", 0, 0, 1, "", "bool")
add("lbass", "Lock Bass", 0, 0, 1, "", "bool")
add("lair", "Lock Air", 0, 0, 1, "", "bool")
add("lplace", "Lock Place", 0, 0, 1, "", "bool")
add("lshim", "Lock Shimmer", 0, 0, 1, "", "bool")
choice("jump", "Jump", ["-", "1", "2", "3", "4", "5", "6", "7", "8"])

# ---- written by the plugin, shown by the skin -------------------------------------------------------------------------
NAME_CODES = 1 + 12 * 12 * 12 * 4 * 3
for n in range(8):
    add("frame%d" % (n + 1), "Frame %d" % (n + 1), 0, 0, NAME_CODES - 1, "", "int")
choice("playkey", "Playing Key", NOTES)
add("now", "Now", 0, 0, 8, "", "int")
add("bank", "Frame Bank", 0, 0, 1000000, "", "int")
for layer in ("pad", "bass", "air", "place", "shim"):
    add("g" + layer, "Glow " + layer.capitalize(), 0, 0, 2, "", "int")

slots = []
# ---- appended after the first release: only ever add below this line ------------------------------------------------------
LIVE_END = len(params)
choice("more", "More Melody", MORE)                         # 0.2.0

ID = {p[0]: i for i, p in enumerate(params)}
assert len(ID) == len(params), "duplicate id"
assert len({p[1] for p in params}) == len(params), "duplicate name: %s" % [p[1] for p in params if [q[1] for q in params].count(p[1]) > 1]
for lst, pos, pid in refs:
    lst[pos] = ID[pid]
TOUCH0 = ID["newscene"]      # below this: sound parameters, all on the knob pages
LIVE0 = ID["frame1"]         # from here: displays the plugin writes
assert params[0][0] == "volume"
TABS = [("SCENE", 0, 0), ("LAYERS", 1, 0), ("MOTION", 2, 0), ("CHORDS", 3, 0), ("SPACE", 4, 0), ("KEYS", 5, 0)]


def generate():
    pj = root / "plugin.json"
    p = json.loads(pj.read_text(encoding="utf-8")) if pj.exists() else {}
    p.update(name="Scenez", manufacturer="GreasyCratez", author="GreasyCratez", version=VERSION, kind="instrument", uid=UID, numInputs=0, numOutputs=2,
             category="Synth", license="MIT", file32="VST/scenez-arm32.so", file64="VST/scenez-arm64.so",
             url="https://greasy.wtf", description=DESCRIPTION)
    p.setdefault("sdk-version", "1.2")
    p.setdefault("format", "vst2")
    pj.write_text(json.dumps(p, indent=2) + "\n", encoding="utf-8")
    consts = dict(kTouch0="k" + params[TOUCH0][0], kLive0="k" + params[LIVE0][0], kLiveEnd="k" + params[LIVE_END - 1][0] + " + 1", kShuffled=5)
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace sz {",
           "enum Param { " + ", ".join("k" + a[0] for a in params) + ", Count };",
           "constexpr int " + ", ".join("%s = %s" % kv for kv in consts.items()) + ";",
           "static const char* const kUnit[] = { " + ", ".join(json.dumps(a[5]) for a in params) + " };",
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (pid, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        if k == "choice":
            src.append('    case %d: return mpc::choiceParam("%s","%s",{%s},%d);' % (i, pid, name, ",".join(json.dumps(t) for t in c), v))
        elif k == "bool":
            src.append('    case %d: return mpc::boolParam("%s","%s",false);' % (i, pid, name))
        elif k == "int":
            src.append('    case %d: return mpc::intParam("%s","%s",%d,%d,%d,"");' % (i, pid, name, lo, hi, v))
        else:       # the unit is written by formatValue, or desktop hosts show it twice
            src.append('    case %d: return mpc::%sParam("%s","%s",%.6ff,%.6ff,%.6ff,"",%d);' % (i, k, pid, name, lo, hi, v, dec))
    src += ["    default: return {};", "    }", "}", "}"]
    (root / "src/sz_params.h").write_text("\n".join(src) + "\n", encoding="utf-8")
    print("panel: %d parameters (%d sound, %d touch, %d display), %d tabs"
          % (len(params), TOUCH0 + len(params) - LIVE_END, LIVE0 - TOUCH0, LIVE_END - LIVE0, len(TABS)))


if __name__ == "__main__":
    generate()
