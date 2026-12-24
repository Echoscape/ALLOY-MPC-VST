# Alloy: design and plan (approved 2026-12-22)
Goal: an original ECHOSCAPE MPC instrument that blends two sounds, in the spirit of Arturia's Augmented series. No Arturia samples, presets or art.
Approach: layered crossfade plus linked settings (picked over spectral morphing: CPU and smeared attacks; over merging older plugins: upkeep).
Rules: MPC Live III first, light enough for Gen1; parameter order and ids are permanent (src/params.h); no allocation or file access on the audio thread.
Not in 1.0: Arturia preset import, MPC sample pool access, VST3 / CLAP.
Files: params.h, sampler.h (loading, root notes), engines.h, fx.h, arp.h, presets.h, Alloy.cpp (voices, morph, MPE, state).
Tools: make_sources.py, art.py, controls.py (knobs, faders, switches), finish_skin.py, make_zips.py. Build: put this folder in the MPC Plugin SDK's plugins/, then ./release.sh and tools/make_zips.py. Tests: tests/test_alloy.cpp.
