# Alloy

**A hybrid instrument for Akai MPC standalone that melts two sounds into one. Put a real instrument or your own sample on one side, a synth on the other, and sweep Morph between them.**

![Alloy](images/main.png)

[Hear a short demo](images/alloy-demo.mp3)

## Download

Get the zip for your MPC:

| File | For |
| --- | --- |
| [Alloy-1.3-MPC-Gen2.zip](releases/Alloy-1.3-MPC-Gen2.zip) | MPC Live III, XL, One Gen 2, Key 37 Gen 2 |
| [Alloy-1.3-MPC-Gen1.zip](releases/Alloy-1.3-MPC-Gen1.zip) | MPC X, X SE, Live, Live II, One, One+, Key 61, Key 37, Force |

## Install

1. You need MPC OS 3.10.1 or newer. On the MPC, open **Preferences → Enhancements** and turn on **Enable Enhancements** and **External Plugin Support**.
2. Unzip the file and copy the `ECHOSCAPE - VST - Alloy` folder into **VST2 Plugins** on your MPC drive.
3. Load Alloy from **External Plugins**.

Updating? If you added WAVs to `Content/My Sounds`, save them first and put them back afterwards.

## What it does

- **Two sides, one Morph.** Each side has a sample player plus a synth engine: analog, wavetable, harmonic or granular.
- **Links.** Morph can move up to eight other settings at the same time.
- **Modulation matrix.** Eight rows of source, destination and amount, worked out separately for every note.
- **Per-note morphing.** With MPE on, slide a finger on an MPCe pad to morph that note; press to brighten it.
- **MPCe pad corners.** On MPCs with MPCe pads, each corner of a pad can do its own job. One switch turns it on or off.
- **Arpeggiator** with chip-style patterns, one-finger chip chords, and steps that move Morph.
- **Effects.** One per side (chorus, drive, crush, phaser, flutter), plus ping-pong delay and reverb.
- **12 sounds and 36 presets**, plus room for 83 of your own sounds.

## Modulation matrix

![Modulation matrix](images/matrix.png)

Pick where the movement comes **from** on the left and where it goes **to** on the right, and a cable joins them. Drag along the cable to set how much, from -100 to 100 %: pink pushes up, cyan pulls down, and a thicker cable does more. Press the MATRIX key again for the same rows as knobs, with Matrix Depth and LFO 2.

| Sources | Destinations |
| --- | --- |
| LFO 1, LFO 2, Mod Env, A Envelope, B Envelope | Morph, Color, Pitch |
| Velocity, Key, Random, Alternate | Pitch, Cutoff, Reso, Shape, Level, Pan and Start for each side |
| Pressure, Slide, Mod Wheel | FX A, FX B, Delay, Reverb, LFO 1 Rate, LFO 1 Depth, LFO 2 Rate |

Every amount is a normal parameter, so the MPC can record and automate it. **Matrix Depth** scales all eight rows at once. *Random* and *Alternate* give each note its own value.
Destinations shared by the whole plugin (effects and LFOs) follow the latest note.

## MPCe pad corners

![Pad corners](images/pads.png)

For the MPC Live III and MPC XL. On the **PADS** page, turn **MPCe Pads** on and choose what each corner does and how much.

- **Hit** keeps the corner you struck for the whole note.
- **Slide** blends between corners as your finger moves. The middle of the pad changes nothing.
- MPE must also be on for the track, because that is how the MPC sends the finger's position to a plugin.
- While it is on, moving sideways picks a corner instead of bending the pitch.
- It is off by default. On other MPCs leave it off, and Alloy plays as before.

The page lights the corner you are holding, and the line under the pad picture shows what the MPC is sending. If the wrong corner lights up, please [report it](../../issues).

## Your own sounds

Copy WAVs into `ECHOSCAPE - VST - Alloy/Content/My Sounds`:

- **One WAV** is one sound. Its pitch comes from the MPC's root note, then the note in the file name, then pitch detection. If it plays in the wrong key, set **Root** on the layer page.
- **A folder of WAVs** named by note (`C2.wav`, `C3.wav`) becomes one sound across the keys.
- Loops saved in the WAV are used. Up to 30 seconds per file. Reload Alloy to see new files.

Projects remember sounds by name, so adding files never changes a saved song.

## Screens

| | |
| --- | --- |
| ![Layer A](images/layer_a.png) | ![Layer B](images/layer_b.png) |
| ![Motion](images/motion.png) | ![Links](images/links.png) |
| ![Arp](images/arp.png) | ![FX](images/fx.png) |

Screens are rendered on a computer and may look slightly different on the MPC.

## Changes

- **1.3** Corners of the MPCe pads, on their own page with an on/off switch. The matrix is now drawn as patch cables. One color scheme throughout: cyan, violet and pink.
- **1.2** Modulation matrix, second LFO, four new presets.
- **1.1** Wood-and-leaf and chrome-and-neon knobs, faders and switches.
- **1.0** First version.

## Building from source

1. Get Akai's [MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) and copy this repository into its `plugins/Alloy` folder.
2. Run `./release.sh`, then `python3 tools/make_zips.py`. The zips land in `dist/`.

| Path | What it is |
| --- | --- |
| `src/` | The plugin: `Alloy.cpp` (voices, morph, matrix, MPE), `sampler.h`, `engines.h`, `fx.h`, `arp.h`, `params.h`, `presets.h` |
| `tools/art.py`, `tools/controls.py` | Draw the pages, knobs, faders and switches. `ALLOY_LOOK=wood` draws a wood-and-leaf version instead |
| `src/mpce_pads.h` | Turns MPE movement into four pad corners. Has no other dependencies, so other plugins can use it |
| `tools/pads_art.py` | Draws the pad page and the patch cables |
| `tools/finish_skin.py` | Adds the touch pad, side B controls, cable matrix and pad labels |
| `tools/make_sources.py` | Rebuilds the 12 factory sounds |
| `tests/test_alloy.cpp` | Behaviour tests |

## Credits

Soft Piano, Strings, Flute and Harp come from VSCO 2 Community Edition, and Kalimba and Glass from the Versilian Community Sample Library. Both are CC0 (public domain). See [CREDITS.txt](CREDITS.txt).

Alloy is an independent plugin. It isn't affiliated with or endorsed by inMusic, Akai Professional or Arturia. Akai and MPC are trademarks of inMusic Brands.

## Support ECHOSCAPE

Made by **ECHOSCAPE**: [thumpermusic.us](https://www.thumpermusic.us/)

- **Bandcamp:** [thumper1.bandcamp.com](https://thumper1.bandcamp.com/)
- **Ko-fi:** [ko-fi.com/jamiestarrmusic](https://ko-fi.com/jamiestarrmusic)
