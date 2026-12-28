# TOYS — Reimagined 23-Plugin Audio Suite

A complete, creative reimagining of all **23 Soundtoys 5.5 audio plugins** built from scratch in **real-time C++20**, shipped as:

- **Native DAW Plugins**: Universal **macOS** (`AU` + `VST3` + `CLAP`), **Windows x64** (`VST3` + `CLAP`), and **Linux x64** (`VST3` + `CLAP`)
- **Browser WebAssembly Studio**: Instant **ToyBox Effect Rack** + all 22 individual pedals running at 48 kHz inside an `AudioWorklet` with zero-install preview, synthesized stems, mic input, file upload, and offline `.wav` bounce.

Every plugin uses a playful **TOYS** name, unique 4-character plugin code under manufacturer `Toys` (`TyAu`), and bundle ID `com.toysaudio.<slug>` so all 23 plugins sit cleanly side-by-side alongside official Soundtoys plugins in any DAW.

---

## Complete 23-Plugin Lineup

| # | TOYS Plugin | Code | Reimagines | Highlighted X-MOD Creative Upgrades |
|---|-------------|------|------------|-------------------------------------|
| 1 | **Guillotine** | `TyGu` | Decapitator | Continuous **Model Morph**, **Transient Guard**, **2x/4x polyphase oversampling** |
| 2 | **GlowTube** | `TyGt` | Radiator | B+ rail **Power Sag** compression, **Vari-Bias** harmonic asymmetry |
| 3 | **PocketGlow** | `TyPg` | Little Radiator | 12 kHz inductive **Transformer Air**, loudness-matched **Auto-Trim** |
| 4 | **Gremlin Deluxe** | `TyGd` | Devil-Loc Deluxe | **SubGuard SC** HPF/clean sub blend, linked 80s **SmashGate** |
| 5 | **Gremlin** | `TyGm` | Devil-Loc | Insert-ready **Mix**, **SubGuard**, and **Fast/Slow** release trims |
| 6 | **EchoKid** | `TyEk` | EchoBoy | Envelope **Auto-Duck**, bipolar **Tape Drift / Octave Shimmer** |
| 7 | **EchoKid Jr.** | `TyEj` | EchoBoy Jr. | One-knob **Duck**, momentary **Dub Hold / Infinite Throw** |
| 8 | **TimeWarp 93** | `TyTw` | PrimalTap | Beat-sliced **Stutter Freeze**, variable mu-law **Bit Grit** companding |
| 9 | **PocketTap** | `TyPt` | Little PrimalTap | **Reverse Freeze** loop playback, organic **VCO Drift** |
| 10 | **PrismGrain** | `TyPr` | Crystallizer | Dual-voice **Harmonic Cloud** intervals, 3D **Stereo Scatter** |
| 11 | **UltraPlate** | `TyUp` | SuperPlate | Mechanical **Dispersion Chirp**, **Transducer Overtone**, **Freeze** |
| 12 | **PocketPlate** | `TyPp` | Little Plate | **Steel / Gold Foil** tank toggle, combined **Pre-Delay / Duck** |
| 13 | **NebulaBlender** | `TyNb` | SpaceBlender (v5.5) | **Tuned Swarm Resonator** (root+5th drone), rotating **Binaural Orbit** |
| 14 | **AlterKid** | `TyAk` | Little AlterBoy | True-stereo phase coherence, **Scale Lock**, **Twin Harmony** voice + MIDI input |
| 15 | **WideShift** | `TyWs` | MicroShift | Orthogonal all-pass **MonoSafe Guard** (zero hollow mono cancellation) |
| 16 | **PocketShift** | `TyPs` | Little MicroShift | **Bass Focus** low-mono anchor, **Mono Audition** toggle |
| 17 | **FreakFilter 1** | `TyF1` | FilterFreak | **Ladder / MS-20 Sallen-Key / SEM** circuit selector, **Stereo Spread** |
| 18 | **FreakFilter 2** | `TyF2` | FilterFreak 2 | **A-E-I-O-U Vowel Formant Morph**, **Cross-Filter audio-rate FM** |
| 19 | **PhaseQueen** | `TyPq` | PhaseMistress | Endless **Barberpole Shepard sweep**, **Sub Bypass** crossover |
| 20 | **PanBox** | `TyPb` | PanMan | Psychoacoustic **3D Haas ITD**, **Bass Center Anchor** |
| 21 | **TremoloBox** | `TyTb` | Tremolator | **Brownface Harmonic Split** tremolo, **Stereo Phase Spread** |
| 22 | **Klang-Q** | `TyKq` | Sie-Q | **Mid / Side / Wide Air** modes, **Dynamic Silk** harshness tamer |
| 23 | **ToyBox Rack** | `TyRk` | Effect Rack | 8-slot chainer, filtered/pitch-shifted safe **Recycle** loop, **Macro Morph**, **DryMid/WetSide** split, 30 presets |

---

## Quick Start — Browser WebAssembly Studio

```bash
bash scripts/build-wasm.sh
node web/serve.mjs
```

Open `http://localhost:8765`, pick a stem (Drum Break, Vocal Formant, Vintage Rhodes, Acid Bassline, Pluck Guitar, Ambient Pad, uploaded WAV/MP3, or live mic), and press **Start Audio**.

---

## Installing Native Plugins (For You & Friends)

Grab the prebuilt zip/tarball from **GitHub Actions → Build TOYS Audio Plugin Suite** (or push a tag like `v1.0.0` to create a GitHub Release automatically), extract it, and run the included installer:

- **macOS (Apple Silicon & Intel Universal)**:
  ```bash
  chmod +x install-macos.sh && ./install-macos.sh
  ```
  Automatically removes Gatekeeper quarantine (`xattr -cr`), ad-hoc codesigns for Apple Silicon DAWs, installs AU/VST3/CLAP, and refreshes `AudioComponentRegistrar`.
- **Windows x64**:
  ```powershell
  .\install-windows.ps1
  ```
  Copies VST3 & CLAP bundles into `Common Files\VST3\Toys` and `Common Files\CLAP\Toys`.
- **Linux x64**:
  ```bash
  chmod +x install-linux.sh && ./install-linux.sh
  ```
  Copies VST3 & CLAP bundles into `~/.vst3/Toys` and `~/.clap/Toys`.

---

## Building From Source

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

## Architecture Highlights

- **`dsp/`**: Pure C++20 real-time audio engine (zero heap allocation in `process()`, FTZ/DAZ denormal guard, `RealtimeParamBank` atomic parameter smoothing, exact 17th-order Butterworth polyphase half-band oversampling + ADAA saturation (`AdaaTanh` / `AdaaPentode`), decimated YIN vocal pitch tracking + 9-band residual Bark formant preservation in `AlterKid`, 8-line Walsh-Hadamard FDN + 4 Schroeder diffusers in `UltraPlate` / `PocketPlate`, 32-tap golden-ratio velvet swarm with 4-zone spectral evolution in `NebulaBlender`, dual-drift 8-tap stereo Rhythm delays in `EchoKid`, true 2/4/6/8-pole filter cascades in `FreakFilter 1`, deterministic PPQ transport phase-lock, and spin-locked zero-allocation routing in `ToyBox Rack`).
- **`plugins/`**: Single-compile `toys_juce_shared` static library compiles JUCE 9.0.6 **once** and links all 23 VST3 / AU / CLAP targets via `clap-juce-extensions`. Includes click-free host bypass (`getBypassParameter()`, 5 ms crossfade), dynamic DAW PDC latency reporting (`Guillotine` 2x/4x, `AlterKid`, `ToyBox Rack`), `Mono->Mono` / `Mono->Stereo` / `Stereo->Stereo` layouts + optional stereo `Sidechain` bus, **250 factory presets** (10 per individual plugin + 30 rack), and cross-platform `.toyspreset` user presets (`~/Documents/Toys/Presets/<slug>/`, async `FileChooser`).
- **`wasm/` + `web/`**: Strict ES6 WebAssembly module built with Emscripten (`-sSTRICT`, `-sEXPORT_ES6`, `-sALLOW_MEMORY_GROWTH`) processing contiguous block buffers inside an `AudioWorkletProcessor`, with PPQ transport sync and Single Pedestal JSON preset export/import.
- **`scripts/validate-all.sh`**: End-to-end verification running `ctest` (23 DSP suites + pro benchmarks), `toys_validate_plugins` (46/46 binaries), `clap-validator 0.4.1`, and Tracktion `pluginval 1.0.4` (`--strictness-level 5`).