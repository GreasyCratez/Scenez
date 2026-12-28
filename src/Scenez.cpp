// GreasyCratez Scenez: pick a mood, it writes the scene. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// Signal flow:
//   keys / transport -> a beat clock (chord changes fall on the exact sample) -> src/sz_moods.h: the progression of the mood,
//   voice-led -> five layers (src/sz_voice.h): Pad, Bass, Air, Place (bells, drones, grains of the pad), Shimmer, and the
//   Melody under your right hand (its own six sounds, or one of the 36 of More Melody, src/sz_more.h) -> each layer through two slow motion filters -> mix type -> src/sz_space.h: drive, wow,
//   chorus, echo, hall with an octave shimmer, low cut, width -> Smooth -> volume -> a soft guard.
//
// Parameters (list, order and ids live in tools/panel.py, which writes src/sz_params.h; never reorder them):
//   0 Volume, then SCENE, LAYERS, MOTION, CHORDS, SPACE, KEYS; then the touch-only keys (New Scene, Shuffle, the locks, Jump)
//   and last what the screen shows (chord names, the lit frame, the glow of each layer). Nothing in the sound reads those.
//
// Realtime: no allocation, locks, files or logging in process(). Everything is built in the constructor.
#include "sz_params.h"
#include "sz_space.h"
#include "sz_bank.h"
#include "sz_gains.h"
#include "sz_more.h"
#include "gc_old_state.h"

#include <atomic>
#include <memory>

using namespace sz;

namespace {
constexpr float kDurBeats[] = { 2, 4, 8, 12, 16, 24, 32 };
constexpr float kSpeedBeats[] = { 2, 4, 8, 16, 32, 64, 128 };
constexpr float kRateSlots[] = { 0.25f, 0.5f, 1, 1, 2, 4 };           // shimmer slots per beat
constexpr float kRateChance[] = { 0.45f, 0.45f, 0.4f, 0.65f, 0.7f, 0.75f };
constexpr float kEchoBeats[] = { 0.25f, 1.0f / 3, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f };
enum { ID_PAD = 1, ID_BASS = 2, ID_MELODY = 100 };
enum KeyMode { AUTO, HOLD, CHORD, FREE };

struct Motion {                                                       // the two slow filters of a layer
    Svf lpL, lpR, bpL, bpR;
    float mix = 0, gain = 0, level = 0;
    void clear() { lpL = lpR = bpL = bpR = Svf{}; mix = gain = level = 0; }
    void process(float* l, float* r, int n, float cut, float sweepHz, float sweep, float target, float fs) {
        lpL.set(cut, 1.25f, fs); lpR.set(cut, 1.25f, fs);
        const float g0 = gain;
        gain += (target - gain) * std::min(1.0f, float(n) / (0.05f * fs));
        mix += (sweep - mix) * std::min(1.0f, float(n) / (0.05f * fs));
        float g = g0; const float dg = (gain - g0) / float(n);
        float pk = 0;
        if (mix > 0.001f) {
            bpL.set(sweepHz, 0.22f, fs); bpR.set(sweepHz * 1.07f, 0.22f, fs);
            const float dry = 1.0f - 0.45f * mix, wet = 0.55f * mix;
            for (int i = 0; i < n; i++) {
                g += dg;
                const float a = lpL.lp(l[i]), b = lpR.lp(r[i]);
                l[i] = (a * dry + bpL.bp(a) * wet) * g; r[i] = (b * dry + bpR.bp(b) * wet) * g;
                pk = std::max(pk, std::fabs(l[i]) + std::fabs(r[i]));
            }
        } else {
            for (int i = 0; i < n; i++) { g += dg; l[i] = lpL.lp(l[i]) * g; r[i] = lpR.lp(r[i]) * g; pk = std::max(pk, std::fabs(l[i]) + std::fabs(r[i])); }
        }
        level += (pk > level ? 0.2f : 0.006f) * (pk - level);
    }
};
}  // namespace

class Scenez : public mpc::Plugin {
    struct Engine {
        Waves waves;
        Planner plan, show;                                            // what plays, and what the film strip shows
        Synth<14> pad; Synth<3> bass; Synth<8> melody; Plucks<8> strings;
        Air air; Place place; Pings<14> shim;
        Space space;
        Motion motion[5];
        std::vector<float> mel[2] = { std::vector<float>(1 << 17, 0.0f), std::vector<float>(1 << 17, 0.0f) };
    };
    std::unique_ptr<Engine> e_;
    std::atomic<bool> hard{true}, soft{false}, resync{true};
    std::atomic<uint32_t> loads{0};                                     // odd while a program or a project is being written
    float sr = 44100;

    // ---- the player, audio thread only --------------------------------------------------------------------------------------
    uint8_t down[128] = {}, sus[128] = {};
    int order[128] = {}, stamp = 0;
    bool pedal = false, latched = false;
    int latchKey = -1, latchRoot = -1;
    float bendWheel = 0, wheel = 0, press = 0, wheelS = 0, pressS = 0, lastMel = -1;
    int melSnap[128] = {};                                              // the note a melody key really started
    // ---- the clock and the scene ---------------------------------------------------------------------------------------------
    bool running = false, hostWas = false;
    double own = 0, origin = 0, freeBeats = 0;
    long skip = 0, startAt = 0, curN = 0;
    Step cur, sounding;
    int padHeld[kMaxVoices] = {}, padN = 0, bassHeld = -1, chordKeyWas = -1, resolved = 0, walked = 0;
    long bassSlot = -1, shimSlot = -1, placeSlot = -1, chordCount = 0;
    bool changed = true;
    float chordPos = 0;
    int curKeyPc = 0, lastRun = 0, rootSeen = -1;
    bool rootTurned = false;                                  // the Root knob was turned after the last root key: it wins
    // ---- keys on the screen ---------------------------------------------------------------------------------------------------
    int newWas = 0, shuffleWas = 0;
    Rng dice;
    SpaceSet set_;
    float padTrim = 1, melTrim = 1;
    float airLev = 0, smoothL[2] = {}, smoothR[2] = {}, smoothK = 1, melEcho = 0, pulseNow = 0;
    int melW = 0;
    int liveClock = 0, quiet = 88200, nextShow = 0;
    int want[kLiveEnd - kLive0] = {}, shown[kLiveEnd - kLive0] = {};
    long showKey = -1;
    PlanSet showSet;

    static mpc::PluginInfo infoForHost() {
        mpc::PluginInfo i;
        i.name = "Scenez";
        i.vendor = "GreasyCratez";
        i.isInstrument = true;
        i.uniqueId = MPC_FOURCC('S', 'c', 'n', 'z');     // == "uid" in plugin.json
        i.version = 2000;                               // 0.2.0 = X*10000 + Y*1000 + Z*10
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 882000;
        return i;
    }
    static int pick(float x, int n) { return std::min(n - 1, std::max(0, int(x + 0.5f))); }
    static int whole(float x) { return int(std::floor(x + 0.5f)); }

    // ---- keys -------------------------------------------------------------------------------------------------------------------
    bool isDown(int n) const { return down[n] || sus[n]; }
    int lastKey(int lo, int hi) const {                                 // the newest held key in [lo, hi)
        int best = -1, at = -1;
        for (int n = lo; n < hi; n++) if (isDown(n) && order[n] > at) { at = order[n]; best = n; }
        return best;
    }
    void noteOn(int n, float vel, const float* p) {
        const int mode = pick(p[kkeys], 4), split = whole(p[ksplit]);
        down[n] = 1; sus[n] = 0; order[n] = ++stamp;
        if (n < split) rootTurned = false;
        if (mode == CHORD) return;                                      // the clock below reads the held keys
        if (mode == FREE && n < split) {
            if (latched && latchKey == n) { latched = false; latchKey = -1; }
            else { latched = true; latchKey = n; latchRoot = n % 12; }
        }
        if (mode == FREE && n >= split && !latched) { latched = true; latchKey = -1; latchRoot = -1; }
        if (n >= split) melodyOn(n, vel, p);
    }
    void melodyOn(int n, float vel, const float* p) {
        const int snap = pick(p[ksnap], 3);
        const int key = keyNow(p);
        int note = n;
        const int extra = pick(p[kmore], kMoreSounds + 1) - 1;          // -1: Melody Sound plays
        const Mood& m = moodDef(pick(p[kmood], kMoods));
        if (snap == 0) note = snapToSet(n, m.scale, key);
        else if (snap == 1) {
            const Step& s = running ? sounding : e_->plan.at(startAt);
            int set = 0; for (int i = 0; i < 12; i++) if (s.set >> i & 1) set |= 1 << mod12(i - key);
            note = snapToSet(n, set ? set : m.scale, key);
        }
        note += 12 * whole(p[kmoct]);
        note = std::min(108, std::max(24, note));
        if (extra >= 0 && moreSounds()[extra].maker == M_KIT) note = n;  // a drum stays on its key
        letMelody(n);
        melSnap[n] = note;
        const float v = 1.0f - p[kvelsense] * 0.01f * (1.0f - vel);
        const float glide = p[kmglide] * 0.001f;
        if (extra >= 0) {
            const More& s = moreSounds()[extra];
            const float pan = clampf((float(note) - 72.0f) / 30.0f, -0.6f, 0.6f), from = glide > 0 && lastMel >= 0 ? lastMel - float(note) : 0.0f;
            if (s.maker == M_PLUCK) e_->strings.start(note, v, pan, s.p, ID_MELODY + n, from, glide, sr);
            else if (s.maker == M_SYNTH) e_->melody.start(note, v, pan, s.s, ID_MELODY + n, 0, from, glide, sr);
            else {                                                      // the kit: twelve drums, spread a little from left to right
                const Drum& d = kitDrum(n % 12);
                melSnap[n] = int(d.note);
                e_->melody.start(int(d.note), v, float(n % 12 - 6) * 0.06f, d.s, ID_MELODY + n);
                return;
            }
            lastMel = float(note);
            return;
        }
        e_->melody.start(note, v, clampf((float(note) - 72.0f) / 30.0f, -0.6f, 0.6f), melodySounds()[pick(p[kmsound], kMelodySounds)], ID_MELODY + n, 0,
                         glide > 0 && lastMel >= 0 ? lastMel - float(note) : 0.0f, glide, sr);
        lastMel = float(note);
    }
    void letMelody(int n) { e_->melody.releaseNote(ID_MELODY + n, melSnap[n]); e_->strings.release(ID_MELODY + n, melSnap[n]); }
    void noteOff(int n) {
        if (!down[n]) return;
        down[n] = 0;
        if (pedal) { sus[n] = 1; return; }
        letMelody(n);
    }
    void pedalSet(bool on) {
        pedal = on;
        if (!on) for (int n = 0; n < 128; n++) if (sus[n]) { sus[n] = 0; if (!down[n]) letMelody(n); }
    }
    void keysOff() { std::memset(down, 0, sizeof down); std::memset(sus, 0, sizeof sus); pedal = false; latched = false; latchKey = latchRoot = -1; e_->melody.releaseAll(); e_->strings.releaseAll(); }
    void midi(const mpc::MidiEvent& e, const float* p) {
        if (e.isNoteOn()) { noteOn(e.note() & 127, float(e.velocity()) / 127.0f, p); return; }
        if (e.isNoteOff()) { noteOff(e.note() & 127); return; }
        if (e.isPitchBend()) { bendWheel = float(e.pitchBend()) / 8192.0f; return; }
        if (e.isAftertouch()) { press = float(e.data[1] & 127) / 127.0f; return; }
        if (!e.isController()) return;
        const int cc = e.controller(), v = e.controllerValue();
        if (cc == 1) wheel = float(v) / 127.0f;
        else if (cc == 64) pedalSet(v >= 64);
        else if (cc == 121) { bendWheel = wheel = press = 0; pedalSet(false); }
        else if (cc == 123 || cc == 120) keysOff();
    }

    // ---- what is the scene ----------------------------------------------------------------------------------------------------
    int keyNow(const float* p) const {
        const int mode = pick(p[kkeys], 4);
        if (mode == FREE && latched && latchRoot >= 0 && !rootTurned) return latchRoot;
        if ((mode == HOLD || mode == AUTO) && !rootTurned) { const int k = lastKey(0, whole(p[ksplit])); if (k >= 0) return k % 12; }
        return pick(p[kroot], 12);
    }
    PlanSet planSet(const float* p, int key) const {
        PlanSet s;
        s.mood = pick(p[kmood], kMoods); s.key = key; s.variation = whole(p[kvariation]); s.complexity = whole(p[kcomplexity]);
        s.length = whole(p[klength]); s.evolve = pick(p[kmode], 2) == 1; s.seed = whole(p[kseed]);
        static const int ph[3] = {2, 4, 8}; s.phrase = ph[pick(p[kphrase], 3)];
        s.home = p[khome] * 0.01f; s.surprise = p[ksurprise] * 0.01f; s.colour = p[kcolour] * 0.01f;
        s.spread = p[kspread] * 0.01f; s.suspend = p[ksuspend] * 0.01f; s.reg = whole(p[kregister]);
        s.bass = pick(p[kbway], 5); s.bassOct = whole(p[kboct]);
        return s;
    }

    // ---- a chord begins --------------------------------------------------------------------------------------------------------
    void padTo(const int* notes, int n, const float* p, bool strum) {
        Synth<14>& pad = e_->pad;
        const Sound& sd = padSounds()[pick(p[kpsound], kPadSounds)];
        const float glide = p[kglide] * 0.001f, gap = p[kstrum] * 0.001f, loose = p[kloose] * 0.01f;
        int freed[kMaxVoices], nf = 0;
        for (int i = 0; i < padN; i++) {
            bool stays = false;
            for (int j = 0; j < n; j++) stays = stays || notes[j] == padHeld[i];
            if (!stays) { pad.releaseNote(ID_PAD, padHeld[i]); freed[nf++] = padHeld[i]; }
        }
        int started = 0;
        for (int i = 0; i < n; i++) {
            if (pad.holds(ID_PAD, notes[i])) continue;                   // a common note is simply held
            float from = 0;
            if (glide > 0) { int best = 99; for (int k = 0; k < nf; k++) if (std::abs(freed[k] - notes[i]) < std::abs(best)) best = freed[k] - notes[i]; if (std::abs(best) <= 7) from = float(best); }
            const uint32_t h = uint32_t(chordCount * 7 + i);
            const long delay = long(sr * ((strum ? gap * float(started) : 0.0f) + loose * 0.045f * hashUni(h, 31)));
            const float vel = 0.85f - loose * 0.25f * hashUni(h, 32);
            const float pan = n > 1 ? (float(i) / float(n - 1) - 0.5f) * 1.3f * (i & 1 ? -1.0f : 1.0f) : 0.0f;
            pad.start(notes[i], vel, pan, sd, ID_PAD, delay, from, glide, sr);
            started++;
        }
        padN = n; for (int i = 0; i < n; i++) padHeld[i] = notes[i];
    }
    void bassTo(int note, const float* p, float fromNote) {
        const Sound& sd = bassSounds()[pick(p[kbsound], kBassSounds)];
        e_->bass.release(ID_BASS);
        const float glide = p[kbglide] * 0.001f;
        e_->bass.start(note, 0.9f, 0, sd, ID_BASS, 0, glide > 0 && fromNote >= 0 ? clampf(fromNote - float(note), -12, 12) : 0.0f, glide, sr);
        bassHeld = note;
    }
    void begin(const Step& s, const float* p) {
        sounding = s;
        chordCount++;
        resolved = !s.sus; walked = 0;
        padTo(s.sus ? s.susV : s.v, s.n, p, true);
        if (s.bass != bassHeld || e_->bass.sounding() == 0) bassTo(s.bass, p, float(bassHeld));
    }
    void stopScene() {
        e_->pad.release(ID_PAD); e_->bass.release(ID_BASS);
        padN = 0; bassHeld = -1; running = false;
    }

    // ---- the beat clock: everything that happens in time --------------------------------------------------------------------------
    // Returns how many samples may be rendered before the next thing that must fall exactly (a chord change).
    int tick(const float* p, double beat, double spb, int n) {
        const int mode = pick(p[kkeys], 4);
        const float D = kDurBeats[pick(p[kduration], 7)];
        PlanSet ps = planSet(p, keyNow(p));
        curKeyPc = ps.key;
        e_->plan.set(ps);
        long idx = long(std::floor(beat / double(D) + 1e-7)) + skip;
        double pos = beat - std::floor(beat / double(D) + 1e-7) * double(D);
        int room = n;
        if (mode == CHORD) {
            // the newest held key names the chord: low notes = chords of the scene, white keys = degrees of the mood
            const int low = lastKey(36, 52), any = lastKey(0, 128);
            const bool scene = pick(p[klowkeys], 2) == 0 && low >= 0 && low == any;
            Step s;
            if (scene) { idx = low - 36; if (!ps.evolve) idx %= std::max(2, ps.length); s = e_->plan.at(idx); }
            else {
                static const int degree[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6}, black[12] = {0,1,0,1,0,0,1,0,1,0,1,0};
                s.chord = degree[any % 12];
                PlanSet one = ps;
                if (black[any % 12]) { one.complexity = 4; one.colour = 1.0f; }
                one.reg = std::min(1, std::max(-1, ps.reg + (any >= 72 ? 1 : 0)));
                one.suspend = 0;
                voiceStep(one, s, padN ? &sounding : nullptr, uint32_t(chordCount), false);
                idx = s.chord;
            }
            curN = idx;
            const int id = any + 1000 * ps.key + 100000 * ps.mood + (scene ? 7 : 0);
            if (changed || id != chordKeyWas) { chordKeyWas = id; changed = false; begin(s, p); }
            pos = 0;
        } else {
            const Step& s = e_->plan.at(idx);
            if (changed || idx != curN || std::memcmp(s.v, cur.v, sizeof s.v) != 0 || s.bass != cur.bass) {
                curN = idx; cur = s; changed = false;
                begin(s, p);
            }
            const double left = (double(D) - pos) * spb;
            if (left < double(room)) room = std::max(1, int(std::ceil(left - 1e-6)));
        }
        chordPos = float(pos / double(D));

        // a suspension resolves
        if (!resolved && pos >= std::min(2.0, double(D) * 0.5)) { resolved = 1; padTo(sounding.v, sounding.n, p, false); }

        // the bass line's rhythm, and its step towards the next chord
        const int rhythm = pick(p[kbrhythm], 4);
        const int habit = ps.bass == 0 ? moodDef(ps.mood).bass : ps.bass - 1;
        long slot = -1;
        if (rhythm == 1) slot = long(std::floor(beat * 0.5 + 1e-7));
        else if (rhythm == 2) slot = long(std::floor(beat + 1e-7));
        else if (rhythm == 3) { const double b = std::fmod(beat + 1e-7, 2.0); slot = 2 * long(std::floor((beat + 1e-7) * 0.5)) + (b >= 1.5 ? 1 : 0); }
        if (slot != bassSlot) { bassSlot = slot; if (slot >= 0 && pos > 0.02 && mode != CHORD) bassTo(walked ? bassHeld : sounding.bass, p, -1); }
        if (mode != CHORD && habit == BASS_WALK && !walked && pos >= double(D) - 1.0) {
            walked = 1;
            const int next = e_->plan.at(curN + 1).bass;
            if (next != sounding.bass) {
                const Mood& m = moodDef(ps.mood);
                const int dir = sounding.bass > next ? 1 : -1;
                int step = next + dir;
                while (!inMood(m, step - ps.key)) step += dir;
                bassTo(step, p, float(bassHeld));
            }
        }

        // shimmer: pings on chord notes, on a grid of the beat; the seed and the grid place say which
        const int rate = pick(p[ksrate], 6);
        const long ss = long(std::floor(beat * double(kRateSlots[rate]) + 1e-7));
        if (ss != shimSlot) {
            shimSlot = ss;
            const float amount = p[kshimmer] * 0.01f;
            const uint32_t h = hash32(uint32_t(ss) * 2246822519u + uint32_t(ps.seed));
            if (amount > 0 && sounding.set && hashUni(h, 41) < kRateChance[rate]) {
                const PingSound& snd = shimmerSounds()[pick(p[kssound], kShimmerSounds)];
                int list[12], cnt = 0; for (int i = 0; i < 12; i++) if (sounding.set >> i & 1) list[cnt++] = i;
                const int k = snd.order == 1 ? int(ss % (cnt * 2)) : snd.order == 2 ? cnt * 2 - 1 - int(ss % (cnt * 2)) : int(h % uint32_t(cnt * 2));
                const float note = float(48 + 12 * snd.octave + list[k % cnt] + (k >= cnt ? 12 : 0));
                const float spread = p[ksspread] * 0.01f;
                const float tone = p[kstone] * 0.01f;
                e_->shim.strike(std::min(108.0f, note), 0.45f + 0.55f * hashUni(h, 42), (hashUni(h, 43) * 2 - 1) * spread, snd, 0.5f + tone, sr);
            }
        }
        // place: bells, bowls, chimes, harp
        const int kind = pick(p[krsound], kPlaceSounds);
        const float every = kind == 0 ? 2.0f : kind == 1 ? 8.0f : kind == 7 ? 2.0f : kind == 11 ? 0.5f : 0.0f;
        if (every > 0) {
            const long ps2 = long(std::floor(beat / double(every) + 1e-7));
            if (ps2 != placeSlot) {
                placeSlot = ps2;
                const uint32_t h = hash32(uint32_t(ps2) * 3266489917u + uint32_t(ps.seed) * 5u);
                const float chance = kind == 1 ? 0.85f : kind == 11 ? 0.55f : 0.5f;
                if (p[kplace] > 0 && sounding.set && (ps2 == 0 || hashUni(h, 51) < chance)) e_->place.event(kind, sounding, h, sr);
            }
        }
        return room;
    }

    // ---- sound settings -----------------------------------------------------------------------------------------------------------
    void layers(const float* p, float* l, float* r, int n, double beat, float bpm) {
        Engine& E = *e_;
        const float bend = bendWheel * float(whole(p[kbend]));
        const int wd = pick(p[kwheel], 5), pd = pick(p[kpress], 5);
        wheelS += (wheel - wheelS) * std::min(1.0f, float(n) / (0.05f * sr));
        pressS += (press - pressS) * std::min(1.0f, float(n) / (0.08f * sr));
        float motion = p[kmotion] * 0.01f, bright = p[kbright] * 0.01f, shimmer = p[kshimmer] * 0.01f, spaceAmt = p[kspace] * 0.01f, swell = p[kswell] * 0.01f;
        if (wd == 1) motion = sat(motion + wheelS); else if (wd == 2) bright = sat(bright + wheelS * 0.5f); else if (wd == 3) shimmer = sat(shimmer + wheelS); else if (wd == 4) spaceAmt = sat(spaceAmt + wheelS);
        if (pd == 1) bright = sat(bright + pressS * 0.4f); else if (pd == 2) motion = sat(motion + pressS); else if (pd == 3) swell = sat(swell + pressS); else if (pd == 4) shimmer = sat(shimmer + pressS);

        const double frac = beat - std::floor(beat);
        const float pulse = p[kpulse] * 0.01f;
        const float dip = running ? (frac < 0.06 ? float(frac / 0.06) : std::exp(-float(frac - 0.06) * 6.0f)) : 0.0f;
        pulseNow = running ? std::exp(-float(frac) * 3.0f) * std::min(1.0f, float(frac) * 30.0f) : 0.0f;
        const float sw = 1.0f - 0.65f * swell * (1.0f - clampf(chordPos * 2.2f, 0.0f, 1.0f));

        const float att = p[kattack], rel = p[krelease], drift = p[kdrift] * 0.01f;
        const int speedId[4] = {kpspeed, kbspeed, kaspeed, krspeed}, sweepId[4] = {kpsweep, kbsweep, kasweep, krsweep};
        const int toneId[4] = {kptone, kbtone, katone, krtone}, moveId[4] = {kpmove, kbmove, kamove, krmove}, levId[4] = {kpad, kbass, kair, kplace};
        const float brightOct = (bright - 0.55f) * 3.2f, depth = 0.35f + 1.6f * motion;
        auto run = [&](int k, float* bl, float* br, float extra) {
            const float period = kSpeedBeats[pick(p[speedId[std::min(3, k)]], 7)];
            const double cyc = (running ? beat : freeBeats) / double(period);
            const float ph = float(cyc - std::floor(cyc)) + 0.21f * float(k);
            const float move = sat(p[moveId[k]] * 0.01f * depth), sweep = sat(p[sweepId[k]] * 0.01f * depth);
            const float tone = p[toneId[k]] * 0.01f;
            const float cut = clampf(140.0f * std::exp2(tone * 7.0f + brightOct + 1.7f * move * std::sin(kTau * ph)), 60.0f, 18000.0f);
            const float sweepHz = 320.0f * std::exp2(1.5f + 1.5f * std::sin(kTau * (ph * 1.5f + 0.3f)));
            const float lv = p[levId[k]] * 0.01f;
            E.motion[k].process(bl, br, n, cut, sweepHz, sweep, lv * lv * extra, sr);   // extra carries the source's trim
            for (int i = 0; i < n; i++) { l[i] += bl[i]; r[i] += br[i]; }
        };
        // pad
        {
            float a[TICK] = {}, b[TICK] = {};
            SynthSet s; s.attack = att; s.release = rel; s.drift = drift;
            E.pad.render(E.waves, s, bend, wd == 0 ? wheelS : 0.0f, a, b, n, sr, false);
            const float trim = kTrim[0][pick(p[kpsound], 12)];             // before Place hears it, so its grains are even too
            const float t0 = padTrim;
            padTrim += (trim - padTrim) * std::min(1.0f, float(n) / (0.05f * sr));
            for (int i = 0; i < n; i++) { const float g = t0 + (padTrim - t0) * float(i + 1) / float(n); a[i] *= g; b[i] *= g; }
            E.place.hear(a, b, n);
            run(0, a, b, 1.7f * sw * (1.0f - 0.8f * pulse * (1.0f - dip) * (running ? 1.0f : 0.0f)));
        }
        {
            float a[TICK] = {}, b[TICK] = {};
            SynthSet s; s.attack = std::min(att * 0.5f, pick(p[kbrhythm], 4) >= 2 ? 0.015f : 0.6f); s.release = std::min(rel, 0.9f); s.drift = drift * 0.3f;
            E.bass.render(E.waves, s, bend, 0, a, b, n, sr, true);
            run(1, a, b, kTrim[1][pick(p[kbsound], 12)] * 1.7f * (1.0f - 0.7f * pulse * (1.0f - dip) * (running ? 1.0f : 0.0f)));
        }
        {
            float a[TICK] = {}, b[TICK] = {};
            const float target = running ? 1.0f : 0.0f;
            airLev += (target - airLev) * std::min(1.0f, float(n) / ((running ? att * 0.6f + 0.1f : rel * 0.35f + 0.05f) * sr));
            E.air.render(pick(p[kasound], kAirSounds), airLev, p[kgust] * 0.01f, a, b, n, sr);
            run(2, a, b, 3.2f * kTrim[2][pick(p[kasound], 12)]);
        }
        {
            float a[TICK] = {}, b[TICK] = {};
            E.place.render(E.waves, pick(p[krsound], kPlaceSounds), airLev, sounding, curKeyPc, pulseNow, a, b, n, sr);
            run(3, a, b, 3.6f * kTrim[3][pick(p[krsound], 12)]);
        }
        {
            float a[TICK] = {}, b[TICK] = {};
            E.shim.render(a, b, n);
            const float cut = clampf(1500.0f * std::exp2(p[kstone] * 0.035f + brightOct * 0.5f), 500.0f, 18000.0f);
            E.motion[4].process(a, b, n, cut, 2000, 0, shimmer * shimmer * 2.8f * kTrim[4][pick(p[kssound], 12)], sr);
            for (int i = 0; i < n; i++) { l[i] += a[i]; r[i] += b[i]; }
        }
        {
            float a[TICK] = {}, b[TICK] = {};
            SynthSet s; s.attack = p[kmattack]; s.release = p[kmrelease]; s.drift = drift * 0.4f;
            E.melody.render(E.waves, s, bend, wd == 0 ? wheelS : 0.0f, a, b, n, sr, false);
            E.strings.render(p[kmattack], p[kmrelease], s.drift, bend, wd == 0 ? wheelS : 0.0f, a, b, n, sr);
            const int extra = pick(p[kmore], kMoreSounds + 1) - 1;
            const float trimTo = extra >= 0 ? kMoreTrim[extra] : kTrim[5][pick(p[kmsound], 12)];
            const float lv = p[kmlevel] * 0.01f, send = p[kmecho] * 0.01f;
            const int delay = std::min((1 << 17) - 8, std::max(64, int(0.75f * 60.0f / bpm * sr)));
            for (int i = 0; i < n; i++) {
                melEcho += 0.001f * (send - melEcho);
                const int rd = (melW - delay) & ((1 << 17) - 1);
                const float el = E.mel[0][size_t(rd)], er = E.mel[1][size_t(rd)];
                melTrim += 0.001f * (trimTo - melTrim);
                const float x = a[i] * lv * lv * 2.6f * melTrim, y = b[i] * lv * lv * 2.6f * melTrim;
                E.mel[0][size_t(melW)] = (x + y) * 0.5f * melEcho + er * 0.55f;
                E.mel[1][size_t(melW)] = el * 0.55f;
                melW = (melW + 1) & ((1 << 17) - 1);
                l[i] += x + el; r[i] += y + er;
            }
        }

        // ---- mix type, then the space -----------------------------------------------------------------------------------------------
        //                        reverb echo chorus tone  drive wow  dream width
        static const float mt[5][8] = { {1.0f, 1.0f, 0.00f, 0.00f, 0.00f, 0.00f, 0.00f, 1.00f},
                                        {1.2f, 1.1f, 0.30f, -0.05f, 0.00f, 0.10f, 0.20f, 1.10f},
                                        {0.95f, 0.9f, 0.10f, -0.35f, 0.25f, 0.22f, 0.00f, 0.95f},
                                        {0.75f, 1.15f, 0.00f, 0.45f, 0.40f, 0.05f, -0.10f, 1.05f},
                                        {1.45f, 1.2f, 0.10f, -0.20f, 0.00f, 0.08f, 0.10f, 1.25f} };
        const float* m = mt[pick(p[kmixtype], 5)];
        SpaceSet& f = set_;
        f.chorus = sat(p[kchorus] * 0.01f + m[2]); f.wow = sat(p[kwow] * 0.01f + m[5]); f.glow = sat(p[kdrive] * 0.01f + m[4]); f.tone = clampf(m[3], -1, 1);
        f.echo = sat(p[kecho] * 0.01f * m[1]); f.echoSamples = kEchoBeats[pick(p[ketime], 8)] * 60.0f / bpm * sr; f.repeats = p[krepeats] * 0.01f; f.echoTone = p[ketone] * 0.01f;
        f.reverb = sat(spaceAmt * m[0]); f.size = p[ksize] * 0.01f; f.damp = p[kdamp] * 0.01f; f.shimmer = sat(p[kdream] * 0.01f + m[6]);
        f.width = p[kwidth] * 0.01f * m[7]; f.lowcut = p[klowcut];
        f.volume = p[kvolume] <= -39.9f ? 0.0f : std::pow(10.0f, p[kvolume] * 0.05f) * 1.6f;
        E.space.process(f, l, r, n);
        const float sm = 1.0f - std::exp(-kTau * std::min(0.45f * sr, 19000.0f * std::exp2(-3.2f * p[ksmooth] * 0.01f)) / sr);
        for (int i = 0; i < n; i++) {
            smoothK += 0.002f * (sm - smoothK);
            smoothL[0] += smoothK * (l[i] - smoothL[0]); smoothL[1] += smoothK * (smoothL[0] - smoothL[1]);
            smoothR[0] += smoothK * (r[i] - smoothR[0]); smoothR[1] += smoothK * (smoothR[0] - smoothR[1]);
            l[i] = smoothL[1]; r[i] = smoothR[1];
        }
    }

    // ---- the screen ---------------------------------------------------------------------------------------------------------------
    long windowBase(const PlanSet& s) const {
        const long n = running ? curN : startAt;
        if (s.evolve) return std::max(0L, n - 2);
        const int len = std::max(2, s.length);
        return ((n % len + len) % len) / 8 * 8;
    }
    void show(const float* p, int frames) {
        if (quiet > 0) { quiet -= frames; return; }
        if ((liveClock -= frames) > 0) return;
        liveClock = std::max(1, int(sr / 20));
        const PlanSet ps = planSet(p, running ? curKeyPc : keyNow(p));
        const long base = windowBase(ps), len = std::max(2, ps.length);
        const long key = base * 2 + (running ? 1 : 0);
        if (!(ps == showSet) || key != showKey) {
            showSet = ps; showKey = key;
            e_->show.set(ps);
            for (int i = 0; i < 8; i++) want[kframe1 - kLive0 + i] = !ps.evolve && base + i >= len ? 0 : nameCode(e_->show.at(base + i));
        }
        const long n = running ? curN : startAt;
        const long at = ps.evolve ? n - base : ((n % len) + len) % len - base;
        want[know - kLive0] = running && at >= 0 && at < 8 ? int(at) + 1 : 0;
        want[kbank - kLive0] = int(std::min(999999L, base));
        want[kplaykey - kLive0] = ps.key;
        for (int k = 0; k < 5; k++) {
            static const int knob[5] = {kpad, kbass, kair, kplace, kshimmer};        // dark when stopped, half or full light with the layer's level
            const float v = running ? p[knob[k]] : 0.0f;
            const int g = v < 0.5f ? 0 : v < 45.0f ? 1 : 2;
            want[kgpad - kLive0 + k] = g;
        }
        int sent = 0;
        for (int i = 0; i < kLiveEnd - kLive0 && sent < 6; i++) {
            const int j = (nextShow + i) % (kLiveEnd - kLive0);
            if (want[j] == shown[j]) continue;
            shown[j] = want[j];
            set(kLive0 + j, float(want[j]));
            notifyHostParameterChanged(kLive0 + j);
            if (++sent == 6) nextShow = (j + 1) % (kLiveEnd - kLive0);
        }
    }

    void put(int id, int v) { if (whole(get(id)) != v) { set(id, float(v)); notifyHostParameterChanged(id); } }
    void screenKeys(float* p, double beat) {
        const int nk = pick(p[knewscene], 2), sk = pick(p[kshuffle], 2), jk = whole(p[kjump]);
        if (nk != newWas) {
            newWas = nk;
            int s = 1 + dice.below(999); if (s == whole(p[kseed])) s = 1 + s % 999;
            put(kseed, s); p[kseed] = float(s); skip = running ? -long(std::floor(beat / double(kDurBeats[pick(p[kduration], 7)]))) : 0; startAt = 0; changed = true; showKey = -1;
        }
        if (sk != shuffleWas) {
            shuffleWas = sk;
            const int ids[5] = {kpsound, kbsound, kasound, krsound, kssound}, locks[5] = {klpad, klbass, klair, klplace, klshim}, counts[5] = {kPadSounds, kBassSounds, kAirSounds, kPlaceSounds, kShimmerSounds};
            for (int k = 0; k < 5; k++) {
                if (pick(p[locks[k]], 2)) continue;
                const int now = whole(p[ids[k]]);
                const int v = (now + 1 + dice.below(counts[k] - 1)) % counts[k];
                put(ids[k], v); p[ids[k]] = float(v);
            }
            changed = true; padN = 0; e_->pad.release(ID_PAD); e_->bass.release(ID_BASS);
        }
        if (jk >= 1 && jk <= 8) {
            const PlanSet ps = planSet(p, running ? curKeyPc : keyNow(p));
            long target = windowBase(ps) + jk - 1;
            if (!ps.evolve && target >= ps.length) target = ps.length - 1;
            if (running) skip = target - long(std::floor(beat / double(kDurBeats[pick(p[kduration], 7)]) + 1e-7));
            startAt = target; changed = true;
            set(kjump, 0); notifyHostParameterChanged(kjump); p[kjump] = 0;
        }
    }

    void fillScreen(std::vector<float>& v) {                  // constructor only: the chord names a program starts with
        const PlanSet ps = planSet(v.data(), pick(v[kroot], 12));
        e_->show.set(ps);
        for (int i = 0; i < 8; i++) v[size_t(kframe1 + i)] = float(!ps.evolve && i >= std::max(2, ps.length) ? 0 : nameCode(e_->show.at(i)));
        v[kbank] = 0; v[kplaykey] = float(ps.key); v[know] = 0;
    }

  public:
    Scenez() : mpc::Plugin(infoForHost()), e_(std::make_unique<Engine>()) {
        std::vector<float> seed(Count);
        for (int j = 0; j < Count; j++) {
            auto d = descriptor(j);
            if (j >= kTouch0 && j < kLiveEnd) d.automatable = false;
            addParam(d);
            seed[size_t(j)] = d.def;
        }
        std::vector<float> fresh = seed;                       // the film strip is filled before any audio runs
        fillScreen(fresh);
        for (int j = kLive0; j < kLiveEnd; j++) set(j, fresh[size_t(j)]);
        for (const auto& program : factoryBank) {
            std::vector<float> v = seed;
            for (int j = 0; j < program.count; j++) v[size_t(program.values[j].id)] = program.values[j].value;
            fillScreen(v);
            addProgram(program.name, v);
        }
        e_->space.prepare(sr);
    }

    bool formatValue(int index, float value, std::string& out) override {
        static const char* pc[] = {"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
        char b[48];
        const int n = whole(value);
        if (index >= kframe1 && index < kframe1 + 8) { out = nameOf(n); return true; }
        if (index == kbank) { std::snprintf(b, sizeof b, "%d - %d", n + 1, n + 8); out = b; return true; }
        if (index == know || (index >= kgpad && index < kLiveEnd) || (index >= kTouch0 && index < kLive0 && index != kjump)) { out.clear(); return true; }
        switch (index) {
            case kvariation: std::snprintf(b, sizeof b, "%d of 7", n); out = b; return true;
            case kcomplexity: std::snprintf(b, sizeof b, "%d Notes", n); out = b; return true;
            case klength: std::snprintf(b, sizeof b, "%d Chords", n); out = b; return true;
            case kseed: std::snprintf(b, sizeof b, "No. %d", n); out = b; return true;
            case kregister: case kboct: case kmoct: std::snprintf(b, sizeof b, n ? "%+d" : "0", n); out = b; return true;
            case ksplit: std::snprintf(b, sizeof b, "%s%d", pc[mod12(n)], n / 12 - 2); out = b; return true;       // MPC names: 60 = C3
            case kbend: case kglide: case kstrum: case kbglide: case kmglide: if (n == 0) { out = "Off"; return true; } break;
            case kattack: case kmattack: if (value < 0.0995f) { std::snprintf(b, sizeof b, "%d ms", int(value * 1000 + 0.5f)); out = b; return true; } break;
            default: break;
        }
        const char* u = kUnit[index];
        if (!*u) return false;
        out = param(index).display(value) + " " + u;
        return true;
    }

    void prepare(double, int) override { hard.store(true, std::memory_order_release); }
    void reset() override { (loads.load(std::memory_order_acquire) & 1u ? soft : hard).store(true, std::memory_order_release); }

    void clearAll(float rate) {
        sr = rate;
        Engine& E = *e_;
        E.pad.clear(11); E.bass.clear(12); E.melody.clear(13); E.strings.clear(16); E.air.clear(14); E.place.clear(15); E.shim.clear();
        E.space.prepare(sr);
        for (auto& m : E.motion) m.clear();
        std::fill(E.mel[0].begin(), E.mel[0].end(), 0.0f); std::fill(E.mel[1].begin(), E.mel[1].end(), 0.0f);
        keysOff(); running = false; padN = 0; bassHeld = -1; curN = 0; skip = 0; startAt = 0; own = 0; origin = 0; freeBeats = 0;
        shimSlot = placeSlot = bassSlot = -1; chordCount = 0; changed = true; chordKeyWas = -1; chordPos = 0;
        airLev = 0; smoothL[0] = smoothL[1] = smoothR[0] = smoothR[1] = 0; melEcho = 0; melW = 0; wheelS = pressS = bendWheel = wheel = press = 0; lastMel = -1;
        sounding = Step{}; cur = Step{}; padTrim = melTrim = 1;
    }

    void process(mpc::ProcessContext& ctx) override {
        if (ctx.numOutputs < 1) return;
        float p[Count];
        for (int j = 0; j < Count; j++) { const float x = get(j); p[j] = std::isfinite(x) ? x : param(j).def; }
        const float rate = ctx.sampleRate >= 16000 && ctx.sampleRate <= 192000 ? float(ctx.sampleRate) : 44100.0f;
        const bool h = hard.exchange(false, std::memory_order_acq_rel) || sr != rate;
        if (h) clearAll(rate);
        const bool settled = (loads.load(std::memory_order_acquire) & 1u) == 0;
        if (soft.exchange(false, std::memory_order_acq_rel) || h || (settled && resync.exchange(false, std::memory_order_acq_rel))) {
            quiet = int(2 * sr); for (int& x : shown) x = -1; showKey = -1;
            newWas = pick(p[knewscene], 2); shuffleWas = pick(p[kshuffle], 2);
            startAt = 0; skip = 0; changed = true; rootSeen = -1; rootTurned = false;
        }
        if (const int r = pick(p[kroot], 12); r != rootSeen) { if (rootSeen >= 0) rootTurned = true; rootSeen = r; }
        const mpc::Transport& t = ctx.transport;
        float bpm = float(t.bpm);
        if (!t.tempoValid || !(bpm >= 20 && bpm <= 400)) bpm = 90;
        const bool host = t.valid && t.playing && t.ppqValid && std::isfinite(t.ppqPos);
        const double spb = 60.0 * double(sr) / double(bpm);
        dice.s ^= uint32_t(chordCount) * 2654435761u + uint32_t(stamp) * 97u + uint32_t(freeBeats * 977.0);
        if (!dice.s) dice.s = 1;

        int event = 0, done = 0;
        while (done < ctx.numFrames) {
            while (event < ctx.numMidiEvents && ctx.midi[event].sampleOffset <= done) midi(ctx.midi[event++], p);
            int n = std::min(TICK, ctx.numFrames - done);
            if (event < ctx.numMidiEvents) n = std::min(n, std::max(1, ctx.midi[event].sampleOffset - done));

            const int mode = pick(p[kkeys], 4);
            if (mode != lastRun) { lastRun = mode; if (mode != FREE) latched = false; changed = true; }
            const double ppq = host ? t.ppqPos + double(done) / spb : 0;
            bool wantRun;
            if (mode == AUTO) wantRun = host || lastKey(0, 128) >= 0;
            else if (mode == FREE) wantRun = latched && !(hostWas && !host);
            else wantRun = lastKey(0, 128) >= 0;
            if (mode == FREE && hostWas && !host) latched = false;              // the transport stopping ends a free scene
            if (wantRun && (!running || host != hostWas)) {
                if (!running) { own = 0; skip = startAt; shimSlot = placeSlot = bassSlot = -1; changed = true; e_->plan.set(planSet(p, keyNow(p))); origin = host ? (mode == AUTO ? 0.0 : std::floor(ppq + 1e-7)) : 0.0; if (mode == CHORD) chordKeyWas = -1; }
                else if (host) origin = mode == AUTO ? 0.0 : std::floor(ppq + 1e-7) - std::floor(own);
                else own = std::max(0.0, double(curN - skip) * double(kDurBeats[pick(p[kduration], 7)]) + double(chordPos) * double(kDurBeats[pick(p[kduration], 7)]));
                running = true;
            } else if (!wantRun && running) { stopScene(); startAt = 0; }
            hostWas = host;
            if (host && ppq < origin - 1.0) origin = 0;                          // the song jumped back

            double beat = 0;
            if (settled) screenKeys(p, host ? std::max(0.0, ppq - origin) : own);
            if (running) {
                beat = host ? std::max(0.0, ppq - origin) : own;
                n = tick(p, beat, spb, n);
            } else chordPos = 0;

            float l[TICK] = {}, r[TICK] = {};
            layers(p, l, r, n, beat, bpm);
            for (int i = 0; i < n; i++) {
                ctx.outputs[0][done + i] = guard(l[i]);
                if (ctx.numOutputs > 1) ctx.outputs[1][done + i] = guard(r[i]);
            }
            if (running && !host) own += double(n) / spb;
            freeBeats += double(n) / spb;
            if (freeBeats > 1e7) freeBeats = 0;
            done += n;
        }
        while (event < ctx.numMidiEvents) midi(ctx.midi[event++], p);
        show(p, ctx.numFrames);
    }
    static float guard(float v) {                                                // untouched up to -2.5 dB, never over 1
        const float a = std::fabs(v);
        if (!(a > 0.75f)) return a == a ? v : 0.0f;
        const float x = (std::min(a, 3.0f) - 0.75f) * 4.0f, o = 0.75f + 0.25f * (x / (1.0f + x));
        return v < 0 ? -o : o;
    }

    // host threads: called by the entry point below
    void loading() { loads.fetch_add(1, std::memory_order_acq_rel); }
    void loaded(bool project) { if (project) hard.store(true, std::memory_order_release); resync.store(true, std::memory_order_release); loads.fetch_add(1, std::memory_order_acq_rel); }

    // for the probe
    long playing() const { return curN; }
    bool isRunning() const { return running; }
    const Step& step() const { return sounding; }
    float layerLevel(int k) const { return e_->motion[k].level; }
};

// The entry point: GC_PLUGIN_ENTRY's (gc_preset_report.h), with one small addition in front of the dispatcher.
namespace {
VstIntPtr scenezDispatcher(AEffect* e, VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt) {
    Scenez* p = e != nullptr && e->object != nullptr ? static_cast<Scenez*>(static_cast<mpc::Plugin*>(e->object)) : nullptr;
    const bool load = p != nullptr && (opcode == effSetProgram || opcode == effSetChunk);
    if (load) p->loading();
    const VstIntPtr r = gc::PresetReporting<Scenez>::dispatcher(e, opcode, index, value, ptr, opt);
    if (load) p->loaded(opcode == effSetChunk);
    return r;
}
}  // namespace
namespace gc {
template <> AEffect* PresetReporting<Scenez>::create(audioMasterCallback host) {
    if (host != nullptr && host(nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f) == 0) return nullptr;
    AEffect* e = mpc::detail::createEffect(new PresetReporting(), host);
    if (e != nullptr) e->dispatcher = &scenezDispatcher;
    return e;
}
}  // namespace gc
GC_PLUGIN_ENTRY_KEEPING(Scenez)
