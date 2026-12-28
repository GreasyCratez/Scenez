// sz_more.h - More Melody (0.2.0): thirty-six further sounds for the melody keys, all calculated.
//
// Three makers:
//   the small synth of sz_voice.h     electric pianos, leads, mallets, bows, winds, tuned drums
//   Plucks, a string that is struck or plucked (a tuned delay line with a gentle loss, one or two strings a note, then a
//   wooden body)                      pianos, harpsichord, harp, guitars, koto, pizzicato
//   the drum kit                      twelve drums, one for each key of an octave; Snap and Octave do not move them
//
// They are a list of their own because a released list may never grow: a longer Melody Sound would move saved automation.
//
// Realtime: fixed arrays; sin, exp and pow only when a note starts or once per slice.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include "sz_voice.h"

namespace sz {

struct Pluck {
    float ring;              // seconds a middle C rings (60 dB)
    float loss;              // how fast the highs die: 0.02 wire .. 0.5 gut
    float width, place;      // the hammer or finger: how wide (part of the string), and where it lands
    float noise;             // the scrape of the attack
    float two;               // cents between two strings, 0 = one string
    float body, drive;       // wood, and an amplifier that is turned up
};
enum Maker { M_SYNTH, M_PLUCK, M_KIT };
struct More { const char* name; int maker; Sound s; Pluck p; };

inline Sound tone(int wave, int uni, float detune, float oct, float ratio, float index, float idecay, float decay, float sustain,
                  float open, float attack, int vowel, float vib, float noise, float gain) {
    Sound s{}; s.name = ""; s.wave = wave; s.uni = uni; s.detune = detune; s.oct = oct; s.ratio = ratio; s.index = index; s.idecay = idecay; s.decay = decay;
    s.sustain = sustain; s.open = open; s.attack = attack; s.vowel = vowel; s.vib = vib; s.noise = noise; s.gain = gain;
    return s;
}
// a hit on top: noise round `hz` that dies in `secs`; a pitch that falls `drop` semitones; a filter that opens and closes
inline Sound hit(Sound s, float knock, float hz, float secs, float drop = 0, float dropT = 0.03f) { s.quick = true; s.knock = knock; s.knockHz = hz; s.knockT = secs; s.drop = drop; s.dropT = dropT; return s; }
inline Sound fall(Sound s, float octaves, float secs) { s.fall = octaves; s.fallT = secs; return s; }
inline Sound shift(Sound s, float semis) { s.shift = semis; return s; }
inline Sound shake(Sound s, float hz, float depth) { s.tremHz = hz; s.trem = depth; return s; }

constexpr int kMoreSounds = 36;
inline const More* moreSounds() {
    static const Sound no{};
    static const Pluck np{};
    static const More m[kMoreSounds] = {
        // keys
        {"Grand Piano",    M_PLUCK, no, {9.0f, 0.13f, 0.10f, 0.125f, 0.05f, 1.1f, 0.30f, 0}},
        {"Old Upright",    M_PLUCK, no, {5.0f, 0.20f, 0.14f, 0.14f, 0.08f, 7.0f, 0.55f, 0}},
        {"Electric Piano", M_SYNTH, tone(W_SOFT, 2, 4, 0, 1.0f, 0.30f, 0.8f, 5.0f, 0.10f, 4.4f, .02f, -1, 0, 0, 1.0f), np},
        {"Bell Piano",     M_SYNTH, tone(W_SINE, 2, 4, 0, 13.99f, 0.09f, 0.30f, 5.0f, 0.06f, 7.0f, .02f, -1, 0, 0, 1.0f), np},
        {"Harpsichord",    M_PLUCK, no, {3.2f, 0.05f, 0.035f, 0.09f, 0.06f, 2.0f, 0.25f, 0.9f}},
        {"Church Organ",   M_SYNTH, tone(W_ORGAN, 3, 4, 0.45f, 0, 0, 0, 0, 1, 5.0f, 4.0f, -1, 0, 0.004f, 0.9f), np},
        // synths
        {"Saw Lead",       M_SYNTH, tone(W_SAW, 3, 11, 0, 0, 0, 0, 0, 1, 4.6f, .5f, -1, 0.15f, 0, 0.9f), np},
        {"Square Lead",    M_SYNTH, tone(W_SQUARE, 1, 0, 0, 0, 0, 0, 0, 1, 4.6f, .5f, -1, 0.28f, 0, 0.9f), np},
        {"Soft Lead",      M_SYNTH, tone(W_SOFT, 2, 7, 0.20f, 0, 0, 0, 0, 1, 3.4f, 2.0f, -1, 0.30f, 0, 1.0f), np},
        {"Synth Pluck",    M_SYNTH, fall(tone(W_SAW, 3, 10, 0, 0, 0, 0, 1.6f, 0.0f, 1.3f, .02f, -1, 0, 0, 1.1f), 4.0f, 0.13f), np},
        {"Synth Brass",    M_SYNTH, fall(tone(W_SAW, 3, 9, 0, 0, 0, 0, 1.2f, 0.75f, 2.9f, 7.0f, -1, 0.10f, 0, 1.0f), 1.5f, 0.35f), np},
        {"Whistle",        M_SYNTH, shift(tone(W_SINE, 1, 0, 0, 0, 0, 0, 0, 1, 5.0f, 5.0f, -1, 0.55f, 0.012f, 0.9f), 12), np},
        // plucked
        {"Harp",           M_PLUCK, no, {5.0f, 0.24f, 0.16f, 0.34f, 0.01f, 0, 0.35f, 0}},
        {"Nylon Guitar",   M_PLUCK, no, {3.2f, 0.36f, 0.13f, 0.21f, 0.04f, 0, 0.75f, 0}},
        {"Steel Guitar",   M_PLUCK, no, {5.5f, 0.12f, 0.055f, 0.15f, 0.08f, 0, 0.55f, 0.8f}},
        {"Clean Electric", M_PLUCK, no, {7.0f, 0.17f, 0.075f, 0.27f, 0.03f, 0, 0.0f, 1.2f}},
        {"Driven Guitar",  M_PLUCK, no, {9.0f, 0.12f, 0.06f, 0.18f, 0.05f, 0, 0.0f, 14.0f}},
        {"Koto",           M_PLUCK, no, {2.6f, 0.10f, 0.05f, 0.07f, 0.10f, 0, 0.45f, 0.6f}},
        // mallets
        {"Xylophone",      M_SYNTH, hit(shift(tone(W_SINE, 1, 0, 0, 3.0f, 0.22f, 0.07f, 0.75f, 0, 7.0f, .02f, -1, 0, 0, 1.0f), 12), 0.9f, 3600, 0.010f), np},
        {"Marimba",        M_SYNTH, hit(tone(W_SINE, 1, 0, 0, 4.0f, 0.13f, 0.07f, 1.7f, 0, 6.0f, .02f, -1, 0, 0, 1.0f), 0.45f, 1300, 0.014f), np},
        {"Vibraphone",     M_SYNTH, shake(hit(tone(W_SINE, 1, 0, 0, 4.0f, 0.10f, 0.35f, 6.5f, 0, 6.0f, .02f, -1, 0, 0, 1.0f), 0.12f, 2600, 0.008f), 5.2f, 0.45f), np},
        {"Glockenspiel",   M_SYNTH, hit(shift(tone(W_SINE, 1, 0, 0, 2.76f, 0.20f, 0.30f, 3.4f, 0, 7.0f, .02f, -1, 0, 0, 1.0f), 12), 0.25f, 6500, 0.006f), np},
        {"Tubular Bells",  M_SYNTH, tone(W_SINE, 2, 3, 0.30f, 1.41f, 0.34f, 2.6f, 9.0f, 0, 6.0f, .02f, -1, 0, 0, 1.0f), np},
        {"Steel Drum",     M_SYNTH, hit(tone(W_SINE, 2, 6, 0.42f, 2.0f, 0.30f, 0.22f, 2.0f, 0, 6.0f, .02f, -1, 0, 0, 1.0f), 0.30f, 1900, 0.012f, 0.35f, 0.05f), np},
        {"Thumb Piano",    M_SYNTH, hit(tone(W_SINE, 1, 0, 0.10f, 5.4f, 0.16f, 0.09f, 2.2f, 0, 6.0f, .02f, -1, 0, 0, 1.0f), 0.40f, 2400, 0.008f), np},
        // strings and winds
        {"Violin",         M_SYNTH, tone(W_SAW, 1, 0, 0, 0, 0, 0, 0, 1, 3.7f, 12.0f, 3, 0.60f, 0.012f, 1.0f), np},
        {"String Section", M_SYNTH, tone(W_SAW, 4, 14, 0, 0, 0, 0, 0, 1, 3.4f, 16.0f, -1, 0.25f, 0.004f, 1.0f), np},
        {"Low Cello",      M_SYNTH, shift(tone(W_SAW, 2, 4, 0, 0, 0, 0, 0, 1, 3.6f, 14.0f, 1, 0.45f, 0.010f, 1.0f), -12), np},
        {"Pizzicato",      M_PLUCK, no, {0.75f, 0.42f, 0.17f, 0.20f, 0.05f, 9.0f, 0.85f, 1.8f}},
        {"Clarinet",       M_SYNTH, tone(W_SQUARE, 1, 0, 0, 0, 0, 0, 0, 1, 3.0f, 7.0f, -1, 0.14f, 0.014f, 0.9f), np},
        {"Oboe",           M_SYNTH, tone(W_VOX, 1, 0, 0, 0, 0, 0, 0, 1, 4.4f, 6.0f, 3, 0.35f, 0.008f, 1.0f), np},
        {"Pan Flute",      M_SYNTH, hit(tone(W_SOFT, 1, 0, 0, 0, 0, 0, 0, 1, 2.6f, 7.0f, -1, 0.22f, 0.085f, 1.0f), 0.5f, 1500, 0.045f), np},
        // drums
        {"Tom Drums",      M_SYNTH, hit(shift(tone(W_SINE, 1, 0, 0, 1.59f, 0.10f, 0.06f, 1.1f, 0, 6.0f, .02f, -1, 0, 0, 1.0f), -24), 0.7f, 1100, 0.016f, 7.0f, 0.045f), np},
        {"Hand Drums",     M_SYNTH, hit(shift(tone(W_SINE, 1, 0, 0, 1.51f, 0.24f, 0.05f, 0.55f, 0, 6.0f, .02f, -1, 0, 0, 1.0f), -12), 1.1f, 2100, 0.012f, 2.5f, 0.02f), np},
        {"Kettle Drum",    M_SYNTH, hit(shift(tone(W_SINE, 2, 5, 0, 1.504f, 0.20f, 0.8f, 3.4f, 0, 6.0f, .02f, -1, 0, 0, 1.0f), -24), 0.45f, 700, 0.030f, 0.6f, 0.06f), np},
        {"Drum Kit",       M_KIT, no, np},
    };
    return m;
}

// one drum for each key of an octave, laid out like a finger drummer's pads: C kick, D snare, F# closed hat, A# open hat
struct Drum { float note; Sound s; };
inline const Drum& kitDrum(int pc) {
    static const auto body = [](float decay, float index, float ratio, float gain) { return tone(W_SINE, 1, 0, 0, ratio, index, 0.04f, decay, 0, 7.0f, .02f, -1, 0, 0, gain); };
    static const Drum d[12] = {
        {31, hit(body(0.95f, 0, 0, 1.70f), 0.8f, 2600, 0.006f, 26, 0.022f)},      // C  kick
        {74, hit(body(0.10f, 0.25f, 1.7f, 0.80f), 2.2f, 2300, 0.010f)},           // C# rim
        {53, hit(body(0.42f, 0.12f, 1.6f, 1.05f), 3.6f, 3300, 0.075f, 5, 0.02f)}, // D  snare
        {60, hit(body(0.01f, 0, 0, 0.60f), 7.0f, 1400, 0.055f)},                  // Eb clap
        {57, hit(body(0.28f, 0.12f, 1.6f, 0.90f), 4.2f, 4600, 0.048f, 6, 0.02f)}, // E  tight snare
        {41, hit(body(1.10f, 0.08f, 1.6f, 1.40f), 0.6f, 900, 0.016f, 7, 0.04f)},  // F  low tom
        {90, hit(body(0.01f, 0, 0, 0.15f), 3.6f, 9200, 0.014f)},                  // F# closed hat
        {46, hit(body(0.95f, 0.08f, 1.6f, 1.30f), 0.6f, 1100, 0.015f, 7, 0.04f)}, // G  mid tom
        {90, hit(body(0.01f, 0, 0, 0.15f), 3.0f, 6400, 0.034f)},                  // Ab shaker
        {52, hit(body(0.80f, 0.08f, 1.6f, 1.20f), 0.6f, 1300, 0.014f, 7, 0.04f)}, // A  high tom
        {90, hit(body(0.01f, 0, 0, 0.15f), 3.2f, 8800, 0.130f)},                  // Bb open hat
        {86, hit(body(2.60f, 0.45f, 1.483f, 0.16f), 1.5f, 7600, 0.300f)},         // B  ride
    };
    return d[pc];
}

template <int N>
class Plucks {
public:
    void clear(uint32_t seed = 5) { for (auto& x : v_) { x = String{}; } for (auto& l : line_) std::memset(l, 0, sizeof l); for (auto& f : body_) f = Svf{}; dl_ = dr_ = 0; busy_ = false; rng_.s = hash32(seed) | 1u; }
    int sounding() const { int n = 0; for (auto& x : v_) n += x.on; return n; }
    void start(int note, float vel, float pan, const Pluck& p, int id, float glideFrom, float glideSecs, float fs) {
        int best = -1; float q = 1e9f;
        for (int i = 0; i < N; i++) {
            const float w = !v_[i].on ? -1.0f : v_[i].env * v_[i].level * (v_[i].released ? 0.3f : 1.0f);
            if (w < q) { q = w; best = i; }
        }
        String& x = v_[best];
        if (x.on) { dl_ += x.lastL; dr_ += x.lastR; }
        x = String{};
        x.on = true; x.note = note; x.id = id; x.vel = vel; x.pan = clampf(pan, -1, 1); x.p = p;
        x.glide = glideFrom; x.glideK = glideSecs > 0 ? std::exp(-float(TICK) / (glideSecs * 0.3f * fs)) : 0.0f;
        // the shape of the string at the moment it is let go: a rounded bump, its mirror image further along, a little scrape
        const float hz = midiHz(float(note)), period = std::min(float(kLine - 8), fs / hz);
        const int n = std::max(8, int(period));
        const float wide = std::max(3.0f, period * p.width * (1.7f - 1.0f * vel)), at = period * p.place, dark = 0.25f + 0.45f * vel;
        for (int s = 0; s < strings(p); s++) {
            float* d = line_[best * 2 + s];
            float mean = 0, power = 0, z = 0;
            for (int i = 0; i < n; i++) {
                const float a = float(i) / wide, b = (float(i) - at) / wide;
                float y = (a < 1.0f ? 0.5f - 0.5f * std::cos(kTau * a) : 0.0f) - (b > 0.0f && b < 1.0f ? 0.5f - 0.5f * std::cos(kTau * b) : 0.0f);
                z += dark * (rng_.bi() - z); y += z * p.noise * 2.0f;
                d[i] = y; mean += y;
            }
            mean /= float(n);
            for (int i = 0; i < n; i++) { d[i] -= mean; power += d[i] * d[i]; }
            const float g = 0.35f / std::sqrt(power / float(n) + 1e-9f);
            const int edge = std::min(16, n / 4);
            for (int i = 0; i < n; i++) d[i] *= g * std::min(1.0f, float(std::min(i, n - 1 - i)) / float(edge));
            for (int i = n; i < kLine; i++) d[i] = 0;
        }
        x.at = n; busy_ = true;
    }
    void release(int id, int note) { for (auto& x : v_) if (x.on && x.id == id && x.note == note) x.released = true; }
    void releaseAll() { for (auto& x : v_) x.released = true; }

    // adds to l/r
    void render(float attack, float release, float drift, float bend, float vibrato, float* l, float* r, int n, float fs) {
        if (!busy_) return;
        const float dt = float(n) / fs;
        float a[TICK] = {}, b[TICK] = {};
        busy_ = std::fabs(dl_) + std::fabs(dr_) > 1e-6f;
        for (int k = 0; k < N; k++) {
            String& x = v_[k];
            if (!x.on) continue;
            busy_ = true; wood_ = x.p.body; amp_ = x.p.drive; idle_ = 0;
            x.t += dt;
            const float e0 = x.env;
            if (x.released) x.env *= std::exp(-6.9f * dt / std::max(0.03f, release));
            else x.env = attack <= 0.0061f ? 1.0f : std::min(1.0f, x.env + dt / attack);         // the string has an attack of its own; the knob only slows it
            const float from = x.t <= dt * 1.5f && attack <= 0.0061f ? 1.0f : e0;
            x.glide *= x.glideK; if (std::fabs(x.glide) < 0.003f) x.glide = 0;
            x.wob += 5.1f * dt; x.wob -= std::floor(x.wob);
            const float st = bend + x.glide + vibrato * 0.35f * std::sin(kTau * x.wob) + drift * 0.12f * std::sin(kTau * (0.37f * x.wob + float(k) * 0.13f));
            const float hz = midiHz(float(x.note) + st);
            const float loss = clampf(x.p.loss * (fs / 44100.0f) * (fs / 44100.0f), 0.0f, 0.5f), w0 = kTau * hz / fs;
            const float ring = x.p.ring * std::exp2((60.0f - float(x.note)) / 26.0f);            // low strings ring longer
            const float back = std::min(0.99995f, std::exp(-6.9f / (hz * ring)) / std::max(0.3f, 1.0f - loss * (1.0f - std::cos(w0))));
            const float lev = 0.36f * (0.35f + 0.65f * x.vel), pl = 1.0f - 0.55f * std::max(0.0f, x.pan), pr = 1.0f + 0.55f * std::min(0.0f, x.pan);
            const int many = strings(x.p);
            float sum = 0, sl[TICK] = {}, sr[TICK] = {};
            for (int s = 0; s < many; s++) {
                float* d = line_[k * 2 + s];
                const float cents = many > 1 ? (s ? 0.5f : -0.5f) * x.p.two : 0.0f;
                const float period = clampf(fs / (hz * (1.0f + cents * 0.00057779f)) - 1.0f, 4.0f, float(kLine - 6));      // the loss filter is one sample long
                const int whole = int(period); const float f = period - float(whole);
                // third-order Lagrange, so a string keeps its highs whatever its pitch
                const float c0 = -f * (f - 1) * (f - 2) / 6, c1 = (f + 1) * (f - 1) * (f - 2) / 2, c2 = -(f + 1) * f * (f - 2) / 2, c3 = (f + 1) * f * (f - 1) / 6;
                float z1 = x.z1[s], z2 = x.z2[s]; int at = x.at;
                const float gl = many > 1 ? (s ? 0.35f : 0.75f) : 0.8f, gr = many > 1 ? (s ? 0.75f : 0.35f) : 0.8f;
                for (int i = 0; i < n; i++) {
                    const int p = at - whole;
                    const float y = c0 * d[(p + 1) & kMask] + c1 * d[p & kMask] + c2 * d[(p - 1) & kMask] + c3 * d[(p - 2) & kMask];
                    const float o = (1.0f - loss) * z1 + 0.5f * loss * (y + z2);
                    z2 = z1; z1 = y;
                    d[at & kMask] = o * back; at++;
                    sl[i] += o * gl; sr[i] += o * gr; sum += o * o;
                }
                x.z1[s] = z1; x.z2[s] = z2;
                if (s == many - 1) x.at = at & kMask;
            }
            x.level = std::max(std::sqrt(sum / float(n * many)), x.level * 0.995f);
            float e = from; const float de = (x.env - from) / float(n);
            for (int i = 0; i < n; i++) { e += de; a[i] += x.lastL = sl[i] * e * lev * pl; b[i] += x.lastR = sr[i] * e * lev * pr; }
            if (!(x.level < 1e4f) || (x.released && x.env < 2e-4f) || (x.t > 0.3f && x.level < 3e-5f)) x.on = false;
        }
        for (int i = 0; i < n; i++) { a[i] += dl_; b[i] += dr_; dl_ *= 0.99f; dr_ *= 0.99f; }
        if (amp_ > 0) {                                                             // an amplifier: even at 1, a wall at 14
            const float up = 1.0f / (1.0f + 0.25f * amp_);
            for (int i = 0; i < n; i++) { const float p = a[i] * amp_ * 2.0f, q = b[i] * amp_ * 2.0f; a[i] = p / (1.0f + std::fabs(p)) * up; b[i] = q / (1.0f + std::fabs(q)) * up; }
            body_[0].set(4200.0f, 1.2f, fs); body_[1].set(4200.0f, 1.2f, fs);
            for (int i = 0; i < n; i++) { a[i] = body_[0].lp(a[i]); b[i] = body_[1].lp(b[i]); }
        } else if (wood_ > 0) {
            static const float hz[3] = { 108, 214, 402 }, q[3] = { 0.16f, 0.14f, 0.22f }, g[3] = { 0.9f, 0.8f, 0.6f };
            for (int j = 0; j < 3; j++) {
                body_[2 * j].set(hz[j], q[j], fs); body_[2 * j + 1].set(hz[j] * 1.03f, q[j], fs);
            }
            for (int i = 0; i < n; i++) {
                const float p = a[i], o = b[i];
                for (int j = 0; j < 3; j++) { a[i] += wood_ * g[j] * q[j] * 2.0f * body_[2 * j].bp(p); b[i] += wood_ * g[j] * q[j] * 2.0f * body_[2 * j + 1].bp(o); }
            }
        }
        for (int i = 0; i < n; i++) { l[i] += a[i]; r[i] += b[i]; }
        if (!busy_ && idle_ < 0.3f) { idle_ += dt; busy_ = true; }                  // let the wood ring out
        if (!busy_) for (auto& f : body_) f = Svf{};
    }

private:
    static constexpr int kLine = 4096, kMask = kLine - 1;
    static int strings(const Pluck& p) { return p.two > 0 ? 2 : 1; }
    struct String {
        bool on = false, released = false;
        int note = 0, id = 0, at = 0;
        float vel = 1, pan = 0, env = 0, t = 0, glide = 0, glideK = 0, wob = 0, level = 1, z1[2] = {}, z2[2] = {}, lastL = 0, lastR = 0;
        Pluck p{};
    };
    String v_[N];
    float line_[N * 2][kLine] = {};
    Svf body_[6];
    Rng rng_;
    float dl_ = 0, dr_ = 0, wood_ = 0, amp_ = 0, idle_ = 0;
    bool busy_ = false;
};

}  // namespace sz
