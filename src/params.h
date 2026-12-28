// params.h - Alloy's parameters. ORDER AND IDS ARE PERMANENT once released: only ever append.
#pragma once
#include "mpc_plugin.h"
#include "dsp/lfo.h"
#include "dsp/tempo.h"

namespace alloy {
enum P
{
    pVolume, pMorph, pTime, pColor, pMotion, pFxA, pFxB, pDelay, pReverb,
    // side A, then side B with the same layout
    pA, sSound = 0, sRoot, sSample, sEngine, sSynth, sShape, sOctave, sTune, sDetune, sCutoff, sReso, sStart,
    sAttack, sDecay, sSustain, sRelease, sLevel, sPan, sFxType, kSide,
    pB = pA + kSide,
    pLfoShape = pB + kSide, pLfoRate, pLfoSync, pLfoMorph, pLfoCut, pLfoPitch, pEnvTime, pEnvMorph, pEnvCut,
    pGlide, pBend, pWheel,
    pLink, pLinkAmt = pLink + 8,
    pArpOn = pLinkAmt + 8, pArpMode, pArpRate, pArpOct, pArpPat, pArpChord, pArpGate, pArpSwing, pArpHold, pArpMorph, pArpMorphAmt,
    pDlyTime, pDlyFb, pDlyTone, pRevSize, pRevTone,
    // 1.2: modulation matrix
    pMSrc, pMDst = pMSrc + 8, pMAmt = pMDst + 8, pMDepth = pMAmt + 8, pLfo2Shape, pLfo2Rate, pLfo2Sync,
    kNumOwn
};
// 1.3: the MPCe pad page. These come after the MPE parameters, so nothing older moves: index = padBase + one of these.
enum PadP { ppOn, ppStyle, ppDst, ppAmt = ppDst + 4, ppCorner = ppAmt + 4, ppX, ppY, ppPress, kNumPadP };
enum PadShow { psOff, psReady, psTL, psTR, psLL, psLR };
enum LinkT { lOff, lCutA, lCutB, lShapeA, lShapeB, lPitchA, lPitchB, lLevelA, lLevelB, lFxA, lFxB, lLfoDepth, lLfoRate, lDelay, lReverb, lStartA, lStartB, kNumLink };

constexpr int kRows = 8;
enum MSrc { mOff, mLfo1, mLfo2, mModEnv, mEnvA, mEnvB, mVel, mKey, mRandom, mAlt, mPress, mSlide, mWheel, kNumMSrc };
enum MDst { dOff, dMor, dCol, dPitch, dPitA, dPitB, dCutA, dCutB, dResA, dResB, dShaA, dShaB, dLevA, dLevB, dPanA, dPanB, dStaA, dStaB,
            dFxA, dFxB, dDly, dRev, dL1Rate, dL1Depth, dL2Rate, kNumMDst };

inline const std::vector<std::string>& destNames()
{
    static const std::vector<std::string> d = {"Off", "Morph", "Color", "Pitch", "A Pitch", "B Pitch", "A Cutoff", "B Cutoff", "A Reso", "B Reso", "A Shape", "B Shape",
        "A Level", "B Level", "A Pan", "B Pan", "A Start", "B Start", "FX A", "FX B", "Delay", "Reverb", "LFO 1 Rate", "LFO 1 Depth", "LFO 2 Rate"};
    return d;
}

inline void addAll(mpc::Plugin& p)
{
    using namespace mpc;
    p.addParam(floatParam("vol", "Volume", -40, 6, -6, "dB", 1));
    p.addParam(floatParam("morph", "Morph", 0, 100, 50, "%", 0));
    p.addParam(floatParam("time", "Time", -100, 100, 0, "%", 0));
    p.addParam(floatParam("color", "Color", -100, 100, 0, "%", 0));
    p.addParam(floatParam("motion", "Motion", 0, 100, 50, "%", 0));
    p.addParam(floatParam("fxa", "FX A", 0, 100, 0, "%", 0));
    p.addParam(floatParam("fxb", "FX B", 0, 100, 0, "%", 0));
    p.addParam(floatParam("delay", "Delay", 0, 100, 0, "%", 0));
    p.addParam(floatParam("reverb", "Reverb", 0, 100, 20, "%", 0));
    for (int s = 0; s < 2; ++s)
    {
        const std::string i = s ? "b_" : "a_", n = s ? "B " : "A ";
        auto I = [&](const char* x) { return i + x; }; auto N = [&](const char* x) { return n + x; };
        p.addParam(intParam(I("sound").c_str(), N("Sound").c_str(), 0, 95, s ? 7 : 0));
        p.addParam(intParam(I("root").c_str(), N("Root").c_str(), 0, 127, 0));
        p.addParam(floatParam(I("smp").c_str(), N("Sample").c_str(), 0, 100, 85, "%", 0));
        p.addParam(choiceParam(I("eng").c_str(), N("Engine").c_str(), {"Analog", "Wavetable", "Harmonic", "Grain"}, s ? 1 : 2));
        p.addParam(floatParam(I("syn").c_str(), N("Synth").c_str(), 0, 100, 0, "%", 0));
        p.addParam(floatParam(I("shape").c_str(), N("Shape").c_str(), 0, 100, 40, "%", 0));
        p.addParam(intParam(I("oct").c_str(), N("Octave").c_str(), -3, 3, 0));
        p.addParam(intParam(I("tune").c_str(), N("Tune").c_str(), -12, 12, 0, "st"));
        p.addParam(floatParam(I("det").c_str(), N("Detune").c_str(), 0, 100, 25, "%", 0));
        p.addParam(logParam(I("cut").c_str(), N("Cutoff").c_str(), 60, 18000, 18000, "Hz", 0));
        p.addParam(floatParam(I("res").c_str(), N("Reso").c_str(), 0, 100, 10, "%", 0));
        p.addParam(floatParam(I("start").c_str(), N("Start").c_str(), 0, 90, 0, "%", 0));
        p.addParam(logParam(I("atk").c_str(), N("Attack").c_str(), 1, 8000, 2, "ms", 0));
        p.addParam(logParam(I("dec").c_str(), N("Decay").c_str(), 5, 12000, 600, "ms", 0));
        p.addParam(floatParam(I("sus").c_str(), N("Sustain").c_str(), 0, 100, 100, "%", 0));
        p.addParam(logParam(I("rel").c_str(), N("Release").c_str(), 5, 12000, 300, "ms", 0));
        p.addParam(floatParam(I("lvl").c_str(), N("Level").c_str(), 0, 100, 80, "%", 0));
        p.addParam(floatParam(I("pan").c_str(), N("Pan").c_str(), -100, 100, 0, "", 0));
        p.addParam(choiceParam(I("fxt").c_str(), N("FX Type").c_str(), {"Chorus", "Drive", "Crush", "Phaser", "Flutter"}, s ? 0 : 4));
    }
    p.addParam(choiceParam("lfosh", "LFO Shape", dsp::LFO::shapeNames(), 0));
    p.addParam(logParam("lforate", "LFO Rate", 0.03f, 20, 0.4f, "Hz", 2));
    std::vector<std::string> sync = dsp::divisionNames(); sync.insert(sync.begin(), "Free"); sync.push_back("4 Bars");
    p.addParam(choiceParam("lfosync", "LFO Sync", sync, 0));
    p.addParam(floatParam("lfomorph", "LFO>Morph", -100, 100, 0, "%", 0));
    p.addParam(floatParam("lfocut", "LFO>Cutoff", -100, 100, 0, "%", 0));
    p.addParam(floatParam("lfopitch", "LFO>Pitch", 0, 100, 0, "ct", 0));
    p.addParam(logParam("envtime", "Env Time", 10, 15000, 800, "ms", 0));
    p.addParam(floatParam("envmorph", "Env>Morph", -100, 100, 0, "%", 0));
    p.addParam(floatParam("envcut", "Env>Cutoff", -100, 100, 0, "%", 0));
    p.addParam(floatParam("glide", "Glide", 0, 1000, 0, "ms", 0, 0.5f));
    p.addParam(intParam("bend", "Bend Range", 0, 24, 2, "st"));
    p.addParam(floatParam("wheel", "Wheel>Morph", -100, 100, 100, "%", 0));
    const std::vector<std::string> targets = {"Off", "A Cutoff", "B Cutoff", "A Shape", "B Shape", "A Pitch", "B Pitch", "A Level", "B Level",
        "FX A", "FX B", "LFO Depth", "LFO Rate", "Delay", "Reverb", "A Start", "B Start"};
    for (int k = 0; k < 8; ++k) { const std::string d = std::to_string(k + 1); p.addParam(choiceParam(("lk" + d).c_str(), ("Link " + d).c_str(), targets, 0)); }
    for (int k = 0; k < 8; ++k) { const std::string d = std::to_string(k + 1); p.addParam(floatParam(("la" + d).c_str(), ("Amount " + d).c_str(), -100, 100, 0, "%", 0)); }
    p.addParam(boolParam("arpon", "Arp", false));
    p.addParam(choiceParam("arpmode", "Arp Mode", {"Up", "Down", "Up/Down", "Random", "Played", "Chord"}, 0));
    p.addParam(choiceParam("arprate", "Arp Rate", dsp::divisionNames(), dsp::kDivisionSixteenth));
    p.addParam(intParam("arpoct", "Arp Octaves", 1, 4, 1));
    p.addParam(choiceParam("arppat", "Arp Pattern", {"Straight", "Gallop", "Chip Run", "Coin", "Bounce", "Arcade", "Boss Fight", "Dream", "Stutter", "Power Up"}, 0));
    p.addParam(choiceParam("arpchd", "Chip Chord", {"Off", "Octave", "Major", "Minor", "Maj7", "Min7", "Sus4", "Add9", "Dim", "Fifth"}, 0));
    p.addParam(floatParam("arpgate", "Arp Gate", 5, 100, 60, "%", 0));
    p.addParam(floatParam("arpswing", "Arp Swing", 0, 75, 0, "%", 0));
    p.addParam(boolParam("arphold", "Arp Hold", false));
    p.addParam(choiceParam("arpmst", "Step Morph", {"Off", "Alternate", "Ramp 4", "Ramp 8", "Random"}, 0));
    p.addParam(floatParam("arpmsa", "Step Amount", 0, 100, 50, "%", 0));
    p.addParam(choiceParam("dlytime", "Delay Time", dsp::divisionNames(), 9));
    p.addParam(floatParam("dlyfb", "Feedback", 0, 92, 40, "%", 0));
    p.addParam(floatParam("dlytone", "Delay Tone", 0, 100, 60, "%", 0));
    p.addParam(floatParam("revsize", "Rev Size", 0, 100, 50, "%", 0));
    p.addParam(floatParam("revtone", "Rev Tone", 0, 100, 60, "%", 0));
    const std::vector<std::string> src = {"Off", "LFO 1", "LFO 2", "Mod Env", "A Envelope", "B Envelope", "Velocity", "Key", "Random", "Alternate", "Pressure", "Slide", "Mod Wheel"};
    const std::vector<std::string>& dst = destNames();
    for (int k = 0; k < kRows; ++k) { const std::string d = std::to_string(k + 1); p.addParam(choiceParam(("ms" + d).c_str(), ("Mod " + d + " Source").c_str(), src, 0)); }
    for (int k = 0; k < kRows; ++k) { const std::string d = std::to_string(k + 1); p.addParam(choiceParam(("md" + d).c_str(), ("Mod " + d + " Dest").c_str(), dst, 0)); }
    for (int k = 0; k < kRows; ++k) { const std::string d = std::to_string(k + 1); p.addParam(floatParam(("ma" + d).c_str(), ("Mod " + d + " Amount").c_str(), -100, 100, 0, "%", 0)); }
    p.addParam(floatParam("mdepth", "Matrix Depth", 0, 100, 100, "%", 0));
    p.addParam(choiceParam("lfo2sh", "LFO 2 Shape", dsp::LFO::shapeNames(), 1));
    p.addParam(logParam("lfo2rate", "LFO 2 Rate", 0.03f, 20, 2, "Hz", 2));
    p.addParam(choiceParam("lfo2sync", "LFO 2 Sync", sync, 0));
}
inline int addPads(mpc::Plugin& p)      // call after enableMpe(); returns padBase
{
    using namespace mpc;
    const int base = p.addParam(boolParam("pad_on", "MPCe Pads", false));
    p.addParam(choiceParam("pad_style", "Pad Style", {"Hit", "Slide"}, 0));
    const char* id[4] = {"tl", "tr", "ll", "lr"}; const char* nm[4] = {"Top Left", "Top Right", "Low Left", "Low Right"};
    const int to[4] = {dCol, dRev, dMor, dMor}; const float by[4] = {60, 70, -100, 100};
    for (int c = 0; c < 4; ++c) p.addParam(choiceParam((std::string("pad_d_") + id[c]).c_str(), nm[c], destNames(), to[c]));
    for (int c = 0; c < 4; ++c) p.addParam(floatParam((std::string("pad_a_") + id[c]).c_str(), (std::string(nm[c]) + " Amt").c_str(), -100, 100, by[c], "%", 0));
    // what the pads are doing, for the screen only
    auto show = [&](Param q) { q.automatable = false; p.addParam(q); };
    show(choiceParam("pad_corner", "Pad Corner", {"Off", "Ready", "Top Left", "Top Right", "Low Left", "Low Right"}, 0));
    show(floatParam("pad_x", "Pad X", -100, 100, 0, "", 0));
    show(floatParam("pad_y", "Pad Y", -100, 100, 0, "%", 0));
    show(floatParam("pad_press", "Pad Press", 0, 100, 0, "%", 0));
    return base;
}
} // namespace alloy
