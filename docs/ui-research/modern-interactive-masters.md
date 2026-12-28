# Modern Interactive UX & Visual Craft Spec — TOYS Audio Suite

> **Scope:** Concrete, implementable UI/UX specifications for **both** the WebAssembly Browser Studio (HTML5 / SVG / Canvas 2D) and native JUCE 9.0.6 VST3/AU/CLAP editors, grounded in verified research of FabFilter, Goodhertz, Valhalla DSP, Baby Audio, XLN Audio, and Output.
>
> **Companion Docs:** Coordinates with [vintage-hardware-masters.md](file:///home/antigravity/simon-lowes/Toys/docs/ui-research/vintage-hardware-masters.md) (tactile material finishes, physical chassis) and [toys-ui-audit-and-architecture.md](file:///home/antigravity/simon-lowes/Toys/docs/ui-research/toys-ui-audit-and-architecture.md) (current codebase audit & Wave 2 module split).

---

## 0. Executive Research Synthesis: What the Leaders Actually Do Right

Every pattern below is drawn from documented behavior of modern audio plugin leaders—explicitly filtering **out** SaaS dashboard tropes, purple-on-dark gradients, neon glowing borders, and cramped accordion layouts.

| Leader & Flagship Plugins | Verified Signature UX Patterns | Direct TOYS Application |
| :--- | :--- | :--- |
| **FabFilter**<br>Pro-Q 4, Saturn 2, Timeless 3, Pro-R 2 | • **Direct-manipulation hero canvases** double as the primary control surface (draggable EQ nodes with mouse-wheel Q, Pro-Q 4 EQ Sketch & inline parameter callout, Pro-R 2 dual-color **blue Decay Rate EQ vs. yellow Post EQ**, Timeless 3 interactive delay taps & filter curve, Saturn 2 multiband analyzer).<br>• **Live modulation target arcs** on knobs originate from the current dial position and show real-time modulation excursion—color-coded by source type (or neutral warm amber/gold when multiple sources combine).<br>• **Precision knob physics**: vertical drag (speed-sensitive), `Shift` fine-tune, `Ctrl/Cmd+click` (or `Alt+click` Pro Tools style) reset, hover value readout, mouse wheel, **smart text entry** (`1k`, `A4`, `C#3+13`, `2x` = `+6 dB`, `50%`).<br>• **Preset ergonomics**: searchable/tag-filtered/favorited browser, arrow-key audition (`Right Arrow` loads without closing, `Enter` loads & closes, `[`/`]` step), Undo/Redo, A/B switch, Copy/Paste between instances.<br>• **Pro-Q 4 Instance List**: manage multiple session instances from one view. | Primary visualizers for **Klang-Q**, **Guillotine**, **EchoKid**, **TimeWarp 93**; knob physics, modulation rings, inline value editing, A/B + Undo/Redo, preset browser, and ToyBox Rack module strip overview. |
| **Goodhertz**<br>Tupe, Vulf Compressor, Megaverb *(+ DC19, Loudness, Coldtype)* | • **Honest digital clarity & calm density**: primary view exposes only essential musical controls; deep calibration sits behind a single `•••` Advanced reveal.<br>• **Interactive side-sketch visualization (Megaverb)**: displays the reverb impulse response, early reflections, and gate envelope—and dynamically swaps to the damping/filter curve when a filter control receives focus/hover.<br>• **Embedded threshold/sensitivity markers**: small triangle `▼` directly along a control shows live detector trigger level (e.g., sidechain activity right on the Gate Sensitivity slider).<br>• **Musical input shortcuts**: `T` key tap-tempo when focused on time controls; typing `1/4`, `1/8T`, `1/4D` converts to ms at current BPM; right-click **"Lock Master Mix When Switching Presets"**.<br>• **Typography via Coldtype**: variable-width fonts (`Nickel Gothic`, `HEX Franklin`, `MD System`) auto-fitted snugly into label rects so terms like `Frequency` and `Saturation` never clip or collide. | **NebulaBlender** interactive envelope sketch, **Dynamic Silk / Duck** inline indicator ticks, Mix-lock toggle in preset browser, `T` tap-tempo, musical note text entry, disciplined typography & `tabular-nums`. |
| **Valhalla DSP**<br>VintageVerb, Supermassive *(+ Swiss School blog)* | • **Swiss School poster restraint** (Josef Müller-Brockmann / Jan Tschichold): 2–3 screen-printed ink values, crisp flat circles with a single clean pointer segment, generous negative space so ears stay calm.<br>• **Color-blind-conscious era palettes**: VintageVerb shifts its entire surface tint across `1970s` / `1980s` / `NOW` so the engineer *feels* the DSP era peripherally without reading a label.<br>• **Single bottom self-documenting readout bar** (Winslow Warren principle): hovering or focusing any control updates *one* quiet bar at the bottom of the plugin—eliminating cluttered paragraph text next to knobs. | Disciplined per-plugin ink hierarchy, non-purple **circuit/model surface tinting** (e.g., Guillotine A/E/N/T/P warmth shift, UltraPlate Steel vs. Gold), and the unified bottom context readout bar. |
| **Baby Audio**<br>Spaced Out, Transit 2 | • **Zero sub-menus immediacy**: 50+ internal parameters distilled into two clear engine zones joined by a central morph control.<br>• **Spaced Out**: left 16-step Echoes grid + right Space circular mod pad + central **XY morph joystick** balancing Echoes/Space vs. Dry/Wet + **Dice / Generate** button for musical randomization.<br>• **Transit 2**: single-macro **Transition Control** sweeps an entire multi-effect chain smoothly across snapshots.<br>• *Critical user-review takeaway:* reviewers flagged Spaced Out's central XY joystick as *"overly sensitive"*—so TOYS must apply damped dragging + `Shift` fine-tune. | **EchoKid** groove/tap visualization, **ToyBox Rack** `Macro × Recycle` XY dub pad (with damped sensitivity & snap-to-center), and optional **Mutate / Dice** trigger on creative slots. |
| **XLN Audio**<br>RC-20 Retro Color (v1 & v2) | • **Macro-to-detail visual hierarchy**: one **Big Knob** per module for immediate balance, flanked by compact shaping controls.<br>• **Live `Flux` motion feedback**: subtle animated markers dance inside each parameter bar/ring to communicate real-time organic modulation instead of leaving the UI static.<br>• **Global `Magnitude` scaling ("grayscale to full color")**: visually desaturates module accents toward monochrome as global intensity pulls down to 0%, making wet authority unmistakable at a glance.<br>• **v2 workflow**: draggable module reorder, per-module **Lock**, one-click loudness matching, Snapshots, Undo/Redo, crisp 4K vector scaling, bottom help-tip strip. | **Global Mix / Magnitude** visual saturation coupling in ToyBox Rack & Single Pedestal, animated `modValue` excursion dots/arcs on **TremoloBox / PhaseQueen / EchoKid / PanBox**, and Rack slot reorder + lock. |
| **Output**<br>Thermal, Portal | • **Performance Main Page vs. Deep Edit**: default view foregrounds an expressive **XY performance pad** paired with real-time responsive geometry (circular granular visualizer in Portal; distortion-reactive field in Thermal) + 2–4 mapped macros.<br>• **Tag-based preset browser** replaces endless alphabetical scroll lists with fast mood/source/character tag filtering. | **PrismGrain** circular/stereo grain cloud visualizer, **ToyBox Rack** `Macro × Recycle` performance pad, and tag-based preset filtering across all 23 plugins. |

### Explicitly Banned Visual Anti-Patterns
1. **No SaaS dashboard cards**: no rounded white/slate KPI boxes, no drop-shadowed Bootstrap rows, no generic horizontal `<input type="range">` stacks.
2. **No purple-on-dark**: zero violet, indigo, magenta, or electric-blue-glow themes. Use TOYS' warm mineral/hardware anchors (`#131416` obsidian chassis, `#1A1C1F` anodized rail, `#212327` slate faceplate, `#F2EEE6` ivory silkscreen, plus each plugin's verified `accentHex` from [ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp)).
3. **No neon borders**: borders use crisp 1 px dark bevels (`rgba(0,0,0,0.72)`) and subtle specular top hairlines (`rgba(255,255,255,0.08–0.14)`). Active energy is communicated by *value*, *warmth*, *fill opacity*, and *needle/curve motion*, never outer CSS `box-shadow: 0 0 18px` neon halos.
4. **No passive 76 px micro-scopes**: replace the cramped `640×76` ribbon in [index.html](file:///home/antigravity/simon-lowes/Toys/web/index.html#L71) and the passive box in [ToysPluginEditor.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginEditor.cpp#L139-L194) with a generous, hero-proportioned interactive display (`160–240 px` tall on desktop) that directly writes DSP parameters.
5. **No drag-only inaccessible controls**: every visualizer node, pad, and rotary dial exposes a keyboard-focusable, ARIA-labeled counterpart or native `role="slider"` semantics.

---

## 1. Direct-Manipulation Interactive Visualizers

### 1.0 Shared Engineering Contract (Web & JUCE)

#### Existing Data Contracts (Zero DSP Breakage)
All visualizers bind strictly to the **existing** telemetry and parameter contracts:

- **Web Wasm (`toys_get_meters(modeSingle, ptr)` → `Float32Array(52)`):**
  - `[0..1]` `inPeakL`, `inPeakR` | `[2..3]` `outPeakL`, `outPeakR`
  - `[4..5]` `inRmsL`, `inRmsR` | `[6..7]` `outRmsL`, `outRmsR`
  - `[8]` `gainReductionDb` *(positive dB reduction, or drive intensity on Guillotine, or `bitgrit*12` on TimeWarp 93, or `maxSilkGr` on Klang-Q)*
  - `[9]` `correlation` (`-1..+1`)
  - `[10]` `modValue` (`0..1` — LFO/wobble/grain/orbit phase, Silk GR norm, or drive norm)
  - `[11]` `auxValue` *(per-plugin: `detectedHz_` on AlterKid, `scatter` on PrismGrain, `shape` on NebulaBlender, `midHz/5600` on Klang-Q, `modelPos/4` on Guillotine, `1-duckGain` on EchoKid, `freeze` flag on TimeWarp 93)*
  - `[12..43]` `vizCurve[32]` (`0..1` normalized DSP curve)
  - `[44..51]` `rackSlotLevels[8]`
- **JUCE (`ToysPluginProcessor::getLatestMeters()` → `MeterSnapshot`):** Identical field meanings as above ([ToyTypes.h](file:///home/antigravity/simon-lowes/Toys/dsp/include/toys/ToyTypes.h#L122-L136)).
- **Parameter Write Path:**
  - Web: `onParamChange(paramIdx, rawValue)` (wired through `engine.send(...)` to Wasm `toys_single_set_param` / `toys_rack_set_global` / `toys_rack_set_slot_param`).
  - JUCE: `RangedAudioParameter::setValueNotifyingHost(range.convertTo0to1(rawVal))` wrapped inside `beginChangeGesture()` on `mouseDown` and `endChangeGesture()` on `mouseUp` (essential for DAW touch/latch automation!).

> **Important Contract Gap Found (`skew` missing in Web JSON):** [ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp#L11-L18) defines `ParamSpec::skew` (e.g., `0.4f` for `lowcut`/`highcut`, `0.35f` for `freq`/`decay`, `0.45f` for `time`/`rate`), and [ToysPluginProcessor.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginProcessor.cpp#L35) uses `juce::NormalisableRange<float>(min, max, step, skew)`. However, [toys_wasm_bridge.cpp](file:///home/antigravity/simon-lowes/Toys/wasm/toys_wasm_bridge.cpp#L242-L255) does **not** currently serialize `skew`. **Wave 2 fix:** either add `,"skew":<val>` to `toys_get_catalog_json()`, or carry a lightweight JS skew fallback map keyed by `slug.paramId`. Skew conversion formula matching JUCE exactly:
> - `toNorm(v) = Math.pow(clamp((v - min) / (max - min), 0, 1), skew)`
> - `fromNorm(t) = min + (max - min) * Math.pow(clamp(t, 0, 1), 1 / skew)`

#### Shared Rendering & Gesture Rules
- **Retina / HiDPI:**
  - Web Canvas: observe container with `ResizeObserver`; set `canvas.width = Math.round(w * dpr)`, `canvas.height = Math.round(h * dpr)`, `ctx.setTransform(dpr, 0, 0, dpr, 0, 0)` using logical CSS pixels in draw routines.
  - JUCE: draw strictly in `float` coordinates; cache static graticules, tick labels, and brushed frame into an offscreen `juce::Image` invalidated only on `resized()`.
- **0 ms Optimistic Local Curve + Live Telemetry Overlay:** While dragging a control node, compute the analytic preview curve locally on the UI thread immediately (don't wait for the 15–30 ms Worklet/Timer meter round-trip). Layer live `meters` telemetry (GR curtain, signal dot, orbiting phase, input peak shadow) cleanly *on top* or *behind* the crisp primary stroke.
- **Pointer Ergonomics:**
  - Node hit radius: `16 px` mouse / `22 px` touch (minimum visible dot diameter `10–12 px`, expanding to `14 px` on hover/drag).
  - Always use `el.setPointerCapture(e.pointerId)` + `touch-action: none` on Web; JUCE captures drag natively.
  - Modifier keys uniform across every visualizer:
    - `Shift` + drag = **5× fine precision** (0.2× delta scale).
    - `Alt` (`Option`) + drag = **axis lock** (lock to whichever axis first exceeds 4 px delta).
    - `Double-click` on a node = **reset that node's bound parameters** to catalog defaults.
    - `Right-click` on a node = compact quick menu (Reset, Switch Mode, Enter Exact Value).
    - `Scroll wheel` over a node = adjusts the secondary parameter (e.g., Q/Silk, Time/Decay, Splice, Harmonic Cloud, Drive) with `Shift` = 5× finer.
- **Reduced Motion:** Honor `@media (prefers-reduced-motion: reduce)` on Web (freeze idle ripple/grain wobble, retain instantaneous parameter-driven curves and level meters).
- **Keyboard Accessibility on Interactive Canvases:** Every draggable node also receives a visually hidden or focus-ring-visible DOM/ARIA handle (`role="slider"` per axis or focusable group with `ArrowKeys` moving primary X/Y parameters, `Shift+Arrows` fine steps, `Enter`/`Space` toggling linked bool like `freeze`/`punish`/`reverse`, `Home` resetting node).

---

### 1.1 Klang-Q (Broadcast EQ) — Draggable 3-Band Curve + Dynamic Silk Curtain

- **Inspiration:** FabFilter Pro-Q 4 interactive EQ display + node callout pill + Dynamic EQ range bar.
- **Accent & Surface:** Steel-grey/champagne `#8A939B` accent on matte slate-charcoal `#1B1E21` recessed glass screen (referencing German W295b broadcast test equipment).
- **Canvas Geometry:** Recommended height `210–240 px` (Web) / `195 px` (JUCE). Padding: `L:38 R:38 T:22 B:26` logical px.
  - **X-axis (log frequency):** `20 Hz .. 20 kHz` using `x(f) = padL + (Math.log10(f / 20) / 3) * plotW`. Vertical hairlines at `50, 100, 200, 500, 1k, 2k, 5k, 10k Hz`.
  - **Y-axis (gain):** `-16 dB .. +16 dB` (`0 dB` centerline at `plotH / 2`). Horizontal gridlines at `-12, -6, 0, +6, +12 dB`. Right-side secondary amber ticks show `Dynamic Silk` attenuation (`0 .. -8 dB`).
- **Bound Parameters ([ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp#L585-L599)):**
  - **Node 1 — LOW (`60 Hz` shelf anchor):** Fixed X at `60 Hz` (visual anchor + subtle horizontal arrow lock glyph); **vertical drag** → `low` (`-15..+15 dB`).
  - **Node 2 — MID (proportional-Q bell):** **vertical drag** → `mid` (`-12..+12 dB`); **horizontal drag** snaps smoothly across the 6 discrete detent frequencies of `midfreq` (`[700, 1000, 1500, 2300, 3500, 5600] Hz`) with crisp detent tick marks drawn along the 0 dB line! **Mouse wheel** while hovering Node 2 cycles `midfreq` step-by-step (or adjusts `drive` with `Alt+wheel`).
  - **Node 3 — HIGH AIR (`15 kHz` shelf anchor):** Fixed X at `12 kHz` (visually placed clearly left of the 20 kHz edge); **vertical drag** → `high` (`-15..+15 dB`). **Mouse wheel** over Node 3 adjusts `silk` (`0..1` Dynamic Silk harshness tamer).
  - **Bonus Silk Handle (when `high > 1 dB`):** Thin downward-hanging amber bracket centered at `6.4 kHz` (matches [EqToys.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/EqToys.cpp#L110) `6400 Hz` Bell filter!). Dragging its lower handle adjusts `silk` (`0..1`). Live attenuation from `meters[8]` (`maxSilkGr` in dB) pulls a translucent warm amber ribbon downward from the composite curve between `4 kHz–9 kHz` in real time—exact Pro-Q 4 dynamic-range feel.
  - **Drive Warmth Halo:** As `drive` (`0..10`) increases, the composite ivory/steel response stroke shifts subtly warmer toward burnished brass (`#8A939B` → `#C69D5E`) and draws a faint 1 px dashed secondary curve representing output transformer tilt.
  - **Channel Mode Badge (top-left pill inside scope):** Click cycles `chmode` (`Stereo` / `Mid Only` / `Side Only` / `Wide Air`). When `Mid` or `Side` is active, draw a subtle secondary ghost curve label (`M` / `S` / `WIDE AIR`) echoing Pro-Q 4's stereo placement clarity.
- **Exact Optimistic Curve Math (mirrors [EqToys.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/EqToys.cpp#L134-L142)):**
  ```js
  // Sample 96 points (3x smoother than vizCurve[32]) during UI render
  const f = 20 * Math.pow(1000, i / 95);
  const midQ = 0.75 + (1.9 - 0.75) * (Math.abs(midDb) / 12); // exact EqToys.cpp:72 proportional-Q
  const lW = 1 / (1 + Math.pow(f / 110, 2));
  const hW = 1 / (1 + Math.pow(9500 / f, 1.8));
  const mDist = Math.log2(f / midHz);
  const mW = Math.exp(-mDist * mDist * midQ * 1.4);
  const db = lowDb * lW + midDb * mW + highDb * hW;
  // WideAir (chmode === 3): draw subtle dashed Side ghost curve with highDb + 3.0 dB (EqToys.cpp:78)
  ```
- **Web vs. JUCE Implementation:**
  - **Web:** Layered `<canvas>` (background grid + live Silk GR ribbon + 96-pt composite stroke) + positioned accessible `<button role="slider">` DOM handles OR `<svg>` nodes layered cleanly inside the same container for crisp vector dots + Pro-Q 4 floating mini-callout pill on hover/select (`MID  +2.0 dB · 2.3 kHz`).
  - **JUCE:** `class KlangQDisplay : public juce::Component` owning 3 virtual draggable handles + `Silk` handle; uses `juce::Path::quadraticTo` / dense `lineTo` over 96 points and paints cached static grid `juce::Image`.

---

### 1.2 NebulaBlender (SpaceBlender) — 2D Envelope & Morph Pad

- **Inspiration:** Goodhertz Megaverb interactive IR/early-reflection/gate sketch + Output XY feel + SpaceBlender's signature Gate → Reverse → Decay → Bloom continuous shape morph.
- **Accent & Surface:** Oxidized copper-teal `#3E9B8F` on deep mineral green-black `#131B1A` CRT canvas.
- **Bound Parameters ([ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp#L361-L376)):**
  - **Primary 2D Drag (anywhere on canvas or central diamond puck):**
    - **X-axis:** `shape` (`0.0` Gate → `0.33` Reverse → `0.66` Decay → `1.0` Bloom), with 4 crisp vertical landmark ticks labeled `GATE`, `REV`, `DECAY`, `BLOOM` along the top rail.
    - **Y-axis:** `time` (`0.1 .. 20.0 s`, skew `0.4f` — dragging UP increases length/size, or dragging right edge adjusts time).
  - **Mouse wheel over canvas:** adjusts `texture` (`0..1` grain ripple density); `Shift+wheel` fine-tunes.
  - **Corner / Secondary Pill Controls overlaid at canvas edges (zero sub-menus):**
    - Bottom-left micro-strip: clickable **shape snap pills** (`GATE` / `REV` / `DECAY` / `BLOOM`) for instant jump or keyboard selection.
    - Top-right toggle pill: `FREEZE` (`freeze`, bool) — latches envelope into a bright flat infinite sustain band with gently drifting phase ticks.
    - Bottom-right `ORBIT` radar dot (diameter `34 px` inset): small circular Lissajous indicator driven by `meters[10]` (`orbitPhase_`) showing `orbit` (`0..1`) rotation; dragging vertically inside it adjusts `orbit`.
- **Exact Optimistic Curve Math (mirrors [ReverbToys.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ReverbToys.cpp#L273-L284)):**
  ```js
  function evalNebulaEnvelope(t, shapeMorph) {
    t = Math.min(1, Math.max(0, t));
    const gate = t < 0.72 ? 1 : Math.max(0, 1 - (t - 0.72) / 0.28);
    const rev  = Math.pow(t, 2.4) * (t < 0.92 ? 1 : (1 - t) / 0.08);
    const dec  = Math.exp(-t * 3.4);
    const bloom = Math.sin(Math.PI * Math.pow(t, 0.78));
    const m = Math.min(1, Math.max(0, shapeMorph)) * 3;
    if (m <= 1) return gate + (rev - gate) * m;
    if (m <= 2) return rev + (dec - rev) * (m - 1);
    return dec + (bloom - dec) * (m - 2);
  }
  ```
- **Visual Layers (back to front):**
  1. Faint horizontal time-scale ruler (`0 .. <time>s`, dynamically rescaled as Y drags!).
  2. Ghost reference silhouettes (8% opacity hairline strokes) for the two *adjacent* landmark shapes so you immediately see *what* you are morphing from and toward.
  3. Filled teal density cloud with grain texture stippling proportional to `texture` (`0..1`) and vertical spectral tilt gradient driven by `evo` (`-1` darker top-cutoff tint → `+1` brighter airy edge tint).
  4. Crisp 2.2 px primary envelope contour — blending live `vizCurve[32]` ripple during playback (`meters[12..43]`) so the envelope visibly breathes with modulation.
  5. Crosshair guide + `12 px` hollow ring puck at `(x = shape, y = toNorm(time, 0.4))` with floating readout tag: `REV · 2.4s`.
  6. If `tuned > 0` (`C..B`), render subtle harmonic note badge (`SWARM: C + G`) in top-left of screen.
- **Note for PocketPlate / UltraPlate:** Reuse a simplified Decay-only variant of this component (fixed exponential tail + `predelay` left gap drag + `tilt` vertical color bias + `freeze` sustain bar + `modamt` shimmer ripple).

---

### 1.3 Guillotine & Saturation Family — Interactive Transfer Curve + Harmonic Glow

Applies cleanly to **Guillotine** (full), **GlowTube** (dual-stage triode + sag), **PocketGlow** (compact heat/bias), and **Gremlin / Gremlin Deluxe** (transfer curve + live GR compression knee).

- **Inspiration:** FabFilter Saturn 2 live dynamics/drive visualization + Output Thermal reactive field + Goodhertz Tupe honest analog curve.
- **Accent & Surface:** Burnt terracotta `#D95D39` (Guillotine) / warm amber `#DF7A2E` (GlowTube) / crimson `#C83E3B` (Gremlin), shifting subtly across Guillotine's 5 circuits (`A` Tape `#C98A42`, `E` TG `#B8864D`, `N` Iron `#9A8570`, `T` Triode `#D96839`, `P` Pentode `#C84336`) — echoing **Valhalla VintageVerb's** era-shifting color feedback *strictly within warm analog hues*.
- **Canvas Layout (Split Scope, 60% Transfer Curve / 40% Live Harmonic & Transient Strip):**
  - **Left Panel — Transfer Function `y = f(x)` (`[-1..+1]` × `[-1..+1]`):**
    - Reference `y = x` unity diagonal (dashed `rgba(255,255,255,0.16)`).
    - **Direct Drag:**
      - **Vertical drag** → `drive` (`0..10`, Guillotine) / `input` (`0..10`, GlowTube) / `heat` (`0..10`, PocketGlow) / `crush` (`0..10`, Gremlin).
      - **Horizontal drag** → `morph` (`-0.5..+0.5`, Guillotine continuous circuit morph around selected `style`), visually sliding the circuit selector ticks `A · E · N · T · P` across the bottom edge! On GlowTube: horizontal drag → `bias` (`0..1`, asymmetric curve offset). On Gremlin Deluxe: horizontal drag → `crunch` (`0..10`).
    - **Live Harmonic Glow:** Compute instant peak excursion dot `(xIn = inPeak, yOut = f(xIn))` sliding along the transfer curve with a short fading comet trail (5 frames). Draw a **warm inner contour halo** (variable stroke alpha `0.06..0.34`, width `4..12 px`, pure warm amber-to-terracotta—*never* neon outer box-shadow) scaled by `meters[8]` (drive intensity / GR dB). Soft saturation stays honey-amber; Punish + Pentode pushes toward incandescent ember `#E85A34`.
    - **Exact Transfer Math (mirrors [SaturationToys.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/SaturationToys.cpp#L15-L49)):** Replicate `evalAnalogCircuit(x, model)` and `evalMorphedCircuit(x, modelPos)` identically in JS and reuse the C++ helper in JUCE directly!
    - **Live `PUNISH` Latch:** When `punish` is ON (`+18 dB` slam), visibly compress the curve toward horizontal limiting ceiling, overlay faint warm diagonal hazard hatches in the headroom band, and flash an ivory `PUNISH +18 dB` micro-stamp inside the top-left corner.
  - **Right Panel — Harmonic Energy & Transient Guard Strip:**
    - Compact vertical **even vs. odd harmonic balance bar** estimated from curve symmetry (symmetric curve like `P` lights odd harmonics `3rd/5th/7th`; asymmetric `A`/`T` lights even `2nd/4th` in warm brass).
    - **Drive / GR Ballistic Meter** reading `meters[8]` (`0..24 dB`) with peak-hold tick.
    - **Transient Guard (`tguard`, `-1..+1`)** bipolar micro-fader integrated along the bottom (`DUCK ← 0 → SLAM`) — directly drags `tguard` on Guillotine.
    - **Band-pass preview rail** showing `lowcut` (`20..500 Hz` + `thump` bump glyph) and `highcut` (`1.5..22 kHz` + `steep` slope angle) on a compact frequency strip below.
- **JUCE Implementation:** Call `evalMorphedCircuit` directly from a tiny shared DSP header (no duplication!). Use `juce::Graphics::Path` with 64 samples, cached grid image, and `juce::ColourGradient` radial glow clipped strictly inside the scope rect.

---

### 1.4 EchoKid & TimeWarp 93 — Interactive Rhythm Tap Timeline

- **Inspiration:** FabFilter Timeless 3 interactive delay display (draggable taps showing decay, stereo pan, feedback trails) + Baby Audio Spaced Out Echoes rhythm visual clarity + Goodhertz DC19 tempo sync ergonomics.
- **Accent & Surface:** Sage-olive `#6A8D5E` (EchoKid) / vintage CRT teal-slate `#4E8E9E` (TimeWarp 93) on recessed dark olive/slate glass (`#141814` / `#13181B`).
- **EchoKid Bound Parameters ([ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp#L175-L201)):**
  - **X-axis (Time window):** Adaptive `0 .. max(1200 ms, timeMs * 5.2)` showing Primary Tap + 5 decaying feedback repeats (L taps extend *upward* from centerline, R taps extend *downward* on Ping-Pong / Dual modes so stereo bounce reads instantly!).
  - **Tap 1 Handle (Primary Echo Stem):**
    - **Horizontal drag** → adjusts delay time! If `sync` is ON, snaps crisply to the 14 musical divisions (`1/32 .. 2/1`) with subtle vertical beat-grid bars derived from `bpm`. If `sync` is OFF, drags continuously in `ms` (`10..2000`, skew `0.45f`). Hold `Shift` to bypass/fine-tune.
    - **Vertical drag** → adjusts `feedback` (`0..1.05`). Above `0.95`, tail bars tint warm amber `#E3A73B` with a tiny `RUNAWAY` indicator to warn about self-oscillation.
    - **Right-click / badge click on Tap 1** → toggles `sync` (BPM note vs. ms), or press `T` while focused to **Tap Tempo** (Goodhertz pattern).
  - **Secondary Echo / Swing Handle (Tap 2, right-channel echo in Dual / Ping-Pong):**
    - **Horizontal drag** → adjusts `groove` (`-1..+1`), visibly pushing even/R taps earlier or later to swing like a real groove box (mirrors [DelayToys.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/DelayToys.cpp#L124-L129): Dual adds `0.333 + groove * 0.16`, Ping-Pong offsets R by `groove * 0.14`).
    - **Drag with `Alt` held** → nudges `feel` (`-1..+1` Rush / Drag micro-timing, ±6%).
  - **Overlay Telemetry Layers:**
    - **Auto-Duck Envelope Curtain:** When `duck > 0`, draw a soft inverted dark-amber envelope dipping the top edge of the taps in real time from `meters[11]` (`1 - duckGainLast`) and `meters[8]` (`GR dB`), showing exactly when echoes duck behind vocals/drums.
    - **Wobble/Drift Ripple:** Tap vertical stems subtly sway horizontally by `sin(modValue * 2π)` scaled by `wobble` (`0..1`).
    - **High-Cut / Saturation Coloration:** Successive feedback repeat stems darken and round their caps proportionally to `sat` and `highcut` (visually showing tape generation loss across repeats!).
    - **Mode Pill Bar (top-left):** `SINGLE` · `DUAL` · `PING-PONG` · `RHYTHM`.
- **TimeWarp 93 Adaptation ([ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp#L236-L255)):**
  - Two independently draggable stem handles: **Tap A** (`delayA`, `20..1024 ms`, upper lane) and **Tap B** (`delayB`, `20..1024 ms`, lower lane), both scaled visibly by `multiply` (`1x / 2x / 4x / 8x` clock-divider badge shown right on the ruler, e.g. `256 ms × 2 = 512 ms`).
  - Vertical drag on either stem → `feedback` (`0..1.08`).
  - Subtle **bit-crushed stair-step waveform** drawn behind repeats when `bitgrit > 0` or `multiply > 0` (inspired by RC-20 Digital module).
  - Top-right tactile `FREEZE` latch button (`freeze`) + `STUTTER` bar (`stutter`, `0..1`) showing sliced loop divisions.
  - Cross/Parallel/Normal feedback arrow glyphs painted lightly between Lane A and Lane B (`fbmode`).

---

### 1.5 PrismGrain (Crystallizer) — Animated Stereo Grain Cloud

- **Inspiration:** Output Portal's circular/musical granular visualizer + FabFilter dynamic feedback visualization.
- **Accent & Surface:** Warm antique gold `#C99B3B` + pale ivory `#F2EEE6` on deep charcoal-bronze `#151410`.
- **Bound Parameters ([ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp#L286-L303)):**
  - **2D Spatial Field (Stereo Pan × Delay Time):**
    - **X-axis:** Stereo panorama (`L` left edge → `C` center → `R` right edge). Spread radius of active grain capsules scales directly with `scatter` (`0..1`).
    - **Y-axis:** Pitch shift offset (`-2400 ct .. +2400 ct`, with `0 ct` center line and crisp subtle octave/5th guide lines at `-12st, -7st, 0, +7st, +12st, +24st`).
  - **Direct Drag (Primary Grain Cluster Puck):**
    - **Vertical drag** → `pitch` (`-2400..+2400 ct`). Snaps lightly to semitone multiples (`100 ct`) when dragging near `0 / ±500 / ±700 / ±1200` (bypass snap with `Shift` for micro-detuned chorus sheen!).
    - **Horizontal drag (from left/right wing handles on the cloud OR main puck drag X)** → **`splice` (`25..700 ms`, skew `0.5f`)** when dragging outer bracket width, OR **`delay` (`0..1500 ms`)** when dragging the bottom timeline bar. To keep 2D pad dragging dead-simple:
      - Center puck **Y** = `pitch`, **X** = `scatter` (visual cloud width), with a clear ring readout `PITCH +12 st · SCAT 55%`.
      - Outer horizontal bracket handles on the cloud = `splice` (`25..700 ms`).
      - Bottom horizontal scrub lane = `delay` (`0..1500 ms`, skew `0.5f`) with feedback echo ticks fading across `recycle` (`0..0.96`).
    - **Reverse Toggle Glyph (`←` / `→`):** Clicking the directional arrow on the grain capsule flips `reverse` (grains animate tail-first sweeping left with tapered trailing comet heads when Reverse is ON; nose-first right when OFF!).
    - **Harmonic Cloud Chord Badges (top strip):** Clickable pills for `cloud` (`Unison`, `+5th`, `+Oct`, `Maj7`, `Min7`, `5th+Oct`) — immediately spawns a **secondary ghost grain cluster** at the exact interval offset from [DelayToys.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/DelayToys.cpp#L586) (`{0, +7, +12, +11, +10, +19}` semitones!).
- **Particle Simulation (Deterministic Visual Pool — Zero Audio-Thread Allocation):**
  - Pre-allocate a fixed pool of `24` lightweight grain descriptors (JS array of structs / C++ `std::array<GrainParticle, 24>`). Zero `new` / GC per frame!
  - Two anchor phases track `meters[10]` (`grainA_.phaseA`) and a mirrored secondary phase offset scaled by `1.19` (matching [DelayToys.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/DelayToys.cpp#L607)) so grains pulse synchronously with actual audio splices.
  - Each grain draws as a soft rounded capsule with Hann-window taper opacity, length proportional to `splice`, vertical height at `pitch` (Cluster A, solid gold) or `pitch2` (Cluster B, ivory-brass outline), modulated by `outRms` amplitude.
  - When `gateduck > 0`, show subtle duck badge (`DUCK`); `< 0` shows `GATE`.

---

### 1.6 AlterKid (Little AlterBoy) — Vocal Pitch / Formant Target HUD

- **Inspiration:** Clean vocal-engineering telemetry (inspired by modern pitch/formant visualizers & FabFilter Pro-Q 4 piano-note quantization cues).
- **Accent & Surface:** Warm coral-terracotta `#CF6A4E` (pitch) paired with soft parchment-ivory `#E6DEC8` (formant) on matte dark walnut-charcoal `#191515`.
- **Bound Parameters ([ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp#L385-L400)):**
  - **2D Pitch × Formant Coordinate Target (Primary Interactive HUD):**
    - **X-axis:** `formant` (`-12.0 .. +12.0 st`, step `0.1`, subtle labels `DARK / CHEST` left ← `0` → `BRIGHT / HEAD` right).
    - **Y-axis:** `pitch` (`-12.0 .. +12.0 st`, step `0.1`, vertical chromatic tick strip on the left edge showing integer semitones `-12, -7, -5, 0, +5, +7, +12`).
    - **Link Diagonal Lock:** When `link` is ON, draw a faint dashed `45°` diagonal guide `y = x` and couple both axes cleanly during drag so Pitch and Formant move together!
    - **Twin Harmony Ghost Reticle:** When `harmony > 0` (`-12`, `+7`, `+12 st`) and `harmmix > 0.01`, render a secondary dashed circle at `(formant, pitch + harmOffset)` with opacity proportional to `harmmix`.
  - **Live Detected Pitch Strip (top/right compact bar using `meters[11] = detectedHz_`):**
    - Convert `detectedHz_` (`> 20 Hz`) to nearest MIDI note + cents deviation:
      ```js
      const midi = 69 + 12 * Math.log2(hz / 440);
      const noteIdx = ((Math.round(midi) % 12) + 12) % 12;
      const octave = Math.floor(Math.round(midi) / 12) - 1;
      const cents = Math.round((midi - Math.round(midi)) * 100);
      ```
    - Displays crisp tabular readout: `IN: A3  +6 ct` → `OUT: D4` (reflecting `pitch` shift + `mode`).
    - When `mode === Quantize` (`1`), highlight active scale semitone ticks along the left axis (`Chromatic` / `Major` / `Minor` from `scale`) and show subtle target snapping notches.
    - When `mode === Robot` (`2`), display a crisp locked flat pitch indicator + `MIDI` lock badge when `midiNote >= 0`.
  - **Background Formant Spectral Silhouette:** Render the live `vizCurve[32]` (`meters[12..43]`) subtly behind the crosshair as a soft translucent envelope so the user sees the formant bump and pitch bump separating in real time.
  - **Bottom Mini-Strip:** Direct toggle pills for `mode` (`TRANSPOSE` / `QUANTIZE` / `ROBOT`), `link`, and `scale`.

---

### 1.7 ToyBox Rack — `Macro × Recycle` XY Dub Pad (+ Signal Flow Strip)

- **Inspiration:** Baby Audio Transit 2 (one macro sweeping an entire multi-FX chain) + Output Thermal/Portal XY performance pad + Baby Audio Spaced Out central morph joystick *(with damped sensitivity fix!)* + XLN RC-20 v2 reorder/lock bar.
- **Accent & Surface:** Warm brushed brass `#D48C38` on obsidian `#141618` with subtle concentric brass reticle rings (strictly zero neon glow!).
- **Bound Parameters ([ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp#L608-L625)):**
  - **X-axis:** `macro` (`0.0 .. 1.0`, `DRY / TAME` ← `0.50` default detent → `FULL / WET MORPH`).
  - **Y-axis:** `recycle` (`0.0 .. 0.96`, `OPEN` bottom → `DUB LOOP / SELF-FEED` top). Above `0.80`, draw subtle warm amber caution arc ticks reminding the player of runaway feedback protection.
  - **Damped Feel (fixing Spaced Out criticism):** Dragging inside the pad maps directly to normalized `[0..1]`, with **optional relative drag** on `Shift` (5× slower precision) and a `18 px` soft detent magnetic snap near `macro = 0.50` / `recycle = 0.0` (overridable with `Shift`). Double-click resets to `(0.50, 0.0)`.
  - **Live Orbital Feedback Inside the Pad:**
    - Concentric feedback rings pulse softly outward from the puck at a radius and speed proportional to `recycle` and `meters[11]` (`auxValue`).
    - When `parallel` (`DryMid / WetSide`) > `0`, render a subtle horizontal split arc indicating stereo side immersion.
    - Right edge integrated vertical **Global Mix / Magnitude Bar** (RC-20 inspiration!) mapped to `mix` (`0..1`): as Global Mix pulls down toward `0`, visually desaturate the pad's brass ring intensity toward neutral slate grey so bypass/parallel blend is immediately readable!
  - **Mini Recycle Filter Strip (under the XY pad):** Compact dual-thumb frequency band showing `reclc` (`20..1500 Hz`) and `rechc` (`800..18000 Hz`) + `recshift` (`-12..+12 st`) badge (`LOOP: 140 Hz – 6.5 kHz · +0 st`).
  - **8-Slot Signal Flow Bar (FabFilter Instance List / RC-20 strip):** Directly alongside or above the XY pad inside the rack header bar, show compact live level blocks for slots `0..7` reading `meters[44..51]`. Clicking a slot scrolls/focuses its mounted hardware module; muted/bypassed slots dim cleanly.

---

### 1.8 Compact Visualizer Summary Matrix (Remaining 15 Plugins)

So no plugin falls back to a passive 76 px line, every category maps to one of the reusable core engines:

| Category | Plugins | Reusable Interactive Display | Primary Direct Drag |
| :--- | :--- | :--- | :--- |
| Saturation & Dynamics | `GlowTube`, `PocketGlow`, `Gremlin`, `GremlinDeluxe` | Transfer Curve + GR Strip (§1.3) | Y = Drive/Input/Heat/Crush · X = Bias/Crunch |
| Echo & Granular | `EchoKidJr`, `PocketTap` | Tap Timeline (§1.4) | X = Time/Div · Y = Feedback |
| Plates & Spaces | `UltraPlate`, `PocketPlate` | Decay Envelope (§1.2 variant) | X = Pre-Delay · Y = Decay · Wheel = Tilt |
| Pitch & Width | `WideShift`, `PocketShift` | Stereo Vector / Haas Spread Arc | Y = Mix · X = Focus / Detune (`corr` needle live!) |
| Modulation & Filters | `FreakFilter1`, `FreakFilter2` | Dual/Single Resonant Filter Plot | X = Freq (`freq`/`freq1`) · Y = Res · Wheel = Dirt |
| Modulation & Filters | `PhaseQueen` | Notch/Peak Sweep Scope + Barberpole arrow | X = Center Freq · Y = Resonance (`-0.95..+0.95`) |
| Modulation & Filters | `PanBox` | 180° Stereo Radar Arc + Live Dot | X = Offset · Y = Width · Wheel = Haas |
| Modulation & Filters | `TremoloBox` | Beat-Synced Wave/Gate Pattern Scope | X = Rate/Div · Y = Depth · Wheel = Groove |

---

## 2. Pro-Audio Rotary Knob Interaction Physics & Accessibility

All rotary knobs across both **Web (`web/src/hardware-controls.js`)** and **JUCE (`plugins/shared/ToysLookAndFeel.*` + custom `ToysKnob` subclass)** MUST share identical muscle-memory feel.

### 2.1 Pointer & Drag Physics

| Interaction | Behavior & Exact Constants | Rationale |
| :--- | :--- | :--- |
| **Vertical drag (default)** | Linear vertical travel: **`200 px` = full normalized sweep (`0.0 → 1.0`)**. Moving **up** increases value; **down** decreases. | Exact pro-audio sweet spot (matches DAW/plugin muscle memory; comfortable on both mouse & laptop trackpad without arm fatigue). |
| **Optional speed assist** *(toggle/JUCE)* | Keep linear `200 px` as default for predictability. If enabled, slow moves (`< 2 px/event`) damp to `0.65×`, fast flicks (`> 12 px/event`) accelerate up to `1.4×` (FabFilter feel). | Predictable linearity wins for A/B recall; `Shift` handles precision deterministically. |
| **`Shift` + drag (fine-tune)** | **`5×` precision** → `1000 px` full sweep (`0.2×` sensitivity). **CRITICAL:** Anchor `startNorm` & `startY` dynamically when `Shift` toggles mid-drag so the knob never jumps! | Prevents the #1 bug in web audio knobs (value leaping on mid-drag Shift press/release). |
| **`Double-click` & `Alt/Option+click`** | **Reset to catalog `defaultVal`** immediately (with crisp 80 ms arc settle transition on non-reduced-motion). **Text entry** opens via `Shift+Double-click`, clicking the **value readout pill**, or pressing `Enter`/`E` while focused (resolving FabFilter's double-click text-entry vs. Pro-audio double-click reset cleanly—reset stays zero-friction on the knob cap, text entry stays one click away on the readout pill!). | Honors both the brief's reset expectation and FabFilter's exact-value entry workflow without modal clash. |
| **`Ctrl/Cmd + click` (optional alias)** | Also reset to `defaultVal` when not modifying a drag (matches FabFilter's desktop shortcut). | Rewards users arriving from FabFilter. |
| **Mouse wheel / trackpad scroll** | **Standard step:** `1/60` of normalized range per `100 px` wheel delta (or `1` discrete step on `Choice`/stepped params like `midfreq`, `oversample`).<br>**`Shift` + wheel:** `1/300` normalized (`5×` finer).<br>**Debounce trackpad momentum:** `deltaY` normalized via `clamp(deltaY / 100, -1, 1)` (respecting `deltaMode === 1` lines × `16 px`). **Always `e.preventDefault()`** when hovered + focused/active so the rack viewport doesn't accidentally scroll while twisting a knob. | Smooth on both notched mouse wheels and macOS/Windows precision touchpads. |
| **Linked parameter drag (`Alt` + drag)** *(where applicable)* | Optional future hook for gain-compensated pairs (e.g., `drive` ↑ automatically pulls `output` ↓ proportionally, FabFilter pattern). | Zero interference with `Alt+click` reset (differentiate click vs. drag `> 4 px`). |
| **Pointer lock / edge clamping** | Use `setPointerCapture` (Web) so dragging past window edges keeps tracking smoothly; clamp normalized value to `[0.0, 1.0]`. Hide cursor subtly or keep `ns-resize` during active drag. | Native-feeling infinite vertical stroke. |

#### Mid-Drag Shift Anchor Snippet (Web Reference — Prevents Jump Bugs)
```js
let lastY = 0;
let norm = toNorm(currentVal, spec);
let activeShift = false;

onPointerDown(e) {
  knob.setPointerCapture(e.pointerId);
  lastY = e.clientY;
  activeShift = e.shiftKey;
  knob.dataset.dragging = 'true';
}
onPointerMove(e) {
  if (!knob.hasPointerCapture(e.pointerId)) return;
  const dy = lastY - e.clientY; // up = positive
  lastY = e.clientY;
  const sensitivity = e.shiftKey ? 1 / 1000 : 1 / 200; // 5x fine with Shift
  norm = Math.min(1, Math.max(0, norm + dy * sensitivity));
  setValue(fromNorm(norm, spec));
}
```
Notice delta-accumulated `lastY` completely eliminates mid-drag jump when `Shift` is pressed or released!

### 2.2 Arc Geometry: Unipolar vs. Bipolar & Modulation Rings

- **Angular Sweep (exact radians matching JUCE `0 = 12 o'clock`):**
  - **7-o'clock start:** `startAngle = 225°` (`-135°` from 12 o'clock = `-2.356194 rad` in JUCE; `135°` in SVG/Canvas where `0° = 3 o'clock`).
  - **5-o'clock end:** `endAngle = 495°` (`+135°` from 12 o'clock = `+2.356194 rad` in JUCE; `405°` in SVG/Canvas).
  - **Total sweep:** `270°` (`4.712389 rad`).
  - **12-o'clock center (bipolar zero):** `centerAngle = 0°` in JUCE (`-90°` / `270°` in SVG/Canvas).
- **Auto-Detection Rule for Bipolar Knobs:**
  A parameter renders as **bipolar** iff `minVal < 0 && maxVal > 0 && Math.abs(defaultVal) < 0.01` (or explicit `bipolar: true` flag):
  - Examples in TOYS: `tone (-1..1)`, `morph (-0.5..0.5)`, `tguard (-1..1)`, `bass/treble (-12..12 dB)`, `groove/feel (-1..1)`, `shimdrift (-1..1)`, `gateduck (-1..1)`, `pitch/formant (-12..12 st)`, `recshift (-12..12 st)`, `low/mid/high (-15..15 dB)`, `offset (-1..1)`, `res (-0.95..0.95)` on PhaseQueen, `spread/depth (-1..1)`, `tilt (-1..1)`, `evo (-1..1)`.
  - **Visuals:** Crisp **12-o'clock detent tick notch** at top of the arc track; active value arc fills **clockwise** from 12 o'clock when `> 0`, **counter-clockwise** from 12 o'clock when `< 0`, and draws *empty* (single dot) at `0` so zero is unmistakable across a whole faceplate.
- **Unipolar Knobs (`min >= 0` or asymmetric defaults):**
  - Active value arc fills **clockwise** from 7 o'clock (`0.0`) to current angle.
  - Optional faint **default marker pip** outside the track at `toNorm(defaultVal)` so engineers instantly see how far a control moved from init!
- **Outer Modulation / Telemetry Ring (FabFilter Saturn 2 + Goodhertz pattern):**
  - Concentric outer ring (`trackR + 4.5 px`, stroke width `2.0 px`, round linecap) drawn *outside* the main value arc.
  - Originates from the **current knob angle** and sweeps live toward the modulated angle:
    - On **mod-driven targets** (`TremoloBox depth`, `PhaseQueen center`, `EchoKid wobble`, `PanBox offset`, `NebulaBlender orbit`, `PrismGrain pitch`): oscillates dynamically using `meters[10]` (`modValue`).
    - On **dynamics/drive targets** (`Guillotine drive`, `Gremlin crush`, `Klang-Q silk`, `EchoKid duck`): renders a subtle amber/terracotta live activity arc from `meters[8]` (`gainReductionDb`), plus a tiny **Goodhertz-style `▼` indicator pip** marking live trigger level.
    - **Color coding:** Single-source modulation inherits the plugin's warm hardware accent (`#D48C38` / `accentHex`); multi-source/override uses high-contrast ivory-gold `#E3B44C` (distinct from purple/neon!).
- **Recommended Knob Sizes (hierarchical, XLN RC-20 "Big Knob" rhythm):**
  - **Hero Knob:** `72–84 px` (e.g., Guillotine `Drive`, AlterKid `Pitch`/`Formant`, EchoKid `Time`, ToyBox `Global Mix`).
  - **Primary Knob:** `52–60 px` (core faceplate parameters).
  - **Secondary / X-MOD Knob:** `40–44 px` (X-MOD strip, filters, rack slot inline mini-knobs: `32–36 px`).
  - **SVG / Canvas layering:** Keep dial shadow, metallic cap, indicator notch, and tick ring inside `aria-hidden="true"` visual wrapper; render crisp `0.5 px` radial tick marks (11 ticks for unipolar, 13 with taller center tick for bipolar).
- **JUCE Custom `ToysKnob` Behavior:**
  - Subclass `juce::Slider` to override `mouseDoubleClick` (reset to default), `mouseDown`/`mouseDrag` (check `e.mods.isAltDown()` click-to-reset, `setVelocityBasedMode(false)`, `setMouseDragSensitivity(200)` with `Shift` automatically handled via JUCE's built-in fine-mode multiplier—or explicitly override `proportionOfLengthToValue` drag scale to exact `5×`!).
  - Call `slider.setDoubleClickReturnValue(true, spec.defaultVal)` AND `slider.setSliderStyle(juce::Slider::RotaryVerticalDrag)` (vertical-only drag prevents accidental horizontal wobble!).
  - Add `bipolar` property via `slider.getProperties().set("bipolar", isBipolar)` and live modulation excursion via `slider.getProperties().set("modDelta", delta)` so `ToysLookAndFeel::drawRotarySlider` draws centered bipolar arcs + outer modulation rings seamlessly!

### 2.3 Live Readout Formatting & Smart Text Entry

Formatting rules applied consistently in **both** JS (`formatParamValue`) and C++ (`withStringFromValueFunction`):

| Parameter Type / Unit | Format Rule | Examples | Smart Text-Entry Accepted Inputs |
| :--- | :--- | :--- | :--- |
| Frequency (`Hz`) | `< 100 Hz`: 1 dec · `100–999 Hz`: integer · `≥ 1000 Hz`: `kHz` with 2 sig figs | `60.0 Hz`, `480 Hz`, `2.30 kHz`, `15.0 kHz` | `1k`, `2.4k`, `440`, `A4` (`440 Hz`), `C#3+13` (note + cents!) |
| Time (`ms` / `s`) | `< 100 ms`: 1 dec · `100–999 ms`: integer · `≥ 1000 ms` (or unit `s`): `s` with 2 dec | `12.5 ms`, `375 ms`, `2.40 s`, `18.0 s` | `375`, `1.2s`, `1/4`, `1/8T`, `1/4D` (note → ms at current BPM!) |
| Gain / Level (`dB`) | Explicit `+` sign when `> 0`; `−` Unicode minus (`\u2212`) when `< 0`; 1 decimal | `+6.5 dB`, `0.0 dB`, `−3.2 dB` | `+3`, `-6.5`, `2x` (`+6.02 dB`), `0.5x` (`-6.02 dB`) |
| Pitch (`st` / `ct`) | Explicit `+` / `−`; `st`: 1 decimal; `ct`: integer | `+12.0 st`, `−4.5 st`, `+700 ct` | `+1oct` (`+12 st`), `-7`, `0` |
| Normalized `0..1` (Mix, Depth, Texture, etc.) | Display as **`0% .. 100%`** integer (never raw `0.38`!) | `38%`, `100%`, `0%` | `50%`, `0.5`, `50` |
| Bipolar `-1..+1` (Tone, Groove, Drift) | Display as signed **`−100% .. +100%`** or contextual tag (`L50 / C / R50` for Pan, `DUCK / GATE` for Gate/Duck) | `−25%`, `0%`, `+42%` | `-25%`, `0`, `center` |
| Drive / Heat / Crush (`0..10`) | 1 decimal (or 2 while `Shift` fine-tuning) | `3.5`, `8.2`, `10.0` | `5.5`, `50%` |
| BPM | 1 decimal when fractional, else integer | `120 BPM`, `128.5 BPM` | `92`, `140` |
| Choice / Enum | Exact choice label | `Ping-Pong`, `1/8D`, `Gold 240` | Arrow cycle / dropdown |

**CSS Requirement:** Every numeric readout MUST set `font-variant-numeric: tabular-nums;` so digits never jitter horizontally while dragging or modulating.

### 2.4 Full ARIA `role="slider"` & Keyboard Accessibility Contract

Because `<input type="range">` cannot express a native rotary dial with custom SVG arcs, bipolar ticks, and live modulation rings without losing visual fidelity, TOYS rotary knobs implement the complete **WAI-ARIA Authoring Practices Slider Pattern** (with an optional screen-reader-friendly focus ring):

```html
<div class="toy-knob" data-param="drive" data-bipolar="false">
  <span class="toy-knob-label" id="lbl-guillotine-drive">DRIVE</span>
  <div class="toy-knob-control"
       role="slider"
       tabindex="0"
       aria-orientation="vertical"
       aria-labelledby="lbl-guillotine-drive"
       aria-valuemin="0"
       aria-valuemax="10"
       aria-valuenow="3.5"
       aria-valuetext="3.5"
       aria-description="Analog saturation drive; press Shift+Arrow for fine tuning, R to reset, Enter to type value">
    <!-- Pure visual SVG dial; hidden from AT to avoid duplicate readout -->
    <svg aria-hidden="true" focusable="false" viewBox="0 0 64 64">...</svg>
  </div>
  <!-- Clicking readout pill opens inline text entry -->
  <button type="button" class="toy-knob-readout" aria-label="Edit Drive value">3.5</button>
</div>
```

**Mandatory Attribute & Event Rules:**
1. **`aria-valuenow`** MUST update synchronously on *every* pointer, wheel, keyboard, and preset-load mutation (never stale!).
2. **`aria-valuetext`** carries the exact formatted string with units (`"2.30 kHz"`, `"+6.5 dB"`, `"38%"`, `"Ping-Pong"`), mirroring the visible readout so screen readers announce human meaning instead of raw floats.
3. **`aria-valuemin` / `aria-valuemax`** reflect the *true* parameter domain (not `0..100` unless it's a percentage).
4. **Full Keyboard Map (focused knob):**
   - `ArrowUp` / `ArrowRight`: `+1/50` normalized (or `+1` step on stepped/choice params).
   - `ArrowDown` / `ArrowLeft`: `−1/50` normalized (or `−1` step).
   - `Shift` + Arrow: `5×` finer (`1/250` normalized).
   - `PageUp` / `PageDown`: `±1/10` normalized (`±10%`).
   - `Home` / `End`: jump to `minVal` / `maxVal`.
   - `r` / `R` / `Backspace` / `Delete`: reset to `defaultVal`.
   - `Enter` / `e`: focus/open inline numeric text entry (`Escape` cancels, `Enter` commits).
   - `t` / `T` (only on time/delay/rate controls): **Goodhertz-style Tap Tempo** (average last 3 inter-tap intervals within `200..2500 ms`!).
5. **Focus Visibility:** Crisp `:focus-visible` 2 px warm-ivory/accent dashed outer ring (`outline: 2px solid var(--ink-primary); outline-offset: 3px;`)—never suppress outlines!
6. **Minimum Touch Target (WCAG 2.5.8):** Hit wrapper is always `>= 44 × 44 CSS px` even on compact `34 px` rack mini-knobs.
7. **Single-Pointer Alternative (WCAG 2.5.7):** Every dragging action (knobs + visualizer nodes) has a non-drag equivalent (`click` readout to type, keyboard arrows, discrete preset/mode pills).
8. **JUCE Parity:** Configure `juce::Slider::setTitle(spec.name)`, `setDescription(tooltip)`, `setAccessible(true)` so VoiceOver (macOS) and Narrator/NVDA (Windows) read the exact parameter name, formatted text value, and allow native screen-reader stepping.

---

## 3. Boutique Layout Hierarchy, Preset/A-B Ergonomics & Typography

### 3.1 Disciplined 4-Zone Single-Plugin Architecture

Synthesizing Valhalla's calm poster grid, FabFilter's hero display, Goodhertz's progressive disclosure, and Soundtoys' tactile hardware authority:

```text
┌─────────────────────────────────────────────────────────────────────────────┐
│ ZONE 1: SLIM UTILITY HEADER (44 px)                                         │
│ [● BYP]  TOY NAME (display) · LINEAGE   [◀ Preset Name ★ ▼ ▶]  [A|B ⇄] [↶ ↷]│
│                                                    [🔒 MIX] [••• ADV/X-MOD] │
├─────────────────────────────────────────────────────────────────────────────┤
│ ZONE 2: HERO INTERACTIVE VISUALIZER (190–240 px, recessed glass bezel)      │
│  [IL/IR]  Direct-manipulation canvas (EQ / Morph / Curve / Taps /    [OL/OR]│
│   VU/LED  Grain Cloud / Pitch-Formant HUD / Rack XY Dub Pad)         VU/LED │
│           (optimistic 0ms preview + live meters[0..51] overlay)             │
├─────────────────────────────────────────────────────────────────────────────┤
│ ZONE 3: PRIMARY CORE CIRCUIT FACEPLATE (generous spacing, Hero → Primary)   │
│  Structured signal-flow columns (INPUT → CIRCUIT/SHAPE → TONE → OUTPUT/MIX) │
│  Real rotary knobs (72px Hero, 54px Primary), tactile switches, jewel lamp  │
├─────────────────────────────────────────────────────────────────────────────┤
│ ZONE 4: X-MOD UPGRADE STRIP (subtle recessed tray, distinct brass pinstripe)│
│  Compact 42px knobs for TOYS' creative X-MOD params (collapsible if crowded)│
├─────────────────────────────────────────────────────────────────────────────┤
│ ZONE 5: SELF-DOCUMENTING STATUS READOUT BAR (24 px, Valhalla/RC-20 pattern) │
│  "DRIVE · 3.5 — Analog input saturation before soft clip (Shift=fine, Dbl=0)"│
└─────────────────────────────────────────────────────────────────────────────┘
```

**Why this fixes v1 immediately:**
- In v1, the top bar steals focus, the scope is a passive `76 px` strip in the transport bar, and all parameters sit in an undifferentiated uniform grid of horizontal range inputs.
- In v2, the **eye hits the hero visualizer first** (Zone 2), **hands go straight to 1–2 hero knobs or draggable nodes** (Zone 2–3), **advanced X-MOD depth stays cleanly separated** (Zone 4), and **zero tooltip clutter pollutes the faceplate** because Zone 5 explains whatever control you hover or focus.

### 3.2 Color Restraint & Era/Model Surface Tinting (No Purple-on-Dark, No Neon)

Keep 85%+ of every UI inside disciplined matte architectural neutrals:
- **Outer Chassis:** `#131416` | **Anodized Rail:** `#1A1C1F` | **Recessed CRT / Scope Well:** `#0C0D0E`
- **Primary Ink (labels & active values):** `#F2EEE6` (warm ivory, ~13:1 contrast on `#212327`)
- **Secondary Ink (units, ticks, axis grid):** `#A8A296` (~5.8:1 contrast—WCAG AA compliant!)
- **Muted Ink (inactive hints):** `#7E7970` (large/decorative ticks only)
- **Bevel Hairlines:** Top specular `rgba(255,255,255,0.08)`, bottom drop `rgba(0,0,0,0.68)`.
- **Valhalla-Inspired Subtle Model Tint Rule (strictly warm/mineral):** Switching hardware voicing gently nudges only the panel undertone (`±6°` hue, `< 12%` saturation) + active accent ink:
  - `Guillotine` A→E→N→T→P shifts undertone from warm walnut-tape charcoal `#24211E` to dark iron-slate `#212325` to ember-oxidized `#261F1D`.
  - `UltraPlate` steel models (`Classic 140` / `Stock 4000`) use cool gunmetal `#222425` + champagne `#B89F62`; `Gold 240` shifts subtly warmer `#25231E` + pale gold `#CEB472`.
  - **Forbidden:** Purple, indigo, violet, magenta, hot cyan (`#00FFFF`), glowing neon green (`#00FF00`), or drop-shadow glow borders.
- **RC-20 "Magnitude" Saturation Coupling:** On any plugin with a `mix` parameter (`0..1`) and on ToyBox Rack's Global Mix, attenuate the active visualizer accent saturation subtly via `accentAlpha = 0.38 + 0.62 * mix` so `Mix = 0%` looks visibly quiescent/monochrome and `Mix = 100%` glows with full warm ink authority!

### 3.3 Preset Browser Ergonomics (FabFilter Pro-Q 4 + Output + Goodhertz)

Upgrade the bare `<select>` / `juce::ComboBox` to a **fast, non-blocking studio preset bar + popover drawer**:

1. **Inline Header Pill:** `[ ◀ ]  [ Preset Name •  (Category)  ▼ ]  [ ★ ]  [ ▶ ]`
   - `◀` / `▶` buttons step sequentially with zero clicks into menus (also mapped to `[` and `]` keys!).
   - **`•` dirty dot:** Subtle amber dot beside the preset name appears the instant *any* parameter diverges from the loaded preset (clears on re-load or Save).
   - **`★` favorite toggle:** One click marks favorites persisted in `localStorage` (Web) / JSON user folder (JUCE).
2. **Dropdown / Drawer Layout (opens cleanly over Zone 2–3, dismissed on `Esc` or click-outside):**
   - **Top search input** (auto-focused): live substring filter matching *name*, *category*, *lineage*, and *tags*.
   - **Category / Tag pill strip:** Single-row filter chips (`All`, `★ Favorites`, plus dynamic catalog categories like `Drums`, `Vocals`, `Synth`, `Guitar`, `Ambient`, `Lo-Fi`, `Mix Bus`, `Creative` from [ToyCatalog.cpp](file:///home/antigravity/simon-lowes/Toys/dsp/processors/ToyCatalog.cpp)).
   - **Keyboard audition contract (FabFilter pattern):** `ArrowUp/Down` moves highlight, `Right Arrow` auditions preset *without closing*, `Enter` loads & closes, `Esc` restores or closes cleanly.
   - **Goodhertz Mix Lock (`🔒 MIX`):** Toggling locks `mix` (and optionally `output` / `autogain`) across preset switches so engineers can audition radical patches at consistent loudness/wet balance!
   - **Actions footer:** `Save User Preset`, `Copy Patch`, `Paste Patch`, `Init / Default`.
   - **Web bonus:** Save/export individual preset JSON + Rack chain patch JSON (already exposed via `toys_rack_get_state_json` / `toys_rack_set_state_json`).

### 3.4 A/B Compare, Undo/Redo & Loudness-Safe Workflow

- **Current JUCE gap:** [ToysPluginEditor.cpp](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginEditor.cpp#L23-L32) has a single toggling button (`State: A` / `State: B`) with **no Copy `A→B` button**, **no Undo/Redo**, and **no Web studio A/B parity**.
- **Required Upgrade (Web & JUCE):**
  1. **Segmented `A | B` Switch:** Always show *both* `A` and `B` buttons simultaneously so you see which slot is live at a glance (lit warm ivory pill vs. quiet muted slot). Clicking `B` saves current state into `A` and loads `B` (and vice-versa).
  2. **Copy `A → B` (or `B → A` when viewing B) button:** One click clones the active state into the alternate slot before pushing an experiment (`Drive 3.5 → 8.0`).
  3. **Undo / Redo (`↶` `↷`):**
     - **JUCE:** Add `juce::UndoManager undoManager_;` member on `ToysPluginProcessor` and pass `&undoManager_` into `apvts_` constructor ([ToysPluginProcessor.cpp:14](file:///home/antigravity/simon-lowes/Toys/plugins/shared/ToysPluginProcessor.cpp#L14) currently passes `nullptr`!). Bind `Cmd/Ctrl+Z` and `Cmd/Ctrl+Shift+Z`.
     - **Web:** Lightweight ring-buffer history (`max 64` snapshots, coalescing continuous drag gestures into **one** undo step committed on `pointerup`!).
  4. **ToyBox Rack Macro/Slot Locks (RC-20 v2 pattern):** Keep per-slot `BYP` / `SOLO` / `MIX` visible on every mounted module, plus drag-handle reordering wired directly to `toys_rack_move_slot(fromIdx, toIdx)`.

### 3.5 Goodhertz / Valhalla Typographic Precision

#### Web Font Stack (avoid generic Inter/Roboto SaaS feel)
- **Display / Plugin Wordmark:** `'Space Grotesk'` (already loaded in [index.html](file:///home/antigravity/simon-lowes/Toys/web/index.html#L11), weights `600–700`, tight tracking `-0.025em`) — OR optional condensed grotesque accent (`'Barlow Condensed'` / `'Oswald'` at `600–700` for silkscreen rack unit model plates, evoking hardware badges & Goodhertz Nickel Gothic).
- **UI Labels & Micro-silkscreen:** `'Space Grotesk'` `500–600`, `UPPERCASE`, generous tracking `+0.08em .. +0.12em` for small sizes (`9.5–10.5 px`).
- **Numeric Readouts, Meters, Axis Scales, Preset Codes:** `'JetBrains Mono'` `400–600` (already loaded!), **`font-variant-numeric: tabular-nums;`**, zero kerning jitter.

#### Type Scale & Hierarchy Rules
| Role | Size | Weight | Tracking | Case | Alignment | Notes |
| :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| Plugin Wordmark (Valhalla anchor) | `22–26 px` | `700` | `-0.02em` | Title / All-caps | Left | Dominant, instant plugin recognition |
| Lineage Subtitle | `9.5 px` | `600` | `+0.11em` | UPPERCASE | Left | Plugin accent at 85% luminance |
| Section Divider Label | `9.5 px` | `700` | `+0.12em` | UPPERCASE | Left | Hairline rule extending right (`CORE ──────`) |
| Knob Silkscreen Label | `10 px` | `600` | `+0.09em` | UPPERCASE | Center | Max 12 chars; auto-condense scale if tight |
| Numeric Value Readout | `11 px` | `500` | `0.00em` | Mixed units | Center | `tabular-nums`, clickable to edit |
| Scope Axis Ticks | `9 px` | `400` | `+0.02em` | Mixed (`1k`, `−6`) | Right/Center | `rgba(242,238,230,0.45)` |
| Bottom Help / Context Bar | `11 px` | `400` | `+0.01em` | Sentence | Left | Updates on hover/focus (Valhalla pattern) |

#### Goodhertz Coldtype Anti-Truncation Principle
- Never let long parameter names (`Transformer Air`, `Dispersion Chirp`, `DryMid / WetSide`) wrap awkwardly to 2 unequal lines or collide with neighboring knobs.
- **Concrete rule:** On Web, provide a short silkscreen `label` override table (`"Transformer Air"` → `"AIR"`, `"Dispersion Chirp"` → `"CHIRP"`, `"Auto-Duck"` → `"DUCK"`, `"SubGuard SC"` → `"SUB SC"`, `"Dynamic Silk"` → `"SILK"`, `"DryMid / WetSide"` → `"M/S SPLIT"`) while keeping the **full descriptive name** in `aria-label` and Zone 5's bottom readout bar! If a font supports `wdth` variable axis (or in JUCE via `Graphics::drawFittedText(text, rect, Justification::centred, 1, 0.80f)` horizontal compression min scale `0.80`), labels remain razor-sharp on a single baseline at every viewport width.

#### JUCE Typography Note
Bundle a clean OTF/TTF pair (e.g., `SpaceGrotesk-Bold.ttf` / `SpaceGrotesk-Medium.ttf` and `JetBrainsMono-Regular.ttf` via `juce_add_binary_data` if licensed under SIL OFL—both are open-source OFL!) so native VST3/AU/CLAP editors look crisp and identical across macOS, Windows, and Linux without falling back to mismatched OS system sans fonts.

---

## 4. Implementation Checklists & Acceptance Criteria (Wave 2 Handoff)

### For Web Studio Implementers
1. **Expose `skew` in catalog JSON** (`wasm/toys_wasm_bridge.cpp` — tiny 1-line addition `<< ",\"skew\":" << p.skew`) OR temporarily mirror skews in JS until rebuilt.
2. **`hardware-controls.js`:** Rotary knob component with `200 px` vertical sweep, `Shift` 5× delta-anchored fine drag, `Double-click`/`Alt+click` reset, click-readout smart text entry (`1k`, `A4`, `1/8T`, `2x`, `50%`), normalized scroll wheel, bipolar 12-o'clock vs. unipolar 7-to-5 arcs, live modulation/GR outer ring, full `role="slider"` + keyboard map (`T` tap-tempo on time params), `≥ 44×44 px` touch target.
3. **`visualizer.js`:** Dispatch by `slug` to concrete direct-manipulation renderers:
   - `klangq` → 3-band draggable EQ + Silk GR ribbon (§1.1)
   - `nebulablender` → 2D Gate/Reverse/Decay/Bloom morph pad (§1.2)
   - `guillotine`, `glowtube`, `pocketglow`, `gremlin`, `gremlindeluxe` → Transfer curve + harmonic/GR strip (§1.3)
   - `echokid`, `echokidjr`, `timewarp93`, `pockettap` → Rhythm tap timeline (§1.4)
   - `prismgrain` → Stereo grain cloud (§1.5)
   - `alterkid` → Pitch × Formant HUD + `detectedHz_` note readout (§1.6)
   - `toyboxrack` → `Macro × Recycle` XY dub pad + Global Mix desaturation + 8-slot signal strip (§1.7)
   - Remaining plugins (`ultraplate`, `pocketplate`, `wideshift`, `pocketshift`, `freakfilter1/2`, `phasequeen`, `panbox`, `tremolobox`) → category visualizers (§1.8)
4. **Preset / A-B / Status Bar:** Segmented `A | B` + `Copy A→B`, 64-step Undo/Redo, searchable/tagged/favorited preset popover with `🔒 MIX` lock and `[` / `]` stepping, bottom context readout bar (Zone 5).

### For Native JUCE Implementers
1. **UndoManager:** Add `juce::UndoManager undoManager_;` on `ToysPluginProcessor` and pass to `apvts_` constructor.
2. **Knob physics:** `ToysKnob` (`RotaryVerticalDrag`, `200 px` sweep, `Shift` 5× fine, double-click & `Alt+click` reset, bipolar property, live modulation ring painted in `ToysLookAndFeel::drawRotarySlider`, `setAccessible(true)`).
3. **Interactive Displays:** Base class `ToysInteractiveDisplay : public juce::Component` subclassed for Klang-Q, NebulaBlender, Saturation Transfer, Echo/TimeWarp Timeline, PrismGrain Cloud, AlterKid HUD, and ToyBox Rack XY Pad — wrapping parameter writes in `beginChangeGesture()` / `endChangeGesture()`.
4. **Layout & Polish:** 5-zone frame (Header with `A|B` + `Copy` + `Undo/Redo` + Preset prev/next + `Mix Lock`, Hero Display `190 px+`, Core Circuit faceplate, X-MOD strip, Bottom self-documenting hint bar).

### Concrete Acceptance Criteria
- Zero purple-on-dark colors, zero neon glowing box-shadows, zero horizontal `<input type="range">` sliders for primary knob parameters.
- Every one of the 7 signature visualizers modifies live audio parameters smoothly at 60 fps (Web) / 30–60 fps (JUCE) while displaying optimistic 0 ms curve preview + live `meters[0..51]` telemetry.
- Dragging any knob upward `200 px` spans full range; holding `Shift` mid-drag smoothly slows 5× with **zero value jump**; double-clicking resets to catalog default; pressing `Tab` focuses every knob and keyboard arrows update both DSP and `aria-valuetext`.
- Switching presets with `🔒 MIX` engaged keeps Mix unchanged; clicking `B` after tweaking `A` toggles cleanly with zero audio clicks.

---

## 5. Primary Research Sources Consulted
- FabFilter Pro-Q 4 Help — [Knobs](https://www.fabfilter.com/help/pro-q/using/knobs), [Display & Workflow](https://www.fabfilter.com/help/pro-q/using/eqdisplay), [Loading Presets](https://www.fabfilter.com/help/pro-q/presets/loadingpresets), [Instance List](https://www.fabfilter.com/help/pro-q/using/instance-list)
- FabFilter Saturn 2 Manual — [Target Level Modulation Indicators & Multiband Display](https://www.fabfilter.com/downloads/pdf/help/ffsaturn2-manual.pdf)
- FabFilter Timeless 3 Help — [Overview & Interactive Delay Display](https://www.fabfilter.com/help/timeless/using/overview)
- FabFilter Pro-R 2 Overview — [Decay Rate EQ (blue) vs. Post EQ (yellow)](https://tabmuse.com/create-planetscapes-of-reverb-with-fabfilter-pro-r-2/)
- Goodhertz Megaverb Manual — [Interactive Sketch, Gate Sensitivity Meter, Tap Tempo & Mix Lock](https://goodhertz.com/megaverb/manual/)
- Goodhertz Typography & Coldtype — [Announcing: Coldtype](https://goodhertz.com/tonal/announcing-coldtype/) & [DC19 Fonts In Use](https://fontsinuse.com/uses/63100/dc19-audio-plugin)
- Goodhertz Loudness Manual — [Momentary/Short-Term/Long-Term Meter Layering](https://goodhertz.com/loudness/manual/)
- Valhalla DSP — [Minimalism In Plugin GUIs (Swiss School & Self-Documenting Bar)](https://valhalladsp.com/2017/05/25/minimalism-in-plugin-guis/) & [VintageVerb Color Modes](https://valhalladsp.com/shop/reverb/valhalla-vintage-verb/)
- Baby Audio — [Spaced Out Official Manual](https://babyaud.io/docs/spaced-out-manual) & [Transit 2 Manual](https://babyaud.io/docs/transit-2-manual)
- XLN Audio — [RC-20 Retro Color v2 Overview](https://www.xlnaudio.com/products/addictive_fx/effect/rc-20_retro_color) & [Getting Started Guide](https://support.xlnaudio.com/hc/en-us/articles/40330700209309-Getting-started)
- Output — [Thermal Main Page](https://support.output.com/en/articles/10297861-main-page) & [Output FX Bundle Review (XY Pads & Tag Browser)](https://pluginoise.com/is-output-bundle-worth-it/)
- WAI-ARIA — [MDN `slider` role reference](https://developer.mozilla.org/en-US/docs/Web/Accessibility/ARIA/Reference/Roles/slider_role)
