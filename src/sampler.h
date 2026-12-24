// sampler.h - Alloy's sound library: finds sounds, loads WAVs (16-bit in memory), works out root notes.
// Everything here does file I/O or allocates: UI / loader thread only, never the audio thread.
#pragma once
#if !defined(_FILE_OFFSET_BITS)
  #define _FILE_OFFSET_BITS 64      // 32-bit MPCs: plain readdir / fopen fail on drives with large inode numbers
#endif
#include "mpc_resources.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#if defined(_WIN32)
  #include <windows.h>
#else
  #include <dirent.h>
  #include <sys/stat.h>
#endif

namespace alloy {

constexpr size_t kMaxSoundBytes = 32u << 20;   // per side, in memory
constexpr double kMaxSeconds = 30.0;

struct Zone
{
    std::vector<int16_t> d;      // interleaved
    int ch = 1, frames = 0;
    double rate = 44100.0;
    int root = 60, lo = 0, hi = 127;
    bool loop = false; int ls = 0, le = 0;
    float at(int f, int c) const { return (float)d[(size_t)(f * ch + (ch > 1 ? c : 0))] * (1.0f / 32768.0f); }
};
struct Sound
{
    std::string key; int rootOverride = 0;
    std::vector<Zone> zones;
    const Zone* pick(int note) const
    {
        for (const Zone& z : zones) if (note >= z.lo && note <= z.hi) return &z;
        return zones.empty() ? nullptr : &zones.back();
    }
};
// Names in a folder (hidden files left out). std::filesystem is avoided: it lists nothing on 32-bit ARM for some drives.
struct DirItem { std::string name; bool dir; };
inline std::vector<DirItem> listDir(const std::string& path)
{
    std::vector<DirItem> out;
#if defined(_WIN32)
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((path + "/*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do { if (fd.cFileName[0] != '.') out.push_back({fd.cFileName, (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0}); } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    #if defined(__linux__)
      using Ent = struct dirent64; auto next = [](DIR* d) { return readdir64(d); };
    #else
      using Ent = struct dirent; auto next = [](DIR* d) { return readdir(d); };
    #endif
    DIR* d = opendir(path.c_str()); if (!d) return out;
    while (Ent* e = next(d))
    {
        if (e->d_name[0] == '.') continue;
        bool dir = e->d_type == DT_DIR;
        if (e->d_type == DT_UNKNOWN || e->d_type == DT_LNK) { if (DIR* t = opendir((path + "/" + e->d_name).c_str())) { dir = true; closedir(t); } }
        out.push_back({e->d_name, dir});
    }
    closedir(d);
#endif
    std::sort(out.begin(), out.end(), [](const DirItem& a, const DirItem& b) { return a.name < b.name; });
    return out;
}
struct Entry { std::string key, label, path; bool folder = false; };

// ---- WAV -------------------------------------------------------------------------------------------------------
struct WavMeta { int unity = -1; bool haveFmt = false; };

inline bool loadWavFile(const std::string& path, size_t maxBytes, Zone& z, int& unity)
{
    unity = -1;
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    struct Closer { std::FILE* f; ~Closer() { std::fclose(f); } } closer{f};
    uint8_t h[12];
    if (std::fread(h, 1, 12, f) != 12 || std::memcmp(h, "RIFF", 4) || std::memcmp(h + 8, "WAVE", 4)) return false;
    std::fseek(f, 0, SEEK_END); const long fileEnd = std::ftell(f); long pos = 12;
    auto u32 = [](const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; };
    auto u16 = [](const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; };
    uint32_t fmt = 0, ch = 0, rate = 0, bits = 0, dataLen = 0; long dataPos = -1;
    bool loop = false; int ls = 0, le = 0;
    while (pos + 8 <= fileEnd)
    {
        uint8_t c[8];
        if (std::fseek(f, pos, SEEK_SET) || std::fread(c, 1, 8, f) != 8) break;
        const uint32_t len = u32(c + 4); const long body = pos + 8;
        const uint32_t avail = (uint32_t)(fileEnd - body);
        if (!std::memcmp(c, "fmt ", 4) && len >= 16 && avail >= 16)
        {
            uint8_t b[26] = {0}; const size_t n = std::fread(b, 1, std::min<uint32_t>(std::min(len, avail), 26u), f);
            fmt = u16(b); ch = u16(b + 2); rate = u32(b + 4); bits = u16(b + 14);
            if (fmt == 0xFFFE) fmt = n >= 26 ? u16(b + 24) : 1;
        }
        else if (!std::memcmp(c, "data", 4)) { dataPos = body; dataLen = std::min(len, avail); }
        else if (!std::memcmp(c, "smpl", 4) && len >= 36 && avail >= 36)
        {
            uint8_t b[36 + 24 + 34] = {0}; const size_t n = std::fread(b, 1, std::min<size_t>(std::min(len, avail), sizeof(b)), f);
            unity = (int)u32(b + 12);
            const uint32_t loops = u32(b + 28);
            size_t ext = 36;
            if (loops >= 1 && n >= 60)
            {
                ls = (int)u32(b + 44); le = (int)u32(b + 48); loop = u32(b + 40) == 0;   // forward loops only
                ext = 60;
            }
            const uint32_t man = u32(b);
            if ((man == 0x01000047u || man == 0x47u) && loops <= 1 && n >= ext + 18 && b[ext] >= 1 && b[ext] <= 9)
            {
                unity = b[ext + 2];                               // MPC's own root note wins
                if (u16(b + ext + 6) < 2) loop = false;           // MPC: loop switched off
            }
            if (unity < 0 || unity > 127) unity = -1;
        }
        const long next = body + (long)len + (long)(len & 1u);
        if (next <= pos) break;
        pos = next;
    }
    if (dataPos < 0 || ch < 1 || ch > 8 || rate < 4000 || rate > 400000) return false;
    const bool isFloat = fmt == 3;
    if (!(fmt == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) && !(isFloat && (bits == 32 || bits == 64))) return false;
    const size_t bps = bits / 8, fs = bps * ch;
    const int outCh = ch >= 2 ? 2 : 1;
    size_t frames = dataLen / fs;
    frames = std::min(frames, (size_t)(kMaxSeconds * rate));
    frames = std::min(frames, maxBytes / (2u * (size_t)outCh));
    if (frames < 32) return false;
    z.d.assign(frames * (size_t)outCh, 0); z.ch = outCh; z.frames = (int)frames; z.rate = rate;
    std::vector<uint8_t> buf(4096 * fs);
    std::fseek(f, dataPos, SEEK_SET);
    size_t done = 0;
    while (done < frames)
    {
        const size_t want = std::min<size_t>(4096, frames - done);
        const size_t got = std::fread(buf.data(), fs, want, f);
        if (got == 0) break;
        if (bits == 16 && fmt == 1) { for (size_t i = 0; i < got; ++i) for (int c = 0; c < outCh; ++c) z.d[(done + i) * (size_t)outCh + (size_t)c] = (int16_t)u16(buf.data() + i * fs + (size_t)c * 2); }
        else for (size_t i = 0; i < got; ++i) for (int c = 0; c < outCh; ++c)
        {
            const uint8_t* p = buf.data() + i * fs + (size_t)c * bps; float v = 0;
            if (isFloat) { if (bits == 32) { float t; std::memcpy(&t, p, 4); v = t; } else { double t; std::memcpy(&t, p, 8); v = (float)t; } }
            else if (bits == 8) v = ((float)p[0] - 128.0f) / 128.0f;
            else if (bits == 16) v = (float)(int16_t)u16(p) / 32768.0f;
            else if (bits == 24) v = (float)((int32_t)((uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24) >> 8) / 8388608.0f;
            else v = (float)((double)(int32_t)u32(p) / 2147483648.0);
            if (!(v == v)) v = 0;
            v = std::max(-1.0f, std::min(1.0f, v));
            z.d[(done + i) * (size_t)outCh + (size_t)c] = (int16_t)std::lround(v * 32767.0f);
        }
        done += got;
    }
    le = std::min(le, z.frames);
    z.loop = loop && ls >= 0 && le - ls > 64; z.ls = ls; z.le = le;
    return true;
}

// ---- root notes ------------------------------------------------------------------------------------------------
// Note in a file name ("Pad_C3", "bass F#1"), middle C = C3. -1 when there is none.
inline int noteFromName(const std::string& s)
{
    static const int pc[7] = {9, 11, 0, 2, 4, 5, 7};
    int found = -1;
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (i > 0 && std::isalnum((unsigned char)s[i - 1])) continue;
        const char L = (char)std::toupper((unsigned char)s[i]);
        if (L < 'A' || L > 'G') continue;
        size_t j = i + 1; int n = pc[L - 'A'];
        if (j < s.size() && (s[j] == '#' || s[j] == 's')) { ++n; ++j; }
        else if (j < s.size() && s[j] == 'b') { --n; ++j; }
        bool neg = false;
        if (j + 1 < s.size() && s[j] == '-' && std::isdigit((unsigned char)s[j + 1])) { neg = true; ++j; }
        if (j >= s.size() || !std::isdigit((unsigned char)s[j])) continue;
        const int o = (s[j] - '0') * (neg ? -1 : 1); ++j;
        if (j < s.size() && std::isalnum((unsigned char)s[j])) continue;
        n += 12 * (o + 2);
        if (n >= 0 && n <= 127) found = n;       // the last one wins
    }
    return found;
}

// Autocorrelation pitch detector. Returns a fractional MIDI note, or -1 when the sound has no clear pitch.
inline float detectNote(const Zone& z)
{
    const int dec = std::max(1, (int)std::lround(z.rate / 11025.0));
    const double sr = z.rate / dec;
    const int n = std::min(z.frames / dec, (int)(sr * 4));
    if (n < 700) return -1;
    std::vector<float> m((size_t)n);
    for (int i = 0; i < n; ++i) { float a = 0; for (int k = 0; k < dec; ++k) a += z.at(i * dec + k, 0) + z.at(i * dec + k, 1); m[(size_t)i] = a / (2.0f * dec); }
    const int hop = 256; int best = 0; float be = 0;
    for (int i = 0; i + hop <= n; i += hop) { float e = 0; for (int k = 0; k < hop; ++k) e += m[(size_t)(i + k)] * m[(size_t)(i + k)]; if (e > be) { be = e; best = i; } }
    if (be < 1e-5f) return -1;
    int start = best + (int)(sr * 0.04);           // just past the attack
    const int maxLag = (int)(sr / 32.0), win = 1024;
    if (start + maxLag + win > n) start = std::max(0, n - maxLag - win);
    const int W = std::min(win, n - start - maxLag);
    if (W < 200) return -1;
    std::vector<float> r((size_t)maxLag + 1, 0.0f);
    const float* x = m.data() + start; float e0 = 1e-12f; for (int i = 0; i < W; ++i) e0 += x[i] * x[i];
    float mx = 0; const int minLag = std::max(2, (int)(sr / 2200.0));
    for (int l = minLag; l <= maxLag; ++l)
    {
        float a = 0, e1 = 1e-12f; for (int i = 0; i < W; ++i) { a += x[i] * x[i + l]; e1 += x[i + l] * x[i + l]; }
        r[(size_t)l] = a / std::sqrt(e0 * e1); 
    }
    int first = minLag; while (first < maxLag && r[(size_t)first] > 0.3f) ++first;    // leave the zero-lag hump
    if (first >= maxLag) first = minLag;
    for (int l = first; l <= maxLag; ++l) mx = std::max(mx, r[(size_t)l]);
    if (mx < 0.8f) return -1;
    for (int l = first + 1; l < maxLag; ++l)
    {
        const float a = r[(size_t)(l - 1)], b = r[(size_t)l], c = r[(size_t)(l + 1)];
        if (b > 0.93f * mx && b >= a && b > c)
        {
            const double lag = l + 0.5 * (a - c) / (a - 2 * b + c);
            return (float)(69.0 + 12.0 * std::log2(sr / lag / 440.0));
        }
    }
    return -1;
}

inline std::string stem(const std::string& p)
{
    const size_t a = p.find_last_of("/\\"); std::string s = a == std::string::npos ? p : p.substr(a + 1);
    const size_t d = s.find_last_of('.'); return d == std::string::npos ? s : s.substr(0, d);
}
inline bool isWav(const std::string& name)
{
    if (name.size() < 5 || name[0] == '.') return false;
    std::string e = name.substr(name.size() - 4); for (char& c : e) c = (char)std::tolower((unsigned char)c);
    return e == ".wav";
}

// One file: MPC / smpl root (60 counts as "never set") -> note in the name -> detected pitch -> C3.
inline int rootForFile(const Zone& z, int unity, const std::string& name)
{
    if (unity >= 0 && unity != 60) return unity;
    const int nn = noteFromName(name); const float det = detectNote(z);
    if (nn >= 0)
    {
        if (det >= 0) { const int o = (int)std::lround((det - nn) / 12.0f); if (std::fabs(det - (nn + 12 * o)) < 1.0f && nn + 12 * o >= 0 && nn + 12 * o <= 127) return nn + 12 * o; }
        return nn;
    }
    if (det >= 0) return std::max(0, std::min(127, (int)std::lround(det)));
    return 60;
}

inline std::unique_ptr<Sound> loadSound(const Entry& e, int rootOverride)
{
    auto s = std::make_unique<Sound>(); s->key = e.key; s->rootOverride = rootOverride;
    if (!e.folder)
    {
        Zone z; int unity;
        if (!loadWavFile(e.path, kMaxSoundBytes, z, unity)) return s;
        z.root = rootOverride > 0 ? rootOverride : rootForFile(z, unity, stem(e.path));
        s->zones.push_back(std::move(z)); return s;
    }
    std::vector<std::string> files;
    for (const DirItem& i : listDir(e.path)) if (!i.dir && isWav(i.name)) files.push_back(e.path + "/" + i.name);
    if (files.size() > 48) files.resize(48);
    if (files.empty()) return s;
    const size_t each = kMaxSoundBytes / files.size();
    int votes[5] = {0};                                  // which octave convention do the names use?
    std::vector<bool> named;
    for (const std::string& p : files)
    {
        Zone z; int unity;
        if (!loadWavFile(p, each, z, unity)) continue;
        const std::string st = stem(p); int nn = noteFromName(st); bool fromName = false;
        const bool digits = !st.empty() && st.size() <= 3 && std::all_of(st.begin(), st.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
        if (unity >= 0 && (unity != 60 || nn < 0) && !(unity == 60 && !digits)) z.root = unity;
        else if (digits) z.root = std::min(127, std::atoi(st.c_str()));
        else if (nn >= 0)
        {
            z.root = nn; fromName = true; const float d = detectNote(z);
            if (d >= 0) { const int o = (int)std::lround((d - nn) / 12.0f); if (o >= -2 && o <= 2 && std::fabs(d - (nn + 12 * o)) < 1.0f) ++votes[o + 2]; }
        }
        else z.root = rootForFile(z, unity, st);
        s->zones.push_back(std::move(z)); named.push_back(fromName);
    }
    int bo = 2; for (int i = 0; i < 5; ++i) if (votes[i] > votes[bo]) bo = i;
    for (size_t i = 0; i < s->zones.size(); ++i) if (named[i]) s->zones[i].root = std::max(0, std::min(127, s->zones[i].root + 12 * (bo - 2)));
    std::stable_sort(s->zones.begin(), s->zones.end(), [](const Zone& a, const Zone& b) { return a.root < b.root; });
    auto& zs = s->zones;                                  // one zone per root (the first file wins)
    zs.erase(std::unique(zs.begin(), zs.end(), [](const Zone& a, const Zone& b) { return a.root == b.root; }), zs.end());
    if (rootOverride > 0 && !zs.empty()) { const int sh = rootOverride - zs[0].root; for (Zone& z : zs) z.root += sh; }   // moves the lowest zone there
    for (size_t i = 0; i < zs.size(); ++i)
    {
        zs[i].lo = i == 0 ? 0 : (zs[i - 1].root + zs[i].root) / 2 + 1;
        zs[i].hi = i + 1 == zs.size() ? 127 : (zs[i].root + zs[i + 1].root) / 2;
    }
    return s;
}

// ---- the list --------------------------------------------------------------------------------------------------
constexpr int kFactorySounds = 12, kSoundSlots = 96, kMissingSlot = kSoundSlots - 1;

inline std::vector<Entry> scanLibrary()
{
    std::vector<Entry> out;
    auto addFrom = [&](const std::string& dir, const char* prefix, bool filesToo, size_t limit)
    {
        for (const DirItem& i : listDir(dir))
        {
            if (out.size() >= limit) return;
            Entry e; e.path = dir + "/" + i.name; e.key = prefix + i.name;
            if (i.dir)
            {
                bool any = false; for (const DirItem& j : listDir(e.path)) if (!j.dir && isWav(j.name)) { any = true; break; }
                if (!any) continue;
                e.folder = true; e.label = i.name;
            }
            else { if (!filesToo || !isWav(i.name)) continue; e.label = stem(i.name); }
            out.push_back(e);
        }
    };
    addFrom(mpc::contentPath("Sources"), "f/", false, kFactorySounds);
    for (Entry& e : out) if (e.label.size() > 3 && e.label[2] == ' ') e.label = e.label.substr(3);
    while ((int)out.size() < kFactorySounds) out.push_back(Entry{"", "-", "", false});   // user sounds always start at 12
    addFrom(mpc::contentPath("My Sounds"), "u/", true, kMissingSlot);
    return out;
}
} // namespace alloy
