# TOYS — 23-Plugin Real-Time Audio Suite

[![Build TOYS Audio Plugin Suite](https://github.com/simon-lowes/Toys/actions/workflows/build-plugins.yml/badge.svg)](https://github.com/simon-lowes/Toys/actions/workflows/build-plugins.yml)
![Formats](https://img.shields.io/badge/formats-VST3%20%7C%20AU%20%7C%20CLAP%20%7C%20WASM-d48c38)
![Platforms](https://img.shields.io/badge/platforms-macOS%20Universal%20%7C%20Windows%20x64%20%7C%20Linux%20x64-4a9eff)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![License: AGPL-3.0](https://img.shields.io/badge/license-AGPL--3--0-green)](LICENSE)

An independent, clean-room suite of **23 real-time C++20 creative audio effects** (22 individual processors plus the modular 8-slot **ToyBox Rack**), shipped as:

- **Native DAW Plugins**: Universal **macOS** (`AU` + `VST®3` + `CLAP`), **Windows x64** (`VST3` + `CLAP`), and **Linux x64** (`VST3` + `CLAP`).
- **Browser WebAssembly Studio**: Zero-install 48 kHz **ToyBox Rack** and all 22 individual pedals running inside an `AudioWorklet` (with automatic `ScriptProcessor` fallback), featuring click-free hardware bypass on every single pedal and the rack chain, a live **WebGL2 CRT FFT & stereo oscilloscope analyser**, 3D raytraced hardware controls and 512 px chassis finishes, self-hosted SIL OFL typography, pro-audio mouse gestures, a numbered two-column 22-pedal selector, **37 real-world studio audio sources** (16 isolated singular component sounds + 21 Western, world-percussion & tuned-percussion ensemble loops, seamless 48 kHz crossfaded grooves normalised to −16 LUFS), mic input, file upload, and offline `.wav` bounce.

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
| 11 | **UltraPlate** | `TyUp` | Five-Tank Electromechanical Plate | 8-line Walsh-Hadamard FDN + 4 Schroeder diffusers, **tempo-synced Pre-Delay (`1/64T–1/2`)**, **Dispersion Chirp**, **Transducer Overtone**, SC Auto-Decay, **Freeze** |
| 12 | **PocketPlate** | `TyPp` | Compact Studio Plate Reverb | **Steel / Gold Foil** tank toggle, combined **Pre-Delay / Duck**, **tempo-synced Pre-Delay (`1/64T–1/2`)**, infinite decay |
| 13 | **NebulaBlender** | `TyNb` | Non-Linear Swarm Reverb | 32-tap golden-ratio velvet swarm, **tempo-synced Pre-Delay (`1/64T–1/2`)**, 4-zone spectral evolution, **Tuned Resonator**, **Binaural Orbit** |
| 14 | **AlterKid** | `TyAk` | Vocal Pitch & Formant Shifter | Sample-rate-adaptive (~16 kHz) hop-amortised **YIN pitch tracker**, 9-band Bark **formant preservation**, **Scale Lock**, **Twin Harmony** + MIDI input |
| 15 | **WideShift** | `TyWs` | Micro-Pitch Stereo Doubler | Three stereo ADT voicings, **Focus** crossover, orthogonal all-pass **MonoSafe Guard** |
| 16 | **PocketShift** | `TyPs` | One-Knob ADT Stereo Widener | **Bass Focus** low-mono anchor, instant **Mono Audition** toggle |
| 17 | **FreakFilter 1** | `TyF1` | Rhythmic Multi-Pole Analog Filter | True **2/4/6/8-pole** Ladder / Dual Sallen-Key / State-Variable cascades, **Stereo Spread**, external SC env trigger |
| 18 | **FreakFilter 2** | `TyF2` | Dual Serial/Parallel Formant Filter | **A-E-I-O-U Vowel Formant Morph**, **Cross-Filter audio-rate FM**, external SC env trigger |
| 19 | **PhaseQueen** | `TyPq` | Multi-Stage Barberpole Phaser | 2–24 stage analog all-pass chain, endless **Barberpole Shepard sweep**, **Sub Bypass** crossover |
| 20 | **PanBox** | `TyPb` | Rhythmic Psychoacoustic Auto-Panner | Dynamic speed/width triggers, **3D Haas ITD**, **Bass Center Anchor** |
| 21 | **TremoloBox** | `TyTb` | Harmonic & Rhythmic Tube Tremolo | Opto/Bias/Vibro/Gate shapes, **Harmonic Split** tremolo, **Stereo Phase Spread** |
| 22 | **Klang-Q** | `TyKq` | Inductor Air Broadcast Equalizer | Nyquist-decramped 15 kHz air shelf, **Mid / Side / Wide Air** modes, **Dynamic Silk** harshness tamer |
| 23 | **ToyBox Rack** | `TyRk` | 8-Slot Modular Multi-FX Rack | Lazy per-slot allocation & lock-free swap routing, filtered/pitch-shifted **Recycle** loop, **Macro Morph**, **DryMid/WetSide** split, **30 presets** |

---

## DAW Host Integration, Routing & Sidechain

- **Channel Layouts**: Supports `Mono → Mono`, `Mono → Stereo`, and `Stereo → Stereo` processing across hosts.
- **External Sidechain Bus**: Optional stereo `Sidechain` input bus (disabled by default for zero overhead) wired to the dynamics, ducking, auto-decay, and envelope-follower detectors in **Gremlin Deluxe**, **EchoKid**, **UltraPlate**, **FreakFilter 1**, and **FreakFilter 2**.
- **Click-Free Host Bypass**: Dedicated `host_bypass` parameter (`getBypassParameter()` + `processBlockBypassed()`) with a 5 ms smooth crossfade and 16,384-sample latency-aligned dry buffer.
- **Dynamic Plugin Delay Compensation (PDC)**: Message-thread-safe `20 Hz` `setLatencySamples(...)` PDC synchronisation (never called on the audio thread) with phase-aligned internal dry paths (**Guillotine** `0 / 6 / 9` samples at `1x / 2x / 4x`, **AlterKid** `~1104` samples @ 48 kHz, **ToyBox Rack** summed dynamically per active chain).
- **Transport Phase-Lock**: Rhythmic modulation engines lock deterministically to host `ppqPosition` (`tickSynced(...)`) with smooth slewing on jumps.
- **Clean Parameter Formatting**: Studio-rounded float string conversions (`withStringFromValueFunction` / `withValueFromStringFunction`) ensure clean DAW readouts and CLAP `param-conversions` roundtrips.
- **Pro-Audio Mouse & Control Suite**: Scroll-wheel everywhere with trackpad detent accumulation, `Shift` + drag/wheel fine-tuning, double-click / middle-click / `Alt`-click default reset, and right-click context menus with **Enter Exact Value**, musical tempo divisions, **Copy/Paste Value**, and **Lock Parameter** across preset switches.
- **Opt-In Diagnostic & Crash Telemetry**: Optional header **Report** overlay with `~/` home-path scrubbing and **Copy Diagnostics** preview plus a module-scoped crash handler. Disabled by default (`TOYS_REPORT_SERVER=""` and `TOYS_AUTO_CRASH_REPORT=0`) in plain source builds so forks never phone home.

---

## Presets & Patch Sharing

- **250 Factory Presets**: **10 studio presets** for each of the 22 individual plugins (`220` total) plus **30 ToyBox Rack chains** (`250` total).
- **Cross-Platform User Presets (`.toyspreset`)**: Async **Save / Load** buttons in every native plugin editor and the ToyBox Rack store user patches under:
  - **macOS / Linux**: `~/Documents/Toys/Presets/<slug>/*.toyspreset`
  - **Windows**: `Documents\Toys\Presets\<slug>\*.toyspreset`
- **Web Studio JSON Patches**: The **Patch JSON** modal exports and imports both full **ToyBox Rack** states and **Single Toy Pedestal** presets (`"kind": "toys-single-preset"`), automatically switching views and clamping imported values.

---

## Verified DSP & Validator Benchmarks

All metrics below are measured in `Release` builds (`v1.0.0-beta build 24`) across Linux x64 (`bash scripts/validate-all.sh build`), Windows x64, and macOS Universal:

| Check | Result |
|-------|--------|
| **`ctest` (`AllDspProcessors` + `Telemetry`)** | **23/23** DSP suites + **ToyBox Rack** + real-time safety/CPU/RAM gates across `11.025–192 kHz` (`0` failures) |
| **Audio-thread heap allocations (`operator new/delete` hook)** | **`0` allocations** across all 23 processors + 8-slot heavy **ToyBox Rack** |
| **`4× ToyBox Rack @ 96 kHz` footprint & `prepare()`** | **`35.72 MB` RAM** (`~70×` reduction), **`15.45 ms`** on 2.0 GHz Xeon (`7.50 ms` on Apple Silicon) |
| **`AlterKid` real-time CPU & P99 spike (`48 kHz / 64-sample`)** | **`4.83%` avg / `9.01%` P99** (`120.1 µs`, `1.38×` `p95/med`) on Xeon (`3.43%` avg / `8.40%` P99 on Apple Silicon); YIN **`220.014 Hz`** (target `220 Hz`) |
| **`NebulaBlender` 32-tap swarm CPU & P99 spike** | **`7.29%` avg / `11.60%` P99** (`154.7 µs`, `1.27×` `p95/med`) on Xeon (`4.28%` avg on Apple Silicon) |
| **Silence / denormal tail sweep (`23 × 200` blocks)** | **`163.2 ms`** (`< 2,000 ms` gate) |
| **Preset & discrete restore integrity** | `220 individual + 30 rack = 250 presets verified` (with normalized discrete parameter snapping) |
| **Guillotine `4x` + ADAA alias suppression @ 3550 Hz** | **`99.593 dB`** cleaner than naive |
| **PDC latency alignment (`AlterKid` / `Guillotine 4x`)** | `reported=1104, peak=1105` / `reported=9, peak=9` |
| **Zipper-free automation & PPQ phase-lock** | Worst boundary `\|dy\| = 0.0134177` (`Gremlin Deluxe`); `TremoloBox` `rmsDiff = 0.0131774` |
| **Apple `auval -v` (macOS Universal `arm64` + `x86_64`)** | **23/23** `.component` Audio Units passed |
| **Tracktion `pluginval 1.0.4` (`--strictness-level 8`)** | **23/23** `.vst3` bundles passed on **Linux x64** and **23/23** on **Windows x64** |
| **`clap-validator 0.4.1`** | **23/23** `.clap` plugins passed (`0` failures, incl. `ToyBox Rack` binary state reproducibility) |
| **`toys_validate_plugins` (out-of-process smoke test)** | **46/46** binaries OK (`23/23 CLAP`, `23/23 VST3`) |
| **WebAssembly Studio E2E (`verify-web-audio.mjs`)** | **37/37** headless Chromium checks passed (`0` console/page errors, `22/22` unclipped pedals, `0` UI layout/knob jitter, live loop playback) |

---

## Quick Start — Browser WebAssembly Studio

```bash
bash scripts/build-wasm.sh
node web/serve.mjs
```

Open `http://localhost:8765`, pick any of the **21 real-world Western & world studio loops** (Western drums/breaks/brushes/congas, West African djembe, Brazilian samba, Middle Eastern darbuka, Indian tabla, marimba, kalimba, Balinese gamelan, steel handpan, vibraphone, acoustic & flamenco guitar, Rhodes & upright bass, koto/guzheng, 303 bass, chamber strings/brass, soul vocal — or an uploaded audio file / live mic), and press **Start Audio**.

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

# 3. Run full validation suite (DSP/RT tests, smoke validator, auval on macOS, clap-validator, pluginval strictness 8)
bash scripts/validate-all.sh build
```

---

## Repository Layout

| Path | Description |
|------|-------------|
| `dsp/` | Pure C++20 real-time audio engine (zero heap allocation in `process()`, FTZ/DAZ guard, lazy per-slot rack allocation, hop-amortised ~16 kHz YIN + Bark formant engine, 17th-order Butterworth polyphase oversampling, ADAA, 8-line FDN tank, 32-tap swarm, 250 factory presets) |
| `plugins/` | Single-compile `toys_juce_shared` static library wrapping JUCE 9.0.6 + `clap-juce-extensions`, hardware-inspired plugin editors, host bypass/PDC/sidechain, pro-audio mouse suite, `.toyspreset` disk I/O, and opt-in report/crash telemetry |
| `wasm/` & `web/` | Strict ES6 Emscripten WebAssembly DSP bridge (`-sINCOMING_MODULE_JS_API`, `-sEXPORT_ES6`), browser Effect Rack / 22-Pedal Studio with WebGL2 CRT analyser, 3D hardware assets, and 21 `48 kHz` Western & world audio loops |
| `packaging/` | macOS `.pkg`/`.dmg` build scripts, Windows Inno Setup `.iss`, offline `user-guide.html`, and combined third-party licences |
| `server/reports/` | Zero-dependency Node 22 diagnostic and crash `report-relay` service |
| `tests/` | Automated C++20 DSP, real-time safety/CPU/RAM, and telemetry tests (`test_all_dsp.cpp`) plus out-of-process plugin validator (`validate_plugins.cpp`) |
| `scripts/` | Dependency fetcher, Wasm build script, end-to-end `validate-all.sh`, Web Studio E2E check, and macOS/Windows/Linux plugin installers |
| `.github/workflows/` | Cross-platform GitHub Actions build matrix (macOS Universal + `auval`, Windows x64 + `pluginval`, Linux x64 + `clap-validator`/`pluginval`, Wasm Studio) and tagged release publishing |

---

## License & Notices

- **Source & Binaries**: Licensed under the **GNU Affero General Public License v3.0** — see [LICENSE](LICENSE).
- **Third-Party SDKs & Fonts**: Full copyright and license notices (JUCE 9.0.6, Steinberg VST 3.8 SDK, `clap-juce-extensions`, CLAP, Apple AudioUnitSDK, and SIL OFL web fonts) are provided in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).
- **Trademarks**: VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc.
