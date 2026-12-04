# Everyverb

**Everyverb** is a modular, multi-engine stereo reverb synthesizer and spatial FX plugin built with **JUCE 8** and **C++20** (VST3, AU, and Standalone).

## Key Features
- **Modular DAG Reverb Canvas**: Patch standard algorithmic reverbs and custom mashup engines in series, parallel diamonds, or cross-fed networks with real-time topological cycle rejection and DC-blocked global feedback.
- **4 Signature Mashup Engines**:
  - **Choir-Verb**: 8-channel Hall FDN + pitch-shifted octave shimmer + envelope-driven 3-band vocal formant filter bank (`U` / `O` / `A` / `E` / `I`).
  - **OTT-Verb**: Dense stereo Plate + 3-band Linkwitz-Riley upward/downward OTT compression + 80s non-linear transient gate.
  - **Orbit-Verb**: Saturated tape echo with wow/flutter + deep cathedral FDN + 3D Doppler stereo orbit panner.
  - **Step-Verb**: Stereo chamber + circular freeze capture + tempo-locked 16-step gate chopper and pitch arpeggiator (`-24` to `+24 st`).
- **141 Embedded Historical Factory Presets**: 35 presets per mashup engine plus a multi-node signature rig, accessible from the top preset browser or via `<` / `>` stepper buttons on each node.
- **Modulation Matrix, 8 DAW Macros & MIDI Learn**:
  - Dual LFOs, dry/sidechain envelope followers, 8 host-automatable Macro knobs, and expressive MIDI sources (Mod Wheel, 14-bit Pitch Bend, Channel Aftertouch, Note Velocity).
  - Right-click any knob for instant **MIDI Learn** or **Assign to DAW Macro**, plus Bank Select + MIDI Program Change preset switching.

## Building Locally
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel

# Run automated unit tests
./build/EveryverbTests_artefacts/Release/EveryverbTests
```

## GitHub Actions CI/CD
Push this repository to GitHub on `main` to automatically compile Universal macOS (`arm64;x86_64`) and Windows (`x64`) VST3/AU/Standalone binaries, execute `EveryverbTests`, and run Tracktion `pluginval` validation.
