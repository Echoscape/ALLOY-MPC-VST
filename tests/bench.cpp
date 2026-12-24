#include <chrono>
#include <filesystem>
#include <mutex>
#include <thread>
#include <map>
#include "mpc_plugin.h"
#define private public
#include "../src/Alloy.cpp"
#undef private
int main(int c, char** v)
{
    double tot = 0, worst = 0; const int only = c > 1 ? atoi(v[1]) : -1;
    for (int p = 0; p < 32; ++p)
    {
        if (only >= 0 && p != only) continue;
        Alloy a; a.internalSetSampleRate(44100); a.internalSetBlockSize(128); a.internalResume(); a.setProgram(p); a.set(pArpOn, 0); a.loadWanted(); a.reset();
        std::vector<mpc::MidiEvent> q; for (int k = 0; k < 8; ++k) q.push_back(mpc::MidiEvent::noteOn(0, 48 + 3 * k, 100));
        float L[128], R[128]; float* o[2] = {L, R}; double t = 0; 
        for (int i = 0; i < 344 * (only >= 0 ? 1 : 2); ++i) { memset(L, 0, 512); memset(R, 0, 512); mpc::ProcessContext x; x.outputs = o; x.numOutputs = 2; x.numFrames = 128; x.midi = q.data(); x.numMidiEvents = (int)q.size(); auto t0 = std::chrono::steady_clock::now(); { mpc::ScopedDenormalsOff d; a.process(x); } t += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); q.clear(); }
        t *= only >= 0 ? 100 : 50; tot += t; if (t > worst) worst = t; if (only < 0) printf("%-16s %.2f%%\n", a.programName(p), t);
    }
    printf("average %.2f%%  worst %.2f%%\n", tot / (only >= 0 ? 1 : 32), worst);
}
