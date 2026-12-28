# TOYS v1 UI Audit & Wave 2 Architecture Blueprint

**Scope:** Candid source-level audit of the current TOYS WebAssembly Browser Studio (`web/`) and Native JUCE 9.0.6 editors (`plugins/shared/`), exact Wasm & C++ data contracts (zero DSP breakage), and a strictly disjoint Wave 2 implementation split for parallel swarm authors.

**Audited Files:**
- Web: [index.html](file:///home/antigravity/simon-lowes/Toys/web/index.html), [tokens.css](file:///home/antigravity/simon-lowes/Toys/web/styles/tokens.css), [studio.css](file:///home/antigravity/simon-lowes/Toys/web/styles/studio.css), [main.js](file:///home/antigravity/simon-lowes/Toys/web/src/main.js), [visualizer.js](file:///home/antigravity/simon-lowes/Toys/web/src/visualizer.js), [audio-engine.js](file:///home/antigravity/simon-lowes/Toys/web/src/audio-engine.js), [worklet-processor.js](file:///home/antigravity/simon-lowes/Toys/web/src/worklet-processor.js), [serve.mjs](file:///home/antigravity/simon-lowes/Toys/web/serve.mjs)
- Wasm Bridge: [toys_wasm_bridge.cpp](file:///home/antigravity/simon-lowes/Toys/wasm/toys_wasm_bridge.cpp), [exported_funcs.txt](file:///home/antigravity/simon-lowes/Toys/wasm/exported_funcs.txt), [build-wasm.sh](file:///home/antigravity/simon-lowes/Toys/scripts/build-wasm.sh)
- Native JUCE: [ToysLookAndFeel.h](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysLookAndFeel.h), [ToysLookAndFeel.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysLookAndFeel.cpp), [ToysPluginEditor.h](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginEditor.h), [ToysPluginEditor.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginEditor.cpp), [ToyBoxRackEditor.h](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToyBoxRackEditor.h), [ToyBoxRackEditor.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToyBoxRackEditor.cpp), [ToysPluginProcessor.h](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginProcessor.h), [ToysPluginProcessor.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginProcessor.cpp), [ToysJucePrecompiled.cmake](file:///home/antigravity/simon-lowes/Toys/plugins/cmake/ToysJucePrecompiled.cmake)
- DSP Contracts: [ToyTypes.h](file:///home/antigravity/simon-lowes/Toys/dsp/include/toys/ToyTypes.h), [ToyBoxRackProcessor.h](file:///home/antigravity/simon-lowes/Toys/dsp/include/toys/ToyBoxRackProcessor.h), [DspPrimitives.h](file:///home/antigravity/simon-lowes/Toys/dsp/include/toys/DspPrimitives.h), [ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp), [ToyBoxRack.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyBoxRack.cpp), and processor telemetry (`SaturationToys.cpp`, `DelayToys.cpp`, `ReverbToys.cpp`, `PitchWidthToys.cpp`, `ModFilterToys.cpp`, `EqToys.cpp`).

> **Core Invariant:** Every Wave 2 UI upgrade binds cleanly to the existing Wasm exports and JUCE `ToysPluginProcessor` / `APVTS` / `MeterSnapshot` contracts. **No edits to `dsp/` or `wasm/` are required**, and no audio DSP rebuild is triggered for the Web or JUCE UI overhaul.

---

## 1. Candid Gap Analysis — Why v1 Looks "Just OK"

The v1 DSP and architecture are strong, and the palette already avoids purple-on-dark tropes (`#131416` gunmetal, `#d95d39` burnt vermilion, `#d48c38` brass amber, `#f2eee6` ivory in [tokens.css](file:///home/antigravity/simon-lowes/Toys/web/styles/tokens.css#L5-L25)). However, the rendered UI reads like a developer test harness rather than a flagship studio suite for five structural reasons:

### 1.1 Flat Horizontal Range Sliders Instead of Rotary Hardware Encoders (Web)
- **What v1 does:** [`createParamControl`](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L75-L147) emits a plain `<input type="range">` styled as a pill track ([studio.css](file:///home/antigravity/simon-lowes/Toys/web/styles/studio.css#L534-L618)) for **every** continuous parameter across all 22 processors, all 11 rack globals, and all slot mix controls. Booleans use a flat pill `<input type="checkbox" switch>` ([main.js](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L81-L97)), and choices use a bare `<select>`.
- **Why it feels generic:**
  - Zero rotary knob geometry, depth shading, pointer caps, knurling/fluting, or tick-mark scales.
  - **No bipolar center-zero arc** even though 16+ parameters span symmetric ranges around 0 (`Tone`, `Model Morph`, `Transient Guard`, `Groove`, `Feel`, `Drift / Shimmer`, `Gate / Duck`, `Tilt EQ`, `Spectral Evo`, `Pitch`, `Formant`, `Depth`, `Resonance` on PhaseQueen, `Offset`, `Low`/`Mid`/`High` on Klang-Q, `Recycle Shift`, `Stereo Spread`).
  - **Missing tactile interaction physics:** no vertical drag (~200px full sweep), no `Shift`+drag 5× fine-tune, no double-click / `Alt`+click reset to `spec.def`, no scroll-wheel increment, and no live modulation indicator arc.
  - **Missing hardware switches & stepped selectors:** high-drama controls like `Punish`, `Freeze`, `Dub Hold`, `Reverse`, and `Mono Audition` feel identical to utility settings rather than glowing mechanical pushbuttons or bat-handle toggle switches with jewel pilot lamps. `Style` (A/E/N/T/P), `Plate Model`, and `Ch. Mode` should feel like rotary detent selectors or latched pushbutton banks, not browser dropdowns.
  - **Missing initial `aria-valuetext`:** [`main.js`](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L138-L144) only sets `aria-valuetext` on `input`, not on initial render.

### 1.2 Uniform Cards Instead of Distinct Per-Plugin Hardware Faceplates & VU/LED Meters
- **What v1 does:** [`renderPedestalFaceplate`](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L364-L434) renders every single plugin — from 4-param `PocketShift` to 17-param `FreakFilter 2` — into the exact same two stacked rectangles (`param-section` + `xmod-section`) with `grid-template-columns: repeat(auto-fill, minmax(170px, 1fr))` ([studio.css](file:///home/antigravity/simon-lowes/Toys/web/styles/studio.css#L499-L503)).
- **Hidden visual bug (brushed texture clobbered):** [`main.js`](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L186) and [`main.js`](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L366) write inline `element.style.background = linear-gradient(...)`, which **completely overwrites** the repeating-linear-gradient brushed-metal hairline texture defined in [`.brushed`](file:///home/antigravity/simon-lowes/Toys/web/styles/studio.css#L27-L40).
- **Why meters look flat:** Slot meters are 64×8px flat CSS `div` bars ([studio.css](file:///home/antigravity/simon-lowes/Toys/web/styles/studio.css#L306-L320)) with `width: ${lv*100}%` and no dB markings, no segmentation, no amber/red peak zones, and no peak-hold LED. Neither the Web Studio nor JUCE has a warm illuminated analog ballistic VU meter or dedicated gain-reduction (GR) needle/LED ladder.
- **No silhouette diversity:** Saturation, Echo, Plate/Space, Pitch/Width, Mod/Filter, and Broadcast EQ all share identical typographic weight, flat header bars, and zero silkscreen grouping lines, badges, screws, or hero centerpiece widgets.

### 1.3 Tiny Passive 76px Scope Instead of Interactive Direct-Manipulation Displays
- **What v1 does:** [index.html](file:///home/antigravity/simon-lowes/Toys/web/index.html#L66-L72) places a single `<canvas id="studio-scope" width="640" height="76">` inside the transport bar, styled to `height: 76px` ([studio.css](file:///home/antigravity/simon-lowes/Toys/web/styles/studio.css#L211-L215)). [StudioVisualizer](file:///home/antigravity/simon-lowes/Toys/web/src/visualizer.js#L1-L113) draws a raw 32-point polyline with a single center line, 4 unsegmented 10px flat bars (`IL`, `IR`, `OL`, `OR`), and muted 10px text `CORR +1.00 | GR 0.0 dB`.
- **What is missing:**
  - **Zero interactivity:** no pointer events, no hover tooltips, no draggable nodes, no XY pad. Every DSP processor already computes rich domain-specific curves in `vizCurve[32]`, yet the user can only stare at a tiny 76px ribbon.
  - **No HiDPI (`devicePixelRatio`) scaling or `ResizeObserver`:** the hard-coded 640×76 backing buffer looks blurry on Retina/HiDPI displays and stretches horizontally on wide viewports.
  - **No domain graticules or playheads:** EQ plots lack Hz / dB axes; echo timelines lack beat subdivisions; transfer curves lack the 1:1 linear diagonal reference; `modValue` and `auxValue` telemetry fields (LFO phase, orbit phase, grain phase, detected vocal Hz, gate gain, recycle amount) are **completely ignored** by v1's visualizer (`m[10]` and `m[11]` are never read in [visualizer.js](file:///home/antigravity/simon-lowes/Toys/web/src/visualizer.js#L33-L88)!).
  - **No idle throttle:** `requestAnimationFrame(draw)` runs continuously at 60–120 fps even when stopped and meters are zero.

### 1.4 Collapsed Text Rows in ToyBox Rack Instead of Mounted 19-Inch Hardware Modules
- **What v1 does (Web & JUCE):** Only a single slot (`expandedSlot = 0` in [main.js](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L47) and [ToyBoxRackEditor.h](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToyBoxRackEditor.h#L45)) is open at any time. Every other module collapses into a thin text row (`[1] EchoKid // Reimagines EchoBoy [meter] [mix] [ON] [S] [▲] [▼] [Edit] [×]`).
- **What is missing:**
  - No 19-inch studio rack enclosure: no walnut wood or anodized aluminum side cheeks, no vertical punched rack rails, no mounting ears or hex/slotted chassis screws, no recessed shadow trough between stacked U-height units, no vertical signal-flow cabling/LED indicators.
  - Collapsed strips expose **zero** DSP parameters (only `Mix` and bypass/solo). You cannot scan or tweak a chain like a real Soundtoys Effect Rack where every mounted unit retains its signature faceplate, mini knobs, switches, and live meter at a glance.
  - The Global Bus & Conditioned Recycle Loop sits at the bottom as a flat auto-fill grid ([index.html](file:///home/antigravity/simon-lowes/Toys/web/index.html#L97-L103), [main.js](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L149-L164)) instead of a 19-inch master console unit with stereo VU meters and an interactive Macro Morph × Recycle XY dub pad.
  - **No drag-and-drop reordering** (only tiny `▲` / `▼` arrows).

### 1.5 Basic Uniform Grids & Layout Bugs in Native JUCE (`plugins/shared/`)
- **[ToysLookAndFeel.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysLookAndFeel.cpp#L50-L122):**
  - `drawRotarySlider` draws one identical flat dark-grey circle with a thick white bar for every knob in every plugin — no tick/detent scale, no bipolar center-origin arc (12 o'clock zero), no knob archetype variation (Bakelite skirt, fluted Siemens broadcast, brushed collet, chicken-head pointer), and no recessed metallic collar.
  - `drawToggleButton` draws a plain rounded pill with a tiny dot — no mechanical illuminated pushbutton (`Punish` / `Freeze`) or bat-handle toggle switch.
- **[ToysPluginEditor.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginEditor.cpp#L202-L251):**
  - Fixed 78px passive scope strip (`scopeRect_ = {18, 68, w - 36, 78}`), zero mouse interaction, unsegmented 10px `fillRect` bars (`L171-L185`), ignores `modValue`/`auxValue`.
  - `layoutGrid` ([L223-L251](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginEditor.cpp#L223-L251)) puts all core controls into one uniform equal-width row/double-row grid with no hero control sizing, no max-diameter cap on resize (knobs bloat awkwardly at 1280×820), no custom `setDoubleClickReturnValue(true, p.defaultVal)`, and no `juce::TooltipWindow`.
  - `abButton_` toggles text between `"State: A"` / `"State: B"` with no visual dual A/B indicator LEDs, and A/B recall does not refresh `presetBox_` selection.
- **[ToyBoxRackEditor.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToyBoxRackEditor.cpp#L140-L404):**
  - **Hard-coded horizontal overflow math:** `mX = 244.0f` ([L181](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToyBoxRackEditor.cpp#L181)) and `mixSlider.setBounds(326, 11, juce::jmax(60, w - 604), 20)` ([L198](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToyBoxRackEditor.cpp#L198)) crowd tightly near the 820px min width (`w - 604 = 216`, squeezing right up to `bypassBtn` at `w - 268`).
  - **Missing skew & units on rack slot sliders:** `SlotCardComponent` calls `mp.sld->setRange(ps.minVal, ps.maxVal, step)` ([L142](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToyBoxRackEditor.cpp#L142)) without calling `setSkewFactor(ps.skew)` or `setTextValueSuffix(ps.unit)` — unlike `ToysPluginProcessor::createLayout` and `ToysPluginEditor`.
  - **Destructive `rebuildSlotCards()` on every resize:** [`ToyBoxRackEditor::resized()`](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToyBoxRackEditor.cpp#L403) calls `rebuildSlotCards()`, destroying and recreating every `SlotCardComponent` child on every pixel of window drag!

### 1.6 Additional Source-Level Bugs & Gaps Caught During Audit
1. **Double-mutation bug in Web `ScriptProcessorNode` fallback mode** ([main.js](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L509-L569) + [audio-engine.js](file:///home/antigravity/simon-lowes/Toys/web/src/audio-engine.js#L214-L220)): When `!engine.worklet && engine.mainWasm`, `main.js` calls `engine.send(...)` (which already executes `applyMainMessage()` synchronously on `mainWasm`), **and then** calls `engine.mainWasm._toys_rack_load_preset` / `_toys_rack_add_slot` / `_toys_rack_clear_slots` / `_toys_rack_set_state_json` a second time. In fallback mode, clicking **+ Add Toy** inserts **two** slots instead of one.
2. **Missing `skew` and `isStepped` in `toys_get_catalog_json()`** ([toys_wasm_bridge.cpp](file:///home/antigravity/simon-lowes/Toys/wasm/toys_wasm_bridge.cpp#L242-L250)): `ParamSpec::skew` and `ParamSpec::isStepped` are omitted from the Wasm JSON bridge. Web Wave 2 controls MUST apply the exact local skew lookup table in Section 2.5 to match native JUCE knob curves without modifying `wasm/`.
3. **One-way BPM sync in Web Studio** ([main.js](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L157-L160) vs [L483](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L483)): Changing Rack Global idx `3` (`Manual BPM`) updates `bpmInput`, but editing `bpmInput` does NOT push `{ type: 'rackGlobal', idx: 3, val }` back to the rack.
4. **Silently dropped `importResult` message** ([worklet-processor.js](file:///home/antigravity/simon-lowes/Toys/web/src/worklet-processor.js#L112) vs [audio-engine.js](file:///home/antigravity/simon-lowes/Toys/web/src/audio-engine.js#L55-L62)): `worklet-processor.js` emits `{ type: 'importResult', ok: Boolean(ok) }`, which `audio-engine.js` ignores; invalid rack state JSON still displays `"Patch imported!"` in [`main.js`](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L570).
5. **No `toys_rack_set_slot_param` / `singleParam` state echo + `innerHTML` hygiene:** [`main.js`](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L197) and [`L341`](file:///home/antigravity/simon-lowes/Toys/web/src/main.js#L341) interpolate catalog strings via `innerHTML` (safe while read-only, better replaced with `textContent` for future user presets).
6. **Unused dead atomics in JUCE processor** ([ToysPluginProcessor.h](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginProcessor.h#L65)): `lastInL_`, `lastInR_`, `lastOutL_`, `lastOutR_` are declared and never written/read.
7. **Single-compile JUCE CMake constraint** ([ToysJucePrecompiled.cmake](file:///home/antigravity/simon-lowes/Toys/plugins/cmake/ToysJucePrecompiled.cmake#L49-L54)): `toys_juce_shared` explicitly lists only `ToysPluginProcessor.cpp`, `ToysLookAndFeel.cpp`, `ToysPluginEditor.cpp`, and `ToyBoxRackEditor.cpp`. New Wave 2 JUCE widgets/faceplates should be **header-only `.h` files inside `plugins/shared/`** so CMake does not need modification.
8. **Copy precision (`22` vs `23`):** [index.html](file:///home/antigravity/simon-lowes/Toys/web/index.html#L106-L108) refers to "All 22 TOYS plugins" (accurate for individual plugins excluding `ToyBox Rack`), while header says `23`. Clarify in Single Toy Pedestal as `22 Processors (+ ToyBox Rack)`.
9. **Rack `slot` levels populated even in Single mode:** [`toys_get_meters`](file:///home/antigravity/simon-lowes/Toys/wasm/toys_wasm_bridge.cpp#L213-L215) always reads `outFloats52[44..51]` from `gRack->getSlotLevel(s)` regardless of `modeSingle`. UI should ignore slot bars when `modeSingle === true`.

---

## 2. Exact Verified Data Contracts (No DSP Changes Required)

### 2.1 Wasm Exported C ABI ([exported_funcs.txt](file:///home/antigravity/simon-lowes/Toys/wasm/exported_funcs.txt), [toys_wasm_bridge.cpp](file:///home/antigravity/simon-lowes/Toys/wasm/toys_wasm_bridge.cpp))
24 DSP exports + `_malloc` / `_free`:
- Lifecycle: `_toys_init(double sampleRate, int maxBlockSize)`, `_toys_reset()`
- Rack globals & slots: `_toys_rack_set_global(int idx, float val)`, `_toys_rack_get_global(int idx) -> float`, `_toys_rack_get_slot_count() -> int`, `_toys_rack_add_slot(int toyId) -> int (0|1)`, `_toys_rack_remove_slot(int slotIdx)`, `_toys_rack_clear_slots()`, `_toys_rack_move_slot(int fromIdx, int toIdx) -> int (0|1)`, `_toys_rack_set_slot_bypass(int slotIdx, int bypassed)`, `_toys_rack_set_slot_solo(int slotIdx, int solo)`, `_toys_rack_set_slot_mix(int slotIdx, float mix01)`, `_toys_rack_set_slot_param(int slotIdx, int paramIdx, float val)`, `_toys_rack_load_preset(int presetIdx)`
- Rack JSON state: `_toys_rack_get_state_json() -> const char*`, `_toys_rack_set_state_json(const char* json) -> int (0|1)`
- Single pedestal: `_toys_single_select(int toyId)` (note: recreates processor & resets params to defaults), `_toys_single_set_param(int paramIdx, float val)`, `_toys_single_load_preset(int presetIdx)`
- Audio processing (contiguous blocks): `_toys_rack_process(float* bufL, float* bufR, int n, double bpm, int midiNote)`, `_toys_single_process(float* bufL, float* bufR, int n, double bpm, int midiNote)`
- Metadata & telemetry: `_toys_get_meters(int modeSingle, float* outFloats52)`, `_toys_get_catalog_json() -> const char*`, `_toys_get_rack_presets_json() -> const char*`

### 2.2 `toys_get_catalog_json()` Schema
Returns a JSON array of **23 objects** (ids `0..21` individual processors, id `22` `toyboxrack`):
```ts
type ToyCatalogEntry = {
  id: number;            // 0..22 (ToyId enum)
  name: string;          // e.g. "Guillotine"
  slug: string;          // e.g. "guillotine"
  code: string;          // 4-char AU/VST3 code e.g. "TyGu"
  category: string;      // e.g. "Saturation & Dynamics"
  categoryId: number;    // 0=Saturation, 1=Delay, 2=Reverb, 3=PitchWidth, 4=ModFilter, 5=Eq, 6=Rack
  lineage: string;       // e.g. "Reimagines Decapitator"
  tagline: string;
  upgrade: string;       // X-MOD upgrade note
  accent: string;        // "#rrggbb"
  panel: string;         // "#rrggbb" (bottom gradient color)
  panelAlt: string;      // "#rrggbb" (top gradient color)
  params: Array<{
    id: string;          // Stable APVTS/param slug
    name: string;
    unit: string;        // "" | "Hz" | "dB" | "ms" | "s" | "st" | "ct" | "BPM"
    kind: 0 | 1 | 2;     // 0=Float, 1=Choice, 2=Bool
    min: number;
    max: number;
    def: number;
    step: number;        // 0 for continuous float
    xmod: boolean;       // true for creative X-MOD upgrade controls
    choices: string[];   // non-empty when kind === 1
    // NOTE: `skew` and `isStepped` are NOT currently emitted by toys_wasm_bridge.cpp!
  }>;
  presets: Array<{
    name: string;
    category: string;
    values: number[];    // Ordered identically to params[]
  }>;
};
```

### 2.3 `toys_get_rack_presets_json()` & `toys_rack_get_state_json()` Schemas
- **Rack Presets** (26 presets in [ToyBoxRack.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyBoxRack.cpp#L430-L551)):
  ```ts
  type RackPresetSummary = { index: number; name: string; category: string; slots: number[]; /* ToyId ints */ };
  ```
- **Rack State JSON** ([ToyBoxRack.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyBoxRack.cpp#L581-L609)):
  ```ts
  type RackState = {
    globals: [
      number, // [0] input (-24..24 dB, def 0)
      number, // [1] output (-24..24 dB, def 0)
      number, // [2] mix (0..1, def 1)
      number, // [3] bpm (40..240 BPM, def 120)
      number, // [4] hosttempo (0|1, def 1)
      number, // [5] recycle (0..0.96, def 0, xmod)
      number, // [6] reclc (20..1500 Hz, def 140, skew 0.5, xmod)
      number, // [7] rechc (800..18000 Hz, def 6500, skew 0.45, xmod)
      number, // [8] recshift (-12..12 st, def 0, xmod)
      number, // [9] macro (0..1, def 0.5, xmod)
      number, // [10] parallel (0..1, def 0, xmod)
    ];
    slots: Array<{
      toy: string;       // slug matching catalog[i].slug
      bypass: boolean;
      solo: boolean;
      mix: number;       // 0..1
      params: number[];  // ordered matching catalogBySlug.get(toy).params
    }>; // max 8 slots (kMaxRackSlots = 8)
  };
  ```

### 2.4 `toys_get_meters(modeSingle, float[52])` & Per-Plugin Telemetry Matrix
Populated at ~30 fps by `worklet-processor.js` (every 12 × 128-sample blocks) or every 3 × 512-sample blocks in `ScriptProcessorNode` fallback. Peak decay in [`MeterTracker::finish()`](file:///home/antigravity/simon-lowes/Toys/dsp/include/toys/DspPrimitives.h#L612-L627) retains `max(blockPeak, prev * 0.7f)`; RMS values are raw block RMS (UI VU meters must apply ballistic integration ~300 ms rise/fall!).

| Float Index | `MeterSnapshot` Field | Range / Units | Notes |
|---|---|---|---|
| `0`, `1` | `inPeakL`, `inPeakR` | `0..~1+` linear | Block peak w/ `0.7` hold factor per block |
| `2`, `3` | `outPeakL`, `outPeakR` | `0..~1+` linear | Block peak w/ `0.7` hold factor per block |
| `4`, `5` | `inRmsL`, `inRmsR` | `0..~1+` linear | Raw block RMS (feed analog VU ballistics) |
| `6`, `7` | `outRmsL`, `outRmsR` | `0..~1+` linear | Raw block RMS (feed analog VU ballistics) |
| `8` | `gainReductionDb` | `>= 0` dB | Repurposed per toy (see table below!) |
| `9` | `correlation` | `-1..+1` | Stereo L/R phase correlation (`+1` when silent) |
| `10` | `modValue` | `0..1` | Live LFO/orbit/phase/macro telemetry |
| `11` | `auxValue` | varies | Domain-specific readout (Hz, shape, scatter, gate, etc.) |
| `12..43` | `vizCurve[32]` | `0..1` | Normalized 32-point mode-aware curve (see below!) |
| `44..51` | `slotLevel[0..7]` | `0..1+` linear | Always from `gRack->getSlotLevel(s)` |

**Verified Per-Plugin `vizCurve[32]`, `grDb` (`m[8]`), `modValue` (`m[10]`), and `auxValue` (`m[11]`) Semantics** *(Jr/Pocket wrappers inherit their parent processor's telemetry)*:

| Toy (`slug` / `id`) | `vizCurve[32]` (0..1) | `grDb` (`m[8]`) | `modValue` (`m[10]`) | `auxValue` (`m[11]`) |
|---|---|---|---|---|
| `guillotine` (0) | Waveshaper transfer curve (`x ∈ [-1,1]`, `0.5` = zero) | Drive intensity dB (0..24) | `drive / 10` | `modelPos / 4` (0..1) |
| `glowtube` (1), `pocketglow` (2) | Asymmetric tube transfer curve (`0.5` = zero) | Sag GR dB (0..18) / `heat*1.4` | `maxSag` / `heat/10` | `bias` / `air` |
| `gremlindeluxe` (3), `gremlin` (4) | Unipolar Crush+Crunch knee curve | Peak GR dB | `peakGr / 24` | `gateGain_` (0..1) |
| `echokid` (5), `echokidjr` (6) | 6-tap exponentially decaying echo envelope | Duck GR dB (0..18) | `wobPhase_` | `1 - duckGain` |
| `timewarp93` (7), `pockettap` (8) | VCO-modulated delay wave (or high-freq freeze wave) | `bitGrit * 12` (0..20) | `vcoPhase_` | `freeze` (0 or 1) |
| `prismgrain` (9) | Overlapping dual Hann grain pulses (`grainA` + `grainB`) | `0` | `grainA_.phaseA` | `scatter` (0..1) |
| `ultraplate` (10), `pocketplate` (11) | Exponential plate decay (flat `0.85` when frozen) | `lastDuck * 16` | `tank_.modPhase` | `freeze ? 1 : baseDecay01` |
| `nebulablender` (12) | Exact Gate→Reverse→Decay→Bloom morph + texture ripple | `0` | `orbitPhase_` | `shape` (0..1) |
| `alterkid` (13) | Formant bump + shifted pitch bump profile | `drive * 1.2` (0..16) | `(lastShift+12)/24` | `detectedHz_` (raw Hz!) |
| `wideshift` (14), `pocketshift` (15) | Stereo ADT spread Gaussian bell | `0` | `monoSafe` (0..1) | `cents / 45` |
| `freakfilter1` (16) | Filter magnitude response + resonance peak | `0` | `lastMod` | `normCut` (0..1) |
| `freakfilter2` (17) | Dual-peak resonant filter response | `0` | `lastMod` | `vowel` (0..1) |
| `phasequeen` (18) | Multi-notch cosine comb sweep | `0` | `bpPhase_` or `lastMod` | `stages / 24` |
| `panbox` (19) | Gaussian stereo pan position indicator | `0` | `lastPan` (0..1) | `haas` (0..1) |
| `tremolobox` (20) | Opto/Tube/Vibro/Gate amplitude depth curve | `(1 - lastGain) * 18` | `lastGain` (0..1) | `harmSplit` (0..1) |
| `klangq` (21) | 20 Hz–20 kHz log EQ curve (`0.5 + dB / 34`) | `maxSilkGr` dB | `maxSilkGr / 8` | `midHz / 5600` |
| `toyboxrack` (22) | 8-slot activity bar profile (`4 bins/slot`) | `recycleAmt * 12` | `macro` (0..1) | `recycleAmt` (0..0.96) |

### 2.5 Missing Wasm `skew` Table (Extracted Directly from [ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp))
Because `toys_get_catalog_json()` omits `ParamSpec::skew`, `web/src/hardware-controls.js` (Track A) should provide this exact lookup so Web rotary knobs match JUCE's `NormalisableRange` feel (`norm = pow((val - min)/(max - min), skew)` and `val = min + (max - min) * pow(norm, 1 / skew)`):

- `guillotine`: `lowcut` `0.4`, `highcut` `0.4`
- `gremlindeluxe`: `subguard` `0.5`
- `echokid`: `time` `0.45`, `lowcut` `0.5`, `highcut` `0.45`
- `echokidjr`: `time` `0.45`
- `timewarp93`: `delayA` `0.55`, `delayB` `0.55`, `vcorate` `0.5`, `rolloff` `0.45`
- `pockettap`: `time` `0.55`
- `prismgrain`: `splice` `0.5`, `delay` `0.5`, `lowcut` `0.5`, `highcut` `0.45`
- `ultraplate`: `decay` `0.35`, `modrate` `0.5`, `lowcut` `0.5`
- `pocketplate`: `decay` `0.35`, `lowcut` `0.5`
- `nebulablender`: `time` `0.4`
- `wideshift`: `focus` `0.5`
- `freakfilter1`: `freq` `0.35`, `rate` `0.45`
- `freakfilter2`: `freq1` `0.35`, `freq2` `0.35`, `rate` `0.45`
- `phasequeen`: `center` `0.45`, `rate` `0.45`, `subbypass` `0.5`
- `panbox`: `rate` `0.45`, `anchor` `0.5`
- `tremolobox`: `rate` `0.45`
- `toyboxrack`: `reclc` `0.5`, `rechc` `0.45`
*(All other float parameters use linear `skew = 1.0`.)*

### 2.6 `engine.send(msg)` & Inbound Message Contract ([audio-engine.js](file:///home/antigravity/simon-lowes/Toys/web/src/audio-engine.js), [worklet-processor.js](file:///home/antigravity/simon-lowes/Toys/web/src/worklet-processor.js))
- **Outbound `engine.send(msg)`:**
  - `{ type: 'mode', single: boolean }`
  - `{ type: 'bpm', bpm: number }`
  - `{ type: 'midi', note: number }` (`-1` off, `0..127` active — useful for AlterKid Robot keyboard widget if added later)
  - `{ type: 'reset' }`
  - `{ type: 'rackGlobal', idx: number, val: number }` (`idx` `0..10`)
  - `{ type: 'rackLoadPreset', presetIdx: number }`
  - `{ type: 'rackAddSlot', toyId: number }`
  - `{ type: 'rackRemoveSlot', slotIdx: number }`
  - `{ type: 'rackClear' }`
  - `{ type: 'rackMoveSlot', fromIdx: number, toIdx: number }`
  - `{ type: 'rackSlotBypass', slotIdx: number, bypassed: boolean }`
  - `{ type: 'rackSlotSolo', slotIdx: number, solo: boolean }`
  - `{ type: 'rackSlotMix', slotIdx: number, mix: number }`
  - `{ type: 'rackSlotParam', slotIdx: number, paramIdx: number, val: number }`
  - `{ type: 'rackGetState' }`
  - `{ type: 'rackSetState', json: string }`
  - `{ type: 'singleSelect', toyId: number }`
  - `{ type: 'singleParam', paramIdx: number, val: number }`
  - `{ type: 'singleLoadPreset', presetIdx: number }`
- **Inbound `worklet.port.onmessage`:** `{ type: 'ready' }`, `{ type: 'error', error: string }`, `{ type: 'meters', data: Float32Array(52) }`, `{ type: 'rackState', json: string }`, `{ type: 'importResult', ok: boolean }` (add `onImportResult` hook in `audio-engine.js` during Track C).
- **Important Fallback Rule:** Because `engine.send()` automatically invokes `applyMainMessage(msg)` synchronously when `!this.worklet`, `main.js` MUST NEVER call `engine.mainWasm._toys_*` directly alongside `engine.send()`.

### 2.7 Native JUCE C++ Contracts ([ToysPluginProcessor.h](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginProcessor.h), [ToyBoxRackProcessor.h](file:///home/antigravity/simon-lowes/Toys/dsp/include/toys/ToyBoxRackProcessor.h))
- `ToysPluginProcessor`:
  - `getToyId() -> ToyId` (`0..22`), `getMetadata() -> const ToyMetadata&` (exact `accentHex`, `panelHex`, `panelAltHex`, `lineage`, `tagline`, `upgradeNote`, `category`, `params`, `presets`)
  - `getApvts() -> juce::AudioProcessorValueTreeState&` (tree type `"TOYS_PARAMS"`, parameter IDs match `ParamSpec::id`, version `1`, exact `NormalisableRange(minVal, maxVal, step, skew)`)
  - `getLatestMeters() -> MeterSnapshot` (thread-safe `SpinLock` copy updated every `processBlock`)
  - `getRackDsp() -> ToyBoxRackProcessor*` (non-null iff `toyId_ == ToyId::ToyBoxRack`)
  - `loadPresetByIndex(int index)` (for Rack, syncs APVTS globals back automatically; for Single, notifies host via `setValueNotifyingHost`)
  - `saveSnapshotAB(bool slotB)` / `recallSnapshotAB(bool slotB)` (XML binary snapshots inside `snapshotA_` / `snapshotB_`)
- `ToyBoxRackProcessor` slot API (direct message-thread mutation; pre-allocated pools of all 22 plugins per slot so swapping is allocation-free):
  - `addSlot(ToyId)`, `setSlotToy(int, ToyId)`, `removeSlot(int)`, `clearSlots()`, `moveSlot(int from, int to)`
  - `setSlotBypass(int, bool)`, `setSlotSolo(int, bool)`, `setSlotMix(int, float)`, `setSlotParam(int, int, float)`
  - `getSlotCount()`, `isSlotOccupied(int)`, `getSlotToyId(int)`, `isSlotBypassed(int)`, `isSlotSolo(int)`, `getSlotMix(int)`, `getSlotParam(int, int)`, `getSlotLevel(int)`
  - `loadRackPreset(int)`, `getRackPresets()` (static, 26 presets)
- **Constraint for Wave 2:** Do NOT rename APVTS parameter IDs, alter `createLayout()`, change `getStateInformation()` XML attribute names (`"rackJson"`, `"program"`), or touch `processBlock()`.

---

## 3. Wave 2 Zero-File-Collision Implementation Split

Four parallel author tracks with **strictly disjoint file ownership**, followed by one verification pass:

```mermaid
flowchart LR
  subgraph Contracts["Existing DSP & Wasm Contracts (Read-Only)"]
    WASM["toys_dsp.wasm / audio-engine.js"]
    JUCE_PROC["ToysPluginProcessor / APVTS / MeterSnapshot"]
  end

  A["Track A: web-controls\nweb/src/hardware-controls.js"]
  B["Track B: web-visualizers\nweb/src/visualizer.js"]
  C["Track C: web-rack-shell\nweb/index.html, web/styles/*,\nweb/src/main.js, web/src/audio-engine.js"]
  D["Track D: juce-native\nplugins/shared/ToysLookAndFeel.*,\nToysPluginEditor.*, ToyBoxRackEditor.*,\n+ header-only Toys*.h"]
  V["Wave 2 Verifier\nBrowser Smoke + CMake/CTest"]

  A -->|"ESM exports"| C
  B -->|"StudioVisualizer API"| C
  WASM --> C
  JUCE_PROC --> D
  C --> V
  D --> V
```

### File Ownership Matrix

| Track | Role | Exclusive File Ownership | Must NOT Touch |
|---|---|---|---|
| **Track A** (`web-controls`) | Web pro-audio rotary encoders, ballistic VU meters, LED ladders & hardware switches | `web/src/hardware-controls.js` *(new)* | `main.js`, `visualizer.js`, `audio-engine.js`, `index.html`, `styles/*`, `plugins/*`, `dsp/*`, `wasm/*` |
| **Track B** (`web-visualizers`) | Web HiDPI interactive direct-manipulation scopes, transfer curves, timelines & XY pads | `web/src/visualizer.js` | `main.js`, `hardware-controls.js`, `audio-engine.js`, `index.html`, `styles/*`, `plugins/*`, `dsp/*`, `wasm/*` |
| **Track C** (`web-rack-shell`) | Web 19-inch Effect Rack chassis, mounted inline module strips, bespoke per-plugin faceplates, theme tokens & wiring fixes | `web/index.html`, `web/styles/tokens.css`, `web/styles/studio.css`, `web/styles/faceplates.css` *(optional new)*, `web/src/main.js`, `web/src/audio-engine.js` *(only `importResult` hook)* | `hardware-controls.js`, `visualizer.js`, `plugins/*`, `dsp/*`, `wasm/*` |
| **Track D** (`juce-native`) | Native JUCE hardware LookAndFeel, VU/LED meters, interactive visualizers, bespoke plugin editors & mounted rack strips | `plugins/shared/ToysLookAndFeel.h`, `plugins/shared/ToysLookAndFeel.cpp`, `plugins/shared/ToysPluginEditor.h`, `plugins/shared/ToysPluginEditor.cpp`, `plugins/shared/ToyBoxRackEditor.h`, `plugins/shared/ToyBoxRackEditor.cpp`, plus new header-only `plugins/shared/ToysHardwareWidgets.h` / `plugins/shared/ToysFaceplates.h` | `plugins/shared/ToysPluginProcessor.*`, `plugins/cmake/ToysJucePrecompiled.cmake`, `web/*`, `dsp/*`, `wasm/*` |

*(Wait: if Track C needs `importResult` forwarded, only Track C edits `audio-engine.js`. Tracks A and B publish exact ESM APIs below so Track C can integrate cleanly in parallel or immediately after A & B post `[done]`.)*

### 3.1 Track A Contract — `web/src/hardware-controls.js`
Pure ES module with zero external dependencies and self-contained SVG/Canvas rendering (CSS classes prefixed `.hw-*` styled via custom properties so Track C can skin colors without collisions; include fallback inline styles for standalone sizing):
- **Skew & Formatting Utilities:**
  - `getParamSkew(toySlug, paramId) -> number` (implements exact table from §2.5)
  - `isBipolarParam(spec) -> boolean` (`spec.min < 0 && spec.max > 0`)
  - `toNorm(val, spec, skew) -> number` (`0..1`), `fromNorm(norm, spec, skew) -> number`
  - `formatParamValue(spec, val) -> string` (handles `Choice`, `Bool`, Hz/kHz auto-unit, dB `+` sign on bipolar, ms/s precision)
- **Widget Factories** (each returns `{ el, setValue(v), setMod?(m01), destroy?() }`):
  - `createRotaryKnob(spec, value, opts)`
    - `opts`: `{ id, toySlug, accent, size = 56, style = 'collet' | 'bakelite' | 'fluted' | 'chickenhead' | 'mini', compact = false, showLabel = true, showValue = true, bipolar, skew, onChange(val) }`
    - Physics: vertical drag (~200px full sweep, pointer capture), `Shift`+drag 5× fine-tune, double-click / `Alt`+click reset to `spec.def`, wheel steps, full `role="slider"`, `tabindex="0"`, `aria-valuemin/max/now/valuetext`, `ArrowUp/Down/Left/Right`, `PageUp/Down`, `Home/End`.
    - Visuals: SVG ticks + recessed track + active unipolar (`-135°..+135°`) or bipolar (`0°` 12-o'clock origin) value arc + optional faint modulation ring (`setMod`) + distinct physical cap geometry per `style`.
  - `createVuMeter(opts)` — `{ el, setLevel(linear), setDb(db), reset() }`
    - Warm cream-amber backlit analog VU dial (Canvas or SVG needle + glass reflection, `-20..+3 VU` arc with crimson red zone, ~300 ms ballistic attack/decay smoothed inside `setLevel` / `step(dt)`, peak LED indicator).
  - `createLedLadder(opts)` — `{ el, setLevel(linear), setGrDb(db), reset() }`
    - Segmented green → amber → red vertical or horizontal LED bar (12 or 16 segments) with 1-second peak-hold segment; `mode: 'level' | 'gr'` (GR fills downward from `0 dB`!).
  - `createHardwareSwitch(spec, value, opts)`
    - `opts`: `{ id, accent, variant = 'pushbutton' | 'toggle' | 'selector' | 'jewel', onChange(val) }`
    - `pushbutton`: glowing mechanical illuminated cap (for `Punish`, `Freeze`, `Dub Hold`, `Reverse`, `Mono`).
    - `toggle`: metallic bat-handle toggle switch with recessed bezel and indicator LED (for `Sync`, `Auto Gain`, `Thump`, `Steep`, `Fast`, `Noise`).
    - `selector`: rotary detent buttons / segmented switch bank for `Choice` params (`Style A-E-N-T-P`, `Plate Model`, `Channel Mode`, `Multiply`).
    - `jewel`: decorative faceted pilot lamp component (`setLit(bool, color)`).

### 3.2 Track B Contract — `web/src/visualizer.js`
Exports `StudioVisualizer` preserving 100% backward compatibility with v1 constructor/methods **plus** HiDPI `ResizeObserver`, idle RAF throttling, and interactive direct-manipulation modes:
- **Existing API kept intact:** `new StudioVisualizer(canvas, readoutEl)`, `.setAccent(hex)`, `.updateMeters(float52)`, `.onSlotLevels = (levels8) => {}`, `.render()`.
- **New Wave 2 API:**
  - `.setContext({ mode: 'rack' | 'single', toyMeta, params, onParamChange(paramIdx, val), onRackGlobalChange(globalIdx, val), onSelectSlot?(slotIdx) })`
  - `.setParams(paramsArray)` (keeps draggable handle positions synced with knob turns & preset loads)
  - `.mount(containerOrCanvas)` / `.destroy()` (cleanly disconnects `ResizeObserver`, removes pointer listeners, cancels RAF when unmounted)
  - Supports **direct-manipulation dragging** (Pointer Capture, `Shift` fine-tune, double-click reset handles, live crosshair readout overlay, keyboard focusable fallback where appropriate) mapped strictly to verified `ToyCatalog.cpp` param indices:
    - `klangq` (`21`): Interactive 20 Hz–20 kHz EQ curve — drag Low (`0`), Mid (`1` Y / `2` X snap to 6 choices), High (`3`); render Dynamic Silk GR (`m[8]`).
    - `nebulablender` (`12`): Interactive 2D **Shape Morph (`0`) × Time (`1`)** envelope pad with live texture ripple (`vizCurve[32]`) and orbiting binaural dot (`m[10]`).
    - `guillotine` (`0`), `glowtube` (`1`), `pocketglow` (`2`), `gremlindeluxe` (`3`), `gremlin` (`4`): Transfer / crush knee curve with diagonal 1:1 reference, harmonic glow driven by `m[8]`; drag X/Y for Drive/Crush (`1`/`0`/`0`/`0`/`0`) & Tone/Bias/Crunch (`5`/`8`/`4`/`1`/`1`).
    - `echokid` (`5`), `echokidjr` (`6`), `timewarp93` (`7`), `pockettap` (`8`): Rhythm tap delay timeline — drag Time (`1`/`1`/`0`/`0`) & Feedback (`4`/`4`/`4`/`1`); wobble/VCO phase cursor from `m[10]`; Freeze indicator from `m[11]`.
    - `prismgrain` (`9`): Dual-voice stereo grain cloud visualizer — drag Pitch (`0`) × Delay (`2`); live animated grains from `m[10]` & scatter `m[11]`.
    - `alterkid` (`13`): Vocal **Pitch (`0`) × Formant (`1`)** 2D target HUD with detected Hz readout (`m[11]`), semitone grid, Scale/Robot badge.
    - `wideshift` (`14`), `pocketshift` (`15`): Stereo ADT spread halo + `MonoSafe` correlation meter arc (`m[9]`).
    - `freakfilter1` (`16`), `freakfilter2` (`17`), `phasequeen` (`18`), `panbox` (`19`), `tremolobox` (`20`): Frequency/notch/pan/tremolo response curves with draggable Cutoff/Center/Offset/Depth handles and live `m[10]` animated modulation cursor.
    - `ultraplate` (`10`), `pocketplate` (`11`): Steel/Gold plate tank decay envelope with shimmer particles; drag Decay (`2`/`0`) & Pre-Delay/Duck (`3`/`5`).
    - `toyboxrack` (`22`): Interactive **Macro Morph (`9`) × Recycle (`5`)** 2D dub performance XY pad alongside the 8-slot activity strip (`m[44..51]`, click slot bar to focus/scroll that rack module!).
- **HiDPI & Ballistics:** Scales backing store by `Math.min(window.devicePixelRatio || 1, 2)`, watches size via `ResizeObserver`, and throttles/pauses heavy particle glow when audio is silent and smoothed peaks decay below `-72 dB`.

### 3.3 Track C Scope — `web/index.html`, `web/styles/*`, `web/src/main.js`, `web/src/audio-engine.js`
- **19-Inch Rack Chassis & Mounted Strips (ToyBox Rack View):**
  - Wrap `#rack-slots` in a realistic 19-inch studio rack enclosure: walnut or anodized side cheeks, punched steel vertical rack rails with mounting screw heads aligned per unit, recessed shadow grooves between modules.
  - Replace plain collapsed accordion rows with **compact mounted hardware faceplates** showing inline mini rotary knobs (3–4 hero params per toy + Mix), a live segmented LED level meter, illuminated power/bypass button, jewel lamp, solo button, drag-and-drop reorder handle (keeping keyboard `▲`/`▼` accessible), and an `Expand` button opening the full faceplate & interactive visualizer inline.
  - Upgrade Global Bus & Conditioned Recycle Loop into a **19-inch Master Console Strip**: stereo warm analog VU meters (`createVuMeter`), GR/Recycle LED ladder (`createLedLadder`), rotary knobs for Input/Output/Mix/Recycle Filters/Shift/DryMid-WetSide, plus an embedded `Macro Morph × Recycle` XY pad (via Track B).
- **Bespoke Per-Plugin Faceplates (Single Toy Pedestal View):**
  - Pass `--panel-top`, `--panel-bot`, `--fp-accent` CSS custom properties instead of inline `element.style.background = ...` so brushed-metal / anodized / tolex / cream-vintage surface CSS textures render properly!
  - Define distinct layout archetypes per category (`data-category="0..6"` and `data-toy="<slug>"`): hero oversized center knob (`Heat`, `Drive`, `Decay`, `Crush`, `Delay`), side-by-side dual big knobs (`Gremlin`, `AlterKid`, `GlowTube`), rack-unit EQ strip (`Klang-Q` horizontal brushed silver/grey with fluted broadcast knobs), and glowing mechanical `Punish`/`Freeze` switches.
  - Promote the visualizer from the 76px transport ribbon to a **prominent interactive centerpiece display** (180–240px tall) inside Single Toy Pedestal and Master Console Strip, while keeping a sleek compact stereo peak/GR/VU strip in the transport header.
  - Add preset Prev/Next buttons and **A/B snapshot compare** in Single Toy Pedestal (stored client-side as two `singleParams` copies).
- **Bugfixes Included in Track C:**
  - Fix fallback double-mutation bug in `main.js` (remove redundant `engine.mainWasm._toys_rack_*` calls alongside `engine.send()`).
  - Surface `importResult` in `audio-engine.js` (`this.onImportResult`) so invalid JSON import shows a real error message.
  - Bidirectional sync between `bpmInput` and `rackGlobal[3]` (`Manual BPM`).
  - Clarify copy: `"22 Processors (+ ToyBox Rack)"` in Single Toy Pedestal sidebar; replace catalog `innerHTML` templating with safe DOM/`textContent` builders.

### 3.4 Track D Scope — `plugins/shared/*` (Native JUCE 9.0.6)
- **CMake-safe structure:** Keep all new widgets and faceplate helpers **header-only** (`plugins/shared/ToysHardwareWidgets.h`, `plugins/shared/ToysFaceplates.h`) so `plugins/cmake/ToysJucePrecompiled.cmake` does NOT need editing.
- **`ToysLookAndFeel.h/.cpp`:**
  - Add knob style property lookup (via `slider.getProperties()["knobStyle"]`: `"bakelite"`, `"fluted"`, `"collet"`, `"chickenhead"`, `"mini"` and `"bipolar"` bool).
  - Draw graduated dial tick marks, recessed collar shadows, bipolar 12-o'clock center-zero arcs, specular rim highlights, and distinct pointer geometry.
  - Add surface finish helpers (`drawWalnutRail`, `drawRackScrew`, `drawBrushedFaceplate`, `drawTolexPanel`, `drawCreamBroadcastPanel`), illuminated mechanical pushbutton styling (`"switchStyle": "pushbutton" | "toggle" | "punish"`), and jewel pilot lamp drawing.
- **`ToysHardwareWidgets.h` (header-only):**
  - `AnalogVuMeterComponent` (300 ms ballistic needle, warm backlit dial, red zone, peak LED).
  - `LedLadderComponent` (12-seg green/amber/red level or top-down GR ladder with peak hold).
  - `InteractiveVizComponent` (direct-manipulation `Component` matching Track B's drag-to-APVTS/slot semantics on `MeterSnapshot::vizCurve[32]`, `modValue`, `auxValue`, `correlation`).
  - `HardwareKnob` helper wrapping `juce::Slider` with `setDoubleClickReturnValue(true, spec.defaultVal)`, `Shift` fine-tune sensitivity, `setSkewFactor(spec.skew)`, unit suffix, and tooltip.
- **`ToysPluginEditor.h/.cpp`:**
  - Add `juce::TooltipWindow` member, preset prev/next buttons, dual A/B indicator LEDs (syncing `presetBox_` cleanly on recall), and a 150–200px interactive `InteractiveVizComponent` + analog VU/GR meters.
  - Replace uniform `layoutGrid` with category-aware hero layouts from `ToysFaceplates.h` (capping max knob diameter so 1280×820 looks crisp and proportional).
- **`ToyBoxRackEditor.h/.cpp`:**
  - Render 19-inch walnut/anodized side rails, punched mounting rails, and screws flanking `viewport_`.
  - Fix `resized()` so it **repositions** existing `slotCards_` instead of calling `rebuildSlotCards()`!
  - Fix broken hardcoded `w - 604` / `mX = 244.0f` math in `SlotCardComponent` with clean relative flex/grid slicing from `getLocalBounds()`.
  - Add `setSkewFactor(ps.skew)`, `setTextValueSuffix(ps.unit)`, and `setDoubleClickReturnValue` on slot mini-knobs.
  - Display 3–4 inline mini rotary knobs + live `LedLadderComponent` on every mounted strip even when not expanded; add drag-and-drop reorder handle on each strip header.
  - Upgrade the bottom global bar into a Master Console Strip with `AnalogVuMeterComponent` pair + interactive `Macro × Recycle` XY pad.

---

## 4. Verification Checklist (Post-Wave 2)
1. **Zero DSP / Wasm regression:** `git diff dsp/ wasm/` is empty; existing DSP tests (`ctest` / `tests/test_all_dsp.cpp`) stay green.
2. **Web Browser Studio (`node web/serve.mjs`):**
   - Zero console errors or failed network requests; Wasm initializes cleanly in both AudioWorklet and fallback tiers.
   - Verify `+ Add Toy` adds exactly **1** slot (not 2) in fallback mode; `importResult` rejects malformed JSON.
   - Verify HiDPI crispness, rotary knob vertical drag / `Shift` fine-tune / double-click reset / keyboard ARIA `role="slider"` navigation, analog VU & LED ladder ballistics, interactive XY/EQ/transfer-curve/tap-timeline dragging, and mounted 19-inch rack strips across all 6 categories + ToyBox Rack.
3. **Native JUCE Build:** `cmake --build` succeeds cleanly on `toys_juce_shared` and plugin targets with zero new CMake source-list errors, and `validate_plugins` passes.
