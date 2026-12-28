#define _FILE_OFFSET_BITS 64
// Alloy.cpp - ECHOSCAPE Alloy: two layers (sample + synth engine each) blended by one Morph control.
#include "mpc_plugin.h"
#include "dsp/adsr.h"
#include "dsp/lfo.h"
#include "dsp/math.h"
#include "dsp/midi_cc.h"
#include "dsp/mpe.h"
#include "dsp/smoother.h"
#include "dsp/svf.h"
#include "dsp/tempo.h"
#include "dsp/voice.h"
#include "params.h"
#include "mpce_pads.h"
#include "sampler.h"
#include "engines.h"
#include "fx.h"
#include "arp.h"
#include "presets.h"
#include <chrono>
#include <mutex>
#include <thread>

using namespace mpc::dsp;
using namespace alloy;

class Alloy : public mpc::Plugin
{
    static constexpr int kVoices = 8, kQ = 16;       // kQ: samples per control step
    enum Dest { dMorph, dColor, dLevel, dVibrato, dShape };

    struct Layer
    {
        const Zone* z = nullptr; double pos = 0, ratio = 1;    // ratio: file rate / host rate
        float zoneNote = 60; bool playing = false; int fade = 0;
        SynthEngine eng; SVF f[2]; ADSR env; float gl = 0, gr = 0; float smpG = 0, synG = 0;
    };
    struct Voice
    {
        Layer s[2]; Smoother glide, press, slide; int note = 60, ch = 0; float vel = 1, ofs = 0, menv = 0, rnd = 0, alt = 1; bool fresh = false; float M[kNumMDst] = {0};
        float lastL[2] = {0, 0}, lastR[2] = {0, 0}, tailL[2] = {0, 0}, tailR[2] = {0, 0};   // de-click when a voice is taken over
        bool active() const { return s[0].env.isActive() || s[1].env.isActive(); }
    };
    struct SideSet
    {
        int engine, oct, tune, fxType; float smp, syn, shape, det, cutOct, reso, start, a, d, sus, r, level, pan;
    };
    struct Settings
    {
        SideSet s[2]; float color, motion, lfoMorph, lfoCut, lfoPitch, envCoef, envMorph, envCut, glide, wheel;
        int linkT[8]; float linkA[8]; bool mpe, pressOn, slideOn; int pressD, slideD; float pressA, slideA;
        int rowS[kRows], rowD[kRows]; float rowA[kRows]; bool matrix, pads; int padD[4]; float padA[4];
    } c_{};

public:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i; i.name = "Alloy"; i.vendor = "ECHOSCAPE"; i.uniqueId = MPC_FOURCC('E', 's', 'A', 'y');
        i.version = 1300; i.isInstrument = true; i.numInputs = 0; i.numOutputs = 2; return i;
    }
    Alloy() : mpc::Plugin(makeInfo())
    {
        addAll(*this);
        if (numParams() != kNumOwn) mpc::log("Alloy: parameter count mismatch %d vs %d", numParams(), (int)kNumOwn);
        addPresets(*this);
        mpc::MpeOptions o; o.destinations = {"Morph", "Color", "Level", "Vibrato", "Shape"};
        o.slideDest = dMorph; o.slideDepth = 50; o.pressDest = dColor; o.pressDepth = 40;
        enableMpe(o); pad_ = addPads(*this);
        Tables::get(); sine(); WavetableSine::lookup(0);
        lib_ = scanLibrary();
        worker_ = std::thread([this] { while (!quit_.load()) { std::this_thread::sleep_for(std::chrono::milliseconds(12)); loadWanted(); showPads(); } });
    }
    ~Alloy() override
    {
        quit_ = true; if (worker_.joinable()) worker_.join();
        for (int s = 0; s < 2; ++s) { delete pending_[s].load(); delete trash_[s].load(); delete cur_[s]; }
    }

    // ---- sounds: loaded off the audio thread, handed over through pending_, thrown away through trash_ ----------
    void loadWanted()
    {
        std::lock_guard<std::mutex> lk(loadMx_);
        for (int s = 0; s < 2; ++s)
        {
            delete trash_[s].exchange(nullptr);
            const int base = s ? pB : pA, idx = getInt(base + sSound), root = getInt(base + sRoot);
            if (idx == loadedIdx_[s] && root == loadedRoot_[s]) continue;
            Entry e; if (idx >= 0 && idx < (int)lib_.size()) e = lib_[(size_t)idx];
            std::unique_ptr<Sound> snd = e.path.empty() ? std::make_unique<Sound>() : loadSound(e, root);
            loadedIdx_[s] = idx; loadedRoot_[s] = root;
            delete pending_[s].exchange(snd.release());       // a newer choice replaces one not picked up yet
        }
    }
    // The pad picture and readouts are parameters the plugin moves itself, so the MPC must be told, off the audio thread.
    void showPads()
    {
        if (++showTick_ < 3) return;                         // about 28 times a second
        showTick_ = 0; const bool on = getBool(pad_ + ppOn); const int k = shCorner_.load();
        auto put = [this](int i, float v) { if (std::fabs(get(i) - v) > 0.5f) { set(i, v); notifyHostParameterChanged(i); } };
        put(pad_ + ppCorner, (float)(!on ? psOff : k < 0 ? psReady : psTL + k));
        put(pad_ + ppX, on ? shX_.load() * 100 : 0); put(pad_ + ppY, on ? shY_.load() * 100 : 0); put(pad_ + ppPress, on ? shPress_.load() * 100 : 0);
    }
    void takePending()     // audio thread
    {
        for (int s = 0; s < 2; ++s)
        {
            if (pending_[s].load(std::memory_order_acquire) == nullptr || trash_[s].load(std::memory_order_acquire) != nullptr) { swapG_[s] = std::min(1.0f, swapG_[s]); continue; }
            bool busy = false; for (Voice& v : v_) if (v.active() && v.s[s].z) busy = true;
            if (busy && swapT_[s] > 0) { --swapT_[s]; swapG_[s] = 0; continue; }    // two blocks to fade the old sound
            Sound* n = pending_[s].exchange(nullptr, std::memory_order_acq_rel);
            for (Voice& v : v_) { v.s[s].z = nullptr; v.s[s].playing = false; for (auto& g : v.s[s].eng.gr) g.on = false; }
            trash_[s].store(cur_[s], std::memory_order_release); cur_[s] = n; swapG_[s] = 1; swapT_[s] = 2;
            for (Voice& v : v_) if (v.s[s].env.isHeld()) startSample(v, s);          // held notes pick up the new sound
        }
    }

    void prepare(double sr, int) override
    {
        loadWanted(); sr_ = (float)sr;
        for (Voice& v : v_) for (Layer& l : v.s) { l.env.setSampleRate(sr); l.f[0].setSampleRate(sr); l.f[1].setSampleRate(sr); }
        for (auto& f : fx_) f.prepare(sr);
        delay_.prepare(sr); verb_.prepare(sr); lfo_.setSampleRate(sr); lfo2_.setSampleRate(sr); ctl_.prepare(sr, 10); morph_.setTime(18, sr); vol_.setTime(10, sr);
    }
    void reset() override
    {
        for (Voice& v : v_)
        {
            for (int s = 0; s < 2; ++s) { Layer& l = v.s[s]; l.env.reset(); l.f[0].reset(); l.f[1].reset(); l.playing = false; l.z = nullptr; l.gl = l.gr = 0; v.lastL[s] = v.lastR[s] = v.tailL[s] = v.tailR[s] = 0; }
            v.press.snap(0); v.slide.snap(0);
        }
        alloc_.reset(); arp_.reset(); lfo_.reset(); lfo2_.reset(); std::memset(gm_, 0, sizeof(gm_)); newest_ = 0; for (int k = 0; k < kRows; ++k) amt_[k] = get(pMAmt + k) * get(pMDepth) * 1e-4f; ctl_.reset(); mpeIn_.reset(); pads_.reset(); for (int k = 0; k < 4; ++k) padAmt_[k] = get(pad_ + ppAmt + k) * 0.01f; for (auto& f : fx_) f.reset(); delay_.reset(); verb_.reset();
        std::memset(polyAt_, 0, sizeof(polyAt_)); morph_.snap(get(pMorph) * 0.01f); vol_.snap(dbToGain(get(pVolume)));
    }

    // ---- state: sounds are remembered by name, so adding files to My Sounds never changes a project ---------------
    void saveExtraState(std::vector<uint8_t>& out) override
    {
        std::string t = "alloy1\n";
        for (int s = 0; s < 2; ++s)
        {
            const int i = getInt((s ? pB : pA) + sSound);
            t += i == kMissingSlot && !missing_[s].empty() ? missing_[s] : (i < (int)lib_.size() ? lib_[(size_t)i].key : std::string()); t += '\n';
        }
        out.assign(t.begin(), t.end());
    }
    void loadExtraState(const uint8_t* d, size_t n) override
    {
        if (!d || n < 8 || n > 8192 || std::memcmp(d, "alloy1\n", 7)) return;
        std::string t((const char*)d + 7, n - 7); size_t p = 0;
        for (int s = 0; s < 2; ++s)
        {
            const size_t e = t.find('\n', p); if (e == std::string::npos) return;
            const std::string key = t.substr(p, e - p); p = e + 1;
            if (key.empty()) continue;
            int at = kMissingSlot; for (size_t i = 0; i < lib_.size(); ++i) if (lib_[i].key == key) at = (int)i;
            missing_[s] = at == kMissingSlot ? key : std::string();
            set((s ? pB : pA) + sSound, (float)at);
        }
        loadWanted();
    }
    bool formatValue(int i, float v, std::string& out) override
    {
        if (i == pad_ + ppX)        // the raw bend too: it shows what the pads really send
        {
            char t[32]; std::snprintf(t, sizeof(t), "%d%% (%.2f)", (int)std::lround(v), shBend_.load()); out = t; return true;
        }
        for (int s = 0; s < 2; ++s)
        {
            const int b = s ? pB : pA;
            if (i == b + sSound)
            {
                const int k = (int)std::lround(v);
                if (k == kMissingSlot) out = missing_[s].empty() ? "-" : "Missing";
                else out = k < (int)lib_.size() ? lib_[(size_t)k].label : "-";
                if (out.size() > 16) out = out.substr(0, 15) + ".";
                return true;
            }
            if (i == b + sRoot)
            {
                static const char* nn[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
                const int k = (int)std::lround(v); out = k == 0 ? std::string("Auto") : nn[k % 12] + std::to_string(k / 12 - 2); return true;
            }
        }
        return false;
    }

    // ---- audio -----------------------------------------------------------------------------------------------------
    void process(mpc::ProcessContext& ctx) override
    {
        takePending(); readSettings(ctx);
        const bool arpOn = getBool(pArpOn), hold = getBool(pArpHold);
        if (arpWas_ && !arpOn) { arpSilence(); arp_.nHeld = 0; }
        if (!arpWas_ && arpOn) alloc_.allNotesOff([this](int i) { off(i); });
        if (holdWas_ && !hold) arp_.dropReleased();
        arpWas_ = arpOn; holdWas_ = hold;
        const double L = divisionBeats(getInt(pArpRate)), sw = get(pArpSwing) * 0.01, bps = safeBpm(ctx.transport.bpm) / 60.0 / ctx.sampleRate;
        const bool playing = ctx.transport.playing && ctx.transport.ppqValid;
        if (arpOn && playing) arp_.locate(ctx.transport.ppqPos, L, sw);
        arp_.wasPlaying = playing;

        int pos = 0, e = 0;
        while (pos < ctx.numFrames)
        {
            while (e < ctx.numMidiEvents && ctx.midi[e].sampleOffset <= pos) midi(ctx.midi[e++], arpOn, hold);
            if (arpOn) arpFire(L, sw, bps);
            int n = std::min(kQ, ctx.numFrames - pos);
            if (e < ctx.numMidiEvents) n = std::min(n, ctx.midi[e].sampleOffset - pos);
            if (arpOn) n = std::max(1, arp_.until(n, L, sw, bps));
            render(ctx, pos, n);
            if (arpOn) arp_.advance(n, bps);
            pos += n;
        }
        while (e < ctx.numMidiEvents) midi(ctx.midi[e++], arpOn, hold);
        shCorner_ = pads_.shownCorner(); shX_ = pads_.shownX(); shY_ = pads_.shownY(); shBend_ = pads_.shownBend(); shPress_ = c_.pads ? mpeIn_.pressure(pads_.shownChannel()) : 0;
    }

private:
    void readSettings(mpc::ProcessContext& ctx)
    {
        const float time = std::pow(5.0f, get(pTime) * 0.01f);
        for (int s = 0; s < 2; ++s)
        {
            const int b = s ? pB : pA; SideSet& q = c_.s[s];
            q.engine = getInt(b + sEngine); q.oct = getInt(b + sOctave); q.tune = getInt(b + sTune); q.fxType = getInt(b + sFxType);
            auto sq = [&](int i) { const float x = get(b + i) * 0.01f; return x * x; };
            q.smp = sq(sSample) * 1.4f; q.syn = sq(sSynth) * 0.8f; q.shape = get(b + sShape) * 0.01f; q.det = get(b + sDetune) * 0.01f;
            q.cutOct = std::log2(get(b + sCutoff) / 1000.0f); q.reso = get(b + sReso) * 0.01f * 0.93f; q.start = get(b + sStart) * 0.01f;
            q.a = get(b + sAttack) * time; q.d = get(b + sDecay) * time; q.sus = get(b + sSustain) * 0.01f; q.r = get(b + sRelease) * time;
            q.level = sq(sLevel) * 1.5f; q.pan = get(b + sPan) * 0.01f;
            for (Voice& v : v_) v.s[s].env.set(clamp(q.a, 0.8f, 30000.0f), q.d, q.sus, clamp(q.r, 3.0f, 30000.0f));
        }
        c_.color = get(pColor) * 0.01f; c_.motion = get(pMotion) * 0.02f; c_.lfoMorph = get(pLfoMorph) * 0.01f; c_.lfoCut = get(pLfoCut) * 0.03f; c_.lfoPitch = get(pLfoPitch) * 0.01f;
        c_.envCoef = std::exp(-1.0f / (get(pEnvTime) * 0.001f * 0.35f * sr_)); c_.envMorph = get(pEnvMorph) * 0.01f; c_.envCut = get(pEnvCut) * 0.05f;
        c_.glide = get(pGlide); c_.wheel = get(pWheel) * 0.01f; alloc_.setBendRange((float)getInt(pBend));
        for (int k = 0; k < 8; ++k) { c_.linkT[k] = getInt(pLink + k); c_.linkA[k] = c_.linkT[k] == lOff ? 0.0f : get(pLinkAmt + k) * 0.01f; }
        mpc::MpeSettings m = mpe(); c_.pads = getBool(pad_ + ppOn); if (c_.pads) m.enabled = true;   // one switch: the pads need per-note input
        pads_.set(c_.pads, getInt(pad_ + ppStyle) == 1); for (int k = 0; k < 4; ++k) { c_.padD[k] = getInt(pad_ + ppDst + k); c_.padA[k] = get(pad_ + ppAmt + k) * 0.01f; }
        const mpc::MpePerformance pf = mpePerformance(); mpeIn_.setSettings(m);
        c_.mpe = m.enabled; c_.pressOn = pf.pressOn; c_.slideOn = pf.slideOn && !c_.pads;   // the corners own the position
        c_.pressD = pf.pressDest; c_.slideD = pf.slideDest; c_.pressA = pf.pressDepth; c_.slideA = pf.slideDepth;
        for (Voice& v : v_) { v.glide.setTime(c_.glide, sr_ / kQ); v.press.setTime(15, sr_ / kQ); v.slide.setTime(15, sr_ / kQ); }
        morph_.setTarget(get(pMorph) * 0.01f); vol_.setTarget(dbToGain(get(pVolume)));
        const float depth = get(pMDepth) * 0.01f; c_.matrix = false;
        for (int k = 0; k < kRows; ++k)
        {
            c_.rowS[k] = getInt(pMSrc + k); c_.rowD[k] = getInt(pMDst + k); const bool on = c_.rowS[k] != mOff && c_.rowD[k] != dOff;
            c_.rowA[k] = on ? get(pMAmt + k) * 0.01f * depth : 0; if (on) c_.matrix = true; else amt_[k] = 0;
        }
        const float mg = morph_.value();
        setLfo(ctx, lfo_, pLfoShape, pLfoRate, pLfoSync, 4.0f * (link(lLfoRate, mg) + gm_[dL1Rate]));
        setLfo(ctx, lfo2_, pLfo2Shape, pLfo2Rate, pLfo2Sync, 4.0f * gm_[dL2Rate]);
        bpm_ = safeBpm(ctx.transport.bpm);
    }
    // octaves only moves a free-running LFO: a synced one stays on the beat
    void setLfo(mpc::ProcessContext& ctx, LFO& l, int shape, int rate, int sync, float octaves)
    {
        l.setShape(getInt(shape)); const int sy = getInt(sync);
        if (sy == 0) { l.setFrequency(clamp(get(rate) * std::pow(2.0f, clamp(octaves, -8.0f, 8.0f)), 0.01f, 40.0f)); return; }
        l.setTempoSync(ctx.transport.bpm, sy > kNumDivisions ? 16.0f : divisionBeats(sy - 1));
        if (ctx.transport.playing && ctx.transport.ppqValid) l.syncToPpq(ctx.transport.ppqPos);
    }
    // ---- modulation matrix: every row adds source x amount to its destination, separately for each note
    // pad pressure for a note: its own channel with MPE; with only the corners switched on, a track without MPE still works
    float press(const Voice& v) const
    {
        const float plain = std::max(polyAt_[v.note & 127], ctl_.aftertouch());
        return !c_.mpe ? plain : c_.pads ? std::max(mpeIn_.pressure(v.ch), plain) : mpeIn_.pressure(v.ch);
    }
    void matrix(const Voice& v, float* M) const
    {
        for (int i = 0; i < kNumMDst; ++i) M[i] = 0;
        if (c_.pads) for (int k = 0; k < 4; ++k) M[c_.padD[k]] += pads_.weight(v.ch, k) * padAmt_[k];
        if (!c_.matrix) { M[dOff] = 0; return; }
        float src[kNumMSrc];
        src[mOff] = 0; src[mLfo1] = lfoV_; src[mLfo2] = lfo2V_; src[mModEnv] = v.menv; src[mEnvA] = v.s[0].env.level(); src[mEnvB] = v.s[1].env.level();
        src[mVel] = v.vel; src[mKey] = (v.note - 60) / 36.0f; src[mRandom] = v.rnd; src[mAlt] = v.alt; src[mWheel] = ctl_.modWheel();
        src[mPress] = press(v); src[mSlide] = c_.mpe ? mpeIn_.slide(v.ch) * 2 - 1 : 0;
        for (int k = 0; k < kRows; ++k) M[c_.rowD[k]] += src[c_.rowS[k]] * amt_[k];
        M[dOff] = 0;
    }
    float link(int target, float m) const { float x = 0; for (int k = 0; k < 8; ++k) if (c_.linkT[k] == target) x += c_.linkA[k]; return x * m; }

    // ---- notes -----------------------------------------------------------------------------------------------------
    void midi(const mpc::MidiEvent& ev, bool arpOn, bool hold)
    {
        if (mpeIn_.handle(ev)) { const int ch = ev.channel(); pads_.move(ch, mpeIn_.settings().isNoteChannel(ch) ? mpeIn_.bend(ch) : 0, mpeIn_.slide(ch)); alloc_.setPitchBendNormalised(mpeIn_.masterBend()); return; }
        if (ev.isNoteOn()) { pads_.noteOn(ev.channel()); polyAt_[ev.note()] = 0; if (arpOn) arp_.press(ev.note(), ev.velocity(), ev.channel(), hold); else on(ev.note(), ev.velocity(), ev.channel(), 0); }
        else if (ev.isNoteOff()) { pads_.noteOff(ev.channel()); if (arpOn) arp_.release(ev.note(), hold); else { const int i = alloc_.noteOff(ev.note(), c_.mpe ? ev.channel() : -1); if (i >= 0) off(i); } }
        else if (ev.isAllNotesOff()) { arp_.nHeld = 0; arpSilence(); alloc_.allNotesOff([this](int i) { off(i); }); }
        else if (ev.status() == 0xA0) polyAt_[ev.data[1] & 127] = ev.data[2] / 127.0f;
        else if (ev.isController() && ev.controller() == cc::Sustain) { ctl_.handle(ev); alloc_.setSustain(ev.controllerValue() >= 64, [this](int i) { off(i); }); }
        else if (ev.isPitchBend()) alloc_.setPitchBend(ev.pitchBend());
        else ctl_.handle(ev);
    }
    void startSample(Voice& v, int s)
    {
        Layer& l = v.s[s]; const Sound* snd = cur_[s];
        const int n = clamp(v.note + 12 * c_.s[s].oct + c_.s[s].tune, 0, 127);
        l.z = snd ? snd->pick(n) : nullptr; l.playing = l.z != nullptr;
        if (!l.z) return;
        l.zoneNote = (float)l.z->root; l.ratio = l.z->rate / sr_;
        const float st = clamp(c_.s[s].start + link(s ? lStartB : lStartA, morph_.value()) + v.M[s ? dStaB : dStaA], 0.0f, 0.9f);
        l.pos = st * (l.z->loop ? l.z->le : l.z->frames); l.fade = st > 0.0005f ? 0 : 128;    // a mid-sample start fades in
    }
    int on(int note, int vel, int ch, float ofs)
    {
        const int last = alloc_.lastNote(); const int i = alloc_.noteOn(note, vel, nullptr, ch); Voice& v = v_[i];
        const bool was = v.active(); const float nf = (float)note;
        if (was) for (int s = 0; s < 2; ++s) { v.tailL[s] += v.lastL[s]; v.tailR[s] += v.lastR[s]; }
        v.note = note; v.ch = ch; v.vel = vel / 127.0f; v.ofs = ofs; v.menv = 1; v.fresh = true;
        rng_ = rng_ * 1664525u + 1013904223u; v.rnd = (float)(rng_ >> 8) / 8388608.0f - 1.0f; altNext_ = -altNext_; v.alt = altNext_; newest_ = i;
        if (c_.glide > 0.5f && last >= 0) { v.glide.snap((float)last); v.glide.setTarget(nf); } else v.glide.snap(nf);
        v.press.snap(c_.mpe ? mpeIn_.pressure(ch) : 0); v.slide.snap(c_.mpe ? mpeIn_.slide(ch) * 2 - 1 : 0);
        for (Layer& l : v.s) l.env.reset();
        matrix(v, v.M);
        for (int s = 0; s < 2; ++s) { Layer& l = v.s[s]; startSample(v, s); l.eng.start(); l.f[0].reset(); l.f[1].reset(); l.env.noteOn(); }
        return i;
    }
    void off(int i) { v_[i].s[0].env.noteOff(); v_[i].s[1].env.noteOff(); }
    void arpOff(int note, int ch) { const int i = alloc_.noteOff(note, c_.mpe ? ch : -1); if (i >= 0) off(i); }
    void arpSilence() { for (int i = 0; i < arp_.nRing; ++i) arpOff(arp_.ring[i].note, arp_.ring[i].ch); arp_.nRing = 0; }
    void arpFire(double L, double sw, double bps)
    {
        for (int i = 0; i < arp_.nRing;) { if (arp_.ring[i].left <= 0) { arpOff(arp_.ring[i].note, arp_.ring[i].ch); arp_.ring[i] = arp_.ring[--arp_.nRing]; } else ++i; }
        if (arp_.nHeld == 0 && !arp_.wasPlaying) return;
        int guard = 0;
        while (Arp::stepAt(arp_.lastStep + 1, L, sw) <= arp_.beat + 1e-7 && guard++ < 4)
        {
            ++arp_.lastStep; if (arp_.nHeld == 0) continue;
            const ArpPattern& pt = arpPattern(getInt(pArpPat)); const ArpStep st = pt.s[arp_.patPos % pt.n]; const int stepNo = arp_.patPos++;
            if (st.vel == 0) continue;
            const int mode = getInt(pArpMode), oct = getInt(pArpOct), chord = getInt(pArpChord), len = (int)(L / bps * get(pArpGate) * 0.01f * st.len);
            float ofs = 0; const float amt = get(pArpMorphAmt) * 0.01f;
            switch (getInt(pArpMorph)) { case 1: ofs = stepNo & 1 ? amt : 0; break; case 2: ofs = amt * (stepNo % 4) / 3.0f; break; case 3: ofs = amt * (stepNo % 8) / 7.0f; break; case 4: ofs = amt * ((arp_.rnd() % 1000) / 999.0f); break; default: break; }
            const int8_t* iv; const int reps = mode == 5 ? std::min(6, arp_.nHeld * chipChord(chord, iv)) : 1;
            for (int k = 0; k < reps; ++k)
            {
                int vel = 100, ch = 0; int nt = arp_.noteFor(mode == 5 ? 0 : mode, mode == 5 ? 1 : oct, chord, mode == 5 ? k : arp_.count, vel, ch);
                if (nt < 0) break;
                nt += 12 * st.oct; while (nt > 120) nt -= 12; while (nt < 0) nt += 12;
                for (int r = 0; r < arp_.nRing;) { if (arp_.ring[r].note == nt) { arpOff(nt, arp_.ring[r].ch); arp_.ring[r] = arp_.ring[--arp_.nRing]; } else ++r; }
                on(nt, clamp(vel * st.vel / 100, 1, 127), ch, ofs); arp_.addRing(nt, ch, len);
            }
            ++arp_.count;
        }
    }

    // ---- rendering -------------------------------------------------------------------------------------------------
    static float herm(float a, float b, float c, float d, float t)
    { const float k1 = 0.5f * (c - a), k2 = a - 2.5f * b + 2.0f * c - 0.5f * d, k3 = 0.5f * (d - a) + 1.5f * (b - c); return ((k3 * t + k2) * t + k1) * t + b; }

    void renderSample(Layer& l, float* L, float* R, int n, double inc, float g0, float g1)
    {
        const Zone& z = *l.z; const float dg = (g1 - g0) / n; const int end = z.loop ? z.le : z.frames; const int st = z.ch;
        for (int i = 0; i < n; ++i)
        {
            if (z.loop) { while (l.pos >= z.le) l.pos -= (z.le - z.ls); }
            else if (l.pos >= z.frames - 2) { l.playing = false; return; }
            const int k = (int)l.pos; const float t = (float)(l.pos - k);
            auto ix = [&](int q) { if (z.loop && q >= end) q -= (z.le - z.ls); return (q < 0 ? 0 : q >= z.frames ? z.frames - 1 : q) * st; };
            const int16_t *d = z.d.data(); int a, b, c, e;
            if (k > 0 && k + 2 < end) { b = k * st; a = b - st; c = b + st; e = c + st; } else { a = ix(k - 1); b = ix(k); c = ix(k + 1); e = ix(k + 2); }
            float g = (g0 + dg * i) * (1.0f / 32768.0f); if (l.fade < 128) g *= ++l.fade / 128.0f;
            const float x = herm(d[a], d[b], d[c], d[e], t) * g; L[i] += x;
            R[i] += st > 1 ? herm(d[a + 1], d[b + 1], d[c + 1], d[e + 1], t) * g : x;
            l.pos += inc;
        }
    }

    void render(mpc::ProcessContext& ctx, int from, int n)
    {
        float bus[2][2][kQ] = {};
        float lfo = 0, lfo2 = 0; for (int i = 0; i < n; ++i) { ctl_.tick(); lfo = lfo_.process(); lfo2 = lfo2_.process(); morph_.process(); }
        const float m0 = clamp(morph_.value() + c_.wheel * ctl_.modWheel(), 0.0f, 1.0f);
        const float depth = c_.motion * std::max(0.0f, 1.0f + 2.0f * (link(lLfoDepth, m0) + gm_[dL1Depth]));
        lfo *= depth; lfoV_ = lfo; lfo2V_ = lfo2;
        const float sm = 1.0f - std::exp(-(float)n / (0.012f * sr_)); for (int k = 0; k < kRows; ++k) amt_[k] += sm * (c_.rowA[k] - amt_[k]);   // automation moves smoothly
        for (int k = 0; k < 4; ++k) padAmt_[k] += sm * (c_.padA[k] - padAmt_[k]);
        pads_.advance(n / sr_);
        matrix(v_[newest_], gm_);           // whole-plugin destinations follow the latest note
        const float decay = std::exp(-(float)n / (0.004f * sr_));
        for (int vi = 0; vi < kVoices; ++vi)
        {
            Voice& v = v_[vi];
            for (int s = 0; s < 2; ++s) if (std::fabs(v.tailL[s]) + std::fabs(v.tailR[s]) > 1e-5f)
            {
                const float dl = v.tailL[s] * (1 - decay) / n, dr = v.tailR[s] * (1 - decay) / n;
                for (int i = 0; i < n; ++i) { v.tailL[s] -= dl; v.tailR[s] -= dr; bus[s][0][i] += v.tailL[s]; bus[s][1][i] += v.tailR[s]; }
            }
            if (!v.active()) continue;
            // per-note expression: MPE when it is on, otherwise pad pressure
            const float pr = press(v);
            v.press.setTarget(c_.pressOn ? pr : 0); v.slide.setTarget(c_.mpe && c_.slideOn ? mpeIn_.slide(v.ch) * 2 - 1 : 0);
            const float p = v.press.process() * c_.pressA, sl = v.slide.process() * c_.slideA;
            float ex[5] = {0}; ex[clamp(c_.pressD, 0, 4)] += p; ex[clamp(c_.slideD, 0, 4)] += sl;
            v.menv *= std::pow(c_.envCoef, (float)n); matrix(v, v.M); const float* M = v.M;
            const float m = clamp(m0 + v.ofs + lfo * c_.lfoMorph * 0.5f + v.menv * c_.envMorph + ex[dMorph] + M[dMor], 0.0f, 1.0f);
            const float note = v.glide.process() + alloc_.bendSemitones() + (c_.mpe && !c_.pads ? mpeIn_.bendSemitones(v.ch) : 0) + lfo * c_.lfoPitch + ex[dVibrato] * std::sin(vibPh_) * 0.6f + 12.0f * M[dPitch];
            const float lvl = (0.35f + 0.65f * v.vel * v.vel) * clamp(1.0f + ex[dLevel], 0.0f, 2.0f);
            for (int s = 0; s < 2; ++s)
            {
                Layer& l = v.s[s]; if (!l.env.isActive()) { v.lastL[s] = v.lastR[s] = 0; continue; }
                const SideSet& q = c_.s[s];
                const float x = s ? m : 1.0f - m, blend = WavetableSine::lookup(0.25f * x * 0.99999f);       // equal power
                const float g = blend * q.level * lvl * clamp(1.0f + link(s ? lLevelB : lLevelA, m) + M[s ? dLevB : dLevA], 0.0f, 2.0f);
                const float pan = clamp(q.pan + M[s ? dPanB : dPanA], -1.0f, 1.0f), l1 = g * std::sqrt(1 - pan), r1 = g * std::sqrt(1 + pan);
                const float l0 = v.fresh ? l1 : l.gl, r0 = v.fresh ? r1 : l.gr; l.gl = l1; l.gr = r1;
                float e[kQ]; for (int i = 0; i < n; ++i) e[i] = l.env.process();
                const float pitch = note + 12.0f * q.oct + q.tune + 12.0f * (link(s ? lPitchB : lPitchA, m) + M[s ? dPitB : dPitA]);
                const double inc = l.z ? l.ratio * std::pow(2.0, (pitch - l.zoneNote) / 12.0) : 0;
                const float shape = clamp(q.shape + link(s ? lShapeB : lShapeA, m) + ex[dShape] + M[s ? dShaB : dShaA] + 0.2f * c_.color, 0.0f, 1.0f);
                const float smpG = q.smp * swapG_[s], a0 = v.fresh ? smpG : l.smpG, y0 = v.fresh ? q.syn : l.synG; l.smpG = smpG; l.synG = q.syn;
                if (l0 + r0 < 2e-4f && l1 + r1 < 2e-4f)                    // silent side: keep time, skip the work
                {
                    if (l.playing) { l.pos += inc * n; if (l.z->loop) { while (l.pos >= l.z->le) l.pos -= l.z->le - l.z->ls; } else if (l.pos >= l.z->frames - 2) l.playing = false; }
                    v.lastL[s] = v.lastR[s] = 0; continue;
                }
                float L[kQ] = {0}, R[kQ] = {0};
                if (l.playing && (a0 > 1e-5f || smpG > 1e-5f)) renderSample(l, L, R, n, inc, a0, smpG);
                if (q.syn > 1e-5f || y0 > 1e-5f)
                    l.eng.render(q.engine, L, R, n, 440.0f * std::pow(2.0f, (pitch - 69.0f) / 12.0f), shape, q.det, 0.5f * (y0 + q.syn), sr_, l.z, inc, q.start);
                const float oct = q.cutOct + 4.0f * (link(s ? lCutB : lCutA, m) + M[s ? dCutB : dCutA]) + lfo * c_.lfoCut + v.menv * c_.envCut + 3.0f * (c_.color + ex[dColor] + M[dCol]) + (v.note - 60) / 36.0f + 1.2f * (v.vel - 0.8f);
                const float hz = clamp(1000.0f * std::pow(2.0f, oct), 40.0f, 0.45f * sr_);
                const float rs = clamp(q.reso + 0.93f * M[s ? dResB : dResA], 0.0f, 0.93f); l.f[0].set(hz, rs); l.f[1].set(hz, rs);
                const float dl = (l1 - l0) / n, dr = (r1 - r0) / n; float yl = 0, yr = 0;
                for (int i = 0; i < n; ++i)
                {
                    yl = l.f[0].process(L[i], SVF::Mode::Lowpass) * (l0 + dl * i) * e[i]; yr = l.f[1].process(R[i], SVF::Mode::Lowpass) * (r0 + dr * i) * e[i];
                    bus[s][0][i] += yl; bus[s][1][i] += yr;
                }
                v.lastL[s] = yl; v.lastR[s] = yr;
                if (!l.playing && q.syn <= 1e-5f && !(q.engine == SynthEngine::Grain)) if (std::fabs(yl) + std::fabs(yr) < 1e-5f && l.z) l.env.reset();   // sample ran out
            }
            v.fresh = false;
            if (!v.active()) alloc_.voiceFinished(vi);
        }
        vibPh_ += 6.2831853f * 5.5f * n / sr_; if (vibPh_ > 6.2831853f) vibPh_ -= 6.2831853f;

        fx_[0].process(c_.s[0].fxType, clamp(get(pFxA) * 0.01f + link(lFxA, m0) + gm_[dFxA], 0.0f, 1.0f), bus[0][0], bus[0][1], n);
        fx_[1].process(c_.s[1].fxType, clamp(get(pFxB) * 0.01f + link(lFxB, m0) + gm_[dFxB], 0.0f, 1.0f), bus[1][0], bus[1][1], n);
        float L[kQ], R[kQ]; for (int i = 0; i < n; ++i) { L[i] = bus[0][0][i] + bus[1][0][i]; R[i] = bus[0][1][i] + bus[1][1][i]; }
        const float dl = clamp(get(pDelay) * 0.01f + link(lDelay, m0) + gm_[dDly], 0.0f, 1.0f), rv = clamp(get(pReverb) * 0.01f + link(lReverb, m0) + gm_[dRev], 0.0f, 1.0f);
        delay_.process(L, R, n, beatsToSeconds(divisionBeats(getInt(pDlyTime)), bpm_), get(pDlyFb) * 0.01f, get(pDlyTone) * 0.01f, dl * 0.8f);
        verb_.process(L, R, n, get(pRevSize) * 0.01f, get(pRevTone) * 0.01f, rv * rv * 0.9f);
        for (int i = 0; i < n; ++i) { const float g = vol_.process(); ctx.outputs[0][from + i] = limit(L[i] * g); ctx.outputs[1][from + i] = limit(R[i] * g); }
    }
    static float limit(float x) { const float a = std::fabs(x); if (a < 0.7f) return x; const float y = 0.7f + 0.29f * fastTanh((a - 0.7f) / 0.29f); return x < 0 ? -y : y; }

    Voice v_[kVoices]; VoiceAllocator<kVoices> alloc_; Arp arp_; LFO lfo_, lfo2_; float gm_[kNumMDst] = {0}, amt_[kRows] = {0}, lfoV_ = 0, lfo2V_ = 0, altNext_ = -1; int newest_ = 0; uint32_t rng_ = 4242; MidiControllers ctl_; MpeInput mpeIn_; Smoother morph_, vol_;
    SideFx fx_[2]; StereoDelay delay_; Reverb verb_; float sr_ = 44100, bpm_ = 120, vibPh_ = 0, polyAt_[128] = {0}; bool arpWas_ = false, holdWas_ = false;
    std::vector<Entry> lib_; std::string missing_[2]; std::mutex loadMx_; std::thread worker_; std::atomic<bool> quit_{false};
    std::atomic<Sound*> pending_[2] = {{nullptr}, {nullptr}}, trash_[2] = {{nullptr}, {nullptr}}; Sound* cur_[2] = {nullptr, nullptr};
    int pad_ = 0, showTick_ = 0; MpcePads pads_; float padAmt_[4] = {0, 0, 0, 0};
    std::atomic<int> shCorner_{-1}; std::atomic<float> shX_{0}, shY_{0}, shPress_{0}, shBend_{0};
    int loadedIdx_[2] = {-1, -1}, loadedRoot_[2] = {-1, -1}, swapT_[2] = {2, 2}; float swapG_[2] = {1, 1};
};

MPC_PLUGIN_ENTRY(Alloy)

// The SDK's toolchain (zig) does not run a library's exit handlers when the host unloads it, so they would run later
// from unmapped memory (mpc::pluginFolder() registers one). Run them at unload instead.
#if defined(__linux__) && defined(__clang__)
extern "C" void __cxa_finalize(void*);
extern "C" __attribute__((visibility("hidden"))) void* __dso_handle;
__attribute__((destructor)) static void alloyUnload() { __cxa_finalize(&__dso_handle); }
#endif
