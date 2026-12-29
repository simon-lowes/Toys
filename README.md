# TOYS — 23-Plugin Real-Time Audio Suite

[![Build TOYS Audio Plugin Suite](https://github.com/simon-lowes/Toys/actions/workflows/build-plugins.yml/badge.svg)](https://github.com/simon-lowes/Toys/actions/workflows/build-plugins.yml)
![Formats](https://img.shields.io/badge/formats-VST3%20%7C%20AU%20%7C%20CLAP%20%7C%20WASM-d48c38)
![Platforms](https://img.shields.io/badge/platforms-macOS%20Universal%20%7C%20Windows%20x64%20%7C%20Linux%20x64-4a9eff)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![License: AGPL-3.0](https://img.shields.io/badge/license-AGPL--3--0-green)](LICENSE)

An independent, clean-room suite of **23 real-time C++20 creative audio effects** (22 individual processors plus the modular 8-slot **ToyBox Rack**), shipped as:

- **Native DAW Plugins**: Universal **macOS** (`AU` + `VST®3` + `CLAP`), **Windows x64** (`VST3` + `CLAP`), and **Linux x64** (`VST3` + `CLAP`).
- **Browser WebAssembly Studio**: Zero-install 48 kHz **ToyBox Rack** and all 22 individual pedals running inside an `AudioWorklet` (with automatic `ScriptProcessor` fallback), built-in synthesized stems, mic input, file upload, and offline `.wav` bounce.

Every plugin uses manufacturer name `Toys` (`TyAu`), a unique 4-character plugin code, and bundle prefix `com.toysaudio.<slug>`.

---

## Complete 23-Plugin Lineup

| # | Plugin | Code | Archetype & DSP Architecture | Key Creative Features |
|---|--------|------|------------------------------|-----------------------|
| 1 | **Guillotine** | `TyGu` | Five-Circuit Analog Saturator | ADAA waveshaping, continuous **Model Morph**, **Transient Guard**, **Chop** +18 dB boost, **2x/4x polyphase oversampling** |
| 2 | **GlowTube** | `TyGt` | Dual-Stage Vacuum Tube Preamp | Passive interactive tone stack, B+ rail **Power Sag** compression, **Vari-Bias** harmonic asymmetry |
| 3 | **PocketGlow** | `TyPg` | Single-Stage Tube Warmer | 12 kHz inductive **Transformer Air**, loudness-matched **Auto-Trim** |
| 4 | **Gremlin Deluxe** | `TyGd` | Program Limiter & Crunch | Dual-time-constant program envelope, **SubGuard SC** HPF/clean sub blend, linked **SmashGate**, external SC detector |
| 5 | **Gremlin** | `TyGm` | Two-Knob Dynamics Smasher | Insert-ready **Mix**, **SubGuard**, and **Fast/Slow** release trims |
| 6 | **EchoKid** | `TyEk` | Multi-Voice Tape & BBD Echo | 12 delay voicings, dual wow/flutter/drift, 8-tap stereo **Rhythm** mode, **Auto-Duck** (external SC), **Octave Shimmer** |
| 7 | **EchoKid Jr.** | `TyEj` | Compact Analog Echo Pedal | 7 tape/analog voices, one-knob **Duck**, momentary **Dub Hold / Infinite Throw** |
| 8 | **TimeWarp 93** | `TyTw` | Dual Clock-Divided Retro Delay | `1x/2x/4x/8x` clock divider, beat-sliced **Stutter Freeze**, variable mu-law **Bit Grit** companding |
| 9 | **PocketTap** | `TyPt` | Lo-Fi Clock-Halving Delay | **Reverse Freeze** loop playback, organic **VCO Drift** |
| 10 | **PrismGrain** | `TyPr` | Reverse Granular Pitch Shimmer | Dual-voice **Harmonic Cloud** intervals, 3D **Stereo Scatter**, gate/duck dynamics |
| 11 | **UltraPlate** | `TyUp` | Five-Tank Electromechanical Plate | 8-line Walsh-Hadamard FDN + 4 Schroeder diffusers, **Dispersion Chirp**, **Transducer Overtone**, SC Auto-Decay, **Freeze** |
| 12 | **PocketPlate** | `TyPp` | Compact Studio Plate Reverb | **Steel / Gold Foil** tank toggle, combined **Pre-Delay / Duck**, infinite decay |
| 13 | **NebulaBlender** | `TyNb` | Non-Linear Swarm Reverb | 32-tap golden-ratio velvet swarm, 4-zone spectral evolution, **Tuned Resonator**, **Binaural Orbit** |
| 14 | **AlterKid** | `TyAk` | Vocal Pitch & Formant Shifter | Decimated **YIN pitch tracker**, 9-band Bark **formant preservation**, **Scale Lock**, **Twin Harmony** + MIDI input |
| 15 | **WideShift** | `TyWs` | Micro-Pitch Stereo Doubler | Three stereo ADT voicings, **Focus** crossover, orthogonal all-pass **MonoSafe Guard** |
| 16 | **PocketShift** | `TyPs` | One-Knob ADT Stereo Widener | **Bass Focus** low-mono anchor, instant **Mono Audition** toggle |
| 17 | **FreakFilter 1** | `TyF1` | Rhythmic Multi-Pole Analog Filter | True **2/4/6/8-pole** Ladder / Dual Sallen-Key / State-Variable cascades, **Stereo Spread**, external SC env trigger |
| 18 | **FreakFilter 2** | `TyF2` | Dual Serial/Parallel Formant Filter | **A-E-I-O-U Vowel Formant Morph**, **Cross-Filter audio-rate FM**, external SC env trigger |
| 19 | **PhaseQueen** | `TyPq` | Multi-Stage Barberpole Phaser | 2–24 stage analog all-pass chain, endless **Barberpole Shepard sweep**, **Sub Bypass** crossover |
| 20 | **PanBox** | `TyPb` | Rhythmic Psychoacoustic Auto-Panner | Dynamic speed/width triggers, **3D Haas ITD**, **Bass Center Anchor** |
| 21 | **TremoloBox** | `TyTb` | Harmonic & Rhythmic Tube Tremolo | Opto/Bias/Vibro/Gate shapes, **Harmonic Split** tremolo, **Stereo Phase Spread** |
| 22 | **Klang-Q** | `TyKq` | Inductor Air Broadcast Equalizer | Nyquist-decramped 15 kHz air shelf, **Mid / Side / Wide Air** modes, **Dynamic Silk** harshness tamer |
| 23 | **ToyBox Rack** | `TyRk` | 8-Slot Modular Multi-FX Rack | Fixed-bay spin-locked routing, filtered/pitch-shifted **Recycle** loop, **Macro Morph**, **DryMid/WetSide** split, **30 presets** |

---

## DAW Host Integration, Routing & Sidechain

- **Channel Layouts**: Supports `Mono → Mono`, `Mono → Stereo`, and `Stereo → Stereo` processing across hosts.
- **External Sidechain Bus**: Optional stereo `Sidechain` input bus (disabled by default for zero overhead) wired to the dynamics, ducking, auto-decay, and envelope-follower detectors in **Gremlin Deluxe**, **EchoKid**, **UltraPlate**, **FreakFilter 1**, and **FreakFilter 2**.
- **Click-Free Host Bypass**: Dedicated `host_bypass` parameter (`getBypassParameter()` + `processBlockBypassed()`) with a 5 ms smooth crossfade and 16,384-sample latency-aligned dry buffer.
- **Dynamic Plugin Delay Compensation (PDC)**: Live latency reporting via `setLatencySamples(...)` with phase-aligned internal dry paths (**Guillotine** `0 / 6 / 9` samples at `1x / 2x / 4x`, **AlterKid** `~1104` samples @ 48 kHz, **ToyBox Rack** summed dynamically per active chain).
- **Transport Phase-Lock**: Rhythmic modulation engines lock deterministically to host `ppqPosition` (`tickSynced(...)`) with smooth slewing on jumps.
- **Clean Parameter Formatting**: Studio-rounded float string conversions (`withStringFromValueFunction` / `withValueFromStringFunction`) ensure clean DAW readouts and CLAP `param-conversions` roundtrips.

---

## Presets & Patch Sharing

- **250 Factory Presets**: **10 studio presets** for each of the 22 individual plugins (`220` total) plus **30 ToyBox Rack chains** (`250` total).
- **Cross-Platform User Presets (`.toyspreset`)**: Async **Save / Load** buttons in every native plugin editor and the ToyBox Rack store user patches under:
  - **macOS / Linux**: `~/Documents/Toys/Presets/<slug>/*.toyspreset`
  - **Windows**: `Documents\Toys\Presets\<slug>\*.toyspreset`
- **Web Studio JSON Patches**: The **Patch JSON** modal exports and imports both full **ToyBox Rack** states and **Single Toy Pedestal** presets (`"kind": "toys-single-preset"`), automatically switching views and clamping imported values.

---

## Verified DSP & Validator Benchmarks

All metrics below are measured directly by `bash scripts/validate-all.sh build` on Linux x64 (`Release`):

| Check | Result |
|-------|--------|
| **`ctest` / `toys_test_all_dsp`** | **23/23** DSP suites + ToyBox Rack + 6 pro benchmarks passed (`0` failures) |
| Preset integrity | `220 individual + 30 rack = 250 presets verified` |
| **Guillotine** `4x` + ADAA alias suppression @ 3550 Hz | **`99.593 dB`** cleaner than naive |
| **AlterKid** YIN pitch tracker (strong 2nd/3rd harmonics) | **`220.008 Hz`** (target `220 Hz`) |
| **AlterKid** / **Guillotine 4x** PDC latency alignment | `reported=1104, peak=1105` / `reported=9, peak=9` |
| Zipper-free automation across 23/23 plugins | Worst boundary `\|dy\| = 0.0134177` (`Gremlin Deluxe`) |
| PPQ transport phase-lock repeatability (`TremoloBox`) | `rmsDiff = 0.0131774` |
| Multi-threaded **ToyBox Rack** stress | `30410` audio blocks vs `400` UI ops, `maxPeak = 0.512833` |
| **`toys_validate_plugins`** (out-of-process smoke test) | **46/46** binaries OK (`23/23 CLAP`, `23/23 VST3`) |
| **`clap-validator 0.4.1`** | **23/23** `.clap` plugins passed (`0` failures; non-fatal `WARN` on `state-invalid-random` from `clap-juce-extensions`) |
| **Tracktion `pluginval 1.0.4`** (`--strictness-level 5`) | **23/23** `.vst3` bundles passed |

---

## Quick Start — Browser WebAssembly Studio

```bash
bash scripts/build-wasm.sh
node web/serve.mjs
```

Open `http://localhost:8765`, pick a stem (Drum Break, Vocal Formant, Vintage Tine EP, Acid Bassline, Pluck Guitar, Ambient Pad, uploaded WAV/MP3, or live mic), and press **Start Audio**.

---

## Installing Native Plugins

Download a tagged public GA release from **GitHub Releases** (tags such as `v1.0.0`), or build directly from source using the commands below. Extract the archive for your platform and run its installer:

- **macOS (Apple Silicon & Intel Universal)**:
  Open the release `.dmg` and run the `.pkg` installer, or from a local build:
  ```bash
  chmod +x install-macos.sh && ./install-macos.sh
  ```
  Installs AU, VST3, and CLAP plug-ins and refreshes `AudioComponentRegistrar`.
- **Windows x64**:
  Extract the release zip and run `Setup.exe`, or from a local build:
  ```powershell
  .\install-windows.ps1
  ```
  Installs VST3 and CLAP bundles into `Common Files\VST3\Toys` and `Common Files\CLAP\Toys`.
- **Linux x64 (Ubuntu 24.04 or newer)**:
  ```bash
  chmod +x install-linux.sh && ./install-linux.sh
  ```
  Copies VST3 and CLAP bundles into `~/.vst3/Toys` and `~/.clap/Toys`.

---

## Building & Validating From Source

```bash
# 1. Fetch JUCE 9.0.6 and clap-juce-extensions
bash scripts/fetch-deps.sh

# 2. Configure & build all 23 plugins + automated tests (single-compile JUCE optimization)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4

# 3. Run full validation suite (DSP tests, smoke validator, clap-validator, pluginval)
bash scripts/validate-all.sh build
```

---

## Repository Layout

| Path | Description |
|------|-------------|
| `dsp/` | Pure C++20 real-time audio engine (zero heap allocation in `process()`, FTZ/DAZ guard, 17th-order Butterworth polyphase oversampling, ADAA, YIN + Bark formant engine, 8-line FDN tank, 32-tap swarm, 250 factory presets) |
| `plugins/` | Single-compile `toys_juce_shared` static library wrapping JUCE 9.0.6 + `clap-juce-extensions`, hardware-inspired plugin editors, host bypass/PDC/sidechain, and `.toyspreset` disk I/O |
| `wasm/` & `web/` | Strict ES6 Emscripten WebAssembly DSP bridge (`-sINCOMING_MODULE_JS_API`, `-sEXPORT_ES6`) and browser Effect Rack / Single Pedestal Studio |
| `tests/` | Automated C++20 DSP tests & pro benchmarks (`test_all_dsp.cpp`) plus out-of-process Linux plugin validator (`validate_plugins.cpp`) |
| `scripts/` | Dependency fetcher, Wasm build script, end-to-end `validate-all.sh`, and macOS/Windows/Linux plugin installers |
| `.github/workflows/` | Cross-platform GitHub Actions build matrix (macOS Universal, Windows x64, Linux x64, Wasm Studio) and tagged release publishing |

---

## License & Notices

- **Source & Binaries**: Licensed under the **GNU Affero General Public License v3.0** — see [LICENSE](LICENSE).
- **Third-Party SDKs & Fonts**: Full copyright and license notices (JUCE 9.0.6, Steinberg VST 3.8 SDK, `clap-juce-extensions`, CLAP, Apple AudioUnitSDK, and SIL OFL web fonts) are provided in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).
- **Trademarks**: VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc.
