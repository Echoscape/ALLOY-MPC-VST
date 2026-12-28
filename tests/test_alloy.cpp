// Behaviour tests. Build: g++ -std=c++17 -O2 -pthread -I../../framework -Isrc tests/test_alloy.cpp -o build/dev/t
#include <map>
#include <random>
#include <sstream>
#include <fstream>
#include "mpc_plugin.h"
#include "dsp/voice.h"
#include "dsp/adsr.h"
#include "dsp/lfo.h"
#include "dsp/midi_cc.h"
#include "dsp/mpe.h"
#include "dsp/smoother.h"
#include "dsp/svf.h"
#include "dsp/tempo.h"
#include <filesystem>
#include <mutex>
#include <thread>
#include <chrono>
#define private public
#include "../src/Alloy.cpp"
#undef private
using std::string; using std::vector; namespace fs = std::filesystem;
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; printf(ok_ ? "ok    " : "FAIL  "); printf(__VA_ARGS__); printf("\n"); } while (0)
struct Buf { vector<float> l, r; };
struct Rig
{
    Alloy a; double beat = 0; bool playing = false; double bpm = 120; vector<mpc::MidiEvent> q;
    Rig() { a.internalSetSampleRate(44100); a.internalSetBlockSize(128); a.internalResume(); }
    void set(int p, float v) { a.set(p, v); }
    void apply() { a.loadWanted(); a.reset(); }
    Buf run(double secs, int bs = 128)
    {
        Buf b; int n = (int)(secs * 44100);
        while (n > 0)
        {
            const int k = std::min(bs, n); float L[512] = {0}, R[512] = {0}; float* o[2] = {L, R}; mpc::ProcessContext c; c.outputs = o; c.numOutputs = 2; c.numFrames = k; c.midi = q.data(); c.numMidiEvents = (int)q.size();
            c.transport.valid = c.transport.ppqValid = c.transport.tempoValid = true; c.transport.playing = playing; c.transport.bpm = bpm; c.transport.ppqPos = beat;
            a.process(c); q.clear(); if (playing) beat += k * bpm / 60 / 44100; b.l.insert(b.l.end(), L, L + k); b.r.insert(b.r.end(), R, R + k); n -= k;
        }
        return b;
    }
    void on(int n, int v = 100, int ch = 0) { q.push_back(mpc::MidiEvent::noteOn(ch, n, v)); }
    void off(int n, int ch = 0) { q.push_back(mpc::MidiEvent::noteOff(ch, n)); }
    void dry() { set(pReverb, 0); set(pDelay, 0); set(pFxA, 0); set(pFxB, 0); set(pLfoMorph, 0); set(pVolume, 0); for (int s : {pA, pB}) { set(s + sCutoff, 18000); set(s + sReso, 0); } }
};
static double rms(const vector<float>& x, size_t a = 0, size_t b = 0) { if (!b) b = x.size(); double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt(e / (b - a) + 1e-20); }
static double db(double x) { return 20 * std::log10(x + 1e-10); }
static float peak(const Buf& b) { float p = 0; for (float x : b.l) p = std::max(p, std::fabs(x)); for (float x : b.r) p = std::max(p, std::fabs(x)); return p; }
static float pitchOf(const vector<float>& x, size_t from) { Zone z; z.ch = 1; for (size_t i = from; i < x.size(); ++i) z.d.push_back((int16_t)(std::max(-1.f, std::min(1.f, x[i] * 2)) * 32000)); z.frames = (int)z.d.size(); return detectNote(z); }
static double tone(const vector<float>& x, double hz, size_t a, size_t n) { double c = 0, s = 0; for (size_t i = 0; i < n; ++i) { double w = 0.5 - 0.5 * std::cos(6.28318530718 * i / n), p = 6.28318530718 * hz * i / 44100; c += w * x[a + i] * std::cos(p); s += w * x[a + i] * std::sin(p); } return 4 * std::sqrt(c * c + s * s) / n; }

static void wav(const string& p, double hz, int bits, bool flt, int ch, int root, int sr = 44100, double secs = 1.5, int loops = 0)
{
    int n = (int)(secs * sr); string d; for (int i = 0; i < n; ++i) for (int c = 0; c < ch; ++c)
    {
        double t = (double)i / sr, v = 0; for (int h = 1; h < 6; ++h) v += std::sin(6.28318530718 * hz * h * t) / h; v *= 0.35;
        if (flt) { float f = (float)v; d.append((char*)&f, 4); } else if (bits == 16) { int16_t q = (int16_t)(v * 32767); d.append((char*)&q, 2); } else if (bits == 24) { int32_t q = (int32_t)(v * 8388607); d.append((char*)&q, 3); } else { uint8_t q = (uint8_t)(128 + v * 127); d.append((char*)&q, 1); }
    }
    auto u32 = [](uint32_t v) { return string((char*)&v, 4); }; auto u16 = [](uint16_t v) { return string((char*)&v, 2); };
    string f = u16(flt ? 3 : 1) + u16(ch) + u32(sr) + u32(sr * ch * bits / 8) + u16(ch * bits / 8) + u16(bits), sm;
    if (root >= 0) { sm = u32(0) + u32(0) + u32(0) + u32(root) + u32(0) + u32(0) + u32(0) + u32(loops) + u32(0); if (loops) sm += u32(0) + u32(0) + u32(n / 2) + u32(n - 10) + u32(0) + u32(0); sm = "smpl" + u32(sm.size()) + sm; }
    string b = "WAVEfmt " + u32(16) + f + sm + "data" + u32(d.size()) + d; std::ofstream(p, std::ios::binary) << "RIFF" << u32(b.size()) << b;
}
int main()
{
    const string root = fs::current_path().string(), tmp = "/tmp/alloytest"; fs::remove_all(tmp); fs::create_directories(tmp + "/Content/My Sounds"); fs::copy(root + "/Content/Sources", tmp + "/Content/Sources", fs::copy_options::recursive);
    const string my = tmp + "/Content/My Sounds/"; setenv("MPC_PLUGIN_FOLDER", tmp.c_str(), 1);
    auto hz = [](double n) { return 440 * std::pow(2, (n - 69) / 12); };
    // user files
    wav(my + "aa nameless.wav", hz(50), 16, false, 1, -1); wav(my + "bb Bass_C1.wav", hz(36), 24, false, 2, -1); wav(my + "cc mpc root.wav", hz(57), 16, false, 1, 57, 48000, 1.5, 1);
    wav(my + "dd float F#3.wav", hz(66), 32, true, 1, 60); wav(my + "ee eight.wav", hz(62), 8, false, 1, -1); std::ofstream(my + "ff broken.wav") << "RIFFxxxxWAVEjunk"; std::ofstream(my + "gg empty.wav"); wav(my + "._hidden.wav", 440, 16, false, 1, -1);
    fs::create_directory(my + "hh multi"); wav(my + "hh multi/pad C4.wav", hz(60), 16, false, 1, -1); wav(my + "hh multi/pad C5.wav", hz(72), 16, false, 1, -1); wav(my + "hh multi/pad G5.wav", hz(79), 16, false, 1, -1); fs::create_directory(my + "ii nothing"); std::ofstream(my + "notes.txt") << "x";

    {   Rig r; CHECK((int)r.a.lib_.size() == 12 + 8, "library lists 12 factory + 8 user sounds (got %d)", (int)r.a.lib_.size()); }
    {   // tuning of every source across the keys
        for (int s = 0; s < 12; ++s) for (int n : {48, 60, 72}) { Rig r; r.dry(); r.set(pMorph, 0); r.set(pA + sSound, s); r.set(pA + sSample, 100); r.apply(); r.on(n); Buf b = r.run(1.2); float p = pitchOf(b.l, 6000); double lv = db(rms(b.l, 4000, 30000));
            const double want = tone(b.l, hz(n), 8000, 16384), sharp = tone(b.l, hz(n + 3), 8000, 16384), flat = tone(b.l, hz(n - 3), 8000, 16384); bool ok = (p > 0 && std::fabs(p - n) < 0.2) || (want > 3 * sharp && want > 3 * flat);
            if (!ok || lv < -36) CHECK(false, "source %d note %d plays %.2f at %.1f dB", s, n, p, lv); } printf("ok    all 12 sources checked at C2, C3, C4\n"); }
    {   // user sounds land on pitch
        const char* nm[8] = {"pitch detected", "24-bit stereo, named C1", "MPC root note, 48 kHz, looped", "float, named, root left at 60", "8-bit", "broken file", "empty file", "folder of notes"};
        for (int k = 0; k < 8; ++k) { Rig r; r.dry(); r.set(pMorph, 0); r.set(pA + sSound, 12 + k); r.apply(); r.on(64); Buf b = r.run(1); if (k == 5 || k == 6) CHECK(peak(b) < 1e-4, "user: %s is silent, no crash", nm[k]); else { float p = pitchOf(b.l, 5000); CHECK(std::fabs(p - 64) < 0.15, "user: %s plays E3 at %.2f", nm[k], p); } }
        Rig r; r.dry(); r.set(pMorph, 0); r.set(pA + sSound, 14); r.apply(); r.on(57); Buf b = r.run(6); CHECK(rms(b.l, 5 * 44100) > 0.01, "user: loop from the WAV keeps a note sounding");
        Rig o; o.dry(); o.set(pMorph, 0); o.set(pA + sSound, 12); o.set(pA + sRoot, 62); o.apply(); o.on(64); b = o.run(1); CHECK(std::fabs(pitchOf(b.l, 5000) - 52) < .15, "Root override moves the pitch as asked"); }
    {   // morph really isolates and blends the sides
        auto lev = [&](float m, bool aOn, bool bOn) { Rig r; r.dry(); r.set(pMorph, m); r.set(pA + sSound, FMKeys); r.set(pB + sSound, SuperSaw); if (!aOn) r.set(pA + sLevel, 0); if (!bOn) r.set(pB + sLevel, 0); r.apply(); r.on(60); return db(rms(r.run(.8).l)); };
        CHECK(lev(0, false, true) < -70 && lev(100, true, false) < -70, "Morph 0 is pure A, Morph 100 is pure B");
        const double a0 = lev(0, 1, 0), a50 = lev(50, 1, 0), b100 = lev(100, 0, 1), b50 = lev(50, 0, 1); CHECK(std::fabs(a0 - a50 - 3) < .6 && std::fabs(b100 - b50 - 3) < .6, "Morph 50 holds each side 3 dB down (%.1f, %.1f)", a0 - a50, b100 - b50); }
    {   // smooth sweep: no zipper steps
        Rig r; r.dry(); r.set(pMorph, 0); r.set(pA + sSample, 0); r.set(pA + sSynth, 100); r.set(pA + sEngine, Har); r.set(pA + sShape, 0); r.set(pB + sSample, 0); r.set(pB + sSynth, 100); r.set(pB + sEngine, Har); r.set(pB + sShape, 0); r.apply(); r.on(48); r.run(.5); float mx = 0, last = 0; bool f = true;
        for (int i = 0; i <= 100; i += 5) { r.set(pMorph, i); Buf b = r.run(.01); for (float x : b.l) { if (!f) mx = std::max(mx, std::fabs(x - last)); f = false; last = x; } } CHECK(mx < .06, "fast Morph sweep has no clicks (largest step %.3f)", mx); }
    {   // links
        Rig r; r.dry(); r.set(pMorph, 100); r.set(pB + sSound, Pulse); r.apply(); r.on(60); double open = db(rms(r.run(.6).l)); Rig t; t.dry(); t.set(pMorph, 100); t.set(pB + sSound, Pulse); t.set(pLink, lPitchB); t.set(pLinkAmt, 100); t.apply(); t.on(60); Buf b = t.run(.8); CHECK(std::fabs(pitchOf(b.l, 9000) - 72) < .1, "Link: Morph can raise B's pitch an octave"); (void)open; }
    {   // MPE slide morphs one note only
        Rig r; r.dry(); r.set(pMorph, 50); r.set(pA + sSound, FMKeys); r.set(pB + sLevel, 0); r.set(r.a.mpeParams().on, 1); r.set(r.a.mpeParams().slideDepth, 100); r.apply();
        r.q.push_back(mpc::MidiEvent::cc(1, 74, 127)); r.on(48, 100, 1); r.q.push_back(mpc::MidiEvent::cc(2, 74, 0)); r.on(67, 100, 2); Buf b = r.run(1);
        const double lo = tone(b.l, hz(48), 12000, 16384), hi = tone(b.l, hz(67), 12000, 16384); CHECK(hi > 30 * lo, "MPE: slide up sends its own note to B, slide down to A (%.4f vs %.4f)", hi, lo); }
    {   // arp stays on the grid
        Rig r; r.dry(); r.set(pMorph, 0); r.set(pA + sSound, Chip); r.set(pA + sRelease, 10); r.set(pArpOn, 1); r.set(pArpGate, 30); r.set(pArpRate, 7); r.apply(); r.playing = true; r.bpm = 100; r.beat = 3.9; r.on(60); Buf b = r.run(4);
        vector<double> on; bool was = false; int quiet = 0; for (size_t i = 0; i < b.l.size(); ++i) { bool s = std::fabs(b.l[i]) > .004; if (s) { if (!was && quiet > 2000) on.push_back(3.9 + i * 100. / 60 / 44100); was = true; quiet = 0; } else if (++quiet > 1500) was = false; }
        double e = 0; for (double x : on) e = std::max(e, std::fabs(x * 2 - std::round(x * 2)) / 2 * 600); CHECK(on.size() >= 11 && e < 3, "arp: %d steps, all within %.2f ms of the beat", (int)on.size(), e);
        r.off(60); Buf z = r.run(2); CHECK(rms(z.l, 44100) < 1e-4, "arp stops when the pad is released"); r.set(pArpHold, 1); r.on(60); r.run(.1); r.off(60); CHECK(rms(r.run(2).l, 44100) > .003, "Arp Hold keeps playing"); r.set(pArpHold, 0); r.run(.5); CHECK(rms(r.run(1).l, 22050) < 1e-4, "Arp Hold off stops it");
        r.set(pArpHold, 1); r.on(60); r.run(.3); r.off(60); r.run(.1); r.set(pArpOn, 0); r.run(1); CHECK(rms(r.run(1).l) < 1e-4, "switching the arp off leaves no stuck notes"); }
    {   // modulation matrix
        auto row = [](Rig& r, int k, int s, int d, float a) { r.set(pMSrc + k, s); r.set(pMDst + k, d); r.set(pMAmt + k, a); };
        auto base = [](Rig& r) { r.dry(); r.set(pMorph, 0); r.set(pA + sSound, Pulse); };
        { Rig a, b; base(a); base(b); b.set(pMSrc, mLfo1); b.set(pMAmt, 100); b.set(pMDst + 1, dPitch); b.set(pMAmt + 1, 100); a.apply(); b.apply(); a.on(60); b.on(60); CHECK(a.run(1).l == b.run(1).l, "matrix: half-filled rows change nothing at all"); }
        { Rig r; base(r); row(r, 7, mVel, dPitA, 100); r.apply(); r.on(48, 127); CHECK(std::fabs(pitchOf(r.run(.8).l, 9000) - 60) < .1, "matrix: row 8, Velocity to A Pitch"); }
        { Rig r; base(r); row(r, 0, mVel, dPitA, 100); r.set(pMDepth, 0); r.apply(); r.on(48, 127); CHECK(std::fabs(pitchOf(r.run(.8).l, 9000) - 48) < .1, "matrix: Matrix Depth 0 switches it all off"); }
        { Rig r; base(r); row(r, 0, mAlt, dPanA, 100); r.apply(); Buf x; double pr[2]; for (int i = 0; i < 2; ++i) { r.on(60 + i); x = r.run(.3); pr[i] = db(rms(x.l)) - db(rms(x.r)); r.off(60 + i); r.run(.8); } CHECK(pr[0] * pr[1] < 0 && std::fabs(pr[0]) > 20, "matrix: Alternate throws notes left and right (%.0f, %.0f dB)", pr[0], pr[1]); }
        { Rig r; base(r); row(r, 0, mLfo2, dLevA, 100); r.set(pLfo2Shape, 0); r.set(pLfo2Rate, 4); r.apply(); r.on(60); r.run(.5); Buf x = r.run(1); int cr = 0; double m = rms(x.l); bool up = false; for (size_t i = 0; i + 1100 < x.l.size(); i += 550) { double q = rms(x.l, i, i + 1100); if (!up && q > m) { ++cr; up = true; } else if (up && q < .6 * m) up = false; } CHECK(cr >= 4 && cr <= 5, "matrix: LFO 2 at 4 Hz pulses the level 4 times a second (%d)", cr); }
        { Rig r; base(r); row(r, 0, mKey, dMor, 100); r.set(pMorph, 50); r.set(pB + sLevel, 0); r.apply(); r.on(24 + 12); r.on(84); Buf x = r.run(1); CHECK(tone(x.l, hz(36), 12000, 16384) > 1.5 * tone(x.l, hz(84), 12000, 16384), "matrix: Key to Morph treats every note separately"); }
        { Rig r; base(r); r.set(pA + sSound, FMKeys); r.set(pA + sCutoff, 800); row(r, 0, mVel, dRev, 0); row(r, 1, mVel, dCutA, 0); r.apply(); r.on(48, 127); r.run(.3); float mx = 0, pv = 0, base0 = 0; Buf q = r.run(.05); pv = q.l.back(); for (size_t i = 1; i < q.l.size(); ++i) base0 = std::max(base0, std::fabs(q.l[i] - q.l[i - 1])); r.set(pMAmt + 1, -60); q = r.run(.05); for (float v : q.l) { mx = std::max(mx, std::fabs(v - pv)); pv = v; } CHECK(mx < base0 * 1.6f + .005f, "matrix: a jump in an automated amount does not click (%.3f, normal %.3f)", mx, base0); }
        bool fin = true; float pk = 0; for (int d = 1; d < kNumMDst; ++d) for (int s = 1; s < kNumMSrc; ++s) { Rig r; r.set(pMorph, 50); r.set(pFxA, 30); row(r, 0, s, d, (d + s) & 1 ? 100 : -100); row(r, 1, mLfo2, d, 100); r.apply(); r.on(60, 110); r.on(72, 60); r.q.push_back(mpc::MidiEvent::cc(0, 1, 100)); Buf x = r.run(.12); for (float v : x.l) if (!(v == v)) fin = false; pk = std::max(pk, peak(x)); } CHECK(fin && pk < 1, "matrix: all %d source and destination pairs are stable", (kNumMSrc - 1) * (kNumMDst - 1));
        { Rig r; r.a.setProgram(32); r.a.setProgram(0); bool z = true; for (int k = 0; k < 8; ++k) z = z && r.a.getInt(pMSrc + k) == 0; CHECK(z, "loading an older preset clears the matrix"); }
    }
    {   // MPCe pad corners
        const int P = Rig().a.pad_, bendCh = 2;
        auto at = [&](Rig& r, int ch, float bend, int cc) { const int b = (int)(8192 + bend * 8191); mpc::MidiEvent e; e.size = 3; e.data[0] = (uint8_t)(0xE0 | ch); e.data[1] = (uint8_t)(b & 127); e.data[2] = (uint8_t)(b >> 7); r.q.push_back(e); r.q.push_back(mpc::MidiEvent::cc(ch, 74, cc)); };
        auto base = [&](Rig& r, int style) { r.dry(); r.set(pMorph, 50); r.set(pA + sSound, Pulse); r.set(pB + sLevel, 0); r.set(P + ppOn, 1); r.set(P + ppStyle, style); for (int k = 0; k < 4; ++k) r.set(P + ppDst + k, dOff); };
        auto level = [&](int style, float bend, int cc, int corner) { Rig r; base(r, style); r.set(P + ppDst + corner, dLevA); r.set(P + ppAmt + corner, -100); r.apply(); at(r, bendCh, bend, cc); r.on(60, 100, bendCh); return db(rms(r.run(.5).l, 4000)); };
        const float bx[4] = {-.5f, .5f, -.5f, .5f}; const int cy[4] = {127, 127, 0, 0}; bool own = true, others = true;
        const double full = level(0, 0, 64, 0);
        for (int hit = 0; hit < 4; ++hit) for (int c = 0; c < 4; ++c) { const double l = level(0, bx[hit], cy[hit], c); if (hit == c) own = own && l < full - 40; else others = others && std::fabs(l - full) < .5; }
        CHECK(own && others, "pads: each corner moves its own setting and no other");
        { Rig r; base(r, 0); r.set(P + ppDst, dLevA); r.set(P + ppAmt, -100); r.apply(); r.on(60); CHECK(std::fabs(db(rms(r.run(.5).l, 4000)) - full) < .5, "pads: a pad without position plays the plain sound"); }
        { Rig a, b; base(a, 0); base(b, 0); b.set(P + ppOn, 0); a.apply(); b.apply(); at(a, bendCh, .5f, 127); a.on(60, 100, bendCh); b.on(60); CHECK(std::fabs(pitchOf(a.run(1).l, 6000) - pitchOf(b.run(1).l, 6000)) < .05, "pads: left-right does not bend the note"); }
        { Rig r; base(r, 0); r.set(P + ppDst + 1, dLevA); r.set(P + ppAmt + 1, -100); r.apply(); at(r, bendCh, .5f, 127); r.on(60, 100, bendCh); r.run(.2); at(r, bendCh, -.5f, 0); CHECK(db(rms(r.run(.3).l, 4000)) < full - 40, "pads: Hit keeps the corner that was struck"); }
        { Rig r; base(r, 1); r.set(P + ppDst + 1, dLevA); r.set(P + ppAmt + 1, -100); r.apply(); at(r, bendCh, .5f, 127); r.on(60, 100, bendCh); const double in = db(rms(r.run(.3).l, 4000)); at(r, bendCh, -.5f, 0); const double out = db(rms(r.run(.4).l, 6000)); CHECK(in < full - 40 && std::fabs(out - full) < 1.5, "pads: Slide follows the finger to another corner (%.1f, %.1f)", in, out); }
        { Rig r; base(r, 0); r.set(P + ppDst + 1, dLevA); r.set(P + ppAmt + 1, -100); r.apply(); r.on(60, 100, bendCh); r.run(.02); at(r, bendCh, .5f, 127); CHECK(db(rms(r.run(.5).l, 6000)) < full - 40, "pads: a position that arrives after the note still counts"); }
        { Rig r; base(r, 0); r.apply(); at(r, bendCh, .5f, 0); r.on(60, 100, bendCh); r.run(.05); std::this_thread::sleep_for(std::chrono::milliseconds(120)); const bool lit = r.a.getInt(P + ppCorner) == psLR; r.set(P + ppOn, 0); r.run(.05); std::this_thread::sleep_for(std::chrono::milliseconds(120)); CHECK(lit && r.a.getInt(P + ppCorner) == psOff, "pads: the screen shows the corner, and Off when switched off"); }
        { Rig r; base(r, 0); r.set(pArpOn, 1); r.apply(); at(r, bendCh, .5f, 127); r.on(60, 100, bendCh); r.run(1); r.off(60, bendCh); r.run(1); CHECK(rms(r.run(.5).l) < 1e-4, "pads: no stuck notes with the arp"); }
        { Rig r; r.a.setProgram(5); CHECK(r.a.getInt(P + ppOn) == 0, "pads: off until switched on"); }
    }
    {   // every preset, every arp pattern
        Rig r; double lo = 0, hi = -99; string bad; for (int p = 0; p < 36; ++p) { r.a.setProgram(p); r.apply(); r.on(60); r.on(64); r.on(67); Buf b = r.run(3); r.off(60); r.off(64); r.off(67); double l = -99; for (size_t w = 0; w + 17640 < b.l.size(); w += 4410) l = std::max(l, db(rms(b.l, w, w + 17640))); float pk = peak(b); lo = std::min(lo, l); hi = std::max(hi, l); printf("      %-16s rms %6.1f  peak %5.1f dB\n", r.a.programName(p), l, db(pk)); if (l < -24 || l > -11 || pk > .995 || !(pk == pk)) bad += string(r.a.programName(p)) + " "; }
        CHECK(bad.empty(), "all 36 presets sound and are level (loudest 0.4 s %.1f to %.1f) %s", lo, hi, bad.c_str()); }
    {   // state by name, and missing sounds
        vector<uint8_t> ex; { Rig r; r.set(pA + sSound, 14); r.a.saveExtraState(ex); } wav(my + "a0 new.wav", 200, 16, false, 1, -1);
        Rig r; r.a.loadExtraState(ex.data(), ex.size()); string t; r.a.formatValue(pA + sSound, r.a.get(pA + sSound), t); CHECK(t == "cc mpc root", "project finds its sound after files were added (%s)", t.c_str());
        fs::remove(my + "cc mpc root.wav"); Rig m; m.a.loadExtraState(ex.data(), ex.size()); m.a.formatValue(pA + sSound, m.a.get(pA + sSound), t); CHECK(t == "Missing", "a deleted sound shows as Missing"); vector<uint8_t> e2; m.a.saveExtraState(e2); CHECK(e2 == ex, "saving again still remembers the missing sound"); }
    {   // changing sounds while playing, through the real loader thread
        Rig r; r.dry(); r.set(pMorph, 0); r.apply(); r.on(60); r.run(.2); float mx = 0, pv = 0; for (int s = 0; s < 14; ++s) { r.set(pA + sSound, s % 12); for (int i = 0; i < 12; ++i) { Buf b = r.run(.006); std::this_thread::sleep_for(std::chrono::milliseconds(6)); for (float x : b.l) { mx = std::max(mx, std::fabs(x - pv)); pv = x; } } } CHECK(mx < .3 && r.a.cur_[0] != nullptr, "sounds swap under held notes without a crash or bang (%.2f)", mx); }
    {   // stealing + long run
        Rig r; r.set(pReverb, 40); r.apply(); std::mt19937 g(1); float pk = 0; for (int i = 0; i < 400; ++i) { int n = 36 + g() % 60; r.on(n, 1 + g() % 127); if (g() % 3) r.off(36 + g() % 60); if (g() % 20 == 0) r.a.setProgram(g() % 36); Buf b = r.run(.03, 32 + g() % 480); pk = std::max(pk, peak(b)); } CHECK(pk < 1 && pk > .01, "10 s of random playing stays clean (peak %.2f)", pk); }
    {   // cpu, 8 held notes
        double worst = 0; string w; for (int p = 0; p < 36; ++p) { Rig r; r.a.setProgram(p); r.set(pArpOn, 0); r.apply(); for (int k = 0; k < 8; ++k) r.on(48 + 3 * k); r.run(.1); auto t0 = std::chrono::steady_clock::now(); r.run(1); double c = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 100; if (c > worst) { worst = c; w = r.a.programName(p); } }
        printf("info  heaviest preset, 8 notes: %s, %.2f%% of one core here\n", w.c_str(), worst); }
    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails != 0;
}
