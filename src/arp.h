// arp.h - tempo-locked arpeggiator with chip-style patterns. Audio-thread safe (no allocation).
#pragma once
#include <cmath>
#include <cstdint>

namespace alloy {
struct ArpStep { int8_t oct; uint8_t vel; float len; };       // vel 0 = rest
struct ArpPattern { int n; ArpStep s[16]; };
inline const ArpPattern& arpPattern(int i)
{
    static const ArpPattern t[10] = {
        {1, {{0, 100, 1}}},
        {4, {{0, 115, 1.6f}, {0, 0, 1}, {0, 85, .8f}, {0, 95, .8f}}},                                       // Gallop
        {8, {{0, 115, 1}, {0, 90, 1}, {1, 100, 1}, {0, 90, 1}, {1, 105, 1}, {0, 90, 1}, {2, 110, 1}, {1, 90, 1}}},   // Chip Run
        {8, {{0, 100, .6f}, {1, 120, 3.5f}, {0, 0, 1}, {0, 0, 1}, {0, 95, .6f}, {1, 115, 1.8f}, {0, 0, 1}, {0, 85, 1}}},  // Coin
        {6, {{0, 115, 1}, {0, 80, .6f}, {1, 95, 1}, {0, 115, 1}, {0, 0, 1}, {1, 85, .6f}}},                     // Bounce
        {8, {{0, 120, .7f}, {0, 90, .5f}, {0, 0, 1}, {1, 110, .7f}, {0, 0, 1}, {0, 100, .7f}, {1, 90, .5f}, {0, 0, 1}}},   // Arcade
        {16, {{0, 125, .8f}, {0, 90, .5f}, {0, 90, .5f}, {1, 115, .9f}, {0, 90, .5f}, {0, 90, .5f}, {1, 115, .9f}, {0, 85, .5f},
              {0, 120, .8f}, {0, 90, .5f}, {1, 110, .9f}, {0, 90, .5f}, {2, 120, .9f}, {1, 100, .7f}, {0, 110, .7f}, {-1, 115, 1}}},  // Boss Fight
        {8, {{0, 90, 2.5f}, {0, 0, 1}, {1, 75, 2.5f}, {0, 0, 1}, {0, 80, 2}, {1, 70, 1.5f}, {0, 0, 1}, {2, 65, 2}}},      // Dream
        {8, {{0, 120, .4f}, {0, 100, .4f}, {0, 80, .4f}, {0, 0, 1}, {0, 115, .4f}, {0, 0, 1}, {0, 105, .4f}, {0, 85, .4f}}},   // Stutter
        {8, {{-1, 90, .8f}, {0, 95, .8f}, {0, 100, .8f}, {1, 105, .8f}, {1, 110, .8f}, {2, 115, .8f}, {2, 122, 1.6f}, {0, 0, 1}}},  // Power Up
    };
    return t[i < 0 || i > 9 ? 0 : i];
}
inline int chipChord(int i, const int8_t*& iv)
{
    static const int8_t c[10][4] = {{0}, {0, 12}, {0, 4, 7}, {0, 3, 7}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 5, 7}, {0, 4, 7, 14}, {0, 3, 6}, {0, 7}};
    static const int n[10] = {1, 2, 3, 3, 4, 4, 3, 4, 3, 2};
    if (i < 0 || i > 9) i = 0; iv = c[i]; return n[i];
}

struct Arp
{
    struct Held { int note, vel, ch; bool down; };
    struct Ringing { int note, ch; int left; };
    Held held[16]; int nHeld = 0; Ringing ring[24]; int nRing = 0;
    double beat = 0; long lastStep = -1; int count = 0; int patPos = 0; uint32_t rng = 77777; bool wasPlaying = false;

    void reset() { nHeld = nRing = 0; beat = 0; lastStep = -1; count = patPos = 0; }
    int numDown() const { int d = 0; for (int i = 0; i < nHeld; ++i) d += held[i].down; return d; }
    void press(int note, int vel, int ch, bool hold)
    {
        if (hold && nHeld > 0 && numDown() == 0) nHeld = 0;               // a fresh chord replaces the held one
        if (nHeld == 0) { count = patPos = 0; if (!wasPlaying) { beat = 0; lastStep = -1; } }
        for (int i = 0; i < nHeld; ++i) if (held[i].note == note) { held[i] = {note, vel, ch, true}; return; }
        if (nHeld < 16) held[nHeld++] = {note, vel, ch, true};
    }
    void release(int note, bool hold)
    {
        for (int i = 0; i < nHeld; ++i) if (held[i].note == note)
        {
            if (hold) { held[i].down = false; return; }
            for (int j = i; j + 1 < nHeld; ++j) held[j] = held[j + 1]; --nHeld; return;
        }
    }
    void dropReleased() { int k = 0; for (int i = 0; i < nHeld; ++i) if (held[i].down) held[k++] = held[i]; nHeld = k; }
    uint32_t rnd() { rng = rng * 1664525u + 1013904223u; return rng >> 8; }

    // start position (in beats) of step k, with swing on odd steps
    static double stepAt(long k, double L, double sw) { return k * L + ((k & 1) ? sw * L * 0.66 : 0.0); }
    // samples until the next step or note-off, at most n
    int until(int n, double L, double sw, double beatsPerSample) const
    {
        for (int i = 0; i < nRing; ++i) if (ring[i].left < n) n = ring[i].left > 0 ? ring[i].left : 0;
        const double t = (stepAt(lastStep + 1, L, sw) - beat) / beatsPerSample;
        if (nHeld > 0 && t < n) n = t > 0 ? (int)std::ceil(t) : 0;
        return n;
    }
    void advance(int n, double beatsPerSample) { beat += n * beatsPerSample; for (int i = 0; i < nRing; ++i) ring[i].left -= n; }
    void locate(double ppq, double L, double sw)      // the song moved: carry on from the nearest step
    {
        const double err = ppq - beat; beat = ppq;
        if (std::fabs(err) > 0.02 || !wasPlaying) { long k = (long)std::floor(ppq / L) - 1; while (stepAt(k + 1, L, sw) < ppq - 1e-4) ++k; lastStep = k; }
    }
    void addRing(int note, int ch, int samples) { if (nRing < 24) ring[nRing++] = {note, ch, samples < 32 ? 32 : samples}; }
    // the n-th arp note for the current mode (returns the base note and its held entry)
    int noteFor(int mode, int octaves, int chord, int idx, int& vel, int& ch)
    {
        const int8_t* iv; const int nc = chipChord(chord, iv);
        struct T { int note, vel, ch; } t[64]; int n = 0;
        for (int i = 0; i < nHeld; ++i) for (int c = 0; c < nc && n < 64; ++c) t[n++] = {held[i].note + iv[c], held[i].vel, held[i].ch};
        if (n == 0) return -1;
        if (mode != 4) for (int i = 1; i < n; ++i) { T k = t[i]; int j = i - 1; while (j >= 0 && t[j].note > k.note) { t[j + 1] = t[j]; --j; } t[j + 1] = k; }
        const int total = n * octaves; int p;
        switch (mode)
        {
            case 1: p = total - 1 - idx % total; break;
            case 2: { const int cyc = total > 1 ? 2 * total - 2 : 1; p = idx % cyc; if (p >= total) p = cyc - p; break; }
            case 3: p = (int)(rnd() % (uint32_t)total); break;
            default: p = idx % total;
        }
        vel = t[p % n].vel; ch = t[p % n].ch; return t[p % n].note + 12 * (p / n);
    }
};
} // namespace alloy
