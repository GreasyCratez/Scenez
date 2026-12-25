"""The 48 programs of Scenez. Writes src/sz_bank.h.

    python tools/bank.py            writes the bank with the levels in tools/bank_levels.json
    python tools/bank.py --level    first reads build/levels.txt (from build/probe bank) and evens the loudness out

Each line: name, mood, root, then only what differs from the parameter defaults. The order is permanent once released:
append, never insert.
"""
import json
import math
import sys
from pathlib import Path

import panel

root = Path(__file__).resolve().parents[1]
TARGET_DB, PEAK_MAX = -19.0, 0.88
PROGRAMS = []


def prog(name, mood, key, **kw):
    v = dict(mood=mood, root=key, seed=1 + (len(PROGRAMS) * 37) % 997)
    v.update(kw)
    out = {}
    for k, x in v.items():
        p = panel.params[panel.ID[k]]
        out[k] = p[7].index(x) if isinstance(x, str) else x
    PROGRAMS.append((name, out))


# ---- first: what Scenez is --------------------------------------------------------------------------------------------
prog("First Light", "Sweet", "C", seed=12, attack=0.25, duration="1 Bar", pad=80, shimmer=50, air=40, place=45, rsound="Far Bells", space=52, bright=60)
prog("Morning Window", "Hopeful", "D", psound="Tape Strings", bsound="Felt Bass", asound="Leaves", rsound="Harp Echoes", ssound="Music Box", attack=0.4)
prog("Soft Letters", "Tender", "F", psound="Felt Warmth", bsound="Round", asound="Vinyl Dust", rsound="Grain Cloud", ssound="Soft Marimba", mixtype="Warm", duration="2 Bars")
prog("Cloud Atlas", "Dreamy", "E", psound="Crystal Air", asound="High Wind", rsound="Grain Octaves", ssound="Starlight", mixtype="Dreamy", duration="2 Bars", space=68, attack=1.4, dream=35)
prog("Open The Doors", "Wonder", "C", psound="Silk Strings", rsound="Harp Echoes", ssound="Rising Arp", srate="Steady", swell=45, mixtype="Dreamy", pad=85, bright=62)
prog("Long Road Out", "Brave", "A", psound="Super Cloud", bsound="Warm Saw", asound="Wind", rsound="Deep Pulse", brhythm="Half Time", duration="1 Bar", pulse=20, drive=20, ssound="Harmonics")
prog("Last Platform", "Longing", "G", psound="Deep Cello", bsound="Bowed Bass", asound="Rain", rsound="Far Bells", duration="2 Bars", attack=1.2, air=45)
prog("Grey Harbour", "Sad", "D", psound="Choir Oo", asound="Sea Wash", rsound="Whale Song", ssound="Water Drops", duration="2 Bars", attack=1.5, air=55, bright=45)
# ---- suspense and night --------------------------------------------------------------------------------------------------
prog("Under The Door", "Tense", "C", psound="Bowed Glass", bsound="Reese", asound="Room Hush", rsound="Deep Pulse", ssound="Bow Sparks", srate="Sparse", pulse=30, brhythm="Pulse", mixtype="Edgy")
prog("Black Water", "Ominous", "C#", psound="Deep Cello", bsound="Growl", asound="Room Hush", rsound="Low Drone", ssound="Bow Sparks", srate="Rare", duration="2 Bars", attack=2.0, bright=40, mixtype="Distant", bass=65)
prog("The Old House", "Haunted", "A", psound="Reed Winds", bsound="Hollow", asound="Vinyl Dust", rsound="Wind Chimes", ssound="Music Box", srate="Sparse", wow=45, duration="2 Bars", mixtype="Warm")
prog("Standing Stones", "Ancient", "D", psound="Reed Winds", bsound="Fifth Drone", asound="Wind", rsound="Temple Bowls", ssound="Soft Marimba", srate="Calm", duration="2 Bars", suspend=45)
prog("Caravan At Dusk", "Desert", "E", psound="Tape Strings", bsound="Felt Bass", asound="Wind", rsound="Fifth Drone", ssound="Crystal", brhythm="Swing", duration="1 Bar", gust=75)
prog("Candle Nave", "Sacred", "F", psound="Choir Ah", bsound="Organ Pedal", asound="Room Hush", rsound="Distant Choir", ssound="High Bells", srate="Sparse", duration="2 Bars", size=88, space=66, attack=1.6)
prog("No Gravity", "Weightless", "G", psound="Super Cloud", bsound="Sub", asound="Night Air", rsound="Grain Cloud", ssound="Starlight", duration="4 Bars", attack=3.0, release=6.0, space=70, dream=40, mixtype="Dreamy")
prog("Banners Up", "Triumph", "D", psound="Super Cloud", bsound="Warm Saw", rsound="Far Bells", asound="High Wind", ssound="Chime Cascade", srate="Steady", pad=88, bright=68, swell=50, attack=0.3, brhythm="Half Time", drive=18)
# ---- places ----------------------------------------------------------------------------------------------------------------
prog("Rain On The Roof", "Tender", "Bb", psound="Felt Warmth", asound="Rain", air=60, rsound="Harp Echoes", ssound="Water Drops", srate="Steady", duration="2 Bars")
prog("Campfire Stories", "Hopeful", "G", psound="Tape Strings", bsound="Round", asound="Camp Fire", air=60, rsound="Night Crickets", place=50, ssound="Soft Marimba", mixtype="Warm")
prog("Summer Night", "Sweet", "A", psound="Silk Strings", asound="Night Air", air=55, rsound="Night Crickets", ssound="Glass Pings", duration="2 Bars", attack=1.0)
prog("Lighthouse", "Longing", "E", psound="Choir Oo", asound="Sea Wash", air=60, rsound="Far Bells", ssound="High Bells", srate="Rare", duration="4 Bars", attack=2.0, mixtype="Distant")
prog("High Country", "Brave", "D", psound="Silk Strings", bsound="Round", asound="High Wind", air=55, gust=80, rsound="Grain Cloud", ssound="Harmonics", duration="2 Bars", spread=70)
prog("Snow Falling", "Dreamy", "F#", psound="Crystal Air", bsound="Sub", asound="Room Hush", rsound="Wind Chimes", ssound="Music Box", srate="Calm", bright=62, duration="2 Bars", smooth=35)
prog("Forest Floor", "Ancient", "A", psound="Reed Winds", asound="Leaves", air=55, rsound="Temple Bowls", ssound="Water Drops", duration="2 Bars")
prog("Deep Sea Cinema", "Sad", "C", psound="Bowed Glass", bsound="Sub", asound="Sea Wash", rsound="Whale Song", place=55, ssound="Starlight", duration="4 Bars", attack=3.0, mixtype="Distant")
# ---- with a pulse -----------------------------------------------------------------------------------------------------------
prog("Night Drive Film", "Longing", "F#", psound="Soft Square", bsound="Warm Saw", brhythm="Pulse", pulse=45, rsound="Deep Pulse", ssound="Rising Arp", srate="Busy", duration="1 Bar", attack=0.1, mixtype="Edgy", motion=55)
prog("Rooftop Run", "Triumph", "A", psound="Super Cloud", bsound="Reese", brhythm="Pulse", pulse=50, ssound="Chime Cascade", srate="Busy", duration="1 Bar", attack=0.05, release=1.2, asound="Tape Hiss", air=30)
prog("Slow Heist", "Tense", "E", psound="Tape Strings", bsound="Dark Pluck", brhythm="Swing", bway="Walking", ssound="Soft Marimba", srate="Sparse", rsound="Fifth Drone", asound="Vinyl Dust", air=45, duration="1 Bar", attack=0.15)
prog("Dust Trail", "Desert", "D", psound="Glass Organ", bsound="Dark Pluck", brhythm="Swing", ssound="Crystal", rsound="Low Drone", pulse=25, duration="1 Bar", attack=0.2)
prog("Heartbeat", "Hopeful", "C", psound="Felt Warmth", bsound="Felt Bass", brhythm="Pulse", pulse=55, rsound="Grain Cloud", ssound="Glass Pings", srate="Steady", duration="1 Bar", attack=0.2)
prog("Clockwork Snow", "Haunted", "E", psound="Glass Organ", bsound="Soft Square", brhythm="Half Time", ssound="Music Box", srate="Busy", rsound="Wind Chimes", duration="1 Bar", attack=0.3)
# ---- evolve: it never ends -----------------------------------------------------------------------------------------------------
prog("Endless Meadow", "Sweet", "G", mode="Evolve", surprise=30, psound="Silk Strings", rsound="Harp Echoes", asound="Leaves", duration="2 Bars", keys="Free")
prog("Tides Forever", "Dreamy", "C", mode="Evolve", surprise=25, psound="Choir Oo", asound="Sea Wash", rsound="Grain Octaves", duration="4 Bars", attack=2.5, release=6.0, keys="Free", mixtype="Dreamy")
prog("Wandering Film", "Wonder", "Eb", mode="Evolve", surprise=35, variation=7, psound="Silk Strings", rsound="Far Bells", duration="2 Bars", swell=40)
prog("Night Watch", "Ominous", "F", mode="Evolve", surprise=20, psound="Deep Cello", bsound="Bowed Bass", rsound="Low Drone", asound="Wind", duration="4 Bars", attack=2.5, mixtype="Distant", keys="Free")
prog("Temple Hours", "Sacred", "C", mode="Evolve", home=85, psound="Choir Ah", bsound="Organ Pedal", rsound="Temple Bowls", ssound="High Bells", srate="Rare", duration="4 Bars", attack=2.0, keys="Auto")
prog("Drift Engine", "Weightless", "D", mode="Evolve", surprise=50, variation=7, psound="Bowed Glass", bsound="Sub", rsound="Grain Cloud", ssound="Harmonics", motion=65, duration="3 Bars", attack=2.0, keys="Free")
# ---- for playing --------------------------------------------------------------------------------------------------------------
prog("No Wrong Notes", "Sweet", "C", keys="Chord", psound="Felt Warmth", bsound="Round", attack=0.08, release=1.6, strum=60, shimmer=40, variation=7, duration="1 Bar")
prog("Cinema Organ Man", "Triumph", "C", keys="Chord", psound="Glass Organ", bsound="Organ Pedal", attack=0.04, release=1.2, variation=7, srate="Calm", shimmer=35)
prog("Choir Under Hand", "Sacred", "D", keys="Chord", psound="Choir Ah", bsound="Sub", attack=0.5, release=2.5, variation=7, asound="Room Hush", msound="Soft Voice")
prog("Harp In The Fog", "Dreamy", "G", keys="Chord", psound="Crystal Air", strum=320, attack=0.05, release=3.0, variation=7, asound="Breath", msound="Music Box")
prog("Solo Over Dusk", "Longing", "D", psound="Tape Strings", pad=62, msound="Bowed Solo", mlevel=88, mglide=90, mecho=50, duration="2 Bars")
prog("Flute And Fire", "Ancient", "E", psound="Reed Winds", pad=55, msound="Breath Flute", mlevel=90, asound="Camp Fire", air=50, duration="2 Bars", attack=1.0)
prog("Bell Keys Over Snow", "Tender", "Eb", psound="Choir Oo", pad=60, msound="Glass Bell", mlevel=80, moct=1, mecho=55, duration="2 Bars", attack=1.0)
prog("Piano In The Attic", "Sad", "A", psound="Tape Strings", pad=55, msound="Felt Keys", mlevel=90, asound="Vinyl Dust", air=50, wow=30, mixtype="Warm", duration="2 Bars")
prog("Warm Ending", "Hopeful", "F", psound="Felt Warmth", bsound="Round", rsound="Distant Choir", ssound="Starlight", duration="2 Bars", attack=1.2, release=7.0, mixtype="Warm", phrase="8 Chords")

prog("Seven Lanterns", "Weightless", "A", psound="Glass Organ", bsound="Hollow", asound="Breath", rsound="Temple Bowls", ssound="Glass Pings", duration="2 Bars", strum=240, variation=7)
prog("Sunken Chapel", "Haunted", "D", psound="Choir Ah", bsound="Sub", asound="Sea Wash", rsound="Distant Choir", ssound="High Bells", srate="Rare", duration="4 Bars", attack=2.5, mixtype="Distant")
prog("End Credits", "Triumph", "F", psound="Silk Strings", bsound="Warm Saw", rsound="Harp Echoes", ssound="Starlight", duration="2 Bars", attack=0.8, release=6.0, phrase="8 Chords", swell=40, mixtype="Dreamy")


def main():
    levels_file = root / "tools/bank_levels.json"
    levels = json.loads(levels_file.read_text()) if levels_file.exists() else {}
    if "--level" in sys.argv:
        for line in (root / "build/levels.txt").read_text().splitlines():
            parts = line.split("\t")
            if len(parts) < 4 or parts[0] != "LEVEL":
                continue
            name, rms, peak = parts[1], float(parts[2]), float(parts[3])
            now = levels.get(name, panel.params[0][2])
            step = min(TARGET_DB - rms, 20 * math.log10(PEAK_MAX / max(peak, 1e-6)))
            levels[name] = round(max(-30.0, min(6.0, now + step)), 1)
        levels_file.write_text(json.dumps(levels, indent=1) + "\n")
    names = [n for n, _ in PROGRAMS]
    assert len(set(names)) == len(names) == 48, len(names)
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "sz_params.h"', "namespace sz {",
           "struct BankValue { int id; float value; };", "struct BankProgram { const char* name; int count; BankValue values[40]; };",
           "static const BankProgram factoryBank[] = {"]
    for name, v in PROGRAMS:
        v = dict(v)
        if name in levels:
            v["volume"] = levels[name]
        for k, x in v.items():
            lo, hi = panel.params[panel.ID[k]][3:5]
            assert lo <= x <= hi, (name, k, x)
        assert len(v) <= 40 and len(name) <= 24, name
        items = ", ".join("{k%s, %gf}" % (k, x) if isinstance(x, float) and x != int(x) else "{k%s, %d}" % (k, x) for k, x in v.items())
        out.append('    {"%s", %d, {%s}},' % (name, len(v), items))
    out += ["};", "}"]
    (root / "src/sz_bank.h").write_text("\n".join(out) + "\n")
    print("bank: %d programs%s" % (len(PROGRAMS), "" if levels else " (not levelled yet)"))


if __name__ == "__main__":
    main()
