// sz_moods.h - what Scenez plays: sixteen moods written as data, the progression writer and the voicer. Pure functions, no audio,
// no allocation: every chord is a function of (settings, chord number), so a scene can always be found again.
//
// A mood = the notes it may use, seven chords in order of importance (Variation = how many of them), four signature
// progressions, the chords that lead home, and habits (where it sits, how wide, what the bass does).
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace sz {

constexpr int mod12(int x) { return ((x % 12) + 12) % 12; }

inline uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
inline float hashUni(uint32_t a, uint32_t b = 0, uint32_t c = 0) { return float(hash32(a * 0x9E3779B1u ^ hash32(b + 0x632BE5ABu) ^ hash32(c * 0x85EBCA6Bu + 7u)) >> 8) * (1.0f / 16777216.0f); }

struct Rng {
    uint32_t s = 0x9E3779B9u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return float(next() >> 8) * (1.0f / 16777216.0f); }
    float bi() { return uni() * 2.0f - 1.0f; }
    int below(int n) { return std::min(n - 1, int(uni() * float(n))); }
};

constexpr int kMoods = 16, kChords = 7, kMaxLoop = 16, kMaxVoices = 4;

// root = semitones above the key; a = the "third" (2 and 5 are suspensions), b = the "fifth", c = the fourth note, d = its other colour
// (0 = none). a, b, c, d are semitones above the chord's root.
struct ChordDef { int8_t root, a, b, c, d, bass; };       // bass: semitones above the key, -1 = the root

enum BassHabit { BASS_ROOT, BASS_SMOOTH, BASS_PEDAL, BASS_WALK };

struct Mood {
    const char* name;
    int scale;                       // bit k set = semitone k above the key is in the mood
    ChordDef chord[kChords];
    int8_t sig[4][4];                // signature progressions (indices into chord); the first of each starts at home
    int8_t cad[3];                   // chords that lead home
    int bass;                        // habit
    int centre;                      // MIDI note the chords sit around
    float spread;                    // how wide
    float sus;                       // how often a suspension
};

constexpr int bits() { return 0; }
template <class... T> constexpr int bits(int v, T... rest) { return (1 << v) | bits(rest...); }

inline const Mood& moodDef(int m) {
    static const Mood all[kMoods] = {
        { "Sweet", bits(0,2,4,5,7,9,11),                                   // I IV vi V iii ii Vsus
          { {0,4,7,2,11,-1}, {5,4,7,11,2,-1}, {9,3,7,10,2,-1}, {7,4,7,9,2,-1}, {4,3,7,10,0,-1}, {2,3,7,10,2,-1}, {7,5,7,10,2,-1} },
          { {0,2,1,3}, {0,4,1,3}, {0,1,4,2}, {0,5,3,1} }, {3,1,6}, BASS_ROOT, 62, 0.45f, 0.10f },
        { "Hopeful", bits(0,2,4,5,7,9,11),                                 // I V/3 vi IV Isus ii V
          { {0,4,7,2,11,-1}, {7,4,7,0,9,11}, {9,3,7,10,0,-1}, {5,4,7,2,11,-1}, {0,5,7,2,0,-1}, {2,3,7,10,5,-1}, {7,4,7,9,2,-1} },
          { {0,1,2,3}, {0,6,2,3}, {0,3,4,6}, {0,2,3,6} }, {6,3,1}, BASS_SMOOTH, 63, 0.55f, 0.20f },
        { "Tender", bits(0,2,4,5,7,9,11),                                  // Imaj7 IV ii iii vi Vsus I/3
          { {0,4,7,11,2,-1}, {5,4,7,11,2,-1}, {2,3,7,10,2,-1}, {4,3,7,10,5,-1}, {9,3,7,10,2,-1}, {7,5,7,10,2,-1}, {0,4,7,2,11,4} },
          { {0,1,2,5}, {0,3,1,2}, {0,4,2,5}, {0,6,1,5} }, {5,2,1}, BASS_SMOOTH, 60, 0.50f, 0.15f },
        { "Dreamy", bits(0,2,4,6,7,9,11),                                  // lydian: Imaj7 II vii iii V vi II/I
          { {0,4,7,11,6,-1}, {2,4,7,10,2,-1}, {11,3,7,10,5,-1}, {4,3,7,10,2,-1}, {7,4,7,11,2,-1}, {9,3,7,10,2,-1}, {2,4,7,2,9,0} },
          { {0,1,0,2}, {0,6,3,1}, {0,5,1,4}, {0,3,6,0} }, {1,6,4}, BASS_PEDAL, 65, 0.75f, 0.15f },
        { "Wonder", bits(0,2,3,4,7,8,9,11),                                // I bVI III vi V iii I/III : film mediants
          { {0,4,7,2,11,-1}, {8,4,7,11,0,-1}, {4,4,7,0,10,-1}, {9,3,7,10,2,-1}, {7,4,7,2,9,-1}, {4,3,7,10,0,-1}, {0,4,7,2,11,4} },
          { {0,2,0,1}, {0,1,0,2}, {0,5,1,4}, {0,3,1,4} }, {4,1,2}, BASS_ROOT, 63, 0.80f, 0.05f },
        { "Brave", bits(0,2,4,5,7,9,10),                                   // mixolydian: I bVII IV v vi ii bVIIsus
          { {0,4,7,2,9,-1}, {10,4,7,2,0,-1}, {5,4,7,2,0,-1}, {7,3,7,10,5,-1}, {9,3,7,10,0,-1}, {2,3,7,10,2,-1}, {10,2,7,11,4,-1} },
          { {0,1,2,0}, {0,3,1,2}, {0,4,1,0}, {0,2,5,1} }, {1,2,6}, BASS_ROOT, 60, 0.55f, 0.20f },
        { "Longing", bits(0,2,3,5,7,8,10),                                 // aeolian: i bVI bIII bVII iv v bVIIsus
          { {0,3,7,10,2,-1}, {8,4,7,11,2,-1}, {3,4,7,11,2,-1}, {10,4,7,2,9,-1}, {5,3,7,10,2,-1}, {7,3,7,10,5,-1}, {10,5,7,2,0,-1} },
          { {0,1,2,3}, {0,4,3,2}, {0,2,1,3}, {0,5,1,3} }, {3,4,6}, BASS_SMOOTH, 61, 0.55f, 0.20f },
        { "Sad", bits(0,2,3,5,7,8,10),                                     // i iv v bVI bIII i/3 ii(dim)
          { {0,3,7,10,2,-1}, {5,3,7,10,2,-1}, {7,3,7,10,0,-1}, {8,4,7,11,2,-1}, {3,4,7,11,2,-1}, {0,3,7,10,2,3}, {2,3,6,10,0,-1} },
          { {0,1,0,2}, {0,3,1,2}, {0,5,1,2}, {0,4,6,2} }, {2,1,6}, BASS_SMOOTH, 58, 0.40f, 0.10f },
        { "Tense", bits(0,1,3,5,6,7,8,10),                                 // i bII iv bVI bV bvii isus
          { {0,3,7,10,0,-1}, {1,4,7,11,0,-1}, {5,3,7,10,0,-1}, {8,4,7,11,0,-1}, {6,4,7,11,0,-1}, {10,3,7,10,0,-1}, {0,5,7,10,0,-1} },
          { {0,1,0,4}, {0,0,3,1}, {0,2,1,6}, {0,5,4,1} }, {1,4,6}, BASS_PEDAL, 59, 0.35f, 0.30f },
        { "Ominous", bits(0,1,2,3,5,7,8,11),                               // i bVIm iv bII V vii i/5
          { {0,3,7,11,2,-1}, {8,3,7,0,0,-1}, {5,3,7,9,2,-1}, {1,4,7,11,0,-1}, {7,4,7,10,0,-1}, {11,3,6,9,0,-1}, {0,3,7,2,11,7} },
          { {0,1,0,1}, {0,2,3,0}, {0,1,2,4}, {0,6,5,3} }, {3,4,5}, BASS_PEDAL, 56, 0.55f, 0.05f },
        { "Haunted", bits(0,2,3,5,7,8,11),                                 // harmonic minor: i iv V bVI iidim bIII+ viidim
          { {0,3,7,11,2,-1}, {5,3,7,9,2,-1}, {7,4,7,10,0,-1}, {8,4,7,11,0,-1}, {2,3,6,10,0,-1}, {3,4,8,11,0,-1}, {11,3,6,9,0,-1} },
          { {0,1,0,2}, {0,3,4,2}, {0,5,3,2}, {0,1,6,0} }, {2,6,4}, BASS_SMOOTH, 61, 0.60f, 0.15f },
        { "Ancient", bits(0,2,3,5,7,9,10),                                 // dorian, open: isus IV v bVII ii bIII i
          { {0,2,7,10,5,-1}, {5,4,7,2,9,-1}, {7,3,7,10,5,-1}, {10,4,7,2,9,-1}, {2,3,7,10,5,-1}, {3,4,7,11,2,-1}, {0,3,7,10,2,-1} },
          { {0,1,0,3}, {0,3,1,0}, {0,4,5,1}, {6,2,3,1} }, {3,1,2}, BASS_PEDAL, 58, 0.70f, 0.05f },
        { "Desert", bits(0,1,4,5,7,8,10),                                  // phrygian dominant: I bII bvii iv bVI+ vdim Isus
          { {0,4,7,10,0,-1}, {1,4,7,11,9,-1}, {10,3,7,10,2,-1}, {5,3,7,2,0,-1}, {8,4,8,11,0,-1}, {7,3,6,10,0,-1}, {0,5,7,10,0,-1} },
          { {0,1,0,2}, {0,3,1,0}, {0,6,1,2}, {0,2,4,1} }, {1,2,3}, BASS_PEDAL, 59, 0.45f, 0.20f },
        { "Sacred", bits(0,2,4,5,7,9,11),                                  // hymn: I IV V vi ii I/3 Vsus
          { {0,4,7,2,0,-1}, {5,4,7,9,2,-1}, {7,4,7,9,0,-1}, {9,3,7,10,0,-1}, {2,3,7,10,0,-1}, {0,4,7,2,0,4}, {7,5,7,2,0,-1} },
          { {0,1,0,2}, {0,3,1,0}, {0,5,1,6}, {0,4,6,2} }, {2,1,6}, BASS_ROOT, 60, 0.85f, 0.35f },
        { "Weightless", bits(0,2,5,7,9,10),                                // fourths and fifths
          { {0,2,7,10,5,-1}, {5,2,7,9,0,-1}, {10,2,7,9,0,-1}, {7,5,7,10,2,-1}, {2,5,7,10,3,-1}, {7,2,7,10,5,-1}, {0,5,7,2,10,-1} },
          { {0,1,2,1}, {0,3,1,5}, {0,4,2,6}, {0,2,3,1} }, {2,3,1}, BASS_PEDAL, 66, 0.95f, 0.00f },
        { "Triumph", bits(0,2,3,4,5,7,8,9,10,11),                          // I IV V vi bVI bVII Isus
          { {0,4,7,2,9,-1}, {5,4,7,2,9,-1}, {7,4,7,9,2,-1}, {9,3,7,10,0,-1}, {8,4,7,2,11,-1}, {10,4,7,2,9,-1}, {0,5,7,2,9,-1} },
          { {0,2,3,1}, {0,4,5,0}, {0,1,2,6}, {0,3,4,5} }, {5,2,1}, BASS_ROOT, 61, 0.80f, 0.20f },
    };
    return all[std::min(kMoods - 1, std::max(0, m))];
}

inline bool inMood(const Mood& m, int semisAboveKey) { return (m.scale >> mod12(semisAboveKey)) & 1; }
inline int snapToSet(int note, int setBits, int key) {
    for (int d = 0; d < 12; d++) { if ((setBits >> mod12(note - d - key)) & 1) return note - d; if ((setBits >> mod12(note + d - key)) & 1) return note + d; }
    return note;
}

// ---- the settings a progression depends on --------------------------------------------------------------------------------
struct PlanSet {
    int mood = 0, key = 0, variation = 5, complexity = 4, length = 8, phrase = 4, seed = 1, bass = 0, bassOct = 0, reg = 0;
    bool evolve = false;
    float home = 0.7f, surprise = 0.15f, colour = 0.4f, spread = 0.5f, suspend = 0.3f;
    bool operator==(const PlanSet& o) const {
        return mood == o.mood && key == o.key && variation == o.variation && complexity == o.complexity && length == o.length && phrase == o.phrase &&
               seed == o.seed && bass == o.bass && bassOct == o.bassOct && reg == o.reg && evolve == o.evolve && home == o.home &&
               surprise == o.surprise && colour == o.colour && spread == o.spread && suspend == o.suspend;
    }
};

struct Step {
    int chord = 0;                   // index in the mood
    bool sus = false;                // starts suspended (the third waits)
    int n = 0;                       // voices
    int v[kMaxVoices] = {};          // pad notes, ascending
    int susV[kMaxVoices] = {};       // the same, as heard first when sus
    int bass = 36;
    int rootPc = 0, a = 4, b = 7, ext = 0, bassPc = 0;       // for the name and the other layers (pitch classes, absolute)
    int set = 0;                     // pitch-class bits of the chord (absolute)
};

inline int sharedTones(const ChordDef& x, const ChordDef& y) {
    auto bitsOf = [](const ChordDef& c) { return (1 << mod12(c.root)) | (1 << mod12(c.root + c.a)) | (1 << mod12(c.root + c.b)); };
    return __builtin_popcount(unsigned(bitsOf(x) & bitsOf(y)));
}
// a chord outside Variation is swapped for the allowed one with most notes in common
inline int allowed(const Mood& m, int idx, int variation) {
    if (idx < variation) return idx;
    int best = 0, score = -9;
    for (int k = 0; k < variation; k++) { const int s = sharedTones(m.chord[idx], m.chord[k]) * 2 - (k == 0); if (s > score) { score = s; best = k; } }
    return best;
}

// The chords of one phrase (up to 8), by index. phraseNo seeds it; `closing` asks for a cadence at the end.
inline void phraseChords(const PlanSet& s, int phraseNo, int len, bool closing, bool openHome, int* out) {
    const Mood& m = moodDef(s.mood);
    const uint32_t h = hash32(uint32_t(s.seed) * 2654435761u + uint32_t(s.mood) * 977u);
    // phrase form A A' B A: the first and fourth share a signature, the second varies it, the third goes elsewhere
    const int form = phraseNo & 3;
    const int sigA = int(hashUni(h, 1, uint32_t(phraseNo >> 2)) * 3.999f);
    const int sigB = (sigA + 1 + int(hashUni(h, 2, uint32_t(phraseNo >> 2)) * 2.999f)) & 3;
    const int sig = form == 2 ? sigB : sigA;
    for (int i = 0; i < len; i++) {
        const int part = (i / 4) ? ((sig + 1) & 3) : sig;          // eight-chord phrases join two signatures
        int c = m.sig[part][i & 3];
        const uint32_t slot = uint32_t(phraseNo * 16 + i);
        // surprise: another chord of the mood, leaning to ones with notes in common
        const bool vary = form == 1 && i == len - 2;
        if (i > 0 && (hashUni(h, 3, slot) < s.surprise * 0.8f || (vary && hashUni(h, 4, slot) < 0.6f))) {
            float w[kChords], sum = 0;
            for (int k = 0; k < kChords; k++) { const int sh = sharedTones(m.chord[out[i - 1]], m.chord[k]); w[k] = (k == out[i - 1] || k >= s.variation) ? 0.0f : 0.3f + float(sh) * (1.0f - s.surprise) + s.surprise; sum += w[k]; }
            float x = hashUni(h, 5, slot) * sum;
            for (int k = 0; k < kChords && sum > 0; k++) if ((x -= w[k]) <= 0) { c = k; break; }
        }
        out[i] = allowed(m, c, s.variation);
    }
    // Home: the scene starts at home; later phrases do as often as Home says, else they start a step away
    if (openHome || hashUni(h, 6, uint32_t(phraseNo)) < s.home) out[0] = 0;
    else out[0] = allowed(m, m.sig[sig][2], s.variation);
    if (closing && len > 2 && hashUni(h, 7, uint32_t(phraseNo)) < 0.15f + 0.85f * s.home) {
        int c = m.cad[int(hashUni(h, 8, uint32_t(phraseNo)) * 2.999f)];
        for (int k = 0; k < 3 && c >= s.variation; k++) c = m.cad[k];
        out[len - 1] = allowed(m, c, s.variation);
    }
    // the same chord three times running gets moving
    for (int i = 2; i < len; i++)
        if (s.variation > 1 && out[i] == out[i - 1] && out[i] == out[i - 2]) out[i - 1] = out[i] == 0 ? 1 : 0;
}

// the chord number n of the scene (by index in the mood). Loop: n wraps at length. Pure.
inline int chordIndexAt(const PlanSet& s, long n) {
    int tmp[8] = {};
    const int ph = std::max(2, std::min(8, s.phrase));
    if (s.evolve) {
        const long k = n >= 0 ? n / ph : 0;
        phraseChords(s, int(k & 0xffffff), ph, true, k == 0, tmp);
        return tmp[n >= 0 ? n % ph : 0];
    }
    const int len = std::max(2, std::min(kMaxLoop, s.length));
    const int i = int(((n % len) + len) % len), k = i / ph;
    const int size = std::min(ph, len - k * ph);                 // the last phrase may be short
    phraseChords(s, k, size, k * ph + size >= len || (k & 1), k == 0, tmp);
    return tmp[i - k * ph];
}

// ---- the voicer -------------------------------------------------------------------------------------------------------------
inline int chordTones(const ChordDef& c, int key, int complexity, float colour, uint32_t pick, int* pcs, int* ext) {
    const int root = mod12(key + c.root);
    int e = 0;
    if (complexity >= 4 || (complexity == 3 && hashUni(pick, 11) < colour * colour * 0.35f)) e = (c.d && hashUni(pick, 12) < colour * 0.7f) ? c.d : c.c;
    if (e == c.a || e == c.b) e = 0;
    int n = 0;
    if (complexity <= 2) { pcs[n++] = mod12(root + c.a); pcs[n++] = mod12(root + c.b); }
    else { pcs[n++] = root; pcs[n++] = mod12(root + c.a); pcs[n++] = mod12(root + c.b); if (e) pcs[n++] = mod12(root + e); }
    *ext = complexity >= 3 ? e : 0;
    return n;
}

// Put the pitch classes pcs[0..n) on notes: ascending, lowest movement from prev, around centre, never tight below C3.
struct Voicer {
    const int* pcs; int n; const int* prev; int nPrev; float centre, span; int floorNote, lo, hi;
    int cur[kMaxVoices], best[kMaxVoices]; float bestScore = 1e9f;
    void go(int k, int from, unsigned used) {
        if (k == n) { score(); return; }
        for (int note = from; note <= hi - (n - 1 - k); note++) {
            if (k && note - cur[k - 1] > 14) break;
            const int pc = mod12(note);
            int j = 0;
            while (j < n && (pcs[j] != pc || (used >> j & 1))) j++;
            if (j == n) continue;
            cur[k] = note;
            const int gap = note < 52 ? 5 : note < 57 ? 3 : 1;
            go(k + 1, note + gap, used | (1u << j));
        }
    }
    void score() {
        float move = 0, mean = 0;
        for (int i = 0; i < n; i++) {
            mean += float(cur[i]);
            if (!nPrev) continue;
            const int j = nPrev == n ? i : (i * nPrev) / n;
            move += float(std::abs(cur[i] - prev[j]));
        }
        mean /= float(n);
        float s = move / float(n) * 2.0f + std::fabs(mean - centre) * 0.55f + std::fabs(float(cur[n - 1] - cur[0]) - span) * 0.22f;
        for (int i = 1; i < n; i++) { const int g = cur[i] - cur[i - 1]; if (g == 1) s += 6.0f; if (g > 9 && i > 1) s += float(g - 9) * 0.3f; }
        if (s < bestScore) { bestScore = s; for (int i = 0; i < n; i++) best[i] = cur[i]; }
    }
};

inline void voiceStep(const PlanSet& s, Step& st, const Step* prev, uint32_t slot, bool strongRoot) {
    const Mood& m = moodDef(s.mood);
    const ChordDef& c = m.chord[st.chord];
    const uint32_t pick = hash32(uint32_t(s.seed) * 31u + uint32_t(st.chord) * 131u + uint32_t(s.mood));
    int pcs[4] = {}, ext = 0;
    const int n = chordTones(c, s.key, s.complexity, s.colour, pick, pcs, &ext);
    const float spread = std::min(1.0f, std::max(0.0f, 0.5f * m.spread + s.spread - 0.25f));
    const float centre = float(m.centre + 12 * s.reg) + 0.5f * float(s.key > 6 ? s.key - 12 : s.key) * 0.5f;
    Voicer v;
    v.pcs = pcs; v.n = n; v.prev = prev ? prev->v : nullptr; v.nPrev = prev ? prev->n : 0;
    v.centre = centre; v.span = float(n == 2 ? 5 : 7) + spread * 13.0f;
    v.lo = std::max(48, int(centre) - 14); v.hi = std::min(96, std::max(v.lo + 28, int(centre) + 17));
    v.go(0, v.lo, 0u);
    st.n = n;
    for (int i = 0; i < kMaxVoices; i++) st.v[i] = st.susV[i] = i < n ? v.best[i] : 0;
    st.rootPc = mod12(s.key + c.root); st.a = c.a; st.b = c.b; st.ext = ext;
    st.set = 0; for (int i = 0; i < n; i++) st.set |= 1 << pcs[i];
    st.set |= (1 << st.rootPc) | (1 << mod12(st.rootPc + c.a)) | (1 << mod12(st.rootPc + c.b));
    // a suspension: the third waits on the second or fourth, if the mood has that note
    st.sus = false;
    for (int i = 0; i < n; i++) st.susV[i] = st.v[i];
    if (s.complexity >= 3 && (c.a == 3 || c.a == 4) && hashUni(pick, 21, slot) < s.suspend * (0.35f + m.sus)) {
        const int up = inMood(m, c.root + 5) ? 5 : inMood(m, c.root + 2) ? 2 : 0;
        if (up)
            for (int i = 0; i < n; i++)
                if (mod12(st.v[i]) == mod12(st.rootPc + c.a)) {
                    const int to = st.v[i] + up - c.a;
                    bool ok = to >= 48;
                    for (int j = 0; j < n; j++) if (j != i && std::abs(to - st.v[j]) < 2) ok = false;
                    if (ok) { st.susV[i] = to; st.sus = true; }
                    break;
                }
    }

    // bass: one note, below every chord note, with intention
    const int habit = s.bass == 0 ? m.bass : s.bass - 1;
    int pc = mod12(s.key + (c.bass >= 0 ? c.bass : c.root));
    const int last = prev ? prev->bass - 12 * s.bassOct : 36 + mod12(s.key);
    auto nearest = [&](int want) {                       // E1 .. B2, the octave nearest to the last note
        int best = 0, bd = 999;
        for (int note = 28; note <= 46; note++) if (mod12(note) == want) { const int d = std::abs(note - last) * 2 + std::abs(note - 36); if (d < bd) { bd = d; best = note; } }
        return best;
    };
    int bass = nearest(pc);
    if (habit == BASS_PEDAL) { pc = mod12(s.key); bass = 36 + pc; if (bass > 43) bass -= 12; }
    else if (habit == BASS_SMOOTH && !strongRoot && c.bass < 0) {
        const int alt = nearest(mod12(st.rootPc + c.a));
        if (std::abs(alt - last) + 2 < std::abs(bass - last) && c.a >= 3 && c.a <= 4) { bass = alt; pc = mod12(st.rootPc + c.a); }
    }
    st.bass = std::min(std::max(24, bass + 12 * s.bassOct), st.v[0] - 7);
    if (mod12(st.bass) != pc) st.bass -= mod12(st.bass - pc);
    st.bassPc = pc;
}

// A plan: the voiced chords of the loop, or of the phrase that is playing.
class Planner {
public:
    void set(const PlanSet& s) { if (!(s == set_) || fresh_) { set_ = s; fresh_ = false; phrase_ = -2; if (!s.evolve) planLoop(); } }
    const PlanSet& settings() const { return set_; }
    const Step& at(long n) {
        if (n < 0) n = 0;
        if (!set_.evolve) { const int len = std::max(2, std::min(kMaxLoop, set_.length)); return loop_[n % len]; }
        const int ph = std::max(2, std::min(8, set_.phrase));
        const long k = n / ph;
        if (k != phrase_) planPhrase(k);
        return cur_[n % ph];
    }
private:
    void planLoop() {
        const int len = std::max(2, std::min(kMaxLoop, set_.length));
        for (int i = 0; i < len; i++) loop_[i].chord = chordIndexAt(set_, i);
        const Step* prev = nullptr;
        Step tonic; tonic.chord = 0;
        voiceStep(set_, tonic, nullptr, 0, true);
        for (int pass = 0; pass < 2; pass++) {          // twice, so the end of the loop leads back into its start
            Step last = pass ? loop_[len - 1] : tonic;
            prev = &last;
            for (int i = 0; i < len; i++) { voiceStep(set_, loop_[i], prev, uint32_t(i), i == 0 || i == len - 1); prev = &loop_[i]; }
        }
    }
    void planPhrase(long k) {                            // every phrase starts again from the home voicing, so it never drifts
        const int ph = std::max(2, std::min(8, set_.phrase));
        Step tonic; tonic.chord = 0;
        voiceStep(set_, tonic, nullptr, 0, true);
        const Step* prev = &tonic;
        for (int i = 0; i < ph; i++) {
            cur_[i].chord = chordIndexAt(set_, k * ph + i);
            voiceStep(set_, cur_[i], prev, uint32_t((k * ph + i) & 0xffffff), i == 0);
            prev = &cur_[i];
        }
        phrase_ = k;
    }
    PlanSet set_;
    bool fresh_ = true;
    long phrase_ = -2;
    Step loop_[kMaxLoop], cur_[8];
};

// ---- names: a chord as one number, and back ---------------------------------------------------------------------------------
constexpr int kNameCodes = 1 + 12 * 12 * 12 * 4 * 3;
inline int nameCode(const Step& s) {
    return 1 + s.rootPc + 12 * (s.bassPc + 12 * (s.ext + 12 * ((s.a - 2) + 4 * (s.b - 6))));
}
inline std::string nameOf(int code) {
    if (code <= 0 || code >= kNameCodes) return std::string();
    static const char* pc[] = {"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
    int c = code - 1;
    const int root = c % 12; c /= 12;
    const int bass = c % 12; c /= 12;
    const int ext = c % 12; c /= 12;
    const int a = 2 + c % 4, b = 6 + c / 4;
    std::string n = pc[root];
    const bool minor = a == 3, dim = minor && b == 6;
    if (dim) n += ext == 9 ? "dim7" : ext == 10 ? "m7b5" : "dim";
    else {
        if (minor) n += "m";
        if (b == 8) n += "+";
        if (ext == 11) n += minor ? "(maj7)" : "maj7";
        else if (ext == 10) n += "7";
        else if (ext == 9) n += "6";
        else if (ext == 2 && a != 2) n += a == 5 ? "sus4add9" : "add9";
        else if (ext == 5 && a != 5) n += "add11";
        else if (ext == 6) n += "(#11)";
        else if (ext == 0 && a == 4 && b == 7) { }
        else if (ext == 3) n += "add#9";
        if (a == 2) n += "sus2";
        if (a == 5 && ext != 2) n += "sus4";
    }
    if (bass != root) { n += "/"; n += pc[bass]; }
    return n;
}

}  // namespace sz
