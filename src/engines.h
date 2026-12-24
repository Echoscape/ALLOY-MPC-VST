// engines.h - the four synth engines one side of a voice can run: analog, wavetable, harmonic, grain.
#pragma once
#include "dsp/math.h"
#include "dsp/oscillator.h"
#include "sampler.h"

namespace alloy {
using mpc::dsp::clamp; using mpc::dsp::lerp;

struct Tables   // band-limited wavetable: 8 frames x 10 octave levels x 1024
{
    static constexpr int F = 8, M = 10, N = 1024;
    std::vector<float> d;
    static const Tables& get() { static const Tables* t = new Tables; return *t; }
    const float* wave(int f, int m) const { return d.data() + ((size_t)f * M + (size_t)m) * (N + 1); }
    Tables() : d((size_t)F * M * (N + 1), 0.0f)
    {
        std::vector<float> sn((size_t)N); for (int i = 0; i < N; ++i) sn[(size_t)i] = std::sin(6.2831853f * i / N);
        for (int f = 0; f < F; ++f)
        {
            float norm = 1.0f;
            for (int m = 0; m < M; ++m)
            {
                const int H = std::max(1, 512 >> m); float* w = d.data() + ((size_t)f * M + (size_t)m) * (N + 1);
                for (int h = 1; h <= H && h < N / 2; ++h)
                {
                    float ph; const float a = amp(f, h, ph); if (std::fabs(a) < 1e-4f) continue;
                    const int p0 = (int)(ph * N) & (N - 1);
                    for (int i = 0; i < N; ++i) w[i] += a * sn[(size_t)((i * h + p0) & (N - 1))];
                }
                if (m == 0) { float e = 0; for (int i = 0; i < N; ++i) e += w[i] * w[i]; norm = 0.45f / std::sqrt(e / N + 1e-9f); }
                for (int i = 0; i < N; ++i) w[i] *= norm;
                w[N] = w[0];
            }
        }
    }
    static float g(float x, float c, float b) { const float t = (x - c) / b; return std::exp(-0.5f * t * t); }
    static float amp(int f, int h, float& ph)
    {
        const float x = (float)h, pi = 3.14159265f; ph = 0;
        switch (f)
        {
            case 0: return h == 1 ? 1.0f : (h == 2 ? 0.15f : 0.0f);                             // soft sine
            case 1: return h % 2 ? 1.0f / (x * x) * ((h / 2) % 2 ? -1.0f : 1.0f) : 0.12f / x;   // triangle
            case 2: return 1.0f / x;                                                            // saw
            case 3: ph = 0.25f; return std::sin(pi * x * 0.25f) / x;                            // 25 % pulse (chip)
            case 4: ph = 0.25f; return std::sin(pi * x * 0.125f) / x;                           // 12.5 % pulse (chip)
            case 5: ph = 0.13f * x; return (g(x, 3, 1.1f) + 0.6f * g(x, 6, 1.4f) + 0.25f * g(x, 13, 2)) + 0.25f / x;    // "ah"
            case 6: ph = 0.21f * x; return (0.8f * g(x, 2, 0.8f) + 0.7f * g(x, 11, 1.6f) + 0.4f * g(x, 15, 2)) + 0.2f / x; // "ee"
            default: ph = 0.5f * (float)((h * 7) % 5) / 5.0f; return (h % 3 == 1 ? 1.0f : 0.25f) / std::sqrt(x) * (h < 40 ? 1.0f : 0.3f); // digital
        }
    }
};

inline float sawBlep(float t, float dt)
{
    float y = 2.0f * t - 1.0f;
    if (t < dt) { const float u = t / dt; y -= u + u - u * u - 1.0f; }
    else if (t > 1.0f - dt) { const float u = (t - 1.0f) / dt; y -= u * u + u + u + 1.0f; }
    return y;
}
inline float wrap01(float p) { return p >= 1.0f ? p - (float)(int)p : p; }

inline const float* sine() { static float t[1025]; static const bool ok = [] { for (int i = 0; i <= 1024; ++i) t[i] = std::sin(6.283185307f * i / 1024); return true; }(); (void)ok; return t; }

struct SynthEngine
{
    enum Kind { Analog = 0, Wavetable, Harmonic, Grain };
    float ph[2] = {0, 0}; float drift = 0; float hAmp[8] = {0};
    struct G { double pos = 0; int age = 0, len = 1; bool on = false; } gr[3];
    int nextGrain = 0; uint32_t rng = 0x1234567u;
    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float)(rng & 0xFFFFFF) / 16777216.0f; }
    void start() { ph[0] = 0; ph[1] = 0.37f; nextGrain = 0; for (G& g : gr) g.on = false; for (float& a : hAmp) a = 0; }

    // Adds n (<= 16) samples to L/R. hz = pitch, shape 0..1, det = detune 0..1, zone / grainInc for the grain engine.
    void render(int kind, float* L, float* R, int n, float hz, float shape, float det, float gain, float sr,
                const Zone* z, double grainInc, float start)
    {
        const float cents = det * 30.0f;
        const float r = 1.0f + cents * 0.000577790f;
        const float i0 = clamp(hz * r / sr, 0.0f, 0.45f), i1 = clamp(hz / r / sr, 0.0f, 0.45f);
        const float w = 0.5f * std::min(1.0f, det * 2.0f);                     // stereo spread grows with detune
        const float a = 0.5f + w, b = 0.5f - w;
        switch (kind)
        {
            case Analog:
            {
                const float pw = 0.5f - 0.32f * std::max(0.0f, shape - 0.5f) * 2.0f, sq = std::min(1.0f, shape * 2.0f);
                const float g = gain * 0.42f;
                for (int i = 0; i < n; ++i)
                {
                    ph[0] = wrap01(ph[0] + i0); ph[1] = wrap01(ph[1] + i1);
                    const float x = (sawBlep(ph[0], i0 + 1e-6f) - sq * sawBlep(wrap01(ph[0] + pw), i0 + 1e-6f)) * g;
                    const float y = (sawBlep(ph[1], i1 + 1e-6f) - sq * sawBlep(wrap01(ph[1] + pw), i1 + 1e-6f)) * g;
                    L[i] += x * a + y * b; R[i] += x * b + y * a;
                }
                break;
            }
            case Wavetable:
            {
                const Tables& T = Tables::get();
                const float fp = shape * (Tables::F - 1.001f); const int f0 = (int)fp; const float fr = fp - f0;
                int m = 0; float lim = i0 * 1024.0f; while (lim > 1.0f && m < Tables::M - 1) { lim *= 0.5f; ++m; }   // top partial below Nyquist
                const float *w0 = T.wave(f0, m), *w1 = T.wave(f0 + 1, m);
                auto rd = [&](float p) { const float x = p * Tables::N; const int k = (int)x; const float t = x - k;
                    const float u = w0[k] + (w0[k + 1] - w0[k]) * t, v = w1[k] + (w1[k + 1] - w1[k]) * t; return u + (v - u) * fr; };
                for (int i = 0; i < n; ++i)
                {
                    ph[0] = wrap01(ph[0] + i0); ph[1] = wrap01(ph[1] + i1);
                    const float x = rd(ph[0]) * gain * 0.7f, y = rd(ph[1]) * gain * 0.7f;
                    L[i] += x * a + y * b; R[i] += x * b + y * a;
                }
                break;
            }
            case Harmonic:
            {
                static const float ratio[8] = {1, 2, 3, 4, 5, 6, 8, 10};
                drift = wrap01(drift + (float)n * 0.31f / sr);
                float step[8]; int top = 0;
                const float tilt = 2.6f * (1.0f - shape) * (1.0f - shape);
                for (int h = 0; h < 8; ++h)
                {
                    float t = std::exp(-tilt * h) * (0.55f + 0.45f * shape) * (h == 0 ? 1.0f : 0.75f);
                    t *= 1.0f + 0.35f * mpc::dsp::WavetableSine::lookup(wrap01(drift * (1 + (h * 3) % 4) + 0.17f * h));   // slow shimmer
                    if (hz * ratio[h] > 0.45f * sr || t < 0.0015f) t = 0; else top = h;
                    step[h] = (t - hAmp[h]) / n;
                    if (hAmp[h] > 0.0015f) top = std::max(top, h);
                }
                // integer phases: a partial is the fundamental's phase times a whole number, wrapping by itself
                static const uint32_t mul[8] = {1, 2, 3, 4, 5, 6, 8, 10}; const float* tb = sine();
                uint32_t p0 = (uint32_t)(ph[0] * 4294967040.0f), p1 = (uint32_t)(ph[1] * 4294967040.0f);
                const uint32_t d0 = (uint32_t)(i0 * 4294967040.0f), d1 = (uint32_t)(i1 * 4294967040.0f);
                float X[16] = {0}, Y[16] = {0};
                for (int h = 0; h <= top; ++h)
                {
                    float* O = h & 1 ? Y : X; uint32_t p = (h & 1 ? p1 : p0) * mul[h]; const uint32_t d = (h & 1 ? d1 : d0) * mul[h]; float am = hAmp[h]; const float st = step[h];
                    for (int i = 0; i < n; ++i) { p += d; am += st; const uint32_t k = p >> 22; const float t = (float)(p & 0x3FFFFF) * (1.0f / 4194304.0f); O[i] += am * (tb[k] + t * (tb[k + 1] - tb[k])); }
                    hAmp[h] = am;
                }
                for (int h = top + 1; h < 8; ++h) hAmp[h] = 0;
                ph[0] = wrap01(ph[0] + i0 * n); ph[1] = wrap01(ph[1] + i1 * n);
                const float g = gain * 0.5f, ka = (a + 0.25f) * g, kb = (b + 0.25f) * g;
                for (int i = 0; i < n; ++i) { L[i] += X[i] * ka + Y[i] * kb; R[i] += X[i] * kb + Y[i] * ka; }
                break;
            }
            default:
            {
                if (!z || z->frames < 64) return;
                const int len = std::min((int)(sr * 0.12f), 12000), gap = len / 3;
                for (int i = 0; i < n; ++i)
                {
                    if (--nextGrain <= 0)
                    {
                        nextGrain = gap;
                        for (G& g : gr) if (!g.on)
                        {
                            const double span = len * grainInc; const double room = std::max(1.0, z->frames - 4 - span);
                            const double c = (start + (1.0f - start) * shape) * room + (rnd() - 0.5f) * (0.02 + 0.16 * det) * room;
                            g.pos = std::max(0.0, std::min(room, c)); g.age = 0; g.len = len; g.on = true; break;
                        }
                    }
                    float l = 0, rr = 0;
                    for (G& g : gr) if (g.on)
                    {
                        const int k = (int)g.pos;
                        if (k + 1 >= z->frames) { g.on = false; continue; }
                        const float t = (float)(g.pos - k), e = (float)g.age / g.len, win = 4.0f * e * (1.0f - e);
                        const float ww = win * win * (3.0f - 2.0f * win);
                        l += ww * lerp(z->at(k, 0), z->at(k + 1, 0), t);
                        rr += ww * (z->ch > 1 ? lerp(z->at(k, 1), z->at(k + 1, 1), t) : lerp(z->at(k, 0), z->at(k + 1, 0), t));
                        g.pos += grainInc; if (++g.age >= g.len) g.on = false;
                    }
                    L[i] += l * gain * 1.1f; R[i] += rr * gain * 1.1f;
                }
            }
        }
    }
};
} // namespace alloy
