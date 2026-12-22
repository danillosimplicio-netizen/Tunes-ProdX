# Tunes-ProdX AutoTune

VST3 pitch-correction effect for FL Studio on Windows, built with JUCE.

## Current prototype features
- Real-time monophonic vocal pitch detection (normalized autocorrelation).
- Key selection (12 notes) and Chromatic / Major / Minor scales.
- Retune Speed, Humanize and Mix controls.
- Stereo and mono processing.
- JUCE GenericAudioProcessorEditor interface.

## Build on Windows
1. Install Visual Studio 2022 with the **Desktop development with C++** workload.
2. Install CMake 3.22+ and Git.
3. Open a Developer PowerShell in this folder.
4. Run:
   ```powershell
   cmake -S . -B build -A x64
   cmake --build build --config Release --target TunesProdXAutoTune_VST3
   ```
5. The VST3 bundle is produced under `build/TunesProdXAutoTune_artefacts/Release/VST3/`.

JUCE 8.0.6 is fetched by CMake at configure time. An internet connection is required on the first build.

## Important
This is an initial engineering prototype, not a replacement for Waves Tune or Antares Auto-Tune yet. Pitch tracking and the delay-line shifter need listening tests, refinement, and latency/artifact measurements before production use. The current UI is the JUCE parameter editor; a custom branded interface is planned.
