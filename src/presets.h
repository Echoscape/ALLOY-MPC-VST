// presets.h - 32 factory presets, written as changes from the default patch.
#pragma once
#include "params.h"
#include <initializer_list>
#include <utility>
namespace alloy {
enum Snd { Piano, Kalimba, Strings, Flute, Harp, Glass, Choir, SuperSaw, Pulse, FMKeys, Vapor, Chip };
enum Eng { Ana, Wav, Har, Gra };
enum Fxt { Cho, Dri, Cru, Pha, Flu };
static const float kTrim[32] = {1.3f, -0.6f, -0.8f, 0.9f, 0.9f, 0.7f, 0.2f, -2.2f, 0.3f, 4.5f, 7.7f, -1.8f, 1.7f, 3.4f, 0.2f, 2.8f, -1.8f, 2, -4.1f, 0.8f, -2.7f, 7.8f, 6.5f, 7.7f, 6.5f, 8.1f, 8.4f, 4.4f, 4.8f, -0.2f, -1, -2};
using KV = std::pair<int, float>;
static thread_local int presetNo = 0;      // restarts for every instance
inline void preset(mpc::Plugin& p, const char* name, std::initializer_list<KV> kv)
{
    std::vector<float> v; for (int i = 0; i < kNumOwn; ++i) v.push_back(p.param(i).def);
    for (const KV& k : kv) v[(size_t)k.first] = k.second;
    const int n = presetNo++; v[pVolume] += n < 32 ? kTrim[n] : 0.0f;          // evens out the presets' loudness (tests/levels)
    p.addProgram(name, v);
}
#define A_(x) pA + s##x
#define B_(x) pB + s##x
#define MX(n, src, dst, a) {pMSrc + n - 1, (float)(src)}, {pMDst + n - 1, (float)(dst)}, {pMAmt + n - 1, (float)(a)}
#define LK(n, t, a) {pLink + n - 1, (float)(t)}, {pLinkAmt + n - 1, (float)(a)}
inline void addPresets(mpc::Plugin& p)
{
    presetNo = 0;
    // --- blends
    preset(p, "Glass Orchard", {{A_(Sound), Piano}, {B_(Sound), Vapor}, {B_(Attack), 300}, {B_(Release), 1200}, {A_(Release), 600}, {pMorph, 35}, {pReverb, 45}, {pRevSize, 65}, {pFxB, 40}, {pLfoMorph, 25}, {pLfoRate, .12f}, LK(1, lReverb, 30), LK(2, lCutA, -25)});
    preset(p, "Wood To Neon", {{A_(Sound), Kalimba}, {B_(Sound), Pulse}, {B_(Decay), 500}, {B_(Sustain), 30}, {B_(Cutoff), 5000}, {pMorph, 0}, {pDelay, 30}, {pReverb, 30}, LK(1, lFxB, 50), LK(2, lDelay, 25)});
    preset(p, "Paper Choir", {{A_(Sound), Choir}, {A_(Attack), 180}, {A_(Release), 900}, {B_(Sound), Glass}, {B_(Octave), -1}, {B_(Attack), 500}, {B_(Release), 1500}, {pMorph, 40}, {pReverb, 55}, {pRevSize, 75}, {pFxA, 30}, {pLfoMorph, 30}, {pLfoRate, .09f}});
    preset(p, "Felt & Voltage", {{A_(Sound), Piano}, {A_(Cutoff), 3500}, {A_(Synth), 0}, {B_(Sample), 0}, {B_(Engine), Ana}, {B_(Synth), 75}, {B_(Shape), 20}, {B_(Cutoff), 1800}, {B_(Reso), 25}, {B_(Attack), 30}, {pMorph, 30}, {pReverb, 35}, {pEnvCut, 25}, {pEnvTime, 900}, LK(1, lCutB, 45)});
    preset(p, "Bowed Circuit", {{A_(Sound), Strings}, {A_(Attack), 220}, {A_(Release), 700}, {B_(Sample), 0}, {B_(Engine), Wav}, {B_(Synth), 80}, {B_(Shape), 70}, {B_(Attack), 150}, {B_(Release), 700}, {B_(Cutoff), 6000}, {pMorph, 45}, {pReverb, 45}, {pLfoMorph, 20}, {pLfoRate, .2f}, LK(1, lShapeB, -40)});
    preset(p, "Harp Hologram", {{A_(Sound), Harp}, {B_(Sound), FMKeys}, {B_(Octave), 1}, {pMorph, 40}, {pDelay, 35}, {pDlyFb, 50}, {pReverb, 45}, {pFxB, 45}, LK(1, lDelay, 25)});
    preset(p, "Flute Ghost", {{A_(Sound), Flute}, {A_(Attack), 60}, {A_(Release), 400}, {B_(Sound), Flute}, {B_(Sample), 0}, {B_(Engine), Gra}, {B_(Synth), 95}, {B_(Shape), 45}, {B_(Detune), 60}, {B_(Attack), 200}, {B_(Release), 1400}, {pMorph, 35}, {pReverb, 60}, {pRevSize, 80}, {pDelay, 20}});
    preset(p, "Crystal Lung", {{A_(Sound), Glass}, {A_(Octave), -1}, {A_(Attack), 400}, {A_(Release), 1500}, {B_(Sound), Choir}, {B_(Attack), 300}, {B_(Release), 1300}, {pMorph, 50}, {pReverb, 60}, {pRevSize, 85}, {pLfoMorph, 45}, {pLfoRate, .08f}, {pFxA, 30}});
    // --- hyperpop and K-pop
    preset(p, "Sugar Chrome", {{A_(Sound), Chip}, {A_(Release), 120}, {B_(Sound), SuperSaw}, {B_(Release), 200}, {pMorph, 60}, {pFxB, 35}, {pFxA, 20}, {A_(FxType), Cru}, {pReverb, 25}, {pDelay, 18}, {pGlide, 45}, LK(1, lFxA, 30)});
    preset(p, "Bubble Saw", {{A_(Sound), Kalimba}, {A_(Octave), 1}, {B_(Sound), SuperSaw}, {B_(Decay), 600}, {B_(Sustain), 0}, {B_(Release), 200}, {pMorph, 60}, {pEnvCut, 45}, {pEnvTime, 350}, {B_(Cutoff), 2500}, {pReverb, 28}, {pDelay, 22}, {pFxB, 30}});
    preset(p, "Idol Stab", {{A_(Sound), Strings}, {A_(Decay), 700}, {A_(Sustain), 0}, {A_(Attack), 4}, {A_(Start), 25}, {B_(Sound), SuperSaw}, {B_(Decay), 900}, {B_(Sustain), 0}, {pMorph, 60}, {pReverb, 35}, {pRevSize, 40}, {pEnvCut, 30}, {B_(Cutoff), 6000}});
    preset(p, "Glitch Doll", {{A_(Sound), Choir}, {A_(Octave), 1}, {A_(FxType), Cru}, {pFxA, 55}, {B_(Sound), Chip}, {B_(FxType), Dri}, {pFxB, 30}, {pMorph, 40}, {pLfoShape, 4}, {pLfoSync, 5}, {pLfoMorph, 70}, {pReverb, 20}, {pDelay, 20}});
    preset(p, "Hyper Bell", {{A_(Sound), FMKeys}, {A_(Octave), 1}, {B_(Sample), 0}, {B_(Engine), Har}, {B_(Synth), 90}, {B_(Shape), 85}, {B_(Decay), 700}, {B_(Sustain), 0}, {B_(Octave), 1}, {pMorph, 45}, {pReverb, 40}, {pDelay, 30}, {pFxA, 25}, {A_(FxType), Cho}});
    preset(p, "Pop Pluck 9000", {{A_(Sound), Harp}, {A_(Decay), 500}, {A_(Sustain), 0}, {B_(Sound), Pulse}, {B_(Decay), 450}, {B_(Sustain), 0}, {pMorph, 50}, {pEnvCut, 40}, {pEnvTime, 250}, {B_(Cutoff), 1800}, {B_(Reso), 35}, {pDelay, 28}, {pReverb, 25}});
    // --- future R&B and PlugnB
    preset(p, "Plug Bells", {{A_(Sound), FMKeys}, {B_(Sound), Glass}, {B_(Octave), 0}, {B_(Attack), 40}, {B_(Release), 900}, {pMorph, 30}, {A_(FxType), Cho}, {pFxA, 45}, {pReverb, 40}, {pDelay, 22}, {pColor, -10}});
    preset(p, "Velvet Keys", {{A_(Sound), Piano}, {A_(Cutoff), 2600}, {B_(Sound), FMKeys}, {pMorph, 60}, {pFxB, 50}, {pFxA, 35}, {pReverb, 30}, {pColor, -8}, LK(1, lCutA, 30)});
    preset(p, "Late Drive Pad", {{A_(Sound), Vapor}, {A_(Attack), 500}, {A_(Release), 1500}, {B_(Sound), Choir}, {B_(Attack), 700}, {B_(Release), 1600}, {pMorph, 35}, {pLfoMorph, 30}, {pLfoRate, .1f}, {pReverb, 50}, {pColor, -15}, {pFxA, 40}});
    preset(p, "Silk Lead", {{A_(Sound), Flute}, {A_(Attack), 25}, {B_(Sample), 0}, {B_(Engine), Ana}, {B_(Synth), 75}, {B_(Shape), 60}, {B_(Cutoff), 3000}, {pMorph, 50}, {pGlide, 70}, {pLfoPitch, 12}, {pLfoRate, 5}, {pReverb, 30}, {pDelay, 25}});
    // --- slushwave
    preset(p, "Mall Fountain", {{A_(Sound), Vapor}, {A_(Attack), 300}, {A_(Release), 2000}, {A_(FxType), Flu}, {pFxA, 60}, {B_(Sound), Glass}, {B_(Octave), -1}, {B_(FxType), Pha}, {pFxB, 60}, {B_(Attack), 600}, {B_(Release), 2000}, {pMorph, 45}, {pReverb, 70}, {pRevSize, 90}, {pDelay, 35}, {pDlyFb, 60}, {pDlyTone, 35}, {pLfoMorph, 35}, {pLfoRate, .07f}});
    preset(p, "Slow Tape Rain", {{A_(Sound), Piano}, {A_(FxType), Flu}, {pFxA, 70}, {B_(Sound), Piano}, {B_(Sample), 0}, {B_(Engine), Gra}, {B_(Synth), 100}, {B_(Shape), 20}, {B_(Detune), 40}, {B_(Attack), 400}, {B_(Release), 2200}, {pMorph, 40}, {pReverb, 65}, {pRevSize, 85}, {pColor, -20}, {pDelay, 25}});
    preset(p, "Neon Drift", {{A_(Sound), Strings}, {A_(Attack), 700}, {A_(Release), 2000}, {A_(FxType), Pha}, {pFxA, 65}, {B_(Sound), Vapor}, {B_(Attack), 900}, {B_(Release), 2200}, {pMorph, 50}, {pReverb, 60}, {pRevSize, 90}, {pLfoMorph, 60}, {pLfoRate, .06f}, {pDelay, 30}});
    // --- chiptune and arps
    preset(p, "Coin Garden", {{A_(Sound), Kalimba}, {A_(Octave), 1}, {B_(Sound), Chip}, {B_(Octave), 1}, {B_(Decay), 250}, {B_(Sustain), 25}, {B_(Release), 90}, {pMorph, 50}, {pArpOn, 1}, {pArpPat, 3}, {pArpChord, 2}, {pArpMode, 0}, {pArpMorph, 1}, {pArpMorphAmt, 50}, {pDelay, 28}, {pReverb, 25}});
    preset(p, "Boss Rush", {{A_(Sound), Pulse}, {A_(Release), 60}, {A_(FxType), Cru}, {pFxA, 30}, {B_(Sound), SuperSaw}, {B_(Release), 90}, {B_(FxType), Dri}, {pFxB, 35}, {pMorph, 30}, {pArpOn, 1}, {pArpPat, 6}, {pArpChord, 3}, {pArpMode, 0}, {pArpGate, 50}, {pArpMorph, 3}, {pArpMorphAmt, 70}, {pReverb, 15}, {pDelay, 15}});
    preset(p, "8-Bit Meadow", {{A_(Sound), Harp}, {B_(Sound), Chip}, {B_(Release), 80}, {B_(Level), 65}, {pMorph, 45}, {pArpOn, 1}, {pArpPat, 2}, {pArpChord, 4}, {pArpMode, 2}, {pArpGate, 55}, {pReverb, 35}, {pDelay, 30}, {pArpMorph, 2}, {pArpMorphAmt, 60}});
    preset(p, "Pixel Trill", {{A_(Sound), Chip}, {A_(Release), 40}, {B_(Sound), Pulse}, {B_(Release), 40}, {pMorph, 30}, {pArpOn, 1}, {pArpRate, 2}, {pArpChord, 3}, {pArpGate, 95}, {pDelay, 20}, {pReverb, 12}});
    preset(p, "Power-Up Rush", {{A_(Sound), FMKeys}, {B_(Sound), Pulse}, {B_(Release), 80}, {pMorph, 40}, {pArpOn, 1}, {pArpPat, 9}, {pArpChord, 2}, {pArpMode, 0}, {pDelay, 30}, {pReverb, 25}, {pArpMorph, 3}, {pArpMorphAmt, 80}});
    preset(p, "Arcade Rain", {{A_(Sound), Glass}, {A_(Attack), 2}, {A_(Release), 300}, {A_(Start), 25}, {B_(Sound), Chip}, {B_(Octave), 1}, {B_(Decay), 160}, {B_(Sustain), 0}, {pMorph, 55}, {pArpOn, 1}, {pArpPat, 5}, {pArpChord, 5}, {pArpMode, 3}, {pArpOct, 2}, {pDelay, 38}, {pDlyFb, 55}, {pReverb, 40}});
    preset(p, "Gallop Choir", {{A_(Sound), Choir}, {A_(Attack), 6}, {A_(Release), 150}, {B_(Sound), SuperSaw}, {B_(Release), 120}, {pMorph, 35}, {pArpOn, 1}, {pArpPat, 1}, {pArpMode, 5}, {pReverb, 30}, {pArpMorph, 1}, {pArpMorphAmt, 45}});
    preset(p, "Dream Cartridge", {{A_(Sound), Piano}, {B_(Sound), Vapor}, {B_(Attack), 20}, {B_(Release), 700}, {pMorph, 45}, {pArpOn, 1}, {pArpRate, 7}, {pArpPat, 7}, {pArpChord, 7}, {pReverb, 50}, {pDelay, 38}, {pDlyFb, 55}, {pFxA, 45}});
    // --- performance and motion
    preset(p, "Pad Quadrants", {{A_(Sound), Strings}, {A_(Attack), 120}, {A_(Release), 600}, {B_(Sound), SuperSaw}, {B_(Attack), 60}, {B_(Release), 500}, {pMorph, 50}, {pReverb, 35}, {pFxB, 30}, LK(1, lCutB, 20), LK(2, lReverb, -15)});
    preset(p, "Auto Bloom", {{A_(Sound), Harp}, {A_(Release), 900}, {B_(Sound), Choir}, {B_(Attack), 900}, {B_(Release), 1600}, {pMorph, 100}, {pEnvMorph, -100}, {pEnvTime, 4000}, {pReverb, 50}, {pDelay, 20}, {pRevSize, 70}});
    preset(p, "Sidestep Pulse", {{A_(Sound), Vapor}, {B_(Sound), Pulse}, {B_(Cutoff), 3500}, {pMorph, 50}, {pMotion, 60}, {pLfoShape, 3}, {pLfoSync, 8}, {pLfoMorph, 80}, {pReverb, 35}, {pDelay, 25}, {pFxA, 35}, {A_(FxType), Pha}});
    // --- modulation matrix (1.2)
    preset(p, "Ping-Pong Pixels", {{pVolume, 1}, {A_(Sound), Chip}, {A_(Release), 70}, {B_(Sound), Pulse}, {B_(Release), 70}, {pMorph, 50}, {pArpOn, 1}, {pArpPat, 2}, {pArpChord, 3}, {pArpGate, 50}, {pDelay, 25}, {pReverb, 18},
        MX(1, mAlt, dPanA, 75), MX(2, mAlt, dPanB, 75), MX(3, mAlt, dMor, 35), MX(4, mRandom, dCol, 25)});
    preset(p, "Garden Weather", {{pVolume, -6}, {A_(Sound), Harp}, {A_(Release), 900}, {B_(Sound), Vapor}, {B_(Attack), 500}, {B_(Release), 1600}, {pMorph, 40}, {pLfoRate, .07f}, {pLfo2Rate, .19f}, {pLfo2Shape, 0}, {pReverb, 50}, {pRevSize, 75}, {pDelay, 25},
        MX(1, mLfo1, dMor, 35), MX(2, mLfo2, dPanB, 45), MX(3, mLfo2, dCutB, 20), MX(4, mLfo1, dLevA, -25), MX(5, mRandom, dStaA, 6), MX(6, mLfo1, dRev, 20)});
    preset(p, "Velvet Wobble", {{pVolume, -4}, {A_(Sound), FMKeys}, {B_(Sample), 0}, {B_(Engine), Ana}, {B_(Synth), 85}, {B_(Shape), 30}, {B_(Cutoff), 900}, {B_(Reso), 35}, {B_(Octave), -1}, {pMorph, 60}, {pLfo2Shape, 0}, {pLfo2Sync, 8}, {pReverb, 25},
        MX(1, mLfo2, dCutB, 45), MX(2, mLfo2, dShaB, 30), MX(3, mVel, dCutB, 30), MX(4, mWheel, dL2Rate, 50), MX(5, mPress, dMor, 40)});
    preset(p, "Idol Android", {{pVolume, -6}, {A_(Sound), Choir}, {A_(Attack), 15}, {A_(Release), 250}, {A_(FxType), Cru}, {B_(Sound), SuperSaw}, {B_(Release), 250}, {pMorph, 45}, {pLfo2Shape, 3}, {pLfo2Sync, 5}, {pEnvTime, 300}, {pReverb, 30}, {pDelay, 20},
        MX(1, mLfo2, dMor, 40), MX(2, mModEnv, dPitB, 100), MX(3, mLfo2, dFxA, 45), MX(4, mKey, dPanA, 50), MX(5, mKey, dPanB, -50)});
}
#undef A_
#undef B_
#undef LK
#undef MX
} // namespace alloy
