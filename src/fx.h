// fx.h - per-side effects (one amount knob each), stereo delay, reverb.
#pragma once
#include "dsp/delay_line.h"
#include "dsp/math.h"
#include "dsp/oscillator.h"

namespace alloy {
using mpc::dsp::DelayLine; using mpc::dsp::WavetableSine;

struct SideFx
{
    enum Kind { Chorus = 0, Drive, Crush, Phaser, Flutter };
    DelayLine dl[2]; float sr = 44100, ph = 0, hold[2] = {0, 0}, cnt = 0, ap[2][4] = {}, tone[2] = {0, 0}, amt = 0; int last = 0;
    void prepare(double s) { sr = (float)s; for (auto& d : dl) d.prepare((int)(0.05 * s)); reset(); }
    void reset() { for (auto& d : dl) d.reset(); std::memset(ap, 0, sizeof(ap)); hold[0] = hold[1] = tone[0] = tone[1] = 0; amt = 0; }
    void process(int kind, float target, float* L, float* R, int n)
    {
        if (kind != last) { amt = 0; last = kind; std::memset(ap, 0, sizeof(ap)); }       // fades the new effect in
        const float st = (target - amt) / (float)n * std::min(1.0f, n / 400.0f + 0.02f);
        if (amt < 1e-4f && target < 1e-4f) { for (int i = 0; i < n; ++i) { dl[0].write(L[i]); dl[1].write(R[i]); } return; }
        float* c[2] = {L, R};
        const float rate = kind == Flutter ? 5.3f : (kind == Phaser ? 0.35f : 0.6f);
        for (int i = 0; i < n; ++i)
        {
            amt += st; ph += rate / sr; if (ph >= 1) ph -= 1;
            if (kind == Crush) cnt += 1.0f;
            const float hop = 1.0f + amt * amt * 22.0f * sr / 44100.0f; const bool take = cnt >= hop; if (take) cnt -= hop;
            for (int s = 0; s < 2; ++s)
            {
                const float x = c[s][i]; dl[s].write(x); float y = x;
                switch (kind)
                {
                    case Chorus:
                    {
                        const float a = WavetableSine::lookup(mpc::dsp::wrapPhase(ph + 0.25f * s)), b = WavetableSine::lookup(mpc::dsp::wrapPhase(ph + 0.5f + 0.25f * s));
                        const float w = dl[s].readLinear((0.011f + 0.0035f * a) * sr) + dl[s].readLinear((0.017f + 0.004f * b) * sr);
                        y = x * (1.0f - 0.3f * amt) + 0.62f * amt * w; break;
                    }
                    case Drive:
                    {
                        const float g = 1.0f + amt * 14.0f, d = mpc::dsp::fastTanh(x * g + 0.12f * amt) - 0.12f * amt;
                        tone[s] += 0.45f * (d - tone[s]); y = x + amt * 1.0f * (tone[s] * (0.75f / std::sqrt(std::sqrt(g))) - x); y = x * (1 - std::min(1.0f, amt * 3)) + y * std::min(1.0f, amt * 3); break;
                    }
                    case Crush:
                    {
                        if (take || amt < 0.001f) { const float q = 4.0f + 252.0f * (1 - amt) * (1 - amt); hold[s] = std::floor(x * q + 0.5f) / q; }
                        y = x + std::min(1.0f, amt * 4.0f) * (hold[s] - x); break;
                    }
                    case Phaser:
                    {
                        const float k = 0.75f + 0.22f * WavetableSine::lookup(mpc::dsp::wrapPhase(ph + 0.2f * s)); float v = x + 0.45f * amt * ap[s][3];
                        for (int j = 0; j < 4; ++j) { const float o = ap[s][j] - k * v; ap[s][j] = v + k * o; v = o; }
                        y = x + amt * 0.8f * v; break;
                    }
                    default:   // tape flutter: wobbling pitch, darker
                    {
                        const float a = WavetableSine::lookup(ph) * 0.6f + WavetableSine::lookup(mpc::dsp::wrapPhase(ph * 3.0f - (float)(int)(ph * 3.0f))) * 0.2f;
                        const float w = dl[s].readLinear((0.006f + 0.0016f * amt * a) * sr); tone[s] += (1.0f - 0.75f * amt) * (w - tone[s]);
                        const float mx = std::min(1.0f, amt * 5.0f); y = x + mx * (tone[s] - x);
                    }
                }
                c[s][i] = y;
            }
        }
    }
};

struct StereoDelay
{
    DelayLine d[2]; float sr = 44100, t = 0, lp[2] = {0, 0}, mix = 0; 
    void prepare(double s) { sr = (float)s; for (auto& x : d) x.prepare((int)(2.05 * s)); reset(); }
    void reset() { for (auto& x : d) x.reset(); lp[0] = lp[1] = 0; t = 0; mix = 0; }
    void process(float* L, float* R, int n, float secs, float fb, float tone, float amount)
    {
        const float tt = std::min(secs, 2.0f) * sr; if (t <= 0) t = tt;
        const float c = 0.08f + 0.9f * tone * tone;
        for (int i = 0; i < n; ++i)
        {
            t += 0.0008f * (tt - t); mix += 0.002f * (amount - mix);
            const float a = d[0].readLinear(t), b = d[1].readLinear(t);
            lp[0] += c * (a - lp[0]); lp[1] += c * (b - lp[1]);
            d[0].write(mpc::dsp::softClip(0.5f * (L[i] + R[i]) + fb * lp[1])); d[1].write(fb * lp[0] + 0.0f);   // ping-pong
            L[i] += mix * lp[0]; R[i] += mix * lp[1] * 1.15f;
        }
    }
};

struct Reverb   // 8-line feedback delay network
{
    DelayLine l[8], ap[4]; float lp[8] = {0}, sr = 44100, mix = 0, hp[2] = {0, 0}, ph = 0; float len[8];
    void prepare(double s)
    {
        sr = (float)s; static const float ms[8] = {31.7f, 37.1f, 41.3f, 46.9f, 53.3f, 59.9f, 67.1f, 73.7f};
        for (int i = 0; i < 8; ++i) { len[i] = ms[i] * 0.001f * sr; l[i].prepare((int)len[i] + 64); }
        static const float am[4] = {4.7f, 7.9f, 11.3f, 5.9f}; for (int i = 0; i < 4; ++i) ap[i].prepare((int)(am[i] * 0.001f * sr) + 4);
        reset();
    }
    void reset() { for (auto& x : l) x.reset(); for (auto& x : ap) x.reset(); for (float& x : lp) x = 0; hp[0] = hp[1] = 0; mix = 0; }
    float diff(int i, float x) { static const float am[4] = {4.7f, 7.9f, 11.3f, 5.9f}; const float d = ap[i].readInt((int)(am[i] * 0.001f * sr)); const float v = x + 0.6f * d; ap[i].write(v); return d - 0.6f * v; }
    void process(float* L, float* R, int n, float size, float tone, float amount)
    {
        const float rt = 0.5f * std::pow(16.0f, size); float g[8]; for (int i = 0; i < 8; ++i) g[i] = std::pow(10.0f, -3.0f * len[i] / sr / rt) * 0.35355339f;
        const float c = 0.12f + 0.85f * tone * tone; ph += (float)n * 0.23f / sr; if (ph >= 1) ph -= 1;
        const float m0 = 7.0f * WavetableSine::lookup(ph), m1 = 7.0f * WavetableSine::lookup(mpc::dsp::wrapPhase(ph + 0.3f)); 
        for (int i = 0; i < n; ++i)
        {
            mix += 0.002f * (amount - mix);
            const float x = diff(1, diff(0, L[i])) * 0.5f, y = diff(3, diff(2, R[i])) * 0.5f; float v[8];
            for (int k = 0; k < 8; ++k) { const float r = l[k].readLinear(len[k] + (k == 2 ? m0 : k == 5 ? m1 : 0.0f)); lp[k] += c * (r - lp[k]); v[k] = lp[k]; }
            const float wl = v[0] - v[2] + v[4] - v[6], wr = v[1] - v[3] + v[5] - v[7];
            for (int s = 4; s; s >>= 1) for (int k = 0; k < 8; k += 2 * s) for (int j = k; j < k + s; ++j) { const float a = v[j], b = v[j + s]; v[j] = a + b; v[j + s] = a - b; }
            for (int k = 0; k < 8; ++k) l[k].write(v[k] * g[k] + ((k & 1) ? y : x));
            hp[0] += 0.02f * (wl - hp[0]); hp[1] += 0.02f * (wr - hp[1]);
            L[i] += mix * (wl - hp[0]); R[i] += mix * (wr - hp[1]);
        }
    }
};
} // namespace alloy
