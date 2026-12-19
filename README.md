# VoiceTune: auto-tune + voice changer VST3 for FL Studio

## What it does
- **Auto-tune**: detects your pitch (YIN) and snaps it to a key/scale (Chromatic, Major, Minor).
- **Retune Speed**: 0 ms = hard "T-Pain" snap, 30 ms = natural, 400 ms = subtle.
- **Correction Amount**: how strongly it pulls toward the note.
- **Voice changer**: Pitch Shift of +/-12 semitones, plus a Robot ring-modulator.
- **Dry/Wet**, mono/stereo, reports latency (~20 ms) so FL Studio compensates it.

## Build on Windows
1. Install **Visual Studio 2022** (workload "Desktop development with C++"), **CMake** and **Git**.
2. In this folder, in a terminal:
   ```
   cmake -B build -G "Visual Studio 17 2022"
   cmake --build build --config Release --target VoiceTune_VST3
   ```
   (the first run downloads JUCE, so it takes a few minutes)
3. Copy `build\VoiceTune_artefacts\Release\VST3\VoiceTune.vst3` to
   `C:\Program Files\Common Files\VST3\` (needs admin rights).

## Use in FL Studio
1. **Options > Manage plugins > Find installed plugins** (Start scan).
2. Put it on a mixer insert: click an FX slot > choose **VoiceTune**.
3. Route your vocal/mic to that insert. Choose your Key and Scale, then adjust Retune Speed.

Tip: use headphones and a quiet, close mic. Auto-tune works best on a single clean voice (no reverb, no backing vocals).

## Run the DSP test (no JUCE needed)
```
g++ -O2 -std=c++17 tests/test_dsp.cpp -o test_dsp && ./test_dsp
```

## Known limits (baseline version)
- Formants shift along with pitch (large shifts sound "chipmunk"/"monster"). Formant-preserving
  shifting (PSOLA or a phase vocoder with spectral envelope) is the best next upgrade.
- Mono/monophonic voices only; chords or noisy input won't track.
- The UI is JUCE's generic slider panel; a custom editor can be added later.
- Dry/wet mixing is only approximately time-aligned, so keep Dry/Wet at 100% for clean results.
