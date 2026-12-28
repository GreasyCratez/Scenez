// sz_voice.h - the sound sources of Scenez, all calculated: waves built once, a small synth used for Pad, Bass and Melody,
// noise textures (Air), slow places (bells, drones, grains of the pad), and ringing pings (Shimmer).
//
// Realtime: nothing is allocated after the constructors; sin, exp and pow only when a note starts or once per slice.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include "sz_moods.h"

#include <cstring>
#include <memory>
#include <vector>

namespace sz {

constexpr int TICK = 32;
constexpr float kTau = 6.28318530717958647692f;

inline float clampf(float v, float lo, float hi) { return v > lo ? (v < hi ? v : hi) : lo; }      // NaN gives lo
inline float sat(float v) { return clampf(v, 0.0f, 1.0f); }
inline float midiHz(float m) { return 440.0f * std::exp2((m - 69.0f) * (1.0f / 12.0f)); }
inline float panL(float p) { return std::sqrt(0.5f * (1.0f - p)); }
inline float panR(float p) { return std::sqrt(0.5f * (1.0f + p)); }

// ---- waves --------------------------------------------------------------------------------------------------------------
enum Wave { W_SAW, W_SOFT, W_SQUARE, W_ORGAN, W_VOX, W_GLASS, W_REED, W_SINE, W_COUNT };

class Waves {
public:
    static constexpr int kBits = 11, kSize = 1 << kBits, kOct = 8;
    Waves() : data_(size_t(W_COUNT) * kOct * (kSize + 1), 0.0f) {
        std::vector<float> s(kSize);
        for (int i = 0; i < kSize; i++) s[size_t(i)] = std::sin(kTau * float(i) / kSize);
        for (int w = 0; w < W_COUNT; w++)
            for (int o = 0; o < kOct; o++) {
                float* t = table(w, o);
                const int harmonics = std::max(1, 192 >> o);            // table o serves notes up to 40 Hz * 2^o
                float power = 0;
                for (int h = 1; h <= harmonics; h++) {
                    const float a = amp(w, h);
                    if (a == 0.0f) continue;
                    power += 0.5f * a * a;
                    const int shift = (h * h * 331) & (kSize - 1);      // spread phases: lower peaks, same sound
                    for (int i = 0; i < kSize; i++) t[i] += a * s[size_t((h * i + shift) & (kSize - 1))];
                }
                const float g = 0.5f / std::sqrt(power);
                for (int i = 0; i < kSize; i++) t[i] *= g;
                t[kSize] = t[0];
            }
    }
    const float* get(int wave, float hz) const {
        int o = 0;
        while (o < kOct - 1 && hz > 40.0f * float(1 << o)) o++;
        return data_.data() + size_t(wave * kOct + o) * (kSize + 1);
    }
    static float read(const float* t, uint32_t ph) {
        const uint32_t i = ph >> (32 - kBits);
        const float f = float(ph & ((1u << (32 - kBits)) - 1)) * (1.0f / float(1u << (32 - kBits)));
        return t[i] + f * (t[i + 1] - t[i]);
    }
    static float sine(const Waves& w, uint32_t ph) { return read(w.data_.data() + size_t(W_SINE * kOct) * (kSize + 1), ph) * 1.41421356f; }
private:
    float* table(int w, int o) { return data_.data() + size_t(w * kOct + o) * (kSize + 1); }
    static float amp(int w, int h) {
        const float k = float(h);
        switch (w) {
            case W_SAW: return 1.0f / k;
            case W_SOFT: return std::pow(k, -2.2f) * (h & 1 ? 1.0f : 0.6f);
            case W_SQUARE: return h & 1 ? 1.0f / (k * (1.0f + 0.04f * k)) : 0.0f;
            case W_ORGAN: return h == 1 ? 1.0f : h == 2 ? 0.55f : h == 3 ? 0.35f : h == 4 ? 0.25f : h == 6 ? 0.18f : h == 8 ? 0.14f : 0.0f;
            case W_VOX: return std::pow(k, -1.15f);
            case W_GLASS: return h == 1 ? 1.0f : h == 3 ? 0.22f : h == 5 ? 0.14f : h == 8 ? 0.10f : h == 13 ? 0.05f : 0.0f;
            case W_REED: return h < 24 ? std::pow(k, -0.9f) * (h & 1 ? 1.0f : 0.25f) : 0.0f;
            default: return h == 1 ? 1.0f : 0.0f;
        }
    }
    std::vector<float> data_;
};

// ---- Pad, Bass and Melody: one small synth ------------------------------------------------------------------------------------
struct Sound {
    const char* name;
    int wave, uni; float detune;           // cents between unison oscillators
    float oct;                             // level of a partner an octave up
    float ratio, index, idecay;            // two-operator FM: modulator ratio, depth (cycles), decay of the depth (s)
    float decay, sustain;                  // seconds to sink to sustain (0 = holds)
    float open;                            // brightness of the voice filter, octaves above the note
    float attack;                          // multiplies the Attack knob
    int vowel;                             // -1 none, else a mouth: 0 oo, 1 oh, 2 ah, 3 eh
    float vib, noise, gain;
    // for More Melody (sz_more.h); all 0 in the sounds above, which then take none of these paths
    float drop = 0, dropT = 0.03f;                         // the pitch starts this many semitones high and falls in dropT seconds
    float knock = 0, knockHz = 2000, knockT = 0.01f;       // a burst of noise at the attack
    float fall = 0, fallT = 0.1f;                          // the filter starts this many octaves further open
    float shift = 0, tremHz = 0, trem = 0;
    bool quick = false;                                    // a decay shorter than 0.2 s needs an envelope that keeps up
};

constexpr int kPadSounds = 12, kBassSounds = 12, kMelodySounds = 6;
inline const Sound* padSounds() {
    static const Sound s[kPadSounds] = {
        {"Silk Strings", W_SAW, 3, 9, 0.00f, 0, 0, 0, 0, 1, 3.6f, 1.0f, -1, 0.10f, 0.000f, 1.00f},
        {"Super Cloud",  W_SAW, 4, 17, 0.16f, 0, 0, 0, 0, 1, 4.2f, 1.0f, -1, 0.00f, 0.000f, 0.90f},
        {"Choir Ah",     W_VOX, 3, 12, 0.00f, 0, 0, 0, 0, 1, 5.0f, 1.1f, 2, 0.28f, 0.020f, 1.25f},
        {"Choir Oo",     W_VOX, 3, 9, 0.00f, 0, 0, 0, 0, 1, 3.6f, 1.2f, 0, 0.24f, 0.012f, 1.35f},
        {"Tape Strings", W_SAW, 2, 6, 0.22f, 0, 0, 0, 0, 1, 2.6f, 0.9f, -1, 0.35f, 0.006f, 1.05f},
        {"Bowed Glass",  W_GLASS, 3, 6, 0.00f, 3.0f, 0.08f, 6, 0, 1, 4.5f, 1.5f, -1, 0.14f, 0.010f, 1.00f},
        {"Glass Organ",  W_ORGAN, 2, 5, 0.00f, 0, 0, 0, 0, 1, 4.0f, 0.6f, -1, 0.06f, 0.000f, 0.90f},
        {"Felt Warmth",  W_SOFT, 3, 8, 0.00f, 1.0f, 0.06f, 2, 0, 1, 2.8f, 0.9f, -1, 0.05f, 0.000f, 1.15f},
        {"Soft Square",  W_SQUARE, 3, 11, 0.00f, 0, 0, 0, 0, 1, 2.4f, 1.0f, -1, 0.10f, 0.000f, 0.85f},
        {"Reed Winds",   W_REED, 2, 7, 0.00f, 0, 0, 0, 0, 1, 2.8f, 0.8f, -1, 0.30f, 0.030f, 0.90f},
        {"Crystal Air",  W_SINE, 3, 7, 0.20f, 3.5f, 0.13f, 3, 0, 1, 6.0f, 1.2f, -1, 0.10f, 0.014f, 1.10f},
        {"Deep Cello",   W_REED, 3, 8, 0.00f, 0, 0, 0, 0, 1, 2.0f, 1.3f, -1, 0.25f, 0.008f, 1.10f},
    };
    return s;
}
inline const Sound* bassSounds() {
    static const Sound s[kBassSounds] = {
        {"Sub",         W_SINE, 1, 0, 0.00f, 0, 0, 0, 0, 1, 3.0f, 0.5f, -1, 0, 0, 1.00f},
        {"Round",       W_SOFT, 1, 0, 0.00f, 0, 0, 0, 0, 1, 2.5f, 0.6f, -1, 0, 0, 1.05f},
        {"Warm Saw",    W_SAW, 2, 6, 0.00f, 0, 0, 0, 0, 1, 1.6f, 0.6f, -1, 0, 0, 0.95f},
        {"Reese",       W_SAW, 3, 19, 0.00f, 0, 0, 0, 0, 1, 1.4f, 0.7f, -1, 0, 0, 0.90f},
        {"Soft Square", W_SQUARE, 1, 0, 0.00f, 0, 0, 0, 0, 1, 1.6f, 0.6f, -1, 0, 0, 0.85f},
        {"Bowed Bass",  W_REED, 2, 5, 0.00f, 0, 0, 0, 0, 1, 2.0f, 1.3f, -1, 0.22f, 0.006f, 0.95f},
        {"Organ Pedal", W_ORGAN, 1, 0, 0.00f, 0, 0, 0, 0, 1, 3.0f, 0.4f, -1, 0, 0, 0.90f},
        {"Felt Bass",   W_SINE, 1, 0, 0.00f, 1.0f, 0.22f, 0.9f, 3.5f, 0.55f, 4.0f, 0.02f, -1, 0, 0, 1.15f},
        {"Dark Pluck",  W_SAW, 2, 7, 0.00f, 0, 0, 0, 1.1f, 0.25f, 2.6f, 0.02f, -1, 0, 0, 1.15f},
        {"Fifth Drone", W_SOFT, 2, 4, 0.00f, 0, 0, 0, 0, 1, 3.0f, 1.5f, -1, 0, 0, 1.00f},
        {"Growl",       W_SINE, 1, 0, 0.00f, 0.5f, 0.30f, 30, 0, 1, 4.0f, 0.7f, -1, 0, 0, 0.85f},
        {"Hollow",      W_GLASS, 2, 6, 0.00f, 0, 0, 0, 0, 1, 3.5f, 0.8f, -1, 0.05f, 0, 1.00f},
    };
    return s;
}
inline const Sound* melodySounds() {
    static const Sound s[kMelodySounds] = {
        {"Felt Keys",   W_SOFT, 2, 5, 0.00f, 1.0f, 0.16f, 0.7f, 3.0f, 0.25f, 3.5f, 0.02f, -1, 0, 0, 1.15f},
        {"Glass Bell",  W_SINE, 2, 4, 0.00f, 3.5f, 0.28f, 1.6f, 4.5f, 0.08f, 6.0f, 0.02f, -1, 0, 0, 1.00f},
        {"Breath Flute",W_SOFT, 1, 0, 0.06f, 0, 0, 0, 0, 1, 3.0f, 1.0f, -1, 0.45f, 0.045f, 1.00f},
        {"Bowed Solo",  W_SAW, 2, 6, 0.00f, 0, 0, 0, 0, 1, 2.6f, 1.6f, -1, 0.45f, 0.008f, 0.85f},
        {"Soft Voice",  W_VOX, 2, 7, 0.00f, 0, 0, 0, 0, 1, 4.5f, 1.2f, 1, 0.45f, 0.020f, 1.35f},
        {"Music Box",   W_SINE, 2, 3, 0.18f, 6.99f, 0.10f, 0.35f, 2.2f, 0.0f, 7.0f, 0.01f, -1, 0, 0, 1.05f},
    };
    return s;
}

struct SynthSet {
    int sound = 0;
    float attack = 0.5f, release = 2.0f;     // seconds
    float drift = 0;                          // 0..1 pitch drift
};

struct SVoice {
    bool on = false, released = false;
    int note = 0, id = 0, wave = 0, uni = 1;
    long delay = 0;
    float vel = 1, env = 0, t = 0, pan = 0, glide = 0, glideK = 1;
    float modDepth = 0, lfo = 0, vib = 0, lp1L = 0, lp2L = 0, lp1R = 0, lp2R = 0, lastL = 0, lastR = 0;
    uint32_t ph[4] = {}, php = 0, phm = 0;
    float hit = 0, kz1 = 0, kz2 = 0, trem = 0;
    Sound sd{};
};

// a mouth: three resonances a side
struct Mouth {
    float z[12] = {}, g[3] = {}, k[3] = {}, a[3] = {}, amp[3] = {}; int vowel = -2; float fs = 0; int hot = 0;
    void set(int v, float rate) {
        if (v == vowel && rate == fs) return;
        vowel = v; fs = rate;
        static const float F[4][3] = { {350, 750, 2400}, {480, 900, 2550}, {750, 1150, 2700}, {550, 1750, 2500} };
        static const float A[4][3] = { {1.0f, 0.35f, 0.08f}, {1.0f, 0.55f, 0.12f}, {0.9f, 0.75f, 0.25f}, {0.9f, 0.55f, 0.30f} };
        for (int j = 0; j < 3; j++) {
            g[j] = std::tan(3.14159265f * std::min(0.4f, F[v][j] / rate)); k[j] = 1.0f / (4.0f + 3.0f * float(j)); a[j] = 1.0f / (1.0f + g[j] * (g[j] + k[j]));
            amp[j] = A[v][j] * k[j] * 2.6f;
        }
    }
    void clear() { std::memset(z, 0, sizeof z); hot = 0; }
    void render(const float* il, const float* ir, float* l, float* r, int n) {
        for (int i = 0; i < n; i++) if (il[i] != 0.0f || ir[i] != 0.0f) { hot = int(fs * 0.1f / TICK); break; }
        if (hot <= 0) return;
        if (--hot == 0) { clear(); return; }
        for (int j = 0; j < 3; j++) {
            float a1 = z[4 * j], b1 = z[4 * j + 1], a2 = z[4 * j + 2], b2 = z[4 * j + 3];
            const float gg = g[j], aa = a[j], am = amp[j];
            for (int i = 0; i < n; i++) {
                const float bl = aa * (a1 + gg * (il[i] - b1)), ql = b1 + gg * bl; a1 = 2 * bl - a1; b1 = 2 * ql - b1;
                const float br = aa * (a2 + gg * (ir[i] - b2)), qr = b2 + gg * br; a2 = 2 * br - a2; b2 = 2 * qr - b2;
                l[i] += bl * am; r[i] += br * am;
            }
            z[4 * j] = a1; z[4 * j + 1] = b1; z[4 * j + 2] = a2; z[4 * j + 3] = b2;
        }
        for (int i = 0; i < n; i++) { l[i] += 0.12f * il[i]; r[i] += 0.12f * ir[i]; }
    }
};

template <int N>
class Synth {
public:
    SVoice v[N];
    Rng rng;
    void clear(uint32_t seed = 1) { for (auto& x : v) x = SVoice{}; for (auto& m : mouth_) m.clear(); dl_ = dr_ = 0; rng.s = hash32(seed) | 1u; drift_ = 0; }
    int sounding() const { int n = 0; for (auto& x : v) n += x.on; return n; }
    bool holds(int id, int note) const { for (auto& x : v) if (x.on && !x.released && x.id == id && x.note == note) return true; return false; }

    void start(int note, float vel, float pan, const Sound& sd, int id, long delay = 0, float glideFrom = 0, float glideSecs = 0, float fs = 44100) {
        SVoice* x = nullptr;
        for (auto& c : v) if (!c.on) { x = &c; break; }
        if (!x) {
            float q = 1e9f;
            for (auto& c : v) { const float w = c.env * (c.released ? 0.3f : 1.0f); if (w < q) { q = w; x = &c; } }
            dl_ += x->lastL; dr_ += x->lastR;                              // the stolen voice slides to zero
        }
        *x = SVoice{};
        x->on = true; x->note = note; x->id = id; x->vel = vel; x->pan = clampf(pan, -1, 1); x->sd = sd; x->delay = delay;
        x->modDepth = sd.index; x->hit = sd.knock;
        x->glide = glideFrom; x->glideK = glideSecs > 0 ? std::exp(-float(TICK) / (glideSecs * 0.3f * fs)) : 0.0f;
        for (int j = 0; j < 4; j++) x->ph[j] = sd.wave == W_SINE && sd.decay > 0 ? 0u : rng.next();
        x->php = rng.next(); x->lfo = rng.uni(); x->vib = rng.uni();
    }
    void let(SVoice& x) { if (x.on) x.released = true; }
    void release(int id) { for (auto& x : v) if (x.id == id) let(x); }
    void releaseNote(int id, int note) { for (auto& x : v) if (x.id == id && x.note == note && !x.released) { let(x); } }
    void releaseAll() { for (auto& x : v) let(x); }

    // adds to l/r; mono = both the same (the bass)
    void render(const Waves& w, const SynthSet& s, float bend, float vibrato, float* l, float* r, int n, float fs, bool mono) {
        float ml[TICK] = {}, mr[TICK] = {};
        int vowel = -1;
        const float dt = float(n) / fs;
        drift_ += dt * 0.11f; drift_ -= std::floor(drift_);
        for (auto& x : v) {
            if (!x.on) continue;
            if (x.delay > 0) { x.delay -= n; if (x.released) x.on = false; continue; }
            const Sound& sd = x.sd;
            const float att = std::max(0.004f, s.attack * sd.attack);
            const float e0 = x.env;
            x.t += dt;
            if (x.released) x.env *= std::exp(-6.9f * dt / std::max(0.03f, s.release));
            else {
                float target = 1.0f;
                if (sd.decay > 0 && x.t > att) target = sd.sustain + (1.0f - sd.sustain) * std::exp(-(x.t - att) * 4.0f / sd.decay);
                if (x.t <= att) { const float k = x.t / att; x.env = std::max(x.env, k * k * (3.0f - 2.0f * k)); }
                else x.env += (target - x.env) * std::min(1.0f, dt * (sd.quick ? 400.0f : 20.0f));
            }
            x.glide *= x.glideK; if (std::fabs(x.glide) < 0.003f) x.glide = 0;
            x.lfo += 0.23f * dt; x.lfo -= std::floor(x.lfo); x.vib += (4.9f + 0.6f * x.pan) * dt; x.vib -= std::floor(x.vib);
            const float late = sat((x.t - 0.4f) * 0.8f);
            const float st = bend + x.glide + (vibrato * 0.35f + sd.vib * 0.16f * late) * std::sin(kTau * x.vib)
                             + s.drift * 0.22f * std::sin(kTau * (x.lfo + drift_));
            const float hz = midiHz(float(x.note) + (sd.drop > 0 || sd.shift != 0 ? st + sd.shift + sd.drop * std::exp(-x.t / sd.dropT) : st)), k32 = 4294967296.0f / fs;
            const int uni = sd.uni;
            uint32_t inc[4];
            const float* tab = w.get(sd.wave, hz);
            for (int j = 0; j < uni; j++) {
                const float c = uni == 1 ? 0.0f : (float(j) / float(uni - 1) - 0.5f) * 2.0f;
                inc[j] = uint32_t(std::min(0.45f * fs, hz * (1.0f + sd.detune * c * (0.00058f) + 0.0011f * c * std::sin(kTau * (x.lfo + 0.23f * float(j))))) * k32);
            }
            const uint32_t incP = uint32_t(std::min(0.45f * fs, hz * 2.003f) * k32);
            const uint32_t incM = uint32_t(std::min(0.45f * fs, hz * sd.ratio) * k32);
            const float* tabP = w.get(sd.wave, hz * 2.0f);
            if (sd.index > 0 && sd.idecay > 0) x.modDepth = sd.index * (0.25f + 0.75f * std::exp(-x.t * 3.0f / sd.idecay)) * (0.6f + 0.4f * x.vel);
            const float fm = hz * sd.ratio < 0.3f * fs ? x.modDepth * 4294967296.0f * clampf(880.0f / std::max(880.0f, hz), 0.2f, 1.0f) : 0.0f;
            const float cut = std::min(0.42f * fs, hz * std::exp2(sd.open * (0.55f + 0.45f * x.vel) * (0.6f + 0.4f * x.env) + (sd.fall > 0 ? sd.fall * std::exp(-x.t / sd.fallT) : 0.0f)));
            const float g = 1.0f - std::exp(-kTau * cut / fs);
            const float lev = 0.20f * sd.gain * x.vel * std::pow(220.0f / std::max(110.0f, hz), 0.18f) / std::sqrt(float(uni) * 0.6f + 0.4f);
            float a[TICK] = {}, b[TICK] = {}, crack[TICK] = {};
            for (int i = 0; i < n; i++) {
                uint32_t mod = 0;
                if (fm > 0) { mod = uint32_t(int32_t(Waves::sine(w, x.phm) * fm * 0.5f)); x.phm += incM; }
                for (int j = 0; j < uni; j++) {
                    const float o = Waves::read(tab, x.ph[j] + mod); x.ph[j] += inc[j];
                    if (uni == 1) { a[i] += o * 0.8f; b[i] += o * 0.8f; }
                    else if (j & 1) { b[i] += o; a[i] += o * 0.25f; } else { a[i] += o; b[i] += o * 0.25f; }
                }
                if (sd.oct > 0) { const float o = Waves::read(tabP, x.php) * sd.oct; x.php += incP; a[i] += o; b[i] += o; }
                if (sd.noise > 0) { const float o = rng.bi() * sd.noise * 6.0f; a[i] += o; b[i] += o; }
            }
            if (x.hit > 1e-4f) {                                          // past the voice filter's reach: a band of its own
                const float kg = std::tan(3.14159265f * clampf(sd.knockHz / fs, 0.0005f, 0.42f)), ka = 1.0f / (1.0f + kg * (kg + 0.8f)), kd = std::exp(-1.0f / (sd.knockT * fs));
                const float loud = (0.3f + 0.7f * x.vel);
                for (int i = 0; i < n; i++) {
                    const float v1 = ka * (x.kz1 + kg * (rng.bi() - x.kz2)), v2 = x.kz2 + kg * v1;
                    x.kz1 = 2 * v1 - x.kz1; x.kz2 = 2 * v2 - x.kz2;
                    crack[i] = v1 * x.hit * loud; x.hit *= kd;
                }
            }
            float* dl = sd.vowel >= 0 ? ml : l; float* dr = sd.vowel >= 0 ? mr : r;
            if (sd.vowel >= 0) vowel = sd.vowel;
            const float pl = mono ? 1.0f : 1.0f - 0.55f * std::max(0.0f, x.pan), pr = mono ? 1.0f : 1.0f + 0.55f * std::min(0.0f, x.pan);
            float e = e0; const float de = (x.env - e0) / float(n);
            float wobble = 0;
            if (sd.trem > 0) { x.trem += sd.tremHz * dt; x.trem -= std::floor(x.trem); wobble = 0.5f - 0.5f * std::cos(kTau * x.trem); }
            for (int i = 0; i < n; i++) {
                e += de;
                if (mono) a[i] = b[i] = 0.5f * (a[i] + b[i]);
                x.lp1L += g * (a[i] - x.lp1L); x.lp2L += g * (x.lp1L - x.lp2L);
                x.lp1R += g * (b[i] - x.lp1R); x.lp2R += g * (x.lp1R - x.lp2R);
                x.lastL = x.lp2L * e * lev * pl; x.lastR = x.lp2R * e * lev * pr;
                if (crack[i] != 0.0f) { x.lastL += crack[i] * lev * pl; x.lastR += crack[i] * lev * pr; }
                if (sd.trem > 0) { const float q = 1.0f - sd.trem * wobble; x.lastL *= q; x.lastR *= q; }
                dl[i] += x.lastL; dr[i] += x.lastR;
            }
            if ((x.released && x.env < 2e-4f) || (sd.decay > 0 && sd.sustain <= 0.001f && x.t > att + sd.decay && x.env < 1e-3f && x.hit < 1e-3f)) { x.on = false; }
        }
        if (vowel >= 0) lastVowel_ = vowel;
        if (lastVowel_ >= 0) { mouth_[0].set(lastVowel_, fs); mouth_[0].render(ml, mr, l, r, n); }
        if (std::fabs(dl_) + std::fabs(dr_) > 1e-6f) for (int i = 0; i < n; i++) { l[i] += dl_; r[i] += dr_; dl_ *= 0.99f; dr_ *= 0.99f; }
    }
private:
    Mouth mouth_[1];
    int lastVowel_ = -1;
    float dl_ = 0, dr_ = 0, drift_ = 0;
};

// ---- Air: weather made of noise ------------------------------------------------------------------------------------------------
constexpr int kAirSounds = 12;
static const char* const kAirNames[kAirSounds] = { "Wind", "High Wind", "Breath", "Vinyl Dust", "Rain", "Drizzle", "Sea Wash", "Room Hush", "Tape Hiss", "Camp Fire", "Leaves", "Night Air" };

struct Svf {                                              // state variable filter, one channel
    float z1 = 0, z2 = 0, g = 0.1f, k = 1.0f, a = 0.5f;
    void set(float hz, float res, float fs) { g = std::tan(3.14159265f * clampf(hz / fs, 0.0005f, 0.45f)); k = res; a = 1.0f / (1.0f + g * (g + k)); }
    float bp(float x) { const float v1 = a * (z1 + g * (x - z2)), v2 = z2 + g * v1; z1 = 2 * v1 - z1; z2 = 2 * v2 - z2; return v1; }
    float lp(float x) { const float v1 = a * (z1 + g * (x - z2)), v2 = z2 + g * v1; z1 = 2 * v1 - z1; z2 = 2 * v2 - z2; return v2; }
    float hp(float x) { const float v1 = a * (z1 + g * (x - z2)), v2 = z2 + g * v1; z1 = 2 * v1 - z1; z2 = 2 * v2 - z2; return x - k * v1 - v2; }
};

class Air {
public:
    void clear(uint32_t seed = 3) { for (auto& f : f_) f = Svf{}; for (auto& d : drop_) d = Drop{}; rng_.s = hash32(seed) | 1u; t_ = 0; w_[0] = w_[1] = 0.5f; tg_[0] = tg_[1] = 0.5f; hum_ = 0; next_ = 0; amp_ = 0; }
    // level 0..1 glides; gust 0..1
    void render(int kind, float level, float gust, float* l, float* r, int n, float fs) {
        const float a0 = amp_;
        amp_ += (level - amp_) * std::min(1.0f, float(n) / (0.25f * fs));
        if (amp_ < 1e-5f && level <= 0) { amp_ = 0; return; }
        t_ += double(n) / fs;
        for (int c = 0; c < 2; c++) {                     // two slow random walks: the gusts
            if (rng_.uni() < float(n) / (fs * 1.7f)) tg_[c] = rng_.uni();
            w_[c] += (tg_[c] - w_[c]) * std::min(1.0f, float(n) / (fs * 0.9f));
        }
        const float g = 0.25f + 1.5f * gust;
        const float wl = clampf(0.5f + (w_[0] - 0.5f) * g, 0.0f, 1.0f), wr = clampf(0.5f + (w_[1] - 0.5f) * g, 0.0f, 1.0f);
        float gainL = 1, gainR = 1, dropRate = 0, dropHz = 0, dropQ = 0.2f, dropLen = 0.004f, dropAmp = 0;
        int mode = 0;                                       // 0 band, 1 low pass, 2 high pass
        float hzL = 800, hzR = 800, res = 1.0f, lev = 0.5f;
        switch (kind) {
            case 0: hzL = 260 + 900 * wl * wl; hzR = 260 + 900 * wr * wr; res = 0.45f; lev = 0.60f; gainL = 0.35f + wl; gainR = 0.35f + wr; break;
            case 1: hzL = 1500 + 2600 * wl * wl; hzR = 1500 + 2600 * wr * wr; res = 0.20f; lev = 0.22f; gainL = 0.2f + wl * wl; gainR = 0.2f + wr * wr; break;
            case 2: { const float b = 0.5f + 0.5f * std::sin(float(std::fmod(t_ * 0.19, 1.0)) * kTau); hzL = hzR = 700 + 900 * b; res = 0.8f; lev = 0.60f; gainL = gainR = b * b; break; }
            case 3: mode = 2; hzL = hzR = 5200; res = 1.4f; lev = 0.12f; dropRate = 11 + 14 * gust; dropHz = 2600; dropQ = 1.2f; dropLen = 0.004f; dropAmp = 1.0f; break;
            case 4: hzL = hzR = 3200; res = 1.5f; lev = 0.14f; dropRate = 90 + 160 * wl; dropHz = 2800; dropQ = 0.12f; dropLen = 0.006f; dropAmp = 0.20f; break;
            case 5: hzL = hzR = 4500; res = 1.5f; lev = 0.05f; dropRate = 14 + 26 * wl; dropHz = 1900; dropQ = 0.04f; dropLen = 0.02f; dropAmp = 0.30f; break;
            case 6: { const float a1 = 0.5f - 0.5f * std::cos(float(std::fmod(t_ * 0.11, 1.0)) * kTau), a2 = 0.5f - 0.5f * std::cos(float(std::fmod(t_ * 0.083 + 0.3, 1.0)) * kTau);
                      mode = 1; hzL = 350 + 2800 * a1 * a1 * a1; hzR = 350 + 2800 * a2 * a2 * a2; res = 1.3f; lev = 0.45f; gainL = 0.12f + a1 * a1; gainR = 0.12f + a2 * a2; break; }
            case 7: mode = 1; hzL = hzR = 420; res = 1.6f; lev = 0.55f; break;
            case 8: mode = 2; hzL = hzR = 3200; res = 1.4f; lev = 0.19f; break;
            case 9: mode = 1; hzL = hzR = 260 + 120 * wl; res = 1.0f; lev = 0.35f; dropRate = 5 + 20 * wr; dropHz = 1800; dropQ = 0.5f; dropLen = 0.003f; dropAmp = 0.55f; break;
            case 10: hzL = 3400; hzR = 3900; res = 1.2f; lev = 0.08f; dropRate = 60 + 500 * wl * wl * gust + 60 * wr; dropHz = 4200; dropQ = 0.7f; dropLen = 0.003f; dropAmp = 0.75f; break;
            default: mode = 1; hzL = hzR = 600; res = 1.4f; lev = 0.22f; break;
        }
        f_[0].set(hzL, res, fs); f_[1].set(hzR, res, fs);
        float e = a0; const float de = (amp_ - a0) / float(n);
        for (int i = 0; i < n; i++) {
            e += de;
            const float x = rng_.bi(), y = rng_.bi();
            float a = mode == 0 ? f_[0].bp(x) : mode == 1 ? f_[0].lp(x) : f_[0].hp(x);
            float b = mode == 0 ? f_[1].bp(y) : mode == 1 ? f_[1].lp(y) : f_[1].hp(y);
            a *= lev * gainL; b *= lev * gainR;
            if (dropRate > 0 && --next_ <= 0) {
                next_ = long(fs / dropRate * (0.2f + 1.6f * rng_.uni()));
                for (auto& d : drop_) if (d.env < 1e-3f) {
                    d.env = dropAmp * (0.15f + 0.85f * rng_.uni() * rng_.uni()); d.k = std::exp(-1.0f / (dropLen * (0.5f + rng_.uni()) * fs));
                    const float p = rng_.bi(); d.l = panL(p); d.r = panR(p); d.f.z1 = d.f.z2 = 0; d.f.set(dropHz * (0.6f + 0.9f * rng_.uni()), dropQ, fs); break; }
            }
            if (dropRate > 0) for (auto& d : drop_) if (d.env >= 1e-3f) { const float o = d.f.bp(rng_.bi()) * d.env; d.env *= d.k; a += o * d.l; b += o * d.r; }
            if (kind == 11) {                              // two crickets far off
                for (int c = 0; c < 2; c++) {
                    const float ph = float(std::fmod(t_ * (c ? 2.1 : 1.7) + double(i) / fs * (c ? 2.1 : 1.7) + 0.37 * c, 1.0));
                    if (ph < 0.22f) {
                        const float pulse = float(std::fmod(ph * 14.0f, 1.0f));
                        cr_[c] += (c ? 4650.0f : 4300.0f) / fs; cr_[c] -= std::floor(cr_[c]);
                        const float tri = 4.0f * std::fabs(cr_[c] - 0.5f) - 1.0f;
                        const float o = tri * (pulse < 0.5f ? pulse * (0.5f - pulse) * 16.0f : 0.0f) * 0.035f;
                        (c ? b : a) += o;
                    }
                }
            }
            l[i] += a * e; r[i] += b * e;
        }
    }
private:
    struct Drop { float env = 0, k = 0.99f, l = 0.7f, r = 0.7f; Svf f; };
    Svf f_[2]; Drop drop_[16]; Rng rng_;
    double t_ = 0; float w_[2] = {0.5f, 0.5f}, tg_[2] = {0.5f, 0.5f}, hum_ = 0, amp_ = 0, cr_[2] = {0, 0}; long next_ = 0;
};

// ---- pings: ringing partials (the Shimmer layer, and the bells of Place) --------------------------------------------------------
struct PingSound { const char* name; float ratio[3], amp[3], decay, attack; int octave, order; float rate, gain; };
constexpr int kShimmerSounds = 12;
inline const PingSound* shimmerSounds() {
    static const PingSound s[kShimmerSounds] = {
        {"Glass Pings",   {1, 2.76f, 5.4f},  {1, .28f, .08f}, 2.2f, .004f, 2, 0, 1.0f, 1.00f},
        {"Music Box",     {1, 3.0f, 6.98f},  {1, .22f, .10f}, 1.3f, .002f, 2, 1, 1.0f, 1.00f},
        {"Starlight",     {1, 1.003f, 2.0f}, {.8f, .8f, .18f}, 3.5f, .30f, 2, 0, 0.7f, 0.85f},
        {"Water Drops",   {1, 1.58f, 3.1f},  {1, .25f, .06f}, 0.45f, .002f, 2, 0, 1.3f, 1.10f},
        {"High Bells",    {1, 2.0f, 4.2f},   {1, .40f, .18f}, 3.0f, .003f, 3, 0, 0.6f, 0.65f},
        {"Harmonics",     {1, 2.0f, 3.0f},   {.7f, .45f, .25f}, 2.6f, .08f, 1, 1, 0.8f, 0.90f},
        {"Soft Marimba",  {1, 3.93f, 9.2f},  {1, .16f, .03f}, 0.8f, .006f, 1, 0, 1.2f, 1.20f},
        {"Crystal",       {1, 4.07f, 7.3f},  {1, .35f, .14f}, 1.8f, .002f, 2, 2, 1.0f, 0.90f},
        {"Chime Cascade", {1, 2.41f, 4.95f}, {1, .45f, .22f}, 2.0f, .003f, 2, 2, 1.8f, 0.70f},
        {"Rising Arp",    {1, 2.0f, 3.99f},  {1, .25f, .10f}, 1.1f, .006f, 1, 1, 1.6f, 0.90f},
        {"Breath Notes",  {1, 2.0f, 1.006f}, {1, .10f, .6f}, 2.2f, .45f, 1, 0, 0.6f, 1.90f},
        {"Bow Sparks",    {1, 2.01f, 3.02f}, {.8f, .5f, .3f}, 3.2f, .6f, 2, 0, 0.5f, 2.20f},
    };
    return s;
}

template <int N>
class Pings {
public:
    void clear() { for (auto& x : v_) x = P{}; }
    void strike(float note, float vel, float pan, const PingSound& s, float decayMul, float fs) {
        P* x = &v_[0];
        float q = 1e9f;
        for (auto& c : v_) { if (!c.on) { x = &c; break; } if (c.env < q) { q = c.env; x = &c; } }
        const float hz = midiHz(note), pl = panL(pan), pr = panR(pan);
        const bool stolen = x->on;
        if (stolen) { sl_ += x->lastL; sr_ += x->lastR; }
        *x = P{};
        x->on = true; x->env = 1;
        float norm = 0;
        for (int j = 0; j < 3; j++) norm += s.amp[j];
        for (int j = 0; j < 3; j++) {
            const float f = hz * s.ratio[j];
            if (f > 0.42f * fs) continue;
            const float w = kTau * f / fs, t60 = std::max(0.05f, s.decay * decayMul / (j && s.ratio[j] > 1.5f ? 1.0f + 0.5f * float(j) : 1.0f));
            const float d = std::exp(-6.9f / (t60 * fs));
            x->re[j] = 1; x->im[j] = 0; x->c[j] = std::cos(w) * d; x->s[j] = std::sin(w) * d;
            x->a[j] = s.amp[j] / norm * vel * s.gain * 0.16f;
        }
        x->gl = pl; x->gr = pr; x->att = 0; x->attK = 1.0f / (std::max(0.001f, s.attack) * fs);
        x->life = long(std::max(0.1f, s.decay * decayMul + s.attack) * fs);
    }
    void render(float* l, float* r, int n) {
        for (auto& x : v_) {
            if (!x.on) continue;
            float o[TICK] = {};
            for (int j = 0; j < 3; j++) {
                float re = x.re[j], im = x.im[j]; const float c = x.c[j], s = x.s[j], a = x.a[j];
                for (int i = 0; i < n; i++) { const float m = re * c - im * s; im = re * s + im * c; re = m; o[i] += im * a; }
                x.re[j] = re; x.im[j] = im;
            }
            for (int i = 0; i < n; i++) {
                x.att = std::min(1.0f, x.att + x.attK);
                x.lastL = o[i] * x.att * x.gl; x.lastR = o[i] * x.att * x.gr; l[i] += x.lastL; r[i] += x.lastR;
            }
            x.env = std::fabs(x.re[0]) + std::fabs(x.im[0]);
            if ((x.life -= n) <= 0 || x.env < 1e-4f) x.on = false;
        }
        if (std::fabs(sl_) + std::fabs(sr_) > 1e-6f) for (int i = 0; i < n; i++) { l[i] += sl_; r[i] += sr_; sl_ *= 0.99f; sr_ *= 0.99f; }
    }
private:
    struct P { bool on = false; float env = 0, re[3] = {}, im[3] = {}, c[3] = {}, s[3] = {}, a[3] = {}, gl = 0, gr = 0, att = 0, attK = 0, lastL = 0, lastR = 0; long life = 0; };
    P v_[N];
    float sl_ = 0, sr_ = 0;
};

// ---- Place: slow textures behind everything --------------------------------------------------------------------------------------
constexpr int kPlaceSounds = 12;
static const char* const kPlaceNames[kPlaceSounds] = { "Far Bells", "Temple Bowls", "Low Drone", "Fifth Drone", "Grain Cloud", "Grain Octaves", "Distant Choir", "Wind Chimes", "Whale Song", "Night Crickets", "Deep Pulse", "Harp Echoes" };

class Place {
public:
    static constexpr int kRing = 1 << 17;                   // three seconds of the pad, for the grains
    Place() : gl_(kRing, 0.0f), gr_(kRing, 0.0f) {}
    void clear(uint32_t seed = 9) {
        bells_.clear(); std::fill(gl_.begin(), gl_.end(), 0.0f); std::fill(gr_.begin(), gr_.end(), 0.0f); w_ = 0; rng_.s = hash32(seed) | 1u;
        for (auto& g : grain_) g = Grain{};
        for (auto& p : ph_) p = 0;
        for (auto& a : amp_) a = 0;
        lp_[0] = lp_[1] = lp_[2] = lp_[3] = 0; lev_ = 0; spawn_ = 0; t_ = 0; wh_ = 0; whEnv_ = 0; whT_ = 0;
    }
    void hear(const float* l, const float* r, int n) {      // what the pad plays goes into the grain memory
        for (int i = 0; i < n; i++) { gl_[size_t(w_)] = l[i]; gr_[size_t(w_)] = r[i]; w_ = (w_ + 1) & (kRing - 1); }
    }
    // an event of the beat clock: bells, chimes, harp
    void event(int kind, const Step& st, uint32_t h, float fs) {
        const int pc = [&] { int list[12], n = 0; for (int i = 0; i < 12; i++) if (st.set >> i & 1) list[n++] = i; return n ? list[h % uint32_t(n)] : st.rootPc; }();
        const float pan = hashUni(h, 2) * 1.6f - 0.8f;
        static const PingSound bell = {"", {1, 2.4f, 4.1f}, {1, .35f, .12f}, 5.0f, .02f, 0, 0, 1, 0.75f};
        static const PingSound bowl = {"", {1, 1.004f, 2.73f}, {.8f, .7f, .3f}, 9.0f, .08f, 0, 0, 1, 0.80f};
        static const PingSound chime = {"", {1, 2.76f, 5.4f}, {1, .4f, .2f}, 2.6f, .003f, 0, 0, 1, 0.55f};
        static const PingSound harp = {"", {1, 2.0f, 3.0f}, {1, .35f, .16f}, 2.4f, .004f, 0, 0, 1, 0.70f};
        if (kind == 0) bells_.strike(float(60 + pc + 12 * int(h >> 8 & 1)), 0.5f + 0.3f * hashUni(h, 3), pan, bell, 1, fs);
        else if (kind == 1) bells_.strike(float(48 + pc), 0.7f, pan * 0.5f, bowl, 1, fs);
        else if (kind == 7) for (int k = 0; k < 3; k++) bells_.strike(float(84 + pc + (k == 1 ? 7 : k == 2 ? 12 : 0)), 0.85f - 0.18f * float(k), pan + 0.2f * float(k - 1), chime, 0.6f + 0.3f * float(k), fs);
        else if (kind == 11) bells_.strike(float(60 + pc), 0.5f + 0.3f * hashUni(h, 4), pan, harp, 1, fs);
    }
    void render(const Waves& w, int kind, float level, const Step& st, int key, float beatPulse, float* l, float* r, int n, float fs) {
        const float l0 = lev_;
        lev_ += (level - lev_) * std::min(1.0f, float(n) / (1.2f * fs));
        t_ += double(n) / fs;
        float tl[TICK] = {}, tr[TICK] = {};
        bells_.render(tl, tr, n);
        const bool live = lev_ > 1e-4f || level > 0;
        if (live && (kind == 2 || kind == 3 || kind == 6 || kind == 10)) drone(w, kind, st, key, beatPulse, tl, tr, n, fs);
        if (live && (kind == 4 || kind == 5)) grains(kind, tl, tr, n, fs);
        if (live && kind == 8) whale(w, st, tl, tr, n, fs);
        if (live && kind == 9) crickets(tl, tr, n, fs);
        float e = l0; const float de = (lev_ - l0) / float(n);
        for (int i = 0; i < n; i++) { e += de; l[i] += tl[i] * e; r[i] += tr[i] * e; }
    }
private:
    void drone(const Waves& w, int kind, const Step& st, int key, float beatPulse, float* l, float* r, int n, float fs) {
        // long held tones on the key note (the choir follows the chord); none lower than C3
        float note[4];
        if (kind == 6) { note[0] = float(60 + st.rootPc); note[1] = float(60 + mod12(st.rootPc + st.b)); note[2] = float(72 + mod12(st.rootPc + st.a)); note[3] = note[0]; }
        else { note[0] = float(48 + key); note[1] = kind == 2 ? float(48 + key) : float(55 + key); note[2] = float(60 + key); note[3] = float(kind == 3 ? 67 + key : 60 + key); }
        const int wave = kind == 6 ? W_VOX : kind == 2 ? W_REED : kind == 10 ? W_SOFT : W_SAW;
        for (int j = 0; j < 4; j++) {
            const float lfo = std::sin(kTau * float(std::fmod(t_ * (0.031 + 0.017 * j) + 0.23 * j, 1.0)));
            float want = (0.55f + 0.45f * lfo) * (j < 2 ? 0.075f : 0.04f);
            if (kind == 10) want *= 0.25f + 1.6f * beatPulse;
            if (kind == 6) want *= 0.9f;
            const float hz = midiHz(note[j]) * (1.0f + 0.0016f * float(j - 1) + 0.0007f * lfo);
            const float* tab = w.get(wave, hz);
            const uint32_t inc = uint32_t(hz * (4294967296.0f / fs));
            float a = amp_[j]; const float da = (want - a) * std::min(1.0f, float(n) / (0.05f * fs)) / float(n);
            const float pl = j & 1 ? 0.45f : 1.0f, pr = j & 1 ? 1.0f : 0.45f;
            for (int i = 0; i < n; i++) { a += da; const float o = Waves::read(tab, ph_[j]) * a; ph_[j] += inc; l[i] += o * pl; r[i] += o * pr; }
            amp_[j] = a;
        }
        const float g = 1.0f - std::exp(-kTau * (kind == 6 ? 1100.0f : kind == 2 ? 520.0f : 900.0f) / fs);
        for (int i = 0; i < n; i++) { lp_[0] += g * (l[i] - lp_[0]); lp_[1] += g * (lp_[0] - lp_[1]); lp_[2] += g * (r[i] - lp_[2]); lp_[3] += g * (lp_[2] - lp_[3]); l[i] = lp_[1] * 1.5f; r[i] = lp_[3] * 1.5f; }
    }
    void grains(int kind, float* l, float* r, int n, float fs) {
        spawn_ -= n;
        if (spawn_ <= 0) {
            spawn_ = long(fs * (0.07f + 0.05f * rng_.uni()));
            for (auto& g : grain_) if (g.left <= 0) {
                const float speed = kind == 5 ? (rng_.uni() < 0.45f ? 2.0f : rng_.uni() < 0.5f ? 0.5f : 1.0f) : 1.0f;
                const long len = long(fs * (0.18f + 0.35f * rng_.uni()));
                g.left = g.len = len; g.speed = speed;
                g.pos = float((w_ - int(len * std::max(1.0f, speed)) - int(fs * (0.05f + 1.6f * rng_.uni())) + kRing * 2) & (kRing - 1));
                const float p = rng_.bi() * 0.85f; g.gl = panL(p); g.gr = panR(p); break; }
        }
        for (auto& g : grain_) {
            if (g.left <= 0) continue;
            for (int i = 0; i < n && g.left > 0; i++, g.left--) {
                const float x = float(g.left) / float(g.len), win = 4.0f * x * (1.0f - x);
                const int k = int(g.pos) & (kRing - 1); const float f = g.pos - std::floor(g.pos);
                const float a = gl_[size_t(k)] + f * (gl_[size_t((k + 1) & (kRing - 1))] - gl_[size_t(k)]);
                const float b = gr_[size_t(k)] + f * (gr_[size_t((k + 1) & (kRing - 1))] - gr_[size_t(k)]);
                l[i] += a * win * win * g.gl * 0.55f; r[i] += b * win * win * g.gr * 0.55f;
                g.pos += g.speed; if (g.pos >= float(kRing)) g.pos -= float(kRing);
            }
        }
    }
    void whale(const Waves& w, const Step& st, float* l, float* r, int n, float fs) {
        const float dt = float(n) / fs;
        whT_ -= dt;
        if (whT_ <= 0) {
            whT_ = 6.0f + 6.0f * rng_.uni(); whLen_ = 3.0f + 2.0f * rng_.uni();
            whFrom_ = float(57 + st.rootPc) + (rng_.uni() < 0.5f ? -5.0f : 7.0f); whTo_ = float(57 + mod12(st.rootPc + st.b)); whPos_ = 0;
        }
        const float e0 = whEnv_;
        whPos_ += dt / std::max(1.0f, whLen_);
        const float p = sat(whPos_);
        whEnv_ = p < 1.0f ? std::sin(3.14159f * p) : 0.0f; whEnv_ *= whEnv_;
        const float s = p * p * (3 - 2 * p), note = whFrom_ + (whTo_ - whFrom_) * s + 0.3f * p * std::sin(kTau * float(std::fmod(t_ * 4.3, 1.0)));
        const float hz = midiHz(note);
        const uint32_t inc = uint32_t(hz * (4294967296.0f / fs));
        float e = e0; const float de = (whEnv_ - e0) / float(n);
        for (int i = 0; i < n; i++) {
            e += de;
            const float o = Waves::read(w.get(W_SOFT, hz), wh_) * e * 0.20f; wh_ += inc;
            lp_[0] += 0.12f * (o - lp_[0]); l[i] += o * 0.7f + lp_[0] * 0.3f; r[i] += o * 0.4f + lp_[0] * 0.8f;
        }
    }
    void crickets(float* l, float* r, int n, float fs) {
        // carrier about 4.5 kHz, a chirp of pulses at about 30 a second (tree and field crickets)
        for (int c = 0; c < 3; c++) {
            const float rate = 1.1f + 0.35f * float(c), hz = 4300.0f + 340.0f * float(c);
            float* o = c == 1 ? r : l; float* q = c == 1 ? l : r;
            for (int i = 0; i < n; i++) {
                const float ph = float(std::fmod((t_ + double(i) / fs) * rate + 0.31 * c, 1.0));
                if (ph > 0.3f) continue;
                const float pulse = float(std::fmod(ph / rate * 30.0f, 1.0f));
                cr_[c] += hz / fs; cr_[c] -= std::floor(cr_[c]);
                const float x = 1.0f - 2.0f * cr_[c], s = 4.0f * x * (1.0f - std::fabs(x));
                const float v = s * (pulse < 0.6f ? pulse * (0.6f - pulse) * 11.0f : 0.0f) * (c == 2 ? 0.07f : 0.16f);
                o[i] += v; q[i] += v * 0.2f;
            }
        }
    }
    struct Grain { long left = 0, len = 1; float pos = 0, speed = 1, gl = 0, gr = 0; };
    Pings<14> bells_;
    std::vector<float> gl_, gr_;
    Grain grain_[10];
    Rng rng_;
    double t_ = 0;
    int w_ = 0;
    uint32_t ph_[4] = {}, wh_ = 0;
    float amp_[4] = {}, lp_[4] = {}, lev_ = 0, whEnv_ = 0, whT_ = 0, whLen_ = 3, whFrom_ = 60, whTo_ = 67, whPos_ = 1, cr_[3] = {};
    long spawn_ = 0;
};

}  // namespace sz
