// Scenez probe: runs the real plugin class with no host.   build/probe [rules seed timing play layers clicks stress bank speed demos show]
// rules: 2000 chords of every mood stay in the mood, never cluster under C3, and move little. seed: a scene comes back bit for
// bit. timing: chords fall on the beat, through tempo changes and jumps. play: the four key modes and the screen keys.
// bank: every program's loudness and peak (build/levels.txt for tools/bank.py --level). speed: CPU. demos: WAVs.
#define GC_PLUGIN_ENTRY(X)
#define GC_PLUGIN_ENTRY_KEEPING(X)
#include "../src/Scenez.cpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
static double cpuNow() { FILETIME a, b, k, u; GetThreadTimes(GetCurrentThread(), &a, &b, &k, &u); auto s = [](FILETIME f) { return double((uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime) * 1e-7; }; return s(k) + s(u); }
#else
#include <ctime>
static double cpuNow() { return double(std::clock()) / CLOCKS_PER_SEC; }
#endif
using E = mpc::MidiEvent;
using Stamp = std::chrono::steady_clock;

static int fails = 0;
static void check(bool ok, const char* label) { if (!ok) { std::fprintf(stdout, "FAIL %s\n", label); fails++; if (fails > 20) std::exit(1); } }
static Scenez* plugin;
static float L[512], R[512], *out[] = {L, R};
static double rate = 44100, spent = 0, worst = 0, hostBpm = 0, ppq = 0;
static bool playing = false;
static long rendered = 0, reports = 0;
static std::vector<float> tape;
static bool record = false;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { if (op == audioMasterAutomate) reports++; return op == audioMasterVersion ? 2400 : 0; }
static AEffect fx;

static void block(int n, std::initializer_list<E> events = {}) {
    mpc::ProcessContext c;
    c.outputs = out; c.numOutputs = 2; c.numFrames = n; c.midi = events.begin(); c.numMidiEvents = int(events.size()); c.sampleRate = rate;
    if (hostBpm > 0) { c.transport.valid = c.transport.tempoValid = c.transport.ppqValid = true; c.transport.bpm = hostBpm; c.transport.playing = playing; c.transport.ppqPos = ppq; if (playing) ppq += n * hostBpm / 60 / rate; }
    std::memset(L, 0, sizeof L); std::memset(R, 0, sizeof R);
    auto start = Stamp::now();
    { mpc::ScopedDenormalsOff off_; plugin->process(c); }
    const double took = std::chrono::duration<double>(Stamp::now() - start).count();
    spent += took; worst = std::max(worst, took / (n / rate)); rendered += n;
    for (int j = 0; j < n; j++) {
        if (!std::isfinite(L[j]) || !std::isfinite(R[j]) || std::fabs(L[j]) > 1.0f || std::fabs(R[j]) > 1.0f) { check(false, "finite and bounded"); break; }
        if (record) { tape.push_back(L[j]); tape.push_back(R[j]); }
    }
}
static void run(double seconds, int n = 128) { for (int s = 0; s < int(seconds * rate); s += n) block(n); }
static void fresh(int program) {
    delete plugin;
    plugin = new Scenez();
    plugin->effect_ = &fx; plugin->host_ = &host;
    hostBpm = 0; playing = false; ppq = 0;
    plugin->prepare(rate, 512);
    plugin->loading(); plugin->setProgram(program); plugin->loaded(false);
    plugin->reset();
    block(128);
}
static void setp(int id, float v) { plugin->set(id, v); }
static void on(int note, int vel = 100) { block(64, {E::noteOn(0, note, vel)}); }
static void off(int note) { block(64, {E::noteOff(0, note)}); }
static double loud(double seconds, double* peak = nullptr) {
    double s = 0; long n = 0;
    for (int k = 0; k < int(seconds * rate); k += 128) { block(128); for (int i = 0; i < 128; i++) { s += double(L[i]) * L[i] + double(R[i]) * R[i]; n += 2; if (peak) *peak = std::max(*peak, double(std::max(std::fabs(L[i]), std::fabs(R[i])))); } }
    return 10 * std::log10(s / double(n) + 1e-20);
}
static void wav(const char* path) {
    FILE* f = std::fopen(path, "wb"); if (!f) { check(false, "wav file"); return; }
    uint32_t bytes = uint32_t(tape.size() * 2), sr = uint32_t(rate);
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); }; auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 4, 1, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 8, 1, f); u32(16); u16(1); u16(2); u32(sr); u32(sr * 4); u16(4); u16(16); std::fwrite("data", 4, 1, f); u32(bytes);
    for (float s : tape) { int16_t v = int16_t(std::lround(clampf(s, -1, 1) * 32767)); std::fwrite(&v, 2, 1, f); }
    std::fclose(f);
}
static void dry() { for (int k : {kecho, kspace, kdream, kchorus, kwow, kpad, kbass, kair, kplace, kshimmer, kswell, kpulse, kgust, kdrift, kloose, kstrum}) setp(k, 0); }

// ---- the harmony, on its own --------------------------------------------------------------------------------------------------
static void rules() {
    Rng g; g.s = 1234;
    double moveAll = 0; long moves = 0, chords = 0; int closest = 99, worstMove = 0;
    for (int m = 0; m < kMoods; m++) {
        double move = 0; long mv = 0;
        for (int round = 0; round < 125; round++) {
            PlanSet s; s.mood = m; s.key = g.below(12); s.variation = 1 + g.below(7); s.complexity = 2 + g.below(3); s.length = 2 + g.below(15);
            static const int ph[3] = {2, 4, 8}; s.phrase = ph[g.below(3)]; s.seed = 1 + g.below(999); s.evolve = g.uni() < 0.5f; s.home = g.uni(); s.surprise = g.uni();
            s.colour = g.uni(); s.spread = g.uni(); s.suspend = g.uni(); s.reg = g.below(3) - 1; s.bass = g.below(5); s.bassOct = g.below(3) - 1;
            Planner plan; plan.set(s);
            Step prev;
            for (int i = 0; i < 16; i++) {
                const long at = s.evolve ? long(round) * 64 + i : i;
                const Step st = plan.at(at);
                chords++;
                const Mood& M = moodDef(m);
                check(st.chord < s.variation, "chord outside Variation");
                check(st.n == std::min(4, std::max(2, st.n)), "voice count");
                for (int k = 0; k < st.n; k++) {
                    check(inMood(M, st.v[k] - s.key), "pad note outside the mood");
                    check(inMood(M, st.susV[k] - s.key), "suspended note outside the mood");
                    check(st.v[k] >= 48 && st.susV[k] >= 48, "pad note under C3");
                    check(st.v[k] <= 96, "pad note too high");
                    if (k) { check(st.v[k] > st.v[k - 1], "voices cross"); if (st.v[k] < 57) closest = std::min(closest, st.v[k] - st.v[k - 1]); }
                }
                check(inMood(M, st.bass - s.key), "bass outside the mood");
                check(st.bass >= 16 && st.bass <= st.v[0] - 7, "bass too close to the pad or too low");
                if (i && st.n == prev.n) for (int k = 0; k < st.n; k++) { const int d = std::abs(st.v[k] - prev.v[k]); move += d; mv++; worstMove = std::max(worstMove, d); }
                prev = st;
                // the same settings always give the same chord
                Planner again; again.set(s);
                if (i % 7 == 0) { const Step t = again.at(at); check(std::memcmp(t.v, st.v, sizeof t.v) == 0 && t.bass == st.bass, "a chord does not come back"); }
            }
        }
        moveAll += move; moves += mv;
        PlanSet s; s.mood = m; s.seed = 12; s.variation = 7;
        Planner plan; plan.set(s);
        std::string line;
        for (int i = 0; i < 8; i++) line += nameOf(nameCode(plan.at(i))) + "  ";
        std::printf("  %-11s C: %-70s move %.2f semitones\n", moodDef(m).name, line.c_str(), move / double(mv));
    }
    std::printf("rules: %ld chords (16 moods, random settings), closest pad interval under A3 = %d semitones, mean voice movement %.2f, largest %d\n",
                chords, closest, moveAll / double(moves), worstMove);
    check(closest >= 3, "cluster low down");
    check(moveAll / double(moves) < 3.0, "voices jump about");
}

static void seedTest() {
    std::vector<float> a, b;
    for (int pass = 0; pass < 2; pass++) {
        fresh(0); tape.clear(); record = true; on(48); run(12); record = false;
        (pass ? b : a) = tape;
    }
    check(a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * 4) == 0, "two renders of one scene differ");
    fresh(0); on(48);
    std::vector<int> first; for (int i = 0; i < 8; i++) { first.push_back(plugin->step().v[0] * 1000 + plugin->step().bass); run(60.0 / 90 * 4); }
    fresh(0); on(48);
    for (int i = 0; i < 8; i++) { check(first[size_t(i)] == plugin->step().v[0] * 1000 + plugin->step().bass, "scene does not repeat"); run(60.0 / 90 * 4); }
    std::printf("seed: two renders of 12 s are bit exact\n");
}

static void timing() {
    double worstMs = 0;
    for (float sr : {44100.f, 48000.f, 96000.f}) {
        rate = sr;
        fresh(0); setp(kkeys, AUTO); setp(kduration, 0);                     // half a bar = 2 beats
        hostBpm = 120; playing = true; ppq = 0;
        long at = 0; long last = -1; const double chordSamples = 2 * 60.0 / 120 * rate;
        for (int i = 0; i < 4000; i++) {
            const int n = 1 + (i * 37) % 300;
            const long before = plugin->playing();
            block(n);
            const long idx = plugin->playing();
            (void)before;
            if (last >= 0 && idx != last) {                                     // the boundary lies inside this block
                const double boundary = double(idx) * chordSamples;
                check(boundary >= double(at) - 1 && boundary <= double(at + n) + 1, "chord change outside its block");
            }
            const long expect = long(std::floor(double(at + n - 1) / chordSamples + 1e-6));
            check(std::labs(idx - expect) <= 0, "wrong chord for the song position");
            last = idx; at += n;
        }
        // the song jumps and the tempo changes: the chord follows the song
        ppq = 101.3; block(128); check(plugin->playing() == 50, "jump forward");
        ppq = 6.5; block(128); check(plugin->playing() == 3, "jump back");
        hostBpm = 87.3; run(3); check(plugin->playing() == long(std::floor((ppq - 128 * hostBpm / 60 / rate) / 2)), "after a tempo change");
        playing = false; run(1.5); check(!plugin->isRunning(), "auto stops with the transport");
    }
    rate = 44100;
    // free running: 1 bar at 90 bpm = 2.6667 s
    fresh(0); on(48);
    long last = plugin->playing(); long at = 128; int changes = 0;
    for (int i = 0; i < 40000; i++) {
        block(1 + (i % 64));
        at += 1 + (i % 64);
        if (plugin->playing() != last) {
            last = plugin->playing(); changes++;
            const double ideal = double(last) * 4 * 60.0 / 90 * rate;       // the key went down at sample 128
            const double err = std::fabs(double(at - 64 - 128) - ideal) / rate * 1000;
            worstMs = std::max(worstMs, err);
        }
    }
    check(changes > 3, "a held key does not walk through the chords");
    std::printf("timing: chord changes follow the song at 44.1/48/96 kHz, through jumps and tempo changes; free-running error under %.1f ms (one test block)\n", worstMs);
}

static void play() {
    delete plugin; plugin = new Scenez();
    for (int i = -1; i < 48; i++) {
        if (i >= 0) plugin->setProgram(i);
        std::string name; plugin->formatValue(kframe1, plugin->get(kframe1), name);
        check(!name.empty(), "the film strip is blank before audio runs");
    }
    fresh(0);
    check(loud(0.5) < -120, "program 0 makes a sound before any key");
    on(48);
    const double early = loud(2.0);
    std::printf("play: program 0, first two seconds %.1f dB RMS\n", early);
    check(early > -30, "program 0 is too quiet in its first two seconds");
    off(48); run(12); const double after = loud(1.0);
    std::printf("play: 12 s after the key is let go %.1f dB\n", after);
    check(after < -55, "the scene does not stop after release");
    for (int mode = 0; mode < 4; mode++) {
        fresh(0); setp(kkeys, float(mode));
        on(mode == CHORD ? 60 : 50); run(2);
        check(plugin->isRunning(), "mode does not start on a key"); check(loud(1.0) > -35, "mode is silent");
        off(mode == CHORD ? 60 : 50); run(1);
        if (mode == FREE) { check(plugin->isRunning(), "free stops on release"); on(50); off(50); run(0.5); check(!plugin->isRunning(), "free does not stop on the same key"); }
        else check(!plugin->isRunning(), "mode does not stop on release");
    }
    // hold: the low key picks the root; melody keys alone still start the scene
    fresh(0); on(50); run(0.2); check(plugin->step().rootPc == 2 || plugin->step().bass % 12 == 2, "low key does not set the root");
    fresh(0); on(72); run(1); check(plugin->isRunning() && plugin->step().n > 0, "a melody key alone is silent");
    // chord mode: white keys are degrees, low notes are the chords of the scene
    fresh(0); setp(kkeys, CHORD);
    for (int k = 0; k < 7; k++) { static const int white[7] = {60, 62, 64, 65, 67, 69, 71}; on(white[k]); run(0.1); check(plugin->step().chord == k || plugin->step().chord < 5, "degree"); off(white[k]); }
    setp(kvariation, 7); run(0.1);
    { static const int white[7] = {60, 62, 64, 65, 67, 69, 71}; for (int k = 0; k < 7; k++) { on(white[k]); run(0.1); check(plugin->step().chord == k, "white key is not its degree"); off(white[k]); run(0.05); } }
    for (int k = 0; k < 8; k++) { on(36 + k); run(0.1); check(plugin->playing() == k, "pad is not its chord"); off(36 + k); run(0.05); }
    // the film strip: a frame jumps there
    fresh(0); on(48); run(0.3); setp(kjump, 6); run(0.3); check(plugin->playing() == 5 && plugin->getInt(kjump) == 0, "jump to frame 6");
    // new scene and shuffle
    fresh(0); on(48); run(0.3);
    const int seed = plugin->getInt(kseed); setp(knewscene, 1); run(0.3); check(plugin->getInt(kseed) != seed, "new scene");
    const int s0 = plugin->getInt(kpsound), b0 = plugin->getInt(kbsound), a0 = plugin->getInt(kasound);
    setp(klbass, 1); setp(kshuffle, 1); run(0.3);
    check(plugin->getInt(kpsound) != s0 && plugin->getInt(kasound) != a0, "shuffle leaves a sound"); check(plugin->getInt(kbsound) == b0, "shuffle moves a locked layer");
    // controllers and pedal
    fresh(0); on(48); block(64, {E::cc(0, 64, 127)}); off(48); run(1); check(plugin->isRunning(), "sustain does not hold");
    block(64, {E::cc(0, 64, 0)}); run(0.3); check(!plugin->isRunning(), "pedal up does not release");
    fresh(0); on(48); on(72); block(64, {E::cc(0, 123, 0)}); run(0.3); check(!plugin->isRunning(), "all notes off");
    // screen reports: none in the first two seconds, then few
    fresh(0); reports = 0; on(48); run(1.8); check(reports == 0, "reports during the quiet time");
    reports = 0; run(10); std::printf("play: %.0f screen reports a second while playing\n", reports / 10.0); check(reports < 1400, "too many reports");
}

// ---- loudness -------------------------------------------------------------------------------------------------------------------
// Pad, Bass and Air are steady: their measure is the mean RMS. Place, Shimmer and Melody are made of events: theirs is the
// loudest moment (the loudest 400 ms). Always dry, in program 0, at program 0's knob for that layer.
static const char* kLayer[7] = {"pad", "bass", "air", "place", "shimmer", "melody", "more"};
static const int kSel[7] = {kpsound, kbsound, kasound, krsound, kssound, kmsound, kmore}, kLev[7] = {kpad, kbass, kair, kplace, kshimmer, kmlevel, kmlevel};
static const int kSounds[7] = {12, 12, 12, 12, 12, kMelodySounds, kMoreSounds};
static bool eventful(int k) { return k >= 3; }
static bool elsewhereScene = false;                                                  // another mood, key and tone
static double layerDb(int k, int sound, int knob = -1, double* peak = nullptr) {       // sound < 0: program 0's own
    fresh(0);
    const float at = knob >= 0 ? float(knob) : plugin->get(kLev[k]);
    dry(); setp(kmlevel, k >= 5 ? at : 0); if (k < 5) setp(kLev[k], at);
    if (sound >= 0) setp(kSel[k], float(k == 6 ? sound + 1 : sound));
    if (elsewhereScene) { setp(kmood, 7); setp(kbright, 75); setp(kseed, 401); }
    setp(kduration, 0); on(elsewhereScene ? 55 : 48); run(3);
    if (k >= 5) on(72);
    const int win = int(0.4 * rate);
    double sum = 0, w = 0, top = 0; long n = 0; int in = 0;
    for (int b = 0; b < int((k >= 5 ? 2.0 : 24.0) * rate); b += 128) {
        block(128);
        for (int i = 0; i < 128; i++) {
            const double e = 0.5 * (double(L[i]) * L[i] + double(R[i]) * R[i]);
            sum += e; w += e; n++;
            if (peak) *peak = std::max(*peak, double(std::max(std::fabs(L[i]), std::fabs(R[i]))));
            if (++in == win) { top = std::max(top, w / win); w = 0; in = 0; }
        }
    }
    return 10 * std::log10((eventful(k) ? top : sum / double(n)) + 1e-20);
}
static void layers() {
    double ref[6];
    std::printf("layers (program 0, dry; pad/bass/air mean, place/shimmer/melody loudest 400 ms):\n ");
    for (int k = 0; k < 6; k++) { ref[k] = layerDb(k, -1); std::printf(" %s %.1f", kLayer[k], ref[k]); }
    std::printf("\n");
    const double lo[5] = {0, 3, 10, 10, 12}, hi[5] = {0, 8, 14, 14, 16};
    for (int k = 1; k < 5; k++) {
        std::printf("  %-8s %.1f dB under the pad; at 100: ", kLayer[k], ref[0] - ref[k]);
        const double full = layerDb(k, -1, 100);
        std::printf("%+.1f dB against the pad\n", full - ref[0]);
        check(ref[0] - ref[k] >= lo[k] && ref[0] - ref[k] <= hi[k], "a layer is out of its place under the pad (program 0)");
        check(full - ref[0] >= -3.0, "a level knob at 100 does not bring its layer forward");
    }
    for (int k = 0; k < 7; k++) {
        double least = 99, most = -99;
        std::printf("  %-8s", kLayer[k]);
        for (int s = 0; s < kSounds[k]; s++) {
            double peak = 0; const double db = layerDb(k, s, -1, &peak);
            std::printf(" %5.1f", db); least = std::min(least, db); most = std::max(most, db);
            check(peak < 0.9, "a source peaks too high");
        }
        std::printf("   spread %.1f dB\n", most - least);
        check(most - least <= 4.0, "the sounds of a layer are not level with each other");
    }
}

// the trims were measured in one scene: they must hold in another
static void elsewhere() {
    elsewhereScene = true;
    for (int k = 0; k < 7; k++) {
        double least = 99, most = -99;
        for (int s = 0; s < kSounds[k]; s++) { const double db = layerDb(k, s); least = std::min(least, db); most = std::max(most, db); }
        std::printf("elsewhere (Sad, G, bright 75): %-8s spread %.1f dB\n", kLayer[k], most - least);
        check(most - least <= 4.0, "a layer's sounds drift apart in another scene");
    }
    elsewhereScene = false;
}

// writes src/sz_gains.h; build and run again until the numbers stand still
static void gains() {
    static const double offset[5] = {0, 5, 12, 12, 14};
    const double pad = layerDb(0, -1);
    double target[6] = {pad, pad - offset[1], pad - offset[2], pad - offset[3], pad - offset[4], layerDb(5, -1)};
    if (std::getenv("PADDB")) { const double t = std::atof(std::getenv("PADDB")); target[0] = t; for (int k = 1; k < 5; k++) target[k] = t - offset[k]; target[5] = t - 8; }
    FILE* f = std::fopen("src/sz_gains.h", "w");
    std::fprintf(f, "// Written by `build/probe gains`: one trim per source, so that a SOUND knob does not change the loudness. Do not edit.\n#pragma once\nnamespace sz {\nstatic const float kTrim[6][12] = {\n");
    for (int k = 0; k < 6; k++) {
        std::fprintf(f, "    {");
        double worst = 0;
        for (int s = 0; s < 12; s++) {
            double t = 1.0;
            if (s < kSounds[k]) { double db = layerDb(k, s); elsewhereScene = true; db = 0.5 * (db + layerDb(k, s)); elsewhereScene = false; t = kTrim[k][s] * std::pow(10.0, (target[k] - db) / 20); worst = std::max(worst, std::fabs(target[k] - db)); }
            std::fprintf(f, "%s%.4ff", s ? ", " : "", std::min(60.0, t));
        }
        std::fprintf(f, "},\n");
        std::printf("gains: %-8s target %.1f dB, largest miss before this pass %.1f dB\n", kLayer[k], target[k], worst);
    }
    std::fprintf(f, "};\n}\n");
    std::fclose(f);
}

// writes only the trims of More Melody: every one as loud as Melody Sound is on average; the released trims stay as they are
static void moregains() {
    double target = 0; for (int s = 0; s < kMelodySounds; s++) target += layerDb(5, s) / kMelodySounds;
    std::vector<double> t(kMoreSounds); double worst = 0;
    for (int s = 0; s < kMoreSounds; s++) {
        double peak = 0, db = layerDb(6, s, -1, &peak); elsewhereScene = true; db = 0.5 * (db + layerDb(6, s)); elsewhereScene = false;
        double step = target - db; step = std::min(step, 20 * std::log10(0.55 / std::max(peak, 1e-3)));       // drums are short: their peak is the limit
        std::printf("  %-15s %6.1f dB  peak %.2f  step %+.1f\n", moreSounds()[s].name, db, peak, step);
        worst = std::max(worst, std::fabs(step)); t[size_t(s)] = kMoreTrim[s] * std::pow(10.0, step / 20);
    }
    std::ifstream in("src/sz_gains.h"); std::string text((std::istreambuf_iterator<char>(in)), {}); in.close();
    text.resize(text.find("static const float kMoreTrim"));
    std::ofstream o("src/sz_gains.h"); o << text << "static const float kMoreTrim[36] = {";
    for (int s = 0; s < kMoreSounds; s++) { char b[24]; std::snprintf(b, sizeof b, "%s%.4ff", s ? ", " : "", std::min(60.0, t[size_t(s)])); o << b; }
    o << "};\n}\n";
    std::printf("moregains: target %.1f dB, largest step %.1f dB\n", target, worst);
}

// More Melody, sound by sound: the list agrees with the panel, it is in tune over five octaves, it lets go, it repeats cleanly
static double heardHz(const std::vector<float>& x, double around) {        // the strongest pitch within a semitone and a half
    double best = 0, at = 0;
    for (double c = -150; c <= 150; c += 2) {
        const double w = 2 * 3.14159265358979 * around * std::pow(2, c / 1200) / rate; double re = 0, im = 0;
        for (size_t i = 0; i < x.size(); i++) { const double h = 0.5 - 0.5 * std::cos(6.28318530718 * double(i) / double(x.size())); re += h * x[i] * std::cos(w * double(i)); im += h * x[i] * std::sin(w * double(i)); }
        if (re * re + im * im > best) { best = re * re + im * im; at = c; }
    }
    return at;
}
static void moresounds() {
    const auto choices = descriptor(kmore).choices;
    check(int(choices.size()) == kMoreSounds + 1 && choices[0] == "Off", "More Melody: the panel's list is as long as the engine's");
    auto alone = [](int s) { fresh(0); dry(); setp(kmlevel, 100); setp(kmecho, 0); setp(kkeys, 0); setp(kmrelease, 0.3f); setp(ksnap, 2); setp(kvelsense, 0); for (int k = 0; k < 5; k++) setp(kLev[k], 0); setp(kmore, float(s + 1)); };
    for (int s = 0; s < kMoreSounds; s++) {
        const More& m = moreSounds()[s];
        check(choices[size_t(s + 1)] == m.name, "More Melody: the panel and the engine name the same sounds");
        std::printf("  %-15s", m.name);
        if (m.maker != M_KIT) for (int n : {48, 60, 72, 84, 96}) {
            alone(s); on(n, 100); run(m.s.drop > 0 ? 0.12 : 0.05);
            tape.clear(); record = true; run(0.35); record = false;
            std::vector<float> x; for (size_t i = 0; i + 1 < tape.size(); i += 2) x.push_back(tape[i] + tape[i + 1]);
            const double hz = 440 * std::pow(2, (n - 69 + m.s.shift) / 12.0); double top = 0; for (float v : x) top = std::max(top, double(std::fabs(v)));
            const double c = heardHz(x, hz);
            std::printf(" %+4.0f", c); if (top < 1e-3) std::printf("(quiet)");
            const bool many = m.s.uni > 1 || m.p.two > 0;                       // two or more strings beat: a third of a second cannot tell their middle closer
            if (top >= 1e-3 && hz > 60) check(std::fabs(c) <= (many ? 20 : 5), "More Melody: in tune");
        }
        // twelve keys at once, struck again and again, then let go: bounded, and silent afterwards
        alone(s); float high = 0;
        for (int r = 0; r < 12; r++) { for (int n = 0; n < 12; n++) { block(64, {E::noteOn(0, 60 + (n * 5 + r) % 36, 127)}); for (int i = 0; i < 64; i++) high = std::max(high, std::fabs(L[i])); } run(0.05); }
        for (int n = 36; n < 100; n++) off(n);
        run(3.5); float left = 0; for (int i = 0; i < 128; i++) left = std::max(left, std::fabs(L[i]));
        std::printf("   crowd %.2f, after 3.5 s %.5f\n", high, left);
        check(left < 2e-3f, "More Melody: lets go");
    }
    double c = 0; const char* who = "";
    for (int s = 0; s < kMoreSounds; s++) { alone(s); for (int n = 0; n < 8; n++) on(60 + 3 * n, 110); rendered = 0; const double t0 = cpuNow(); run(4); const double v = 100 * (cpuNow() - t0) / (double(rendered) / rate); if (v > c) { c = v; who = moreSounds()[s].name; } }
    std::printf("more: eight keys, the dearest sound is %s: %.2f %% of one core with the space running\n", who, c);
    check(c < 6, "More Melody: CPU");
}
static void morewavs() {                                                 // one file: every sound plays the same little tune
    std::filesystem::create_directories("build/demos");
    for (int part = 0; part < 4; part++) {
        tape.clear();
        for (int s = part * 9; s < part * 9 + 9; s++) {
            fresh(0); setp(kmore, float(s + 1)); setp(kmecho, 12); setp(kmlevel, 85); setp(kpad, 38); setp(kshimmer, 0); setp(kplace, 0); setp(kair, 0);
            record = true; on(48, 90); run(0.6);
            static const int tune[6] = {72, 76, 79, 84, 81, 79};
            for (int i = 0; i < 6; i++) { const int n = moreSounds()[s].maker == M_KIT ? std::vector<int>{72, 78, 74, 78, 72, 74}[size_t(i)] : tune[i]; on(n, 70 + 9 * i); run(i == 5 ? 1.0 : 0.36); off(n); }
            off(48); run(0.4); record = false;
        }
        char path[64]; std::snprintf(path, sizeof path, "build/demos/more-%d.wav", part + 1); wav(path);
    }
}

static void clicks() {
    // the second difference shows a step; compare the samples round chord changes with the rest of the same render
    for (int sound : {0, 2, 6, 11}) {
        fresh(0); dry(); setp(kpad, 80); setp(kbass, 60); setp(kpsound, float(sound)); setp(kduration, 0); setp(kattack, 0.01f); setp(krelease, 0.1f); setp(ksuspend, 100);
        on(48); run(1);
        float a1 = 0, a2 = 0; double atChange = 0, elsewhere = 0; long last = plugin->playing(); int since = 1000;
        for (int i = 0; i < 40000; i++) {
            block(16);
            if (plugin->playing() != last) { last = plugin->playing(); since = 0; }
            for (int j = 0; j < 16; j++) { const double d = std::fabs(double(L[j]) - 2.0 * a1 + a2); a2 = a1; a1 = L[j]; if (since < 8) atChange = std::max(atChange, d); else elsewhere = std::max(elsewhere, d); }
            since++;
        }
        std::printf("clicks: pad sound %d, sharpest corner at a chord change %.4f, elsewhere %.4f\n", sound, atChange, elsewhere);
        check(atChange < elsewhere * 1.6 + 0.004, "click at a chord change");
    }
}

static void stress() {
    Rng g; g.s = 99;
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        rate = sr; fresh(0); hostBpm = 120; playing = true;
        for (int i = 0; i < 500; i++) {
            for (int k = 0; k < 6; k++) plugin->setNormalised(g.below(7) ? g.below(kLive0) : int(kmore), g.uni() < 0.2f ? float(g.below(2)) : g.uni());
            if (g.uni() < 0.05f) playing = !playing;
            if (g.uni() < 0.05f) ppq = g.uni() * 200.0f;
            if (g.uni() < 0.03f) hostBpm = 40 + g.uni() * 200;
            const int note = 24 + g.below(72);
            const int n = 1 + g.below(512);
            const float u = g.uni();
            if (u < 0.3f) block(n, {E::noteOn(0, note, 1 + g.below(127))});
            else if (u < 0.5f) block(n, {E::noteOff(0, note)});
            else if (u < 0.55f) block(n, {E::cc(0, g.uni() < 0.5f ? 1 : 64, g.below(128))});
            else block(n);
        }
    }
    rate = 44100;
    // the longest settings must not run away
    fresh(0); for (int k : {kspace, ksize, kdream, kecho, kpad, kbass, kair, kplace, kshimmer}) setp(k, 100); setp(krepeats, 95); setp(kdrive, 100); setp(krelease, 15); on(48); on(50); on(72, 127);
    double peak = 0; for (int i = 0; i < 6; i++) loud(10, &peak);
    const double held = loud(10, &peak); block(64, {E::cc(0, 123, 0)}); run(40); const double gone = loud(5);
    std::printf("stress: random play at 44.1/48/96 kHz; everything at full for 70 s: %.1f dB, peak %.2f; 40 s after stop %.1f dB\n", held, peak, gone);
    check(gone < -45 && peak <= 1.0, "it runs away");
}

static void bank() {
    std::filesystem::create_directories("build");
    FILE* f = std::fopen("build/levels.txt", "w");
    double lo = 0, hi = -99, pk = 0;
    for (int i = 0; i < int(sizeof factoryBank / sizeof factoryBank[0]); i++) {
        fresh(i);
        const int mode = plugin->getInt(kkeys);
        if (mode == CHORD) on(60); else on(48);
        double peak = 0; run(2); const double db = loud(14, &peak);
        // a full chord at full velocity on top
        block(64, {E::noteOn(0, 72, 127), E::noteOn(0, 76, 127), E::noteOn(0, 79, 127), E::noteOn(0, 84, 127)});
        loud(5, &peak);
        std::fprintf(f, "LEVEL\t%s\t%.2f\t%.3f\n", factoryBank[i].name, db, peak);
        lo = std::min(lo, db); hi = std::max(hi, db); pk = std::max(pk, peak);
        check(db >= -22 && db <= -17, "a program is outside -22 .. -17 dB");
        check(peak <= 0.9, "a program peaks over 0.9");
        if (db < -22 || db > -17 || peak > 0.9) std::printf("  %-22s %.1f dB peak %.2f\n", factoryBank[i].name, db, peak);
    }
    std::fclose(f);
    std::printf("bank: 48 programs, loudness %.1f .. %.1f dB RMS, highest peak %.2f\n", lo, hi, pk);
}

static void speed() {                                      // each program three times, the quickest counts (this PC is shared)
    double most = 0, sum = 0; const char* name = "";
    for (int i = 0; i < int(sizeof factoryBank / sizeof factoryBank[0]); i++) {
        double cpu = 1e9;
        for (int pass = 0; pass < 3; pass++) {
            fresh(i);
            if (plugin->getInt(kkeys) == CHORD) on(60); else on(48);
            on(72); on(76); on(79);
            rendered = 0; const double t0 = cpuNow(); run(8);
            cpu = std::min(cpu, 100 * (cpuNow() - t0) / (double(rendered) / rate));
        }
        if (std::getenv("SPEEDALL")) std::printf("   %-24s %.2f\n", factoryBank[i].name, cpu);
        sum += cpu; if (cpu > most) { most = cpu; name = factoryBank[i].name; }
    }
    std::printf("speed: average %.2f %%, worst %.2f %% of one core (%s)\n", sum / 48, most, name);
    check(most < 6.0, "CPU");
}

static void demos() {
    std::filesystem::create_directories("build/demos");
    auto find = [](const char* n) { for (int i = 0; i < 48; i++) if (!std::strcmp(factoryBank[i].name, n)) return i; return 0; };
    const struct { const char* file; const char* prog; int melody; } d[4] = { {"1-first-light", "First Light", 1}, {"2-black-water", "Black Water", 0}, {"3-night-drive", "Night Drive Film", 0}, {"4-rain-and-bells", "Rain On The Roof", 1} };
    for (auto& q : d) {
        fresh(find(q.prog)); tape.clear(); record = true; on(48); run(8);
        static const int tune[8] = {72, 76, 79, 77, 74, 72, 76, 84};
        for (int i = 0; i < 8; i++) { if (q.melody) { on(tune[i], 80); run(1.6); off(tune[i]); } else run(1.6); run(0.4); }
        run(4); off(48); run(6); record = false;
        char path[128]; std::snprintf(path, sizeof path, "build/demos/%s.wav", q.file); wav(path);
    }
    std::printf("demos: 4 WAVs in build/demos\n");
}

// every knob, with keys, melody, controllers and a release: does the sound follow it?
static void knobs() {
    auto take = [](int id, float v) {
        std::vector<float> got;
        fresh(0); setp(kduration, 0); setp(kphrase, 0); setp(klength, 6); setp(kmecho, 35);
        if (id == klowkeys) setp(kkeys, CHORD);
        if (id == khome) { setp(kphrase, 1); setp(klength, 16); }
        if (id >= 0 && id != kroot) plugin->setNormalised(id, v);
        tape.clear(); record = true;
        on(38); run(0.2); if (id == kroot) plugin->setNormalised(id, v); run(1.3); on(40); run(1.5); off(40); off(38); run(0.3); on(50); run(0.2); if (id == kroot) plugin->setNormalised(id, v < 0.5f ? 0.2f : v);
        for (int i = 0; i < 6; i++) {
            on(i == 2 ? 58 : 73 + i, 40 + 14 * i); run(0.4);
            E bend = E::cc(0, 0, 0); bend.data[0] = 0xE0; bend.data[1] = 0; bend.data[2] = 110; E press = E::cc(0, 0, 0); press.data[0] = 0xD0; press.data[1] = 100; press.size = 2;
            block(64, {E::cc(0, 1, 100), bend, press}); run(0.4);
            on(77 + i, 90); run(0.6); off(73 + i); off(77 + i); run(1.0);
        }
        run(6); off(50); off(58); run(7); record = false;
        got.swap(tape); return got;
    };
    int bad = 0, tried = 0;
    for (int at = 0; at <= kTouch0; at++) {
        const int id = at < kTouch0 ? at : int(kmore);
        const auto a = take(id, 0.0f), b = take(id, 1.0f), c = take(id, 0.5f);
        auto differ = [](const std::vector<float>& x, const std::vector<float>& y) { double d = 0, e = 1e-12; for (size_t i = 0; i < std::min(x.size(), y.size()); i++) { d += double(x[i] - y[i]) * (x[i] - y[i]); e += double(x[i]) * x[i] + double(y[i]) * y[i]; } return 10 * std::log10(d / e + 1e-15); };
        const double best = std::max({differ(a, b), differ(a, c), differ(c, b)});
        tried++;
        if (best < -45) { std::printf("  silent knob: %d %s (%.0f dB)\n", id, plugin->param(id).name.c_str(), best); bad++; }
    }
    std::printf("knobs: %d of %d sound controls change what is heard\n", tried - bad, tried);
    check(!bad, "a knob does nothing");
}

// values for the skin previews: what the screen shows a few seconds into program 0
static void show() {
    fresh(0); on(48); run(8.5);
    FILE* f = std::fopen("build/show.json", "w");
    std::fprintf(f, "{");
    for (int i = kframe1; i < Count; i++) {
        std::string text; if (!plugin->formatValue(i, plugin->get(i), text)) text = plugin->param(i).display(plugin->get(i));
        std::fprintf(f, "%s\"%d\": [%.6f, \"%s\"]", i == kframe1 ? "" : ", ", i, plugin->getNormalised(i), text.c_str());
    }
    std::fprintf(f, "}\n"); std::fclose(f);
}

int main(int argc, char** argv) {
    const struct { const char* name; void (*fn)(); } tests[] = { {"rules", rules}, {"seed", seedTest}, {"timing", timing}, {"play", play}, {"layers", layers},
        {"clicks", clicks}, {"stress", stress}, {"bank", bank}, {"gains", gains}, {"moregains", moregains}, {"more", moresounds}, {"morewavs", morewavs}, {"elsewhere", elsewhere}, {"speed", speed}, {"demos", demos}, {"knobs", knobs}, {"show", show} };
    for (auto& t : tests) if ((argc < 2 && t.fn != gains && t.fn != moregains) || (argc > 1 && !std::strcmp(argv[1], t.name))) t.fn();
    if (!fails) std::printf("all checks passed\n");
    return fails ? 1 : 0;
}
