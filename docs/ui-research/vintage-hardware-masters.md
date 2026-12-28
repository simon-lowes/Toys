# Vintage Hardware & Boutique Plugin UI Craft — Design Spec for TOYS

**Scope:** Research-backed visual, tactile, and mechanical UI specification synthesizing established leaders — **Soundtoys 5.5**, **Universal Audio (UADx)**, **Arturia FX Collection**, and **Softube** — into concrete implementation specs for all **23 TOYS plugins** across Web (`HTML/CSS/SVG/Canvas`) and Native C++ (`JUCE 9.0.6`).

> **Non-Negotiable Palette Rule:** **Zero purple-on-dark.** Every finish, glow, phosphor screen, and indicator lamp in TOYS draws from real studio metals, baked enamels, oiled hardwoods, parchment dial paper, tungsten bulbs, amber/verdigris CRTs, and signal-red switches.

---

## 0. Benchmark Synthesis — What the Established Players Actually Nail

| Benchmark | Signature Craft to Adopt in TOYS | Pitfalls to Deliberately Avoid |
| :--- | :--- | :--- |
| **Soundtoys 5.5** (`Decapitator`, `EchoBoy`, `SpaceBlender`, `SuperPlate`, `Radiator`, `Sie-Q`, `Devil-Loc Deluxe`, `FilterFreak`, `Crystallizer`, `Little AlterBoy`, `Effect Rack`) | Each unit looks like its *own physical ancestor* — different faceplate metal, paint, knob family, switch hardware, and meter — united by shared scale, top-left lighting, and cohesive top control bar. `SpaceBlender` proves vintage chassis craft pairs brilliantly with a playable center-piece visualizer. `Effect Rack` stacks distinct 19" rack faceplates vertically inside one cabinet with shared global `Input`, `Output`, `Mix`, `Tempo`, and `Recycle`. | Pre-v5.5 fixed bitmap sizes (v5.5 added resizing to individual plugins, though `Effect Rack` itself remained non-resizable). Floating `Tweak`/`Style Edit` sub-windows that cover the main faceplate knobs (criticized by *Sound On Sound*'s EchoBoy review — TOYS should use *inline push-down hinged drawers* instead). `SpaceBlender`'s purple cursor dot (replace with seafoam-teal + amber). |
| **Universal Audio (UADx)** (`1176 Rev A/D/AE`, `LA-2A Silver/Gray/LA-2`, `Pultec EQP-1A`, `Galaxy Tape Echo`, `Neve 1073`, `Culture Vulture`, `EMT 140`) | Obsessive material realism: brushed anodized aluminum grain, revision-accurate paint chips (`Bluestripe` silver vs `Blackface` matte black), incandescent `#47`-bulb radial bloom behind Weston Buff VU dials, tactile interlocked pushbutton banks (`4:1–20:1`), real screw heads with rotated slot angles, and authentic **Dakaware** skirted phenolic knobs & chrome bat-handle toggles. | Oversized empty rack-ear margins that waste plugin screen real estate; forcing engineers to squint at unlabelled vintage markings without optional crisp digital readouts/tooltips. |
| **Arturia FX Collection** (`FX Collection 4–6`: `Pre 1973`, `Comp FET-76`, `Rev Plate-140`, `Delay Tape-201`, `Filter MS-20`, `Rev LX-24`, `Efx Motions`, `Efx Ambient`) | The **"Classic Front + Hidden Modern Drawer"** pattern: immediate 4-to-7 knob vintage faceplate on open, while DAW-native extras (sidechain EQ, stereo offset, envelope follower, step sequencer, oversampling) unfold cleanly in a hinged lower **Advanced / X-MOD Panel** without cluttering the classic hardware silhouette. Crisp modern accessibility (text-to-speech/ARIA readouts). | Overly flat vector overlays pasted awkwardly on top of photoreal textures; inconsistent contrast when dark charcoal legends sit on dark blue/green panels. |
| **Softube** (`Tube-Tech CL 1B Mk II`, `Blue Tone`, `Chandler Curve Bender`, `Weiss DS1-MK3`, `Console 1 Mk III`) | High-resolution physical tactility ("We love VU meters, Bakelite knobs, and analog quirks — but we want modern precision and workflow") paired with **Extended Features** panels, *live waveform/gain-reduction overlay views* (Weiss Complete Collection 2), and calibrated large-format knobs whose physical diameter encodes functional hierarchy (big Gain/Threshold/Cutoff knobs vs small trimmers). | Unmarked detents with zero readout feedback (the hardware Tube-Tech CL 1B lacks numeric markings — *Recording Magazine* noted this makes repeatable setting recall harder; TOYS pairs authentic hardware tick scales with subtle numeric value badges on hover/drag). |

### Unified Studio Lighting Law (Critical for Cohesive Realism)

Every single component across all 23 plugins — rack rails, faceplates, screws, knob skirts, bat toggles, recessed meter glass, illuminated buttons — shares **one physical light rig**:

* **Key Light Angle:** `315°` (top-left, **10:30 o'clock**, elevation `~55°`).
* **Cast Shadow Vector:** `dx = +0.28 * height`, `dy = +0.36 * height` (down and slightly right), soft penumbra blur `~0.6 * height`, color `rgba(0, 0, 0, 0.58)` (ambient occlusion core `0.78` directly under base).
* **Upper-Left Bevel Specular:** `1px` crisp rim `rgba(255, 248, 232, 0.14–0.28)` (warm studio tungsten overhead bounce — *never* sterile `#FFFFFF`).
* **Lower-Right Bevel Shadow:** `1px` edge `rgba(0, 0, 0, 0.65–0.82)`.
* **Recessed Wells (Meters, Screens, Screw Countersinks):** Invert the bevel! Inner shadow at top-left (`inset 0 2px 6px rgba(0,0,0,0.85)`), subtle rim catchlight along bottom-right lip (`rgba(255,248,232,0.09)`).

> **Note on Color Accuracy & Synthesis:** Standard specs below (EIA-310 rack geometry, ANSI C16.5 / IEC 60268-17 VU meter ballistics, BS 381C 633 / RAL 7031 color references, Weston Buff reproduction hexes) are verified directly from published standards and manufacturer docs. Surface hex stops for procedural CSS/JUCE faceplates are tuned approximations calibrated for dark-room studio UI legibility while preserving authentic material warmth and contrast.

---

## 1. Vertical 19-Inch Rack Architecture (Soundtoys Effect Rack → ToyBox Rack)

### 1.1 Soundtoys Effect Rack Anatomy

Soundtoys Effect Rack separates its UI into **three disciplined zones**:
1. **Top Global Control Panel:** Fixed horizontal master strip hosting Preset Manager, A/B compare, Global `Input`, `Output`, `Mix` (parallel dry/wet), Tempo (`Tap` / BPM readout / `Host Sync`), **`Recycle`** (global feedback loop from rack output back into rack input), and the `Show Gear` drawer toggle.
2. **Center Vertical 19-Inch Rack Well:** A dark steel recessed equipment bay flanked by continuous **vertical side rails** where full-width hardware modules stack vertically in series signal order (top → bottom). Modules can be dragged to reorder, bypassed individually, swapped, or removed. Every mounted unit displays its **complete, distinct hardware faceplate** — *never* a generic accordion card or flat horizontal slider row.
3. **Right Collapsible Gear List Drawer:** Categorized module browser (drag or double-click to mount into the rack bay). When collapsed, the 19-inch rack expands cleanly to own the frame.

### 1.2 Real EIA-310 Proportions Translated to UI Coordinates

Authentic 19-inch rack ratios immediately make software look like *real bolted studio iron* instead of a web app:

| Physical EIA-310 Spec | Real Measurement | Ratio vs Panel Width | Web Reference Width (`960px` Bay) | JUCE Reference Width (`1020px` Window) |
| :--- | :--- | :--- | :--- | :--- |
| Standard Panel Width | `482.6 mm` (19.00") | `100%` | `920px` (inside walnut cheeks) | `932px` |
| Rack Rail Hole C-to-C Spacing | `465.1 mm` (18.312") | `96.37%` | `886px` (ear centers `17px` in) | `898px` |
| Visible Faceplate Body (between rails) | `~440 mm` (17.32") | `91.2%` | `848px` (`36px` rack ears each side) | `860px` |
| **1U Height** (`Pocket*`, `Gremlin`, `Klang-Q`) | `44.45 mm` (1.75", panel `43.66 mm`) | `9.2%` | **`118–132px`** *(readable scaled 1U)* | **`118–132px`** |
| **2U Height** (`Guillotine`, `GlowTube`, `UltraPlate`, `TimeWarp 93`, `AlterKid`, `WideShift`, `FreakFilter`, `PhaseQueen`, `PanBox`, `TremoloBox`) | `88.90 mm` (3.50") | `18.4%` | **`184–212px`** | **`184–210px`** |
| **3U Height** (`EchoKid`, `PrismGrain`, `NebulaBlender`, `FreakFilter 2`, plus any module with **X-MOD Drawer open**) | `133.35 mm` (5.25") | `27.6%` | **`252–288px`** *(visual center-piece bay)* | **`250–284px`** |
| Vertical Rail Hole Pitch (1U repeat) | `0.50" + 0.625" + 0.625"` (3 holes/U) | — | Repeat 3 oval slots per `~128px` U step | Same repeating vector pattern |

*(Note: Real 1U physical panels are very wide-and-thin, ratio ~11:1. For comfortable mouse interaction with rotary knobs + legible silkscreen legends on desktop monitors, use **visual-compact 1U ≈ 124px, 2U ≈ 196px, 3U ≈ 268px** at 920px panel width — still unmistakably communicating compact vs. flagship chassis hierarchy while giving every knob generous drag clearance.)*

### 1.3 Cabinet Construction: Walnut Cheeks, Anodized Rails, Ears & Screws

```
┌──┬────┬────────────────────────────────────────────────────────────────────┬────┬──┐
│W │ R  │ ▓▓▓▓ TOP GLOBAL MASTER BRIDGE (Brushed Gunmetal #1E2023) ▓▓▓▓▓▓▓▓  │ R  │W │
│A │ A  │ [Preset] [A/B] | [IN] [OUT] [MIX] [RECYCLE] [MACRO] [MID/SIDE] [BPM]│ A  │A │
│L │ C  ├────────────────────────────────────────────────────────────────────┤ C  │L │
│N │ K  │ ⊕ ─── [01] GUILLOTINE (2U Black Anodized + Punish + VU) ────── ⊕  │ K  │N │
│U │    │ ⊕   [A][E][N][T][P]  (Drive)  [PUNISH]  (Tone)  (Mix)  [VU]    ⊕  │    │U │
│T │ R  ├──────────────────── 2px physical rack gap (#060708) ───────────────┤ R  │T │
│  │ A  │ ⊕ ─── [02] ECHOKID (3U Olive-Tolex & Cream + Tap Display) ──── ⊕  │ A  │  │
│S │ I  │ ⊕   [Style] [Time] [Feedback]  [≡Tape/Tap CRT≡]  [Groove][Mix] ⊕  │ I  │S │
│I │ L  ├──────────────────── 2px physical rack gap (#060708) ───────────────┤ L  │I │
│D │    │ ⊕ ─── [03] NEBULABLENDER (3U Slate-Teal + Envelope Pad) ────── ⊕  │    │D │
│E │    │ ⊕   [Time] [Texture]  [◈ Sonar Envelope XY ◈]  [Evo] [Mix]    ⊕  │    │E │
│  │ ░  │ ░░░ EMPTY 1U/2U VENTED BLANKING PLATE (slotted steel grill) ░░░   │ ░  │  │
└──┴────┴────────────────────────────────────────────────────────────────────┴────┴──┘
```

* **Oiled American Black Walnut Side Cheeks (`22–28px` wide, left & right edges of cabinet):**
  * Warm organic frame echoing classic Moog/API/custom mastering consoles and Soundtoys studio racks.
  * Base palette: `#4A3121` → `#3A2518` → `#29190F` with subtle horizontal bevel chamfer (`4px`) and dark inner shadow (`6px`) where wood meets steel rail.
  * Vertical grain rendered via layered subtle `repeating-linear-gradient` (varied 1–4px darker sapwood veins `#1F130B` and warm amber heartwood streaks `#62412B` at `8–16%` opacity) + ultra-subtle specular oil sheen band on the outer chamfer.
* **Continuous Brushed Anodized Rack Rails (`26px` wide inside each wood cheek):**
  * Dark gunmetal anodized aluminum `#23262A` with vertical brushed micro-streaks, chamfered inner lip catching 1px light, and recessed EIA-310 **threaded mounting holes / oval cage-nut slots** (`#090A0C` inner dark, `1px` bright lower rim) stamped along empty slots.
* **Per-Unit Rack Ears (`34px` integrated ends of each module faceplate):**
  * Slightly stepped/beveled extension of the *module's own metal finish* (e.g., brushed black on Guillotine, matte olive-green on GlowTube, RAF blue-grey on Klang-Q) with **4 countersunk oval slots** and **pan-head Phillips / slotted steel `#10-32` rack screws** over **black nylon shoulder washers** (`#141517`).
  * **Micro-realism detail:** Deterministically rotate each screw head slot angle by slot index (`-35°`, `+18°`, `+72°`, `-12°`, etc.) so they look hand-torqued rather than copy-pasted!
* **Empty Rack Slots (When < 8 modules filled):**
  * *Never* leave flat blank empty CSS background. Fill unoccupied bay height with **vented black steel blanking plates** (`#181A1D` with horizontal die-punched louver slots `#090A0C` + bottom highlight edge + screws) or perforated mesh panels, showing a subtle engraved `"DROP MODULE HERE"` etched brass plaque only when empty or during drag-over.
* **Per-Unit Rack Chrome (Thin, Non-Intrusive Top Edge / Left Ear Control Strip):**
  * Keep rack chrome *out of the faceplate's artwork* by confining slot management to a `20px` brushed-edge bracket bar or integrated right-ear mini-strip:
    * **Slot Index** (`01–08` engraved monospace)
    * **Power / Bypass** miniature toggle or amber micro-LED jewel
    * **Reorder Grip** (vertical knurled grab handle `⋮⋮` + `↑`/`↓` accessible buttons)
    * **X-MOD Hinge Button** (brass latch labelled `X-MOD` / `TWEAK` that smoothly *expands a hinged bottom drawer pushing lower rack units downward*, **never** floating over knobs!)
    * **Remove (`×`)** subtle etched recess in upper-right ear
    * **Slot Output Micro-Ladder** (tiny vertical 5-segment LED bar tucked along the inner right rack ear showing live per-slot audio activity from `slotLevels[0..7]`)
* **Global `ToyBox Rack` Master Bridge Mapping (`ToyCatalog.cpp`):**
  * **Left bay:** Engraved `"TOYBOX RACK"` brass badge + Preset dropdown + A/B compare toggle + `Show Gear` hinged drawer button.
  * **Center-left:** **Master Tempo LCD** (warm amber-on-charcoal LED/OLED readout for `bpm`, clickable to type, paired with latched `hosttempo` `SYNC` pushbutton).
  * **Center-right:** 4 large **machined aluminum collet knobs**: `INPUT` (`-24..+24 dB`), `OUTPUT` (`-24..+24 dB`), `MIX` (`0..100%`), and hero red-accented **`RECYCLE`** (`0..96%`) with glowing amber safety ring warning when > `65%`.
  * **Lower/Hinged X-MOD Ribbon (always visible compact strip or single click):** `MACRO` (`0..1`), `DRYM/WETS` (`parallel` M/S split), and Recycle Tone/Shift trio (`reclc`, `rechc`, `recshift`) styled as small recessed silver trimmer pots with center-detent indicators — matching real outboard feedback loop send filters.
  * **Far right:** **Dual-channel Dorrough-style LED bar + Warm Analog Output VU Meter** (or toggleable).

---

## 2. Authentic Surface Finishes, Hex Palettes, Silkscreen Typography & Material Recipes

### 2.1 The 7 Physical Hardware Surface Finishes

No two adjacent modules in the rack should share the same flat hex fill. Assign each unit a real-world industrial coating:

| Finish ID | Real-World Heritage | Base Hex Stops | Micro-Texture Recipe (CSS / Canvas / JUCE) | Best For |
| :--- | :--- | :--- | :--- | :--- |
| **`wrinkle-black`** | Vintage Ampex, Shure PA, early Eventide & industrial rack steel | `#1C1D1F` → `#161719` → `#111214` | Low-sheen isotropic pebbled crinkle: tileable `128×128` monochrome value noise (`freq ~0.7`, high contrast micro-pits, `opacity: 0.08–0.12`, blended `overlay`/`soft-light`) + top-left subtle sheen gradient. | `Guillotine`, `Gremlin`, `Gremlin Deluxe` |
| **`brushed-anodized-dark`** | UREI 1176 Rev D Blackface, Eventide H3000 black editions | `#25272B` → `#1E2023` → `#191B1E` | Fine horizontal brushed striations (`1–2px` alternating alpha lines `rgba(255,255,255,0.025)` / `rgba(0,0,0,0.045)` at slight length variation) + `1px` bright milled edge bevel. | `ToyBox Rack` bridge, `TimeWarp 93`, `PocketTap` |
| **`brushed-anodized-silver`** | Teletronix LA-2A Silver, UREI 1176 Rev A Bluestripe (with RAF blue stripe `#2D5D8A`), Studer/Ampex meter bridges | `#BFC2C4` → `#A8ACB0` → `#8F9499` *(darkened slightly for studio glare: `#7A8085` → `#63696E` if dark-mode harmony preferred)* | Horizontal anodized aluminum streaks (`0.04` light / `0.05` dark) + dark etched silkscreen ink `#1A1D20` instead of white! Optional vertical/horizontal accent stripe. | `UltraPlate` (Classic 140), `PocketPlate` |
| **`hammertone-blue-grey`** | Pultec EQP-1A / MEQ-5, vintage broadcast cabinets | `#4E6270` → `#3D4E5A` → `#2F3D47` | Soft dimpled metallic hammer finish: layered low-frequency blotchy radial noise (`8–18px` soft dimples, subtle bright rim per dimple, `opacity: 0.11`). | `WideShift`, `PocketShift` |
| **`altec-hammered-olive`** | Altec 1567A / 1566A Motown tube mixers, Roland RE-201 Space Echo (darker emerald-olive variant `#26382E`) | Altec: `#425444` → `#344436` → `#28352A`<br>RE-201: `#293A30` → `#1E2C24` → `#15201A` | Baked metallic hammer enamel (`10px` dimples, subtle olive brass glint) paired with warm cream silkscreen `#EAE1C9` and aged Bakelite knobs. | `GlowTube`, `PocketGlow`, `EchoKid`, `EchoKid Jr.` |
| **`broadcast-raf-blue-grey` & `abbey-green`** | Neve 1073 (`BS 381C 633` `#424C53` / `#5A6B7A`, `RAL 7031` `#474B4E`–`#5B686D`) & Chandler Curve Bender / EMI TG (`#1E3129` deep British racing green) | Neve/Sitral: `#495259` → `#3C444B` → `#31373D`<br>Abbey Green: `#25372E` → `#1C2A23` → `#141F19` | Satin powder-coated steel: very fine matte stipple (`opacity: 0.05`) + crisp silkscreen white/ivory dividing rules grouping channel bands cleanly. | `Klang-Q` (Siemens W295b German stone/blue-grey `#4E565C`), `FreakFilter 1/2` (warm bronze-charcoal / olive-amber) |
| **`industrial-putty-tan`** | Shure Level-Loc M62V (champagne/taupe anodized), vintage Eventide H3000 putty (`#B5AFA0`), Electro-Harmonix / Fender tweed accents | Putty: `#3E3A33` *(dark studio interpretation)* or `#9C9382` *(light vintage panel)*<br>Champagne Brass: `#6F6249` → `#564B38` | Fine bead-blasted matte aluminum / lightly brushed satin lacquer with dark oxblood/charcoal silkscreen and red chicken-head accents. | `Gremlin Deluxe` accent inlays, `PrismGrain` (antique brass-bronze trim), `AlterKid` (warm terracotta-charcoal) |

* **Hardware Wear Restraint:** Follow UADx's tasteful realism — *tiny* brushed chamfer glints and subtle corner vignette (`radial-gradient` from `rgba(255,248,232,0.04)` top-left to `rgba(0,0,0,0.22)` bottom-right), **NOT** cartoon rust, heavy fake scratches, or unreadable smudged labels.
* **Color-Blindness & Contrast Floor:** Every silkscreen label meets **≥ 4.5:1** contrast against its faceplate finish (`#EAE4D7` / `#F2EEE6` ivory on dark finishes; `#181A1D` etched charcoal on brushed silver/putty panels). Avoid relying on red-vs-green alone for bypass/active state — pair hue with **luminance + shape/depression** (bright amber/emerald lit cap vs flat unlit cap, depressed bevel).
* **Divergence from Soundtoys `SpaceBlender`:** Recording Magazine documents Soundtoys SpaceBlender using a **purple** draggable dot. **TOYS strictly replaces purple** in `NebulaBlender` with **bioluminescent seafoam-teal (`#3E9B8F` / `#5CC2B3`)** and **warm tungsten amber (`#E8A348`)** over dark ocean-slate phosphor glass (`#0E1718`).

### 2.2 Authentic Silkscreen Typography System

Real studio gear communicates authority through disciplined engraved/screen-printed typography:

| Role | Authentic Hardware Lineage | Free Web / Bundled Font Pairing | Case, Weight & Tracking | Ink Hex & Micro-Craft |
| :--- | :--- | :--- | :--- | :--- |
| **Plugin Model Wordmark** | Eurostile Bold Extended (`1970s` Eventide/Roland), Futura Heavy (Moog), Neve Serif/Grotesque badges | `'Space Grotesk'` (600–700) or `'Archivo Narrow'` (700) / `'Oswald'` (600) | `UPPERCASE` or small-caps, `+0.08em`–`+0.14em` tracking, `15–22px` | Warm Silkscreen Ivory `#ECE6D8` (opacity `0.92`) or Etched Charcoal `#1B1D20` on silver; slight `0 1px 0 rgba(0,0,0,0.6)` drop or `0 1px 0 rgba(255,255,255,0.25)` deboss. |
| **German / Broadcast Faceplates (`Klang-Q`, `UltraPlate`)** | **DIN 1451 Mittelschrift / Engschrift** (Siemens, Telefunken, EMT) | `'Barlow Condensed'` (600) or `'DIN Alternate'` fallback | `UPPERCASE`, `+0.10em` tracking, crisp technical hairlines connecting dial ticks | `#E6E2D8` crisp matte white silkscreen, grouped inside `1px solid rgba(230,226,216,0.28)` hairline rules. |
| **Section Headers & Control Legends** | Helvetica Medium (UREI 1176, Lexicon), Futura Book (Pultec), Microgramma | `'Space Grotesk'` (500–600) / `'Barlow Condensed'` (600) for tight 1U racks | `UPPERCASE`, `9.5–10.5px`, `+0.12em`–`+0.16em` tracking | Primary legend `#E2DBD0` (`0.88`), secondary sub-legend / X-MOD marker `#C99B3B` or `#D48C38` brass-amber tag. |
| **Dial Scale Numerals (`0..10`, `-15..+15 dB`, `Hz`)** | Engraved phenolic dial skirts, printed bezel arcs | `'JetBrains Mono'` (500) with `font-variant-numeric: tabular-nums` | `8–9px`, tight tabular spacing | `#CFC8BA` (`0.78`), red warning end-ticks `#CC3333` (`0 VU`, `10`, `PUNISH`). |
| **Digital Displays / Value Readouts** | 7-segment / VFD / amber LED matrices (Lexicon Prime Time 93, Eventide H3000, EchoBoy LCD) | `'JetBrains Mono'` or `'Share Tech Mono'` (`tabular-nums`) | `11–13px`, zero layout jitter | Amber LED `#F5B24C` on `#14100B`, Emerald VFD `#7ED296` on `#0B1410`, or Warm Phosphor Cream `#EFE2C2` on `#121417` with subtle text bloom `0 0 6px rgba(245,178,76,0.35)`. |

> **Screen-Print Realism Rule:** Never render `#FFFFFF` pure white legends or `#000000` pure black ink. Physical epoxy silkscreen ink reads warm (`#EAE4D7` ivory) and slightly matte (`opacity: 0.88–0.93`).

---

## 3. Tactile Hardware Controls Specification

### 3.1 Five Physical Knob Geometries

Every knob uses **radial scale tick marks painted onto the faceplate *beneath* the knob** (never rotating with the shaft!), a **cast shadow strictly offset along the 315° light vector**, a **non-rotating body shadow**, and a **rotating cap/skirt/pointer**. Typical drag sweep: `270°` (`-135°` at 7 o'clock to `+135°` at 5 o'clock). *(See `modern-interactive-masters.md` for interaction physics & ARIA accessibility.)*

| Knob Family | Physical Reference | Visual Anatomy (Back → Front Layer Stack) | Used On |
| :--- | :--- | :--- | :--- |
| **1. Skirted Phenolic Bakelite** *(Daka-Ware #1450 / #2200 style)* | Pultec EQP-1A, Teletronix LA-2A, UREI 1176, Altec 1567A | 1. Faceplate dial ticks (`11` ticks `0–10` or bipolar center detent tick)<br>2. Soft angled drop shadow (`+4px, +6px`, blur `7px`)<br>3. Wide beveled **skirt ring** (`radius 1.0`, dark gloss `#18191B` with subtle engraved radial lines every 30°, optional brushed silver trim ring `r=0.98`)<br>4. Conical **fluted phenolic barrel** (`radius 0.72`, `16–20` subtle vertical scallops shading dark `#141517` to specular `#3A3D42` at 10:30)<br>5. Domed or brushed-silver spun aluminum **cap** (`radius 0.50`, concentric radial sheen)<br>6. Recessed **engraved ivory pointer line** (`#EFEADF`, `2–2.5px` wide, running from cap center down skirt bevel). | `Guillotine` (`Drive`, `Output`, `Tone`, `Mix`), `GlowTube`, `PocketGlow`, `Gremlin`, `Gremlin Deluxe` (red/oxblood cap variant!) |
| **2. Fluted Siemens Broadcast Knob** | Siemens / Sitral W295b, TAB/Telefunken V276 / W695 | 1. Printed precision dB/Hz scale with crisp German DIN numerals & hairline box<br>2. Tight cylindrical shadow (`+3px, +4px`)<br>3. Tall cylindrical **finely fluted matte body** (`12–16` sharp vertical ribs alternating `#1F2225` and `#32373C`)<br>4. Distinct **color-coded recessed plastic cap** encoding band function: **Brick Red `#B84238`** (High/Air), **Warm Slate `#5F6E7A`** (Mid), **Charcoal `#26292D`** (Low), **Aged Brass/Amber `#B88E40`** (Drive/Output)<br>5. Crisp white/cream triangular index wedge pointing outward from center cap to outer rim. | `Klang-Q`, `PocketPlate` (`Low Cut`, `Decay`) |
| **3. Neve / Marconi Winged Skirted Knob** | Neve 1073/1081, Elma/Marconi British console modules | 1. Stepped detent tick dots around skirt perimeter (ideal for `Choice` params)<br>2. Drop shadow matching subtle asymmetric wing silhouette<br>3. Circular base flange (`radius 0.96`, dark matte skirt or brushed collar)<br>4. Tapered **flat-sided wing bar** across center (`height 0.34*d`, narrowing toward pointer end) in authentic British console colors: **Oxblood `#7A2B2B`**, **RAF Slate Blue `#3C5D7A`**, **Warm Grey `#6A7076`**, or **Black `#1F2124`**<br>5. Brass/aluminum center domed **set-screw bezel** + engraved white pointer trench along the wing ridge. | `UltraPlate` (Model/Preamp), `Guillotine` (Tone/Filter trims), `EchoKid` (Style / Mode stepped switch) |
| **4. Daka-Ware Chicken-Head Pointer** | Chandler Curve Bender & RS124, vintage guitar/filter selectors | 1. Wide bold stepped arc markers (`I, II, III...` or note values `1/16–1/1`)<br>2. Asymmetric wedge drop shadow (rotates correctly in 2D light space — keep shadow offset constant in *screen* space, rotating the silhouette!)<br>3. Gloss phenolic **tapered beak silhouette** (wide rounded tail, curved concave flanks, pointed beak tip) in **Signal Red `#A8322D`**, **Warm Cream `#DED6C5`**, **Vintage Grey `#6E7275`**, or **Charcoal `#1F2022`**<br>4. Center specular ridge highlight + thin painted tip stripe (`#F2EEE6` on dark/red, `#1B1D20` on cream)<br>5. Recessed brass center screw dot. | `FreakFilter 1 & 2` (`Type`, `Poles`, `Circuit`), `PhaseQueen` (`Stages`, `Barberpole`), `TremoloBox` (`Shape`), `PanBox` (`Mode`), `EchoKid Jr.` (`Style`) |
| **5. Machined Brushed-Aluminum Collet** | 1978–1993 rack gear (Lexicon Prime Time 93, Eventide H3000, Weiss DS1, modern boutique) | 1. Ultra-clean recessed halo ring (`2px` subtle parameter-value arc **around** knob collar, only `18%` idle / `100%` accent when hovered/modulated — blending vintage hardware with modern readout clarity!)<br>2. Tight CNC drop shadow (`+2px, +4px`)<br>3. **Turned aluminum drum** (`radial-gradient` conic metallic sheen reflecting 315° key light — 4 lobes mimicking lathe turning marks)<br>4. Chamfered knurled perimeter band (`36–48` ultra-fine vertical ticks around outer bevel)<br>5. Colored **anodized accent pointer dot/slot** (`#4E8E9E` cyan-steel, `#3E9B8F` seafoam, `#D48C38` amber-brass, or `#D95D39` vermilion). | `ToyBox Rack` global knobs, `TimeWarp 93`, `PocketTap`, `PrismGrain`, `NebulaBlender`, `WideShift`, `PocketShift`, `AlterKid` |

**Diameter Hierarchy Rule (Softube / Soundtoys Ergonomics):**
* **Hero Control** (1–2 per module: e.g., `Drive`, `Crush`, `Time`, `Pitch`/`Formant`, `Freq`): **`58–74px`** diameter.
* **Primary Parameter**: **`44–52px`** diameter.
* **Secondary / Tone / Trim**: **`32–38px`** diameter.
* **X-MOD Drawer Mini-Trimmer**: **`26–30px`** diameter.

---

### 3.2 Mechanical Switches & Illuminated Pushbuttons

1. **Glowing Illuminated Square Pushbutton (`Punish`, `Freeze`, `Dub Hold`, `Host Sync`):**
   * *Lineage:* Switchcraft PL series / EAO industrial illuminated caps (as popularized by Soundtoys Decapitator's **Punish** button).
   * **Bezel:** Dark recessed metal collar (`#0B0C0E`, `padding: 3px`, `border-radius: 3px`, top-left inner shadow).
   * **Unlit / Off State:** Translucent smoked red (`#3A1816`), amber (`#382B14`), or teal (`#14302E`) cap with vertical bevel, `1px` bright top edge, and `2px` raised skirt shadow (`box-shadow: 0 3px 0 #09090B, 0 5px 8px rgba(0,0,0,0.6)`). Engraved uppercase label muted (`opacity: 0.65`).
   * **Lit / Engaged State:** Cap **physically depresses** (`translateY(1.5px)`, bottom skirt shadow collapses to `0 1px 0 #09090B`), internal **incandescent filament bloom** radiates from center (`radial-gradient(circle at 50% 48%, #FFE0B0 0%, #E84A2A 42%, #8F1E14 100%)` for **Punish**; `#FFE9B8` → `#D98C28` → `#6B3C0C` for **Freeze**; `#D2F7F0` → `#3E9B8F` → `#17433E` for **Sync/Orbit**), outer subtle spill halo onto adjacent faceplate (`0 0 14px rgba(232,74,42,0.52)`), label switches to crisp `#FFF6E8` or backlit dark silhouette.
   * **Momentary Safety:** `Dub Hold` and `Freeze` visually support a micro `"HOLD"` etched indicator dot and pulse smoothly when active.

2. **Interlocked Mechanical Ratio Bank (UREI 1176-Style Button Row):**
   * *Used on:* `Guillotine` (`A`, `E`, `N`, `T`, `P` style selector), `UltraPlate` (`140`, `240`, `AUD`, `ECO`, `4000` plate selector & `Tube/SS/Clean`), `WideShift` (`I / II / III`), `EchoKid` (`SGL / DUAL / PING / RHYTHM`).
   * Styled as a single bolted **recessed dark steel bezel trough** (`#0F1012`) housing flush-butting rectangular Bakelite/ivory keycaps separated by `2px` dark gaps.
   * **Active button:** Recessed `1.5px` *deeper* with warm backlit amber/red bottom edge LED slit (`3px` tall hairline) or backlit engraved character — instant peripheral scanning.
   * **Bonus visual craft:** Add tiny 2-character hardware lineage sub-marks printed above each Guillotine button (`AMP`, `TG`, `NEV`, `TRI`, `PEN`).

3. **Chrome Bat-Handle Toggle Switch (2-pos / 3-pos):**
   * *Lineage:* Classic Carling/C&K industrial toggles (`Thump`, `Steep`, `Fast Release`, `Mic Boost`, `Noise`, `Link`, `Reverse`, `Gold Foil`, `Mono`).
   * **Base:** Brushed hex mounting nut (`6-sided SVG/polygon`, chrome gradient `#DCE0E4` → `#5E646B`) over a dark threaded bushing hole + star washer.
   * **Lever:** Tapered chrome bat shaft pivoting up (`ON` / `+`) or down (`OFF` / `-`) with cylindrical specular streak along the shaft and subtle angled shadow falling *across the faceplate* opposite the 315° key light.
   * **Silkscreen Legend:** Explicit labels printed *above* and *below* the bushing (e.g., `FAST` above / `SLOW` below, `STEEL` / `GOLD`, `OFF` / `ON`) so state is unambiguous even without reading position memory.

4. **Slide / Rocker Switches:**
   * Horizontal recessed phenolic slider channel with serrated black/red thumb actuator (`#222428` ribs) — great for `Auto Gain`, `Auto-Trim`, or `Noise/Hum` vintage power toggles (`Pultec`/`Altec` aesthetic).

---

### 3.3 Faceted Jewel Pilot Lamps (`#47` Incandescent Bayonet)

* *Lineage:* Fender / Marshall / Altec / Pultec screw-in faceted glass jewel pilot lenses backlit by `#47` frosted 6.3V tungsten bulbs.
* **Anatomy (`16–22px` OD):**
  1. Outer **chrome hex collar / knurled bezel ring** catching top-left glint.
  2. Inner dark socket recess (`#0E0A08`).
  3. **8-to-12 facet cut-glass polygon** dome tinted by lamp color:
     * **Ruby Red** (`#7A1818` unlit → `#FF5A42` lit core `#FFD6BA`) — Power/Overload on `Guillotine`, `Gremlin`, `PhaseQueen`
     * **Amber Tungsten** (`#6E4814` unlit → `#FFB84A` lit core `#FFF0C4`) — Power/Drive warmth on `GlowTube`, `PocketGlow`, `UltraPlate`, `Klang-Q`
     * **Emerald Green** (`#1A4F2C` unlit → `#52D178` lit core `#D8FFE0`) — Active/Lock on `EchoKid`, `EchoKid Jr.`, `ToyBox Rack`
     * **Steel Teal** (`#174548` unlit → `#4FC2C8` lit core `#D8FBFF`) — Sync/Clock/Orbit on `TimeWarp 93`, `NebulaBlender`, `WideShift`
  4. Offset specular glass crescent highlight at 10:30 (`rgba(255,255,255,0.65)`).
  5. **Soft Faceplate Bloom:** Subtle radial glow (`opacity` modulated dynamically by RMS level or tube bias / overload state — e.g., `GlowTube` pilot lamp subtly breathes warm with **Power Sag**!).

---

### 3.4 Metering Specifications: Analog Ballistic VU vs. Segmented LED Ladders

#### A. Standard Analog Ballistic VU Meter (`ANSI C16.5-1942` / `IEC 60268-17` / `BS 6840`)

Verified mechanical & visual standards from our research:
* **Zero Reference:** `0 VU` = `+4 dBu` (`1.228 Vrms` across `600 Ω`), scale spans **`-20 VU` to `+3 VU`** (with `% modulation` `0–100%` secondary arc printed beneath for broadcast authenticity). Red overload zone spans **`0` to `+3 VU`**.
* **True Second-Order Needle Ballistics (Not a Naive Exponential LPF!):**
  * Standard requires **300 ms ±10% rise and fall time** to reach **99%** of steady-state deflection (`1 kHz` sine at `0 VU`), with **overshoot strictly between 1.0% and 1.5%**.
  * Simulate as a critically-underdamped spring-mass ODE per frame (sub-stepped at fixed `dt ≤ 4ms` for frame-rate independence):
    ```
    acceleration = ωn² * (target - pos) - 2 * ζ * ωn * vel
    vel += acceleration * dt
    pos += vel * dt
    ```
  * **Verified constants:** damping ratio **`ζ = 0.813`**, natural angular frequency **`ωn = 13.52 rad/s`** (`f₀ ≈ 2.15 Hz`). Step response verified numerically: `y(0.25s) = 0.942`, **`y(0.300s) = 0.990`**, peak **`tp = 399 ms`** at **`+1.24%` overshoot** (squarely inside ANSI C16.5's `1.0%–1.5%` band!).
  * **Detector front-end:** Full-wave rectified average (`|sample|`), *not* peak — matching moving-coil behavior so short snare spikes swing organically rather than twitching nervously. *(Keep fast true-peak/clip LED dot separately in corner of meter bezel!)*
* **Verified Vintage Dial Palette (`Weston Instruments` 1938 spec):**
  * **Dial Face (Day / Standard):** `#F5E6C4` (*Weston Buff* — pale matte almond designed specifically to eliminate harsh black-on-white eye fatigue)
  * **Dial Face (Aged / Warm Tube):** `#E8D5A8` (*Vintage* — subtly yellowed by heat and age)
  * **Backlit Tungsten Wash (`#47` Incandescent):** Dual radial gradients centered low-left and low-right at `#FFC680` (`35–55%` opacity) bleeding warmer toward the bottom corners, falling off toward dimmer edges.
  * **Needle Ink:** `#1A1A1A` (*Matte Charcoal* — **never** `#000000`, which looks plastic)
  * **Overload / Red Zone (`0` to `+3 VU`):** `#CC3333` (*Signal Red* — flat, non-fluorescent paint)
  * **Optional British Broadcast Variant (BBC PPM / `BS 4297`):** Matte black dial face `#181A1C`, crisp warm-white numerals `#EBE8E0` (`1` to `7`, Mark `4` ref), `10 ms` attack / `2.8 s` fall (-24 dB), razor-thin white **Knife-Edge** needle (great on `Klang-Q`!).
* **Needle Pointer Geometries:**
  * **Spade / Lance (Teardrop):** Wide tapered heart/lance body + circular counterbalance tail hidden behind bottom arc cap — *best for vintage VU* (`Guillotine`, `GlowTube`, `EchoKid`, `UltraPlate`).
  * **Knife-Edge:** Razor-thin blade — *best for precision broadcast* (`Klang-Q`, `ToyBox Rack` optional PPM).
* **Recessed Glass Enclosure:** Molded charcoal Bakelite frame (`#151618`), deep inner shadow (`inset 0 3px 8px rgba(0,0,0,0.85)`), diagonal soft **curved-glass reflection streak** (`linear-gradient(125deg, rgba(255,255,255,0.12) 0%, transparent 38%)`), subtle curved needle shadow cast offset onto dial paper beneath it (`+2px, +2px`, `rgba(20,14,6,0.28)`), and a black/brass semi-circular lower hinge cap covering the pivot.

#### B. Segmented LED Gain-Reduction & Peak Ladders

* **Housing:** Deep recessed dark smoked-acrylic slit (`#0E0D0C`), `1px` matte bezel, inner shadow.
* **Segment Die:** Individual bevelled rectangular LED capsules (`width: 10–14px`, `height: 4–5px`, `gap: 2px`) — **never** a continuous smooth CSS gradient bar!
* **Unlit State:** Distinct dimly visible tinted resin (`#1F241D` green-dark, `#292316` amber-dark, `#2A1715` red-dark) so the user can read the full ladder resolution even in silence.
* **Lit State (Traffic-Light Broadcast Logic):**
  * **Input/Output Peak Ladder:** Safe (`-36` to `-6 dB`) **Olive-Emerald `#68B25E`** → Reference (`-6` to `0 dB`) **Amber `#E5A93B`** → Overload (`0` to `+3 dB` + clip hold) **Signal Red `#D94236`**.
  * **Gain Reduction (GR) Ladder (`Gremlin`, `Gremlin Deluxe`, `Guillotine` Punish peak):** Hung **top-down from `0 dB`** (moving downward as compression slams harder), glowing **Warm Amber `#E89E38`** → **Hot Vermilion `#D94A3A`** → **Searing Red `#FF4536`** at `-20 dB+`.
* **Peak Hold Dot:** Single-segment ghost hold staying `1.2s` before linear fade (`15 dB/s`).

#### C. Dorrough-Style Relationship Bar (ToyBox Rack Master Bridge)

* **Function:** Displays **Average (600 ms RMS/VU)** as a solid trailing bar AND **Fast Peak** as a floating single-segment pip simultaneously on the same scale — the visual *gap* between them instantly reads **crest factor / dynamic punch** (tight gap = crushed/squeezed, wide gap = transient punchy).

#### D. Meter Type Matrix — When to Use Each

| Plugin(s) | Primary Meter | Rationale |
| :--- | :--- | :--- |
| `Guillotine` | **Warm Aged Weston VU** (switchable `IN / OUT / DRIVE`) + **Red `CLIP/PUNISH` Jewel** | Ampex/console saturation heritage; slow 300ms average reads harmonic density while jewel catches peaks. |
| `GlowTube`, `PocketGlow` | **Warm Backlit Altec-style Mini VU** (`GlowTube`) / **Breathe-Glow Amber Jewel** (`PocketGlow`) | Vintage Motown tube mixer look; lamp dims/flares subtly with `Power Sag`. |
| `Gremlin Deluxe`, `Gremlin` | **Vertical 12-Segment Amber/Red GR Ladder** (top-down) + **Peak Jewel** | Shure Level-Loc aggression needs instant fast transient squash feedback; a slow VU would miss 100ms drum slaps. |
| `EchoKid`, `EchoKid Jr.` | **Compact Horizontal/Arc RE-201-Style Weston VU** (`Peak/Drive` tape saturation meter) + **Tempo Pulse Amber LED** | Pays direct tribute to Roland RE-201's iconic illuminated record-level VU. |
| `TimeWarp 93`, `PocketTap` | **Retro Horizontal 8-Segment VFD/LED Input Ladder** (emerald → amber → red) | Authentic 1978 Lexicon Prime Time Model 93 digital LED display aesthetic. |
| `UltraPlate`, `PocketPlate` | **Dual Stereo Mini Weston VU** (`UltraPlate`, soft ivory-tungsten) / **Single Input Jewel** (`PocketPlate`) | EMT V54/162 studio rack elegance. |
| `Klang-Q` | **BBC-Style High-Contrast Black-Face Meter** (white ticks, knife-edge needle) + **Silk GR Micro-LED** | European broadcast authority paired with German W295b ergonomics. |
| `FreakFilter 1/2`, `PhaseQueen`, `PanBox`, `TremoloBox` | **Compact 5-LED Input Ladder + Dedicated Mod/Beat Pulse Jewel** | Shows envelope follower / LFO / rhythm accent directly on hardware. |
| `ToyBox Rack` | **Dual Dorrough-Style Output LED Bars + Warm Master Analog VU** + **Per-Slot 5-LED Activity Strips** | Best of both worlds: vintage musical averaging + modern crest-factor safety. |

---

## 4. Category-by-Category Visual Identity & Signature Center-Piece Widgets (All 23 Plugins)

Every category anchors to its exact `ToyCatalog.cpp` accent family (zero purple anywhere!), upgraded with real physical finishes, knob assignments, and **one unmistakable center-piece widget** that makes each plugin feel bespoke rather than templated.

---

### Category 1: Saturation & Dynamics (5 Plugins)
*Heritage: Ampex 350, EMI TG12345, Neve 1057, Thermionic Culture Vulture, Altec 1567A / 1566A, Shure Level-Loc M62V*

* **Core Palette:**
  * Chassis / Well: `#171615` / `#0D0C0B`
  * Primary Accents: Vermilion `#D95D39` (`Guillotine`), Vacuum Amber `#DF7A2E` / `#E28E36` (`GlowTube`/`PocketGlow`), Danger Crimson `#C83E3B` / `#B8423F` (`Gremlin` pair)
  * Silkscreen Ink: Warm Ivory `#ECE4D5`, Warning Red `#CC3333`
* **Signature Center-Piece Widget:**
  * **`Guillotine`:** **Illuminated Punish Well + Interactive Soft-Clip Transfer Tube-Scope (toggleable/compact beside Aged Weston VU)** — the massive red **Switchcraft `PUNISH` pushbutton** physically sits dead-center next to a glowing **Weston Buff VU meter** and a live **non-linear transfer curve / harmonic-bloom lens** (warm phosphor amber trace showing `A/E/N/T/P` knees bending dynamically under `Model Morph` and `Transient Guard`).
  * **`GlowTube` / `PocketGlow`:** **Recessed Mesh Vacuum-Tube Filament Window** — perforated stamped steel grille revealing dual subtle glass triode bulbs whose heater glow (`#3A1608` → `#FFA342`) smoothly tracks input drive and *dips momentarily* on heavy **Power Sag** hits.
  * **`Gremlin Deluxe` / `Gremlin`:** **Heavy-Duty Top-Down GR Ladder + Danger Cage Bar** — raw industrial crimson/amber 12-seg LED meter framed by miniature hex bolt heads; `SubGuard` clean-sub LED indicates low-end bypass anchoring.

| Plugin (Code) | Rack | Faceplate Finish | Knob & Switch Hardware | Hero Controls & X-MOD Drawer |
| :--- | :--- | :--- | :--- | :--- |
| **Guillotine** (`TyGu`) | `2U` | `wrinkle-black` (`#1C1D1F`) with dark bronze bevel trim | Large Skirted Bakelite (`Drive`, `Output`, `Tone`, `Mix`); **5-button interlocked `A E N T P` bank**; Chrome bat toggles (`Thump`, `Steep`, `Auto Gain`); **Hero Glowing Red `PUNISH` cap** | **X-MOD Drawer:** `Model Morph` continuous dial, `Transient Guard` bipolar dial, `Oversample` 3-way selector (`1x/2x/4x`). |
| **GlowTube** (`TyGt`) | `2U` | `altec-hammered-olive` (`#3B4C3D`) | Cream-lined Skirted Bakelite (`Input`, `Output`, `Bass`, `Treble`, `Mix`); Slide switches (`Mic Boost`, `Noise`); Amber `#47` jewel lamp | **X-MOD Drawer:** `Power Sag` & `Vari-Bias` trimmer pots + live filament sag meter. |
| **PocketGlow** (`TyPg`) | `1U` | `altec-hammered-olive` (`#364638`, tighter compact panel) | Oversized center **`HEAT`** Skirted Bakelite (`68px`); compact `Mix`; Chrome toggle (`Hot Bias`, `Noise`) | **X-MOD Drawer:** `Transformer Air` (12 kHz) & `Auto-Trim` toggle. |
| **Gremlin Deluxe** (`TyGd`) | `2U` | Dark oxidized taupe-gunmetal (`#2B2625`) with subtle industrial crimson frame lines | Oversized **`CRUSH`** & **`CRUNCH`** Skirted Bakelite with **oxblood red top caps**; `Darkness` & `Mix` smaller dials; Chrome `Fast/Slow` toggle | **X-MOD Drawer:** `SubGuard SC` HPF + `SmashGate` threshold/level. |
| **Gremlin** (`TyGm`) | `1U` | `wrinkle-black` tinted warm oxide (`#221E1E`) | Twin iconic **`CRUSH`** / **`CRUNCH`** red-cap Bakelite knobs flanking recessed vertical GR ladder | **X-MOD Drawer:** `Mix`, `SubGuard`, `Fast Release` toggle. |

---

### Category 2: Echo & Granular (5 Plugins)
*Heritage: Ampex ATR-102, Maestro Echoplex EP-3, Roland RE-201 Space Echo, EHX Memory Man, Boss DM-2, Lexicon Prime Time Model 93, Eventide H3000*

* **Core Palette:**
  * `EchoKid` / `EchoKid Jr.`: **RE-201 Olive-Emerald** (`#26362A` / `#202E24`), Warm Cream Ink `#EAE1C9`, Sage Accent `#6A8D5E` / `#7FA36E`, Amber Tape Glow `#D99B43`
  * `TimeWarp 93` / `PocketTap`: **1978 Rack Black-Slate** (`#1B2125`), Steel-Teal Accent `#4E8E9E` / `#629CAD`, Warm Burnt-Orange `#D47238` secondary rule
  * `PrismGrain`: **Dark Bronze-Charcoal** (`#221F1A`), Antique Gold-Brass `#C99B3B`, Pale Parchment Ink `#EDE5D0`
* **Signature Center-Piece Widget:**
  * **`EchoKid`:** **Warm Amber OLED/Tape-Head Rhythm Timeline** — recessed dark glass strip combining *animated dual/multi tape-head readouts*, swing-adjusted echo tap markers moving live with **`Groove`** (`Shuffle`) & **`Feel`** (`Rushin / Draggin`), and a vintage mini RE-201 Weston VU dial right beside it.
  * **`EchoKid Jr.`:** **Compact Spinning Tape-Loop Window** (dual miniature reel hubs turning proportionally to delay time, wobbling with analog flutter) + momentary glowing **`DUB HOLD`** throw button.
  * **`TimeWarp 93` / `PocketTap`:** **1978 Lexicon-Style Dual Numeric Red/Amber 7-Segment Time Display** showing effective multiplied delay (`A`/`B` × `1x/2x/4x/8x` clock-divider badge) + **Illuminated `FREEZE` button** + recessed emerald/amber/red LED meter.
  * **`PrismGrain`:** **Framed Brass-Bezel Amber-Gold Granular Cloud Scope** (recessed oscilloscope CRT with `#0E110E` dark glass, subtle phosphor graticule, drifting gold/amber grain particles reflecting `Splice`, `Pitch`, `Reverse`, `Harmonic Cloud`, and `Stereo Scatter`).

| Plugin (Code) | Rack | Faceplate Finish | Knob & Switch Hardware | Hero Controls & X-MOD Drawer |
| :--- | :--- | :--- | :--- | :--- |
| **EchoKid** (`TyEk`) | `3U` | `altec-hammered-olive` (RE-201 darker `#253429`) | Large Skirted Bakelite (`Time`, `Feedback`, `Mix`) with cream caps; Chicken-Head selector (`Style`: 12 echo voicings); Stepped Marconi (`Mode`: SGL/DUAL/PP/RHY); Center-detent `Groove` & `Feel`; `Saturation`, `Wobble`, `Width`, `LC/HC` mini Bakelite | **X-MOD Drawer:** `Auto-Duck` + bipolar `Drift / Shimmer` + inline 16-tap rhythm editor (never floating over knobs!). |
| **EchoKid Jr.** (`TyEj`) | `2U` | Darker sage-tolex enamel (`#233025`) | Chicken-Head `Style` (`7` voices); Large cream-cap `Time`, `Feedback`, `Mix`; `Glide`, `Sat`; **Illuminated Momentary `DUB HOLD`** | **X-MOD Drawer:** `Duck` trimmer + `HOLD` latch switch. |
| **TimeWarp 93** (`TyTw`) | `2U` | `brushed-anodized-dark` blue-black (`#1C2227`) | Brushed **Aluminum Collet Knobs** (`Delay A`, `Delay B`, `Feedback`, `VCO Rate/Depth`, `Rolloff`, `Mix`) with teal/orange pointer dots; **4-button `1x 2x 4x 8x` clock bank**; Illuminated amber **`FREEZE`** cap | **X-MOD Drawer:** `Stutter Slice` & `Bit Grit` companding trimmers. |
| **PocketTap** (`TyPt`) | `1U` | `brushed-anodized-dark` (`#1E2428`) | Aluminum Collets (`Time`, `Feedback`, `Adjust`, `Mix`); `1x/2x/4x/8x` micro-bank; Amber **`FREEZE`** button + Chrome `Rev Freeze` toggle | **X-MOD Drawer:** `Reverse Freeze` + `VCO Drift`. |
| **PrismGrain** (`TyPr`) | `3U` | Dark bronze-anodized (`#211E18`) with antique brass pinstripe (`#8C6B28`) | Aluminum Collets with brass pointer slots (`Pitch`, `Splice`, `Delay`, `Recycle`, `Gate/Duck`, `Mix`); Chrome **`REVERSE`** toggle; Amber jewel | **X-MOD Drawer:** `Harmonic Cloud` (`Unison..5th+Oct`) stepped Marconi knob + `Stereo Scatter`. |

---

### Category 3: Plates & Spaces (3 Plugins)
*Heritage: EMT 140 (1957 Welsh steel), EMT 240 Goldfoil (1970 24k gold), Audicon, EcoPlate III, Stocktronics RX4000, Ursa Major Space Station, Lexicon 224 remote, Swarmatron*

* **Core Palette:**
  * `UltraPlate` / `PocketPlate`: **Brushed Silver-Pewter Steel** (`#5C605F` → `#494D4C`, low-glare studio anodized silver) & **Warm Gold Foil Brass** accent `#B89F62` / `#C6B27A`, dark etched ink `#E8E3D6` or true light-steel `#A7AAAC` with `#191B1E` engraved ink!
  * `NebulaBlender`: **Deep Ocean-Slate Phosphor Chassis** (`#182223` → `#121A1B`), **Seafoam-Teal / Verdigris** `#3E9B8F` / `#5CC2B3`, **Warm Tungsten Amber** `#E8A348` *(strictly ZERO purple!)*
* **Signature Center-Piece Widget:**
  * **`UltraPlate` / `PocketPlate`:** **Visual Plate Tank Frame & Damper Slider** — an etched metallic plate-diagram window that subtly shifts texture tint as you switch models (`Classic 140` cold-rolled gunmetal steel, `Gold 240` warm brushed 24k gold foil `#B89F62`, `Audicon` satin pewter, `EcoPlate` stainless silver, `Stock 4000` cool Swedish blue-steel) with a tactile **mechanical damper slider / vertical decay readout** (tribute to the EMT 140 remote box) and twin soft-lit Weston VU dials.
  * **`NebulaBlender`:** **Playable Phosphor-Glass Sonar Envelope XY Visualizer** (our proud, non-purple reimagining of SpaceBlender's centerpiece!) — circular/rounded-rect recessed radar-CRT scope (`#0A1213`) with fine polar/time graticules in muted teal (`rgba(92,194,179,0.16)`), live dry-vs-wet wave contour shaping smoothly across **Gate → Reverse → Decay → Bloom**, and a **luminous warm-amber / seafoam sonar cursor ring** pulsing gently with **`Tuned Swarm`** resonance and **`Binaural Orbit`**.

| Plugin (Code) | Rack | Faceplate Finish | Knob & Switch Hardware | Hero Controls & X-MOD Drawer |
| :--- | :--- | :--- | :--- | :--- |
| **UltraPlate** (`TyUp`) | `2U` | `brushed-anodized-silver` *(medium studio pewter `#5B5F5D` with optional brass edge molding)* | **5-button interlocked Plate Model bank** (`140 / 240 / AUD / ECO / 4K`); **3-button Preamp bank** (`Tube / SS / Clean`); Marconi Wing (`Decay`, `Pre-Delay`, `Mix`); Siemens flutes (`Tilt`, `Low Cut`, `Width`, `Mod`, `Auto-Decay`); Amber **`FREEZE`** button | **X-MOD Drawer:** `Dispersion Chirp`, `Transducer Overtone`, `Freeze` latch. |
| **PocketPlate** (`TyPp`) | `1U` | Warm brushed pewter (`#50534F`) | **Iconic horizontal/large rotary EMT `DECAY` dial** (`64px`); `Low Cut`, `Mix`; Chrome toggles (`Mod`, **`Steel / Gold Foil`** shifting panel bezel tint to `#B89F62`!) | **X-MOD Drawer:** Combined `Pre-Delay / Duck` aluminum trimmer. |
| **NebulaBlender** (`TyNb`) | `3U` | Deep ocean-slate matte (`#182223`), recessed machined black CRT bezel | **Machined Aluminum Collets** with luminous seafoam-teal collar arcs (`Time`, `Texture`, `Spectral Evo`, `Mod`, `Mix`); Glowing seafoam/amber **`FREEZE`** cap | **X-MOD Drawer:** `Tuned Swarm` root-note selector (`Off, C..B`) + `Binaural Orbit` dial (with animated orbit dot inside scope). |

---

### Category 4: Pitch & Width (3 Plugins)
*Heritage: Eventide H910/H949/H3000, AMS DMX 15-80S, Soundtoys PurePitch, vintage studio ADT tape boxes*

* **Core Palette:**
  * `AlterKid`: **Warm Terracotta-Charcoal Anodized** (`#262020` / `#332A29`), Copper-Terracotta Accent `#CF6A4E`, Ivory Silkscreen `#EFE7DA`
  * `WideShift` / `PocketShift`: **Broadcast Steel-Blue Hammertone** (`#25303A` / `#1D262E`, echoing Eventide/AMS 1980s cool steel instrumentation), Sky-Steel Accent `#4C86A8` / `#5D97B8`, Warm Amber `#D9A44B` mono warning LED
* **Signature Center-Piece Widget:**
  * **`AlterKid`:** **Warm Amber VFD Vocal Pitch × Formant HUD & Note Readout** — central dual-axis vocal readout displaying real-time semitone offset (`-12..+12 st`) and formant target against a mini illuminated piano/scale strip (`Chromatic / Major / Minor`), glowing bright copper-amber when **`Quantize`** or **`Robot`** mode locks onto a MIDI pitch.
  * **`WideShift` / `PocketShift`:** **AMS-Style Recessed Stereo Phase-Correlation & Vectorscope Meter** — crisp horizontal `-1 / 0 / +1` correlation needle bar (emerald safe → amber caution → signal red anti-phase warning) paired with a tight phosphor-amber Lissajous width arc proving **`MonoSafe Guard`** keeps the center solid while widening the sides.

| Plugin (Code) | Rack | Faceplate Finish | Knob & Switch Hardware | Hero Controls & X-MOD Drawer |
| :--- | :--- | :--- | :--- | :--- |
| **AlterKid** (`TyAk`) | `2U` | Warm oxide-charcoal brushed (`#272020`) with copper divider rules | **Twin Hero Aluminum Collets** (`Pitch`, `Formant`, `64px` each) joined by a physical glowing **`LINK`** bridge button between them; **3-button Mode bank** (`Transpose / Quantize / Robot`); Smaller `Drive` (Bakelite red-dot!) & `Mix` | **X-MOD Drawer:** `Scale Lock`, `Twin Harmony` (`Off/-12/+7/+12`), `Twin Mix`. |
| **WideShift** (`TyWs`) | `2U` | `hammertone-blue-grey` (`#2B3640`) | **3-button interlocked `I (H3K) / II (AMS) / III (Lush)` bank**; Aluminum Collets (`Mix`, `Focus`, `Delay`, `Detune`); Steel-blue pilot jewel | **X-MOD Drawer:** `MonoSafe Guard` trimmer with live phase-correlation readout. |
| **PocketShift** (`TyPs`) | `1U` | Compact `hammertone-blue-grey` (`#27323B`) | `I / II / III` bank + oversized **`MIX`** collet (`62px`) + illuminated amber **`MONO`** audition check button | **X-MOD Drawer:** `Bass Focus` trimmer. |

---

### Category 5: Modulation & Filters (5 Plugins)
*Heritage: Moog Ladder / Korg MS-20 / Oberheim SEM filters, Mutron Bi-Phase / Shin-ei Uni-Vibe / MXR Phase 90, PanScan / Spanner, Fender Brownface tube amp tremolo*

* **Core Palette:**
  * `FreakFilter 1 & 2`: **Warm Bronze-Walnut Charcoal** (`#26201A` / `#332B23`), Burnt Amber-Ochre `#C67B35` / `#D2863D`
  * `PhaseQueen`: **Deep Burgundy-Oxide Metal** (`#261E1E` / `#342929`), Terracotta Rose `#A8584D` *(warm earth-red, NO purple/magenta!)*
  * `PanBox`: **Slate Steel-Blue** (`#1F252A` / `#283138`), Cool Cerulean-Slate `#6B8FA3`
  * `TremoloBox`: **Brownface Fender Tolex & Brass** (`#29231B` / `#362F24`), Aged Gold-Ochre `#9C8444` (amber pilot jewel reminiscent of a Fender Brownface amp!)
* **Signature Center-Piece Widget:**
  * **`FreakFilter 1 & 2`:** **Amber Phosphor Filter Curve CRT + Inline 16-Step Rhythm Strip** — live Bode curve morphing across `Ladder / MS-20 Sallen-Key / SEM` saturation peaks and (`FreakFilter 2`) dual Serial/Parallel peaks morphing across **`A-E-I-O-U`** formant markers, with Soundtoys' signature beat-synced **Rhythm Editor** unfolded directly inside the bottom drawer (never blocking the filter knobs!).
  * **`PhaseQueen`:** **Glowing Notch-Comb Phase Arc Scope** — amber-terracotta sweeping notch visualizer showing `2–24` pole notches moving endlessly left/right under **`Barberpole`** Shepard sweep.
  * **`PanBox`:** **Overhead Stereo Arc & Haas Radar Dial** — semicircular `L – C – R` illuminated LED bead track with moving glowing dot tracking stereo pan position, width brackets, and `3D Haas` ITD offset.
  * **`TremoloBox`:** **Warm Amber Amp-Lamp Pulse & Oscilloscope Strip** — live amplitude-envelope trace + pulsating `#47` jewel whose brightness physically modulates in real time with `Opto / Bias / Vibro / Gate` waveforms and **`Brownface Harmonic Split`** (cool/warm dual-band flicker).

| Plugin (Code) | Rack | Faceplate Finish | Knob & Switch Hardware | Hero Controls & X-MOD Drawer |
| :--- | :--- | :--- | :--- | :--- |
| **FreakFilter 1** (`TyF1`) | `2U` | Warm bronze-charcoal wrinkle (`#241F1A`) | Large **`FREQ`** (`66px`) & **`RES`** (`52px`) Bakelite knobs; Chicken-Head `Type`, `Poles`, `Mod Mode`; Chrome `Sync` toggle | **X-MOD Drawer:** `Circuit` (`Ladder/Sallen-Key/SEM`) chicken-head, `Stereo Spread`, inline **Rhythm Pattern Editor**. |
| **FreakFilter 2** (`TyF2`) | `3U` | Warm bronze-charcoal (`#25201A`) with twin gold-bordered filter bays | Paired Filter 1 / Filter 2 Bakelite knobs; central **`SERIAL / PARALLEL`** illuminated bridge switch; Chicken-Head `Mod Mode` | **X-MOD Drawer:** **`Vowel Morph`** (`A-E-I-O-U` etched labels!), **`Cross-Filter FM`**, inline Rhythm Editor. |
| **PhaseQueen** (`TyPq`) | `2U` | Deep oxblood-charcoal matte (`#251E1E`) | Chicken-Head `Stages` (`2–24`), `Mod Mode`; Hero Bakelite `Center`, `Resonance` (bipolar `-0.95..+0.95`), `Rate`, `Depth`, `Mix` | **X-MOD Drawer:** **`Barberpole`** 3-way switch (`Down / Off / Up`) + `Sub Bypass` HPF. |
| **PanBox** (`TyPb`) | `2U` | Anodized slate-blue (`#1F262B`) | Large bipolar `Offset` & `Width` collets; Chicken-Head `Mode`; `Rate`, `Shape`, `Dyn Trig`, `Dirt` | **X-MOD Drawer:** `3D Haas` ITD & `Bass Anchor` crossover. |
| **TremoloBox** (`TyTb`) | `2U` | Vintage **Brownface** espresso-bronze (`#2A231B`) with warm cream amp silkscreen | Classic Fender/Daka-Ware skirted numbered `1–10` knobs (`Depth`, `Rate`, `Drive`, `Groove`, `Feel`); Chicken-Head `Shape` (`Opto/Bias/Vibro/Gate`); **Flashing Amber Amp Jewel** | **X-MOD Drawer:** `Harmonic Split` + `Stereo Phase` + inline Rhythm pattern bar. |

---

### Category 6: Broadcast EQ (1 Plugin)
*Heritage: Siemens / Sitral W295b (early 1970s West German broadcast console EQ module)*

* **Core Palette:**
  * Faceplate: **Authentic German Sitral Stone/Blue-Grey Satin Metal** (`#4E565C` → `#3F464B` → `#33393E`), crisp hairline white DIN module dividers (`rgba(242,238,230,0.34)`), **Brick-Red `#B84238`**, **Cool Slate `#5E707D`**, **Amber Brass `#C49A42`** knob caps, Steel-Silver Accent `#8A939B`.
* **Signature Center-Piece Widget:**
  * **`Klang-Q`:** **Interactive German Broadcast Frequency Response Curve Glass + BBC Black-Face Meter** — recessed dark-tinted strip (`#14181B`) displaying the smooth transformer-flavored 60 Hz shelf, stepped proportional-Q mid bell (`700 Hz–5.6 kHz`), and luminous 15 kHz Air shelf curve, flanked by a crisp **BBC `BS 4297` black-face knife-edge meter** and tiny glowing **`Dynamic Silk`** amber reduction LED showing real-time harshness taming.

| Plugin (Code) | Rack | Faceplate Finish | Knob & Switch Hardware | Hero Controls & X-MOD Drawer |
| :--- | :--- | :--- | :--- | :--- |
| **Klang-Q** (`TyKq`) | `1U` *(2U when curve bay visible)* | German Sitral blue-grey satin (`#485057`) with crisp white DIN rules | **Fluted Siemens Broadcast Knobs** with color-coded caps: **Red** `High (Air)`, **Slate** `Mid Gain` + stepped **Marconi** `Mid Freq` (`700–5.6k`), **Charcoal** `Low (60 Hz)`, **Brass** `Drive` & `Output` | **X-MOD Drawer:** `Channel Mode` (`Stereo / Mid / Side / Wide Air`) 4-button bank + `Dynamic Silk` trimmer. |

---

### Category 7: Multi-FX Rack — `ToyBox Rack` (`TyRk`)
*Heritage: Soundtoys Effect Rack in a custom oiled-walnut studio mastering cabinet*

* **Core Palette:**
  * Walnut Cheeks: `#4A3121` / `#29190F`
  * Rack Rails & Master Bridge: Brushed Anodized Gunmetal `#1E2023` / `#292C30`
  * Master Accent: **Aged Brass Amber `#D48C38`**, Safety Red `#CC3333` (`Recycle > 65%`), Ok Green `#7FA66D`
* **Signature Center-Piece Widget:**
  * **Vertical 19-Inch Multi-Hardware Stack + Global `Macro × Recycle` Dub Matrix Pad** — the stack itself is the hero: users visually see an *authentic mixed-metal studio tower* (black wrinkle Guillotine bolted above olive-green EchoKid bolted above slate-teal NebulaBlender bolted above Sitral blue-grey Klang-Q). In the master bridge (collapsible toggle), an optional **compact engraved `Macro × Recycle` XY Dub Pad** lets performers sweep the global rack morph and filtered feedback throw simultaneously with one gesture while watching the **Dorrough dual crest-factor bars** and **warm master Weston VU needle** react live.

---

## 5. Implementation Checklist for Wave 2 Builders (Web & JUCE)

1. **Zero Generic Cards:** Ban rounded SaaS flex cards with uniform `#212327` backgrounds and horizontal `<input type="range">` sliders. Every plugin mounts as a **distinct metal faceplate** with its own finish, knob family, switch hardware, meter, and silkscreen typography.
2. **One Light Rig Everywhere:** Keep `315°` (top-left) key lighting identical across CSS box-shadows, SVG gradients, Canvas procedural textures, and JUCE `ColourGradient` / `DropShadow` draws.
3. **Inline Hinged X-MOD Drawers (Never Floating Overlays):** Fix Soundtoys EchoBoy's classic floating-window flaw by unfolding X-MOD / Tweak / Rhythm Editor strips smoothly *below* the main controls, pushing lower rack units down inside the 19" cabinet.
4. **Authentic Ballistics:** Use the verified **`ζ = 0.813`, `ωn = 13.52 rad/s`** second-order ODE for every analog VU meter needle (`300 ms` rise/fall to 99%, `1.24%` overshoot) — *and* separate fast peak/clip detection onto a dedicated `#47` jewel or peak-hold LED.
5. **Deterministic Hardware Micro-Details:** Rotate rack-screw slots deterministically by slot index; generate subtle offscreen procedural noise textures once at startup (cached Canvas pattern in Web, cached `juce::Image` tile in JUCE) so 60 fps rendering stays feather-light even with 8 rack units mounted simultaneously.
6. **Zero Purple-On-Dark Audit:** Final check before shipping — grep hex codes and `hsl()` hues in `web/styles/*`, `web/src/*`, and `plugins/shared/*` to ensure zero purple/violet accents remain (especially verifying `NebulaBlender` uses `#3E9B8F` seafoam-teal + `#E8A348` tungsten amber).
7. **Accessible Precision Under the Hood:** Vintage looks must never sacrifice workflow — pair every analog tick dial with crisp hover/active numeric tabular readouts, `Shift` fine-drag, double-click reset, and `aria-label` / keyboard arrow support (specified by `@modern-ux` in `modern-interactive-masters.md`).

---

## Sources & References

* **Soundtoys 5.5 Documentation & Product Pages:** [Effect Rack](https://www.soundtoys.com/product/effect-rack/), [Decapitator](https://www.soundtoys.com/product/decapitator/), [EchoBoy](https://www.soundtoys.com/product/echoboy/), [SpaceBlender](https://www.soundtoys.com/product/spaceblender/), [SuperPlate](https://www.soundtoys.com/product/superplate/), [Radiator](https://www.soundtoys.com/product/radiator/), [Sie-Q](https://www.soundtoys.com/product/sie-q/), [Devil-Loc Deluxe](https://www.soundtoys.com/product/devil-loc-deluxe/), [FilterFreak](https://www.soundtoys.com/product/filterfreak/), [Crystallizer](https://www.soundtoys.com/product/crystallizer/), [Little AlterBoy](https://www.soundtoys.com/product/little-alterboy/)
* **Published Plugin & Hardware Reviews:** [*Sound On Sound* — Sound Toys EchoBoy](https://www.soundonsound.com/reviews/sound-toys-echoboy), [*Recording Magazine* — Soundtoys SpaceBlender (Sept 2025)](https://www.recordingmag.com/resources/featured-reviews/september-2025-soundtoys-spaceblender/), [*Sound On Sound* — Arturia FX Collection](https://www.soundonsound.com/reviews/arturia-fx-collection), [*Sound On Sound* — Arturia FX Collection 6 News](https://www.soundonsound.com/news/arturia-announce-fx-collection-6), [*Sound On Sound* — Chandler Curve Bender](https://www.soundonsound.com/reviews/chandler-curve-bender), [*Recording Magazine* — Softube Tube-Tech CL 1B Mk II](https://www.recordingmag.com/resources/featured-reviews/softube-tube-tech-cl-1b-mk-ii-plug-in/)
* **Universal Audio & Softube Manuals/Pages:** [UAD 1176 Collection](https://www.uaudio.com/products/1176-collection), [Teletronix LA-2A Collection Manual](https://help.uaudio.com/hc/en-us/articles/4419496124180-Teletronix-LA-2A-Leveler-Collection-Manual), [Pultec EQP-1A](https://pulsetechniques.com/products/eqp-1a), [Galaxy Tape Echo](https://www.uaudio.com/products/galaxy-tape-echo), [Lexicon 224 Manual](https://help.uaudio.com/hc/en-us/articles/4419497193492-Lexicon-224-Digital-Reverb-Manual), [Softube Tube-Tech Blue Tone](https://www.softube.com/us/products/plug-ins/tube-tech-blue-tone)
* **Technical Standards:** [Reference of Audio Metering — ANSI C16.5, IEC 60268-17, BS 4297, Dorrough & Weston Buff Hexes](https://like.audio/20260203/reference-of-audio-metering/), [Wikipedia — VU meter (300 ms / 1–1.5% overshoot)](https://en.wikipedia.org/wiki/VU_meter), [EIA-310 19-inch Rack Dimensions — Rainford Solutions](https://rainfordsolutions.com/19-inch-rack-dimensions/), [BS 381C 633 RAF Blue Grey](https://www.britishstandardcolour.com/colours/bs381c-633-raf-blue-grey.html), [RAL 7031 Blue Grey](https://www.raltone.com/ral-7031-blue-grey), [DIN 1451](https://en.wikipedia.org/wiki/DIN_1451)
* **Repository Anchor:** [`dsp/processors/ToyCatalog.cpp`](../../dsp/processors/ToyCatalog.cpp) (all 23 plugin slugs, codes, categories, parameters, X-MOD upgrades, and baseline accents)
