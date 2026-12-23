# MUSCINAE

**An experimental granular multi-effect — a microscopic universe of sound.**
VST3 / AU / Standalone · Windows · macOS · Linux · JUCE 8 · C++17

*Muscinae* is the old botanical name for the mosses: small things that make
whole landscapes. The plugin works the same way: it takes ordinary audio apart into
particles, memories, fragments and echoes and grows something new out of them.

It has eight independent processing engines, six expressive macros, a musical clock,
a modulation matrix, a living FREEZE, a self-stabilising feedback loop and an
INSPIRATION randomiser that stays musical.

![MUSCINAE main screen](docs/screenshot-main.png)

| 01 PARTICLE | 02 FRAGMENTS | 03 HALO | 04 MEMORY |
|---|---|---|---|
| micro-granular cloud | rhythmic slice sequencer | shimmering pitched echoes | tape heads in the past |
| **05 CASCADE** | **06 SPECTRAL** | **07 BLOOM** | **08 CHAOS** |
| multitap granular delay | phase-vocoder spectra | evolving ambient textures | probability glitch lab |

> Original design. MUSCINAE explores the same creative territory as boutique granular
> hardware effects, but every algorithm, preset and screen here is its own.

---

## Install (pre-built)

Download the ZIP for your system from the **Releases** page (built automatically by GitHub Actions).

| System | Copy | to |
|---|---|---|
| Windows | `MUSCINAE.vst3` | `C:\Program Files\Common Files\VST3\` |
| macOS | `MUSCINAE.vst3` | `/Library/Audio/Plug-Ins/VST3/` (or `~/Library/...`) |
| macOS (Logic, GarageBand) | `MUSCINAE.component` | `/Library/Audio/Plug-Ins/Components/` |
| Linux | `MUSCINAE.vst3` | `~/.vst3/` |

Then rescan plug-ins in your DAW. MUSCINAE appears under *trockenmoos → MUSCINAE* (category Fx).

**macOS note:** the builds are ad-hoc signed, not notarised. If macOS refuses to load the
plug-in after downloading, remove the quarantine flag once:

```bash
xattr -cr /Library/Audio/Plug-Ins/VST3/MUSCINAE.vst3
xattr -cr /Library/Audio/Plug-Ins/Components/MUSCINAE.component
```

A standalone app is included for each platform as well (useful for live input and quick tests).

---

## Build from source

Requirements: CMake ≥ 3.22, a C++17 compiler (Visual Studio 2022, Xcode 15+, GCC 11+ / Clang 14+).
JUCE 8.0.15 is fetched automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Muscinae_VST3
# macOS also: --target Muscinae_AU      all platforms: --target Muscinae_Standalone
```

Output: `build/Muscinae_artefacts/Release/VST3/MUSCINAE.vst3`

To use an existing JUCE checkout instead of downloading: `-DMUSCINAE_JUCE_PATH=/path/to/JUCE`.

Linux packages needed: `libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev
libxcomposite-dev libxext-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev`.

### Continuous builds

`.github/workflows/build.yml` builds Windows (x64), macOS (Universal, on `macos-26` Apple Silicon)
and Linux (x64) on every push. Pushing a tag such as `v1.0.0` publishes a GitHub Release with the
three ZIPs attached.

### Tests

```bash
cmake -B build -DMUSCINAE_BUILD_TESTS=ON
cmake --build build --target Muscinae_VST3 MuscinaeTestHost
./build/MuscinaeTestHost_artefacts/Release/MuscinaeTestHost build/Muscinae_artefacts/Release/VST3/MUSCINAE.vst3 renders/
```

The test host loads the real VST3 binary and checks all 32 presets (NaN/Inf, level, CPU, tails), every
engine at 44.1/96/192 kHz with odd block sizes (37, 1024 and 1 sample), that FREEZE stays alive and
evolving, feedback at 100 % with drive on every route, 60 fuzzed parameter sets with per-block
automation, a bit-exact dry-path null test, engine-switch smoothness and state round-trips. It also
writes a WAV of every preset into `renders/`.

Version 1.0.0 additionally passes **pluginval at strictness level 10** (44.1–192 kHz, all block sizes,
including allocation-in-process, thread-safety, editor-stress and Steinberg VST3 validator tests) and
pluginval's real-time-safety check (`--rtcheck`).

---

## Performance (measured, Linux x64, single core, 48 kHz / 512)

| | typical CPU |
|---|---|
| PARTICLE, FRAGMENTS, CHAOS | ~1.1 % |
| MEMORY, HALO, BLOOM | ~1.5–2.0 % |
| CASCADE, SPECTRAL | ~2.5–3 % |

No allocation, locking or file access happens on the audio thread. The plug-in reports zero latency;
the SPECTRAL engine's wet signal carries its own FFT delay (~43 ms at 48 kHz), which is part of its sound.

---

## Project layout

```
Source/
  PluginProcessor.*   audio graph, control blocks, telemetry for the UI, state
  Params.*            all 105 parameters
  Presets.cpp         32 factory presets, user presets, INSPIRATION
  PluginEditor.*      main window
  dsp/                engines and building blocks (header-only)
    Buffers.h         capture memory with anti-alias mip levels, freeze logic
    Grains.h          grain pool + morphable envelopes
    LoopVoice.h       slice player for FRAGMENTS / CHAOS
    Effects.h         pitch shifter, diffuser, FDN reverb, reverse chunker, limiter
    Modulation.h      clock, LFOs, drift, S&H, envelope follower, feedback path
    EnginesGranular.h PARTICLE, BLOOM, CASCADE
    EnginesTime.h     FRAGMENTS, HALO, MEMORY, CHAOS
    EngineSpectral.h  SPECTRAL
  ui/                 look & feel, widgets, visualiser, advanced screen
tests/                offline VST3 test host, UI snapshot tool
docs/MANUAL.md        full user manual
```

See **[docs/MANUAL.md](docs/MANUAL.md)** for the complete guide.

![Advanced screen](docs/screenshot-advanced.png)

---

MUSCINAE · trockenmoos audio plugins · code written with Claude (Anthropic) from concept and testing by trockenmoos.

## Licence

MUSCINAE is free software: you can redistribute it and/or modify it under the terms of the **GNU Affero General Public License, version 3**, as published by the Free Software Foundation. See [LICENSE](LICENSE) for the full text.

The plugin is built with [JUCE](https://juce.com), used here under the AGPLv3 arm of its dual licence, together with the Steinberg VST3 SDK that ships with JUCE. Choosing AGPLv3 is what keeps those licences compatible, and it is why the complete source is published here.

It comes with no warranty.
