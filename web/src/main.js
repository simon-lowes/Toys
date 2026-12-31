import { ToysAudioEngine } from './audio-engine.js?v=1.0.0-b26';
import { StudioVisualizer } from './visualizer.js?v=1.0.0-b26';
import { createWebTelemetry } from './telemetry.js?v=1.0.0-b26';
import {
  getParamSkew,
  isBipolarParam,
  formatParamValue,
  createRotaryKnob,
  createVuMeter,
  createLedLadder,
  createHardwareSwitch,
  openParamContextMenu,
} from './hardware-controls.js?v=1.0.0-b26';

// ---------------------------------------------------------------------------
// Hardware Material, Layout & Silkscreen Label Specs (All 22 Individual Toys)
// Strictly zero purple-on-dark, zero neon borders.
// ---------------------------------------------------------------------------
const PLUGIN_HARDWARE = Object.freeze({
  // Saturation & Dynamics
  guillotine:    { finish: 'wrinkle-black',           u: 2, layout: 'hero-center', hero: ['drive'], heroSwitches: ['punish'], style: 'bakelite', inline: ['style', 'drive', 'punish', 'tone'], vuVariant: 'weston', meterKind: 'vu' },
  glowtube:      { finish: 'hammered-olive',    u: 2, layout: 'dual-hero',   hero: ['input', 'output'], style: 'bakelite', inline: ['input', 'bass', 'treble', 'output'], vuVariant: 'tungsten', meterKind: 'vu' },
  pocketglow:    { finish: 'hammered-olive',    u: 1, layout: 'hero-center', hero: ['heat'], style: 'bakelite', inline: ['heat', 'bias', 'air'], vuVariant: 'tungsten', meterKind: 'vu' },
  gremlindeluxe: { finish: 'wrinkle-black',           u: 2, layout: 'dual-hero',   hero: ['crush', 'crunch'], style: 'bakelite', capColor: '#8d2b28', inline: ['crush', 'crunch', 'fast', 'darkness'], meterKind: 'gr' },
  gremlin:       { finish: 'wrinkle-black',           u: 1, layout: 'dual-hero',   hero: ['crush', 'crunch'], style: 'bakelite', capColor: '#8d2b28', inline: ['crush', 'crunch', 'fast'], meterKind: 'gr' },
  // Echo & Granular
  echokid:       { finish: 'hammered-olive',    u: 3, layout: 'hero-center', hero: ['time', 'feedback'], style: 'bakelite', inline: ['style', 'time', 'feedback', 'groove'], vuVariant: 'weston', meterKind: 'vu' },
  echokidjr:     { finish: 'hammered-olive',    u: 2, layout: 'hero-center', hero: ['time', 'feedback'], style: 'chickenhead', inline: ['style', 'time', 'feedback', 'hold'], vuVariant: 'weston', meterKind: 'vu' },
  timewarp93:    { finish: 'brushed-anodized-dark',   u: 2, layout: 'hero-center', hero: ['delayA', 'delayB'], heroSwitches: ['freeze'], style: 'collet', inline: ['delayA', 'delayB', 'multiply', 'freeze'], meterKind: 'level' },
  pockettap:     { finish: 'brushed-anodized-dark',   u: 1, layout: 'hero-center', hero: ['time'], heroSwitches: ['freeze'], style: 'collet', inline: ['time', 'feedback', 'multiply', 'freeze'], meterKind: 'level' },
  prismgrain:    { finish: 'industrial-putty-tan',    u: 3, layout: 'hero-center', hero: ['pitch', 'delay'], heroSwitches: ['reverse'], style: 'collet', inline: ['pitch', 'splice', 'delay', 'recycle'], meterKind: 'level' },
  // Plates & Spaces
  ultraplate:    { finish: 'brushed-anodized-silver', u: 2, layout: 'hero-center', hero: ['decay'], heroSwitches: ['freeze'], style: 'fluted', inline: ['model', 'decay', 'predelay', 'tilt'], vuVariant: 'weston', meterKind: 'vu' },
  pocketplate:   { finish: 'brushed-anodized-silver', u: 1, layout: 'hero-center', hero: ['decay'], style: 'fluted', inline: ['decay', 'lowcut', 'gold'], vuVariant: 'weston', meterKind: 'vu' },
  nebulablender: { finish: 'brushed-anodized-dark',   u: 3, layout: 'hero-center', hero: ['shape', 'time'], heroSwitches: ['freeze'], style: 'collet', inline: ['shape', 'time', 'texture', 'freeze'], meterKind: 'level' },
  // Pitch & Width
  alterkid:      { finish: 'industrial-putty-tan',    u: 2, layout: 'dual-hero',   hero: ['pitch', 'formant'], heroSwitches: ['link'], style: 'collet', inline: ['pitch', 'formant', 'mode', 'drive'], meterKind: 'level' },
  wideshift:     { finish: 'hammertone-blue-grey',    u: 2, layout: 'hero-center', hero: ['mix'], style: 'collet', inline: ['style', 'focus', 'delay', 'detune'], meterKind: 'level' },
  pocketshift:   { finish: 'hammertone-blue-grey',    u: 1, layout: 'hero-center', hero: ['mix'], heroSwitches: ['mono'], style: 'collet', inline: ['style', 'bassfocus', 'mono'], meterKind: 'level' },
  // Modulation & Filters
  freakfilter1:  { finish: 'wrinkle-black',           u: 2, layout: 'hero-center', hero: ['freq', 'res'], style: 'bakelite', inline: ['type', 'freq', 'res', 'rate'], meterKind: 'level' },
  freakfilter2:  { finish: 'wrinkle-black',           u: 3, layout: 'dual-hero',   hero: ['freq1', 'freq2'], heroSwitches: ['parallel'], style: 'bakelite', inline: ['freq1', 'res1', 'freq2', 'parallel'], meterKind: 'level' },
  phasequeen:    { finish: 'wrinkle-black',           u: 2, layout: 'hero-center', hero: ['center', 'res'], style: 'bakelite', inline: ['stages', 'center', 'res', 'rate'], meterKind: 'level' },
  panbox:        { finish: 'hammertone-blue-grey',    u: 2, layout: 'hero-center', hero: ['offset', 'width'], style: 'collet', inline: ['offset', 'width', 'rate', 'mode'], meterKind: 'level' },
  tremolobox:    { finish: 'industrial-putty-tan',    u: 2, layout: 'hero-center', hero: ['depth', 'rate'], style: 'bakelite', inline: ['depth', 'rate', 'shape', 'groove'], meterKind: 'gr' },
  // Broadcast EQ
  klangq:        { finish: 'bbc-grey',                u: 1, layout: 'console-eq',  hero: ['low', 'mid', 'high', 'drive'], style: 'fluted', inline: ['low', 'mid', 'high', 'drive'], vuVariant: 'bbc', meterKind: 'vu' },
});

const SHORT_LABELS = Object.freeze({
  'Transformer Air': 'AIR',
  'Dispersion Chirp': 'CHIRP',
  'Transducer Overtone': 'OVERTONE',
  'Auto-Duck': 'DUCK',
  'SubGuard SC': 'SUB SC',
  'Dynamic Silk': 'SILK',
  'DryMid / WetSide': 'M/S SPLIT',
  'Transient Guard': 'T-GUARD',
  'Model Morph': 'MORPH',
  'Drift / Shimmer': 'SHIMMER',
  'Recycle LowCut': 'REC LC',
  'Recycle HighCut': 'REC HC',
  'Recycle Shift': 'REC ST',
  'Manual BPM': 'BPM',
  'Host Tempo': 'SYNC',
  'Global Mix': 'MIX',
  'Macro Morph': 'MACRO',
  'Harmonic Cloud': 'CLOUD',
  'Stereo Scatter': 'SCATTER',
  'Binaural Orbit': 'ORBIT',
  'Tuned Swarm': 'SWARM',
  'MonoSafe Guard': 'MONOSAFE',
  'Mono Audition': 'MONO',
  'Stereo Spread': 'SPREAD',
  'Cross-Filter FM': 'X-FM',
  'Stereo Offset': 'STEREO',
  'Sub Bypass': 'SUB BYP',
  'Bass Anchor': 'ANCHOR',
  'Harmonic Split': 'HARM SPL',
  'Stereo Phase': 'ST PHASE',
  'Reverse Freeze': 'REV FRZ',
  'Stutter Slice': 'STUTTER',
  'Low (60 Hz)': 'LOW 60',
  'High (Air)': 'HIGH AIR',
  'Channel Mode': 'CH MODE',
  'Fast Release': 'FAST REL',
  'Hum/Noise': 'NOISE',
  'Pre-Delay': 'PRE-DLY',
  'Pre-Delay Sync': 'PD SYNC',
  'Pre-Delay Div': 'PD DIV',
  'Pre-Delay / Duck': 'PD / DUCK',
  'Spectral Evo': 'SPEC EVO',
  'Twin Harmony': 'HARMONY',
  'Twin Mix': 'HARM MIX',
  'Scale Lock': 'SCALE',
});

const PUSHBUTTON_IDS = new Set(['punish', 'freeze', 'hold', 'mono', 'reverse', 'link', 'parallel', 'pdsync', 'sync']);
const CHICKENHEAD_IDS = new Set(['style', 'stages', 'midfreq', 'tuned', 'shape', 'circuit', 'topology']);
const SCREW_ANGLES = [-35, 18, 72, -14, 48, -62, 27, -41];
const FAV_STORAGE_KEY = 'toys_fav_presets_v1';
const MAX_UNDO = 64;
const PREFERS_REDUCED = () => window.matchMedia?.('(prefers-reduced-motion: reduce)').matches ?? false;

// ---------------------------------------------------------------------------
// DOM References
// ---------------------------------------------------------------------------
const engine = new ToysAudioEngine();
const scopeCanvas = document.getElementById('studio-scope');
const scopeReadout = document.getElementById('scope-readout');
const rackVizMount = document.getElementById('rack-viz-mount');
const rackLoopReadout = document.getElementById('rack-loop-readout');
const rackReadoutText = document.getElementById('rack-readout-text');
const rackLiveRegion = document.getElementById('rack-live-region');
const statusEl = document.getElementById('audio-status');

const visualizer = new StudioVisualizer(scopeCanvas, scopeReadout);
visualizer.setAudioSampler?.((outB, inB, wave) => engine.sampleAudioVisuals(outB, inB, wave));

const modeRackBtn = document.getElementById('mode-rack-btn');
const modeSingleBtn = document.getElementById('mode-single-btn');
const viewRack = document.getElementById('view-rack');
const viewSingle = document.getElementById('view-single');

const btnPlay = document.getElementById('btn-play');
const sourceSelect = document.getElementById('source-select');
const bpmInput = document.getElementById('bpm-input');
const fileUpload = document.getElementById('file-upload');
const btnBounce = document.getElementById('btn-bounce');

const rackPresetSelect = document.getElementById('rack-preset-select');
const btnRackPrev = document.getElementById('btn-rack-prev');
const btnRackNext = document.getElementById('btn-rack-next');
const addToySelect = document.getElementById('add-toy-select');
const btnAddSlot = document.getElementById('btn-add-slot');
const btnRackBypass = document.getElementById('btn-rack-bypass');
const btnClearRack = document.getElementById('btn-clear-rack');
const rackSlotsEl = document.getElementById('rack-slots');
const rackVentPlatesEl = document.getElementById('rack-vent-plates');
const rackGlobalIoEl = document.getElementById('rack-global-io');
const rackGlobalRecycleEl = document.getElementById('rack-global-recycle');
const slotCountLabel = document.getElementById('slot-count-label');

const transportInLedsEl = document.getElementById('transport-in-leds');
const transportOutLedsEl = document.getElementById('transport-out-leds');
const masterVuPairEl = document.getElementById('master-vu-pair');
const masterGrLadderEl = document.getElementById('master-gr-ladder');

const catalogSidebar = document.getElementById('catalog-sidebar');
const pedestalFaceplate = document.getElementById('pedestal-faceplate');

const dialogPatch = document.getElementById('dialog-patch');
const dialogInstall = document.getElementById('dialog-install');
const dialogReport = document.getElementById('dialog-report');
const btnReportModal = document.getElementById('btn-report-modal');
const patchArea = document.getElementById('patch-json-area');
const patchMsg = document.getElementById('patch-msg');

// ---------------------------------------------------------------------------
// Application State
// ---------------------------------------------------------------------------
let catalog = [];
let catalogBySlug = new Map();
let rackMeta = null;
let rackPresets = [];
let rackState = { globals: [], slots: [] };
let expandedRackSlot = -1;

let modeSingle = false;
let singleBypassed = false;
let rackBypassed = false;
let selectedToyId = 0;
let singleParams = [];
let activeSinglePreset = -1;
let singleDirty = false;
const lockedParamsByToy = new Map(); // toySlug -> Set<paramId>
let xmodOpen = true; // open by default for easy discovery
let presetPopoverOpen = false;
let presetSearchQuery = '';
let presetActiveTag = 'All';

// Per-toy A/B snapshots & 64-step Undo/Redo ring buffers
const abStore = new Map(); // toyId -> { active: 'A'|'B', A: number[], B: number[] }
const undoStore = new Map(); // toyId -> { stack: number[][], index: number }
let favoritesSet = loadFavorites();

// Active widget instances for clean teardown & real-time telemetry updates
let rackGlobalWidgets = [];
let rackGlobalByIdx = new Map();
let rackSlotCleanups = [];
let rackSlotLadders = [];
let rackSlotMiniScopes = [];
let rackSlotLevels = [];
let rackSlotJewels = [];
let rackSlotParamSync = []; // Array<Map<paramIdx, Array<ctrl>>>

let pedestalCleanups = [];
let pedestalWidgetsByIdx = new Map();
let pedestalVuL = null;
let pedestalVuR = null;
let pedestalGrLadder = null;
let pedestalReadoutEl = null;
let pedestalVizMount = null;
let pedestalActivePresetBtn = null;
let pedestalBypassBtn = null;
let pedestalMixLockBtn = null;
let pedestalUndoBtn = null;
let pedestalRedoBtn = null;
let pedestalJewel = null;
let closePresetPopoverFn = null;

function getLockedSet(toySlug) {
  if (!toySlug) return null;
  let s = lockedParamsByToy.get(toySlug);
  if (!s) {
    s = new Set();
    lockedParamsByToy.set(toySlug, s);
  }
  return s;
}

function isToyParamLocked(toySlug, paramId) {
  return Boolean(toySlug && paramId && lockedParamsByToy.get(toySlug)?.has(paramId));
}

function syncLockUiForToy(toySlug) {
  const lockedSet = lockedParamsByToy.get(toySlug);
  if (toySlug === 'toyboxrack' && rackMeta) {
    rackMeta.params.forEach((p, idx) => {
      rackGlobalByIdx.get(idx)?.setLocked?.(Boolean(lockedSet?.has(p.id)));
    });
    return;
  }
  const meta = catalogBySlug.get(toySlug);
  if (meta && modeSingle && selectedToyId === meta.id) {
    meta.params.forEach((p, idx) => {
      pedestalWidgetsByIdx.get(idx)?.setLocked?.(Boolean(lockedSet?.has(p.id)));
    });
    if (pedestalMixLockBtn) {
      pedestalMixLockBtn.setAttribute('aria-pressed', String(Boolean(lockedSet?.has('mix'))));
    }
  }
}

function toggleToyParamLock(toySlug, paramId, readoutTarget) {
  if (!toySlug || !paramId) return;
  const s = getLockedSet(toySlug);
  const next = !s.has(paramId);
  if (next) s.add(paramId);
  else s.delete(paramId);
  syncLockUiForToy(toySlug);
  if (readoutTarget) {
    readoutTarget.textContent = next
      ? `LOCKED ${paramId.toUpperCase()} — preserved across preset changes`
      : `UNLOCKED ${paramId.toUpperCase()}`;
  }
}

function unlockAllToyParams(toySlug, readoutTarget) {
  const s = lockedParamsByToy.get(toySlug);
  if (s) s.clear();
  syncLockUiForToy(toySlug);
  if (readoutTarget) readoutTarget.textContent = 'All parameters unlocked';
}

// Persistent Transport & Master Console meters
const tInL = createLedLadder({ segments: 10, orientation: 'horizontal', mode: 'level', ledWidth: 6, ledHeight: 5 });
const tInR = createLedLadder({ segments: 10, orientation: 'horizontal', mode: 'level', ledWidth: 6, ledHeight: 5 });
const tOutL = createLedLadder({ segments: 10, orientation: 'horizontal', mode: 'level', ledWidth: 6, ledHeight: 5 });
const tOutR = createLedLadder({ segments: 10, orientation: 'horizontal', mode: 'level', ledWidth: 6, ledHeight: 5 });
transportInLedsEl.append(tInL.el, tInR.el);
transportOutLedsEl.append(tOutL.el, tOutR.el);

const masterVuL = createVuMeter({ variant: 'weston', label: 'OUT L', width: 112, height: 74 });
const masterVuR = createVuMeter({ variant: 'weston', label: 'OUT R', width: 112, height: 74 });
const masterGrLadder = createLedLadder({ segments: 12, orientation: 'horizontal', mode: 'gr', maxGrDb: 18, ledWidth: 7, ledHeight: 8 });
masterVuPairEl.append(masterVuL.el, masterVuR.el);
masterGrLadderEl.appendChild(masterGrLadder.el);

// ---------------------------------------------------------------------------
// Utility Helpers
// ---------------------------------------------------------------------------
function loadFavorites() {
  try {
    const raw = localStorage.getItem(FAV_STORAGE_KEY);
    if (!raw) return new Set();
    const arr = JSON.parse(raw);
    return Array.isArray(arr) ? new Set(arr.filter((x) => typeof x === 'string')) : new Set();
  } catch {
    return new Set();
  }
}

function saveFavorites() {
  try {
    localStorage.setItem(FAV_STORAGE_KEY, JSON.stringify([...favoritesSet]));
  } catch {
    // ignore quota / private-browsing failures
  }
}

function favKey(toySlug, presetName) {
  return `${toySlug}::${presetName}`;
}

function el(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

function shortLabel(name) {
  return SHORT_LABELS[name] || name;
}

let lastMeters = null;

function setStatus(text, isError = false) {
  if (!isError && engine.hasFatalError && /^(Playing|Live mic)\b/i.test(String(text || ''))) {
    return;
  }
  statusEl.textContent = text;
  statusEl.classList.toggle('is-error', Boolean(isError));
}

function syncPlayButton(isRunning) {
  const active = Boolean(isRunning);
  btnPlay.textContent = active ? 'Stop Audio' : 'Start Audio';
  btnPlay.setAttribute('aria-pressed', String(active));
  btnPlay.classList.toggle('is-running', active);
}

function announceRack(msg) {
  rackLiveRegion.textContent = '';
  setTimeout(() => {
    rackLiveRegion.textContent = msg;
  }, 50);
}

function updateReadout(targetEl, spec, val, extraHint) {
  if (!targetEl || !spec) return;
  const formatted = formatParamValue(spec, val);
  const hint = extraHint || (spec.xmod ? 'X-MOD Upgrade control' : 'Analog circuit parameter');
  const text = `${spec.name.toUpperCase()} · ${formatted} — ${hint}`;
  targetEl.textContent = text;
  targetEl.title = text;
}

function getCurrentBpm() {
  const raw = Number(bpmInput.value);
  return Number.isFinite(raw) ? Math.max(40, Math.min(240, raw)) : 120;
}

function formatLoopBadge() {
  const g = rackState.globals || [];
  const lc = Number.isFinite(g[6]) ? g[6] : 140;
  const hc = Number.isFinite(g[7]) ? g[7] : 6500;
  const st = Number.isFinite(g[8]) ? g[8] : 0;
  const lcStr = lc >= 1000 ? `${(lc / 1000).toFixed(1)} kHz` : `${Math.round(lc)} Hz`;
  const hcStr = hc >= 1000 ? `${(hc / 1000).toFixed(1)} kHz` : `${Math.round(hc)} Hz`;
  const stSign = st > 0.05 ? '+' : st < -0.05 ? '\u2212' : '';
  return `LOOP: ${lcStr} – ${hcStr} · ${stSign}${Math.abs(st).toFixed(0)} st`;
}

function updateRackLoopReadout() {
  rackLoopReadout.textContent = formatLoopBadge();
}

function syncBpmFromGlobal(bpmVal, sendEngine = true) {
  const clamped = Math.max(40, Math.min(240, Number(bpmVal) || 120));
  bpmInput.value = String(Math.round(clamped));
  rackState.globals[3] = clamped;
  rackGlobalByIdx.get(3)?.setValue(clamped);
  if (sendEngine) engine.setBpm(clamped);
  if (!modeSingle) visualizer.setContext({ bpm: clamped, params: rackState.globals });
  else visualizer.setContext({ bpm: clamped });
}

function makeScrew(rotDeg) {
  const s = el('span', 'rack-screw');
  s.style.setProperty('--screw-rot', `${rotDeg}deg`);
  return s;
}

function wireToolbarWheelSelect(selEl, onChanged) {
  if (!selEl) return;
  let wheelAcc = 0;
  selEl.addEventListener('wheel', (e) => {
    const rawDy = Math.abs(e.deltaY) >= Math.abs(e.deltaX) ? e.deltaY : -e.deltaX;
    if (Math.abs(rawDy) < 0.01) return;
    e.preventDefault();
    wheelAcc += rawDy;
    if (Math.abs(wheelAcc) < 28) return;
    const step = wheelAcc > 0 ? 1 : -1;
    wheelAcc = 0;
    const n = selEl.options.length;
    if (n <= 0) return;
    const nextIdx = Math.max(0, Math.min(n - 1, selEl.selectedIndex + step));
    if (nextIdx !== selEl.selectedIndex) {
      selEl.selectedIndex = nextIdx;
      if (typeof onChanged === 'function') onChanged(selEl.value, nextIdx);
      else selEl.dispatchEvent(new Event('change', { bubbles: true }));
    }
  }, { passive: false });
}

function makeHardwareControl(spec, value, opts) {
  const {
    id,
    toySlug,
    accent,
    size = 56,
    style = 'collet',
    capColor,
    compact = false,
    preferSelectForChoice = false,
    bankMaxChoices = 6,
    allowLock = false,
    onChange,
    onCommit,
    readoutTarget,
  } = opts;

  const hoverFn = (sp, v) => updateReadout(readoutTarget, sp, v);
  const lbl = shortLabel(spec.name);
  const lockOpts = allowLock && toySlug ? {
    isLocked: () => isToyParamLocked(toySlug, spec.id),
    onToggleLock: () => toggleToyParamLock(toySlug, spec.id, readoutTarget),
    onUnlockAll: () => unlockAllToyParams(toySlug, readoutTarget),
  } : {};

  if (spec.kind === 2) {
    const isPush = PUSHBUTTON_IDS.has(spec.id);
    const sw = createHardwareSwitch(spec, value, {
      id,
      accent,
      variant: isPush ? 'pushbutton' : 'toggle',
      color: spec.id === 'punish' ? 'red' : (spec.id === 'freeze' || spec.id === 'hold' ? 'amber' : (spec.id === 'pdsync' || spec.id === 'sync' ? 'teal' : undefined)),
      label: lbl,
      compact,
      ...lockOpts,
      onChange: (nv) => {
        onChange?.(nv);
        onCommit?.(nv);
        updateReadout(readoutTarget, spec, nv);
      },
      onHover: hoverFn,
      onFocus: hoverFn,
    });
    return {
      el: sw.el,
      setValue: (v) => sw.setValue(v),
      setMod: null,
      setLocked: (locked) => sw.setLocked?.(locked),
      destroy: () => sw.destroy?.(),
    };
  }

  if (spec.kind === 1) {
    const choices = spec.choices || [];
    if (!compact && !preferSelectForChoice && choices.length > 0 && choices.length <= bankMaxChoices && !CHICKENHEAD_IDS.has(spec.id)) {
      const bank = createHardwareSwitch(spec, value, {
        id,
        accent,
        variant: 'selector',
        label: lbl,
        subLabels: toySlug === 'guillotine' && spec.id === 'style' ? ['AMP', 'TG', 'NEV', 'TRI', 'PEN'] : undefined,
        compact,
        ...lockOpts,
        onChange: (nv) => {
          onChange?.(nv);
          onCommit?.(nv);
          updateReadout(readoutTarget, spec, nv);
        },
        onHover: hoverFn,
        onFocus: hoverFn,
      });
      return {
        el: bank.el,
        setValue: (v) => bank.setValue(v),
        setMod: null,
        setLocked: (locked) => bank.setLocked?.(locked),
        destroy: () => bank.destroy?.(),
      };
    }

    if (CHICKENHEAD_IDS.has(spec.id) && choices.length <= 13) {
      const knob = createRotaryKnob(spec, value, {
        id,
        toySlug,
        accent,
        size: compact ? 36 : Math.min(size, 58),
        style: 'chickenhead',
        capColor: spec.id === 'style' && toySlug === 'guillotine' ? '#a8322d' : undefined,
        label: lbl,
        compact,
        skew: 1,
        bpm: getCurrentBpm,
        ...lockOpts,
        onChange,
        onCommit,
        onHover: hoverFn,
        onFocus: hoverFn,
      });
      return knob;
    }

    // Accessible styled select for large choice lists (divisions, patterns, compact rack strips)
    const wrap = el('div', `${compact ? 'param-item' : 'hw-knob-wrap'} hw-select-wrap`);
    wrap.style.cssText = 'display:flex;flex-direction:column;gap:3px;align-items:center;min-width:74px;';
    const labelEl = el('label', '', lbl.toUpperCase());
    labelEl.setAttribute('for', id);
    labelEl.style.cssText = `font-family:var(--font-condensed);font-size:${compact ? '9' : '10'}px;font-weight:700;letter-spacing:0.1em;color:var(--ink-secondary);`;
    const lockBadge = el('span', 'hw-select-lock-badge hidden', '🔒');
    lockBadge.setAttribute('aria-hidden', 'true');
    labelEl.appendChild(lockBadge);

    const sel = document.createElement('select');
    sel.id = id;
    sel.style.cssText = compact ? 'padding:3px 5px;font-size:10px;max-width:96px;' : 'padding:5px 7px;font-size:11px;max-width:136px;';
    choices.forEach((choiceText, idx) => {
      const opt = document.createElement('option');
      opt.value = String(idx);
      opt.textContent = choiceText;
      if (Math.round(value) === idx) opt.selected = true;
      sel.appendChild(opt);
    });
    const applyChoice = (v) => {
      const clamped = Math.max(0, Math.min(Math.max(0, choices.length - 1), Math.round(v)));
      sel.value = String(clamped);
      onChange?.(clamped);
      onCommit?.(clamped);
      updateReadout(readoutTarget, spec, clamped);
    };
    const setLocked = (locked) => {
      wrap.classList.toggle('is-locked', Boolean(locked));
      lockBadge.classList.toggle('hidden', !locked);
    };
    if (allowLock && toySlug) setLocked(isToyParamLocked(toySlug, spec.id));

    sel.addEventListener('change', () => applyChoice(Number(sel.value)));
    sel.addEventListener('pointerenter', () => updateReadout(readoutTarget, spec, Number(sel.value)));
    sel.addEventListener('focus', () => updateReadout(readoutTarget, spec, Number(sel.value)));
    wireToolbarWheelSelect(sel, (val) => applyChoice(Number(val)));
    wrap.addEventListener('mousedown', (e) => {
      if (e.button === 1) {
        e.preventDefault();
        applyChoice(spec.def);
      } else if (e.button === 0 && e.altKey) {
        e.preventDefault();
        applyChoice(spec.def);
      }
    });
    wrap.addEventListener('auxclick', (e) => { if (e.button === 1) e.preventDefault(); });
    wrap.addEventListener('contextmenu', (e) => {
      e.preventDefault();
      e.stopPropagation();
      openParamContextMenu(sel, e.clientX, e.clientY, spec, Number(sel.value), {
        bpm: getCurrentBpm(),
        onSelect: (v) => applyChoice(v),
        ...lockOpts,
      });
    });

    wrap.append(labelEl, sel);
    return {
      el: wrap,
      setValue: (v) => { sel.value = String(Math.round(v)); },
      setMod: null,
      setLocked,
      destroy: () => {},
    };
  }

  // Continuous float -> tactile SVG Rotary Encoder
  const skew = getParamSkew(toySlug, spec.id);
  let resolvedCap = capColor;
  if (toySlug === 'klangq') {
    if (spec.id === 'high') resolvedCap = '#b84238';
    else if (spec.id === 'mid') resolvedCap = '#5f6e7a';
    else if (spec.id === 'low') resolvedCap = '#26292d';
    else if (spec.id === 'drive' || spec.id === 'output') resolvedCap = '#b88e40';
  }
  return createRotaryKnob(spec, value, {
    id,
    toySlug,
    accent,
    size: compact ? 46 : size,
    style: style || 'collet',
    capColor: resolvedCap,
    label: lbl,
    compact,
    bipolar: isBipolarParam(spec),
    skew,
    bpm: getCurrentBpm,
    ...lockOpts,
    onChange,
    onCommit,
    onHover: hoverFn,
    onFocus: hoverFn,
  });
}

// ---------------------------------------------------------------------------
// ToyBox Rack Master Console Global Knobs
// ---------------------------------------------------------------------------
function renderRackGlobals() {
  for (const w of rackGlobalWidgets) w.destroy?.();
  rackGlobalWidgets = [];
  rackGlobalByIdx = new Map();
  rackGlobalIoEl.replaceChildren();
  rackGlobalRecycleEl.replaceChildren();
  if (!rackMeta) return;

  const ioIndices = [0, 1, 2, 10, 3, 4]; // input, output, mix, parallel, bpm, hosttempo
  const recIndices = [9, 5, 6, 7, 8];   // macro, recycle, reclc, rechc, recshift

  const mountGlobal = (idx, container) => {
    const spec = rackMeta.params[idx];
    if (!spec) return;
    const val = rackState.globals[idx] ?? spec.def;
    const isHero = idx === 2 || idx === 5 || idx === 9;
    const ctrl = makeHardwareControl(spec, val, {
      id: `rack-global-${spec.id}`,
      toySlug: 'toyboxrack',
      accent: idx === 5 ? '#d95d39' : rackMeta.accent,
      size: isHero ? 56 : 48,
      style: 'collet',
      allowLock: true,
      readoutTarget: rackReadoutText,
      onChange: (nv) => {
        rackState.globals[idx] = nv;
        engine.send({ type: 'rackGlobal', idx, val: nv });
        if (idx === 3) {
          bpmInput.value = String(Math.round(nv));
          engine.send({ type: 'bpm', bpm: nv });
          if (!modeSingle) visualizer.setContext({ bpm: nv, params: rackState.globals });
        } else if (!modeSingle) {
          visualizer.setParams(rackState.globals);
        }
        updateRackLoopReadout();
      },
      onCommit: (nv) => {
        if (idx === 3) syncBpmFromGlobal(nv, true);
      },
    });
    rackGlobalWidgets.push(ctrl);
    rackGlobalByIdx.set(idx, ctrl);
    container.appendChild(ctrl.el);
  };

  for (const i of ioIndices) mountGlobal(i, rackGlobalIoEl);
  for (const i of recIndices) mountGlobal(i, rackGlobalRecycleEl);
  updateRackLoopReadout();
  if (!modeSingle) {
    visualizer.setContext({
      mode: 'rack',
      toyMeta: rackMeta,
      params: rackState.globals,
      bpm: getCurrentBpm(),
      onRackGlobalChange: (globalIdx, nv) => {
        rackState.globals[globalIdx] = nv;
        engine.send({ type: 'rackGlobal', idx: globalIdx, val: nv });
        rackGlobalByIdx.get(globalIdx)?.setValue(nv);
        if (globalIdx === 3) syncBpmFromGlobal(nv, true);
        updateRackLoopReadout();
      },
      onSelectSlot: (slotIdx) => focusRackSlot(slotIdx),
    });
  }
}

function focusRackSlot(slotIdx) {
  const slots = rackState.slots || [];
  if (slotIdx < 0 || slotIdx >= slots.length) return;
  expandedRackSlot = slotIdx;
  renderRackSlots();
  const card = rackSlotsEl.children[slotIdx];
  if (card) {
    card.scrollIntoView({ behavior: PREFERS_REDUCED() ? 'auto' : 'smooth', block: 'nearest' });
    card.classList.add('is-highlighted');
    setTimeout(() => card.classList.remove('is-highlighted'), 950);
  }
}

// ---------------------------------------------------------------------------
// 19-Inch Rack Mounted Module Strips + Vented Blanking Plates + Drag-Reorder
// ---------------------------------------------------------------------------
function renderVentPlates(slotCount) {
  rackVentPlatesEl.replaceChildren();
  const targetMin = 4;
  const platesNeeded = Math.max(0, targetMin - slotCount);
  if (platesNeeded === 0) return;

  for (let i = 0; i < platesNeeded; i++) {
    const plate = el('div', 'rack-vent-plate');
    const earL = el('div', 'rack-ear');
    earL.append(makeScrew(SCREW_ANGLES[(slotCount + i) % SCREW_ANGLES.length]), makeScrew(SCREW_ANGLES[(slotCount + i + 3) % SCREW_ANGLES.length]));
    const body = el('div', 'rack-vent-body');
    if (i === 0 && slotCount === 0) {
      body.appendChild(el('span', 'rack-vent-plaque', 'RACK BAY EMPTY — SELECT A MODULE ABOVE & CLICK "+ ADD TOY"'));
    } else if (i === platesNeeded - 1 && slotCount < 8) {
      body.appendChild(el('span', 'rack-vent-plaque', `VENTED BLANKING PLATE · ${8 - slotCount} SLOTS AVAILABLE`));
    }
    const earR = el('div', 'rack-ear rack-ear--right');
    earR.append(makeScrew(SCREW_ANGLES[(slotCount + i + 5) % SCREW_ANGLES.length]), makeScrew(SCREW_ANGLES[(slotCount + i + 1) % SCREW_ANGLES.length]));
    plate.append(earL, body, earR);
    rackVentPlatesEl.appendChild(plate);
  }
}

function registerSlotParamCtrl(slotIdx, paramIdx, ctrl) {
  if (!rackSlotParamSync[slotIdx]) rackSlotParamSync[slotIdx] = new Map();
  const map = rackSlotParamSync[slotIdx];
  if (!map.has(paramIdx)) map.set(paramIdx, []);
  map.get(paramIdx).push(ctrl);
}

function syncSlotParam(slotIdx, paramIdx, val, sourceCtrl) {
  if (rackState.slots[slotIdx]) rackState.slots[slotIdx].params[paramIdx] = val;
  engine.send({ type: 'rackSlotParam', slotIdx, paramIdx, val });
  const list = rackSlotParamSync[slotIdx]?.get(paramIdx);
  if (list) {
    for (const c of list) {
      if (c !== sourceCtrl) c.setValue(val);
    }
  }
}

function commitRackMove(fromIdx, toIdx, slotName) {
  const slots = rackState.slots;
  if (!slots || fromIdx === toIdx || toIdx < 0 || toIdx >= slots.length) return;
  if (expandedRackSlot === fromIdx) expandedRackSlot = toIdx;
  else if (expandedRackSlot > fromIdx && expandedRackSlot <= toIdx) expandedRackSlot -= 1;
  else if (expandedRackSlot < fromIdx && expandedRackSlot >= toIdx) expandedRackSlot += 1;
  engine.send({ type: 'rackMoveSlot', fromIdx, toIdx });
  announceRack(`Moved ${slotName} to slot ${toIdx + 1}`);
}

function wireRackDragHandle(handle, moduleEl, slotIdx, slotName) {
  let activePointer = null;
  let startY = 0;
  let startRects = [];
  let dropTargetIdx = slotIdx;

  const clearMarker = () => {
    rackSlotsEl.removeAttribute('data-drop');
    rackSlotsEl.style.removeProperty('--drop-x');
    rackSlotsEl.style.removeProperty('--drop-y');
    rackSlotsEl.style.removeProperty('--drop-w');
    moduleEl.style.removeProperty('translate');
    moduleEl.classList.remove('is-drag-source');
    document.documentElement.classList.remove('is-dragging-slot');
  };

  const computeDropSpot = (clientY) => {
    const items = [...rackSlotsEl.querySelectorAll('.rack-module')];
    const listRect = rackSlotsEl.getBoundingClientRect();
    let insertBefore = items.length;
    for (let i = 0; i < items.length; i++) {
      const r = startRects[i] || items[i].getBoundingClientRect();
      if (clientY < r.top + r.height / 2) {
        insertBefore = i;
        break;
      }
    }
    const targetIdx = insertBefore > slotIdx ? insertBefore - 1 : insertBefore;
    dropTargetIdx = Math.max(0, Math.min(items.length - 1, targetIdx));

    if (dropTargetIdx === slotIdx) {
      rackSlotsEl.removeAttribute('data-drop');
      return;
    }
    let markerY;
    if (insertBefore === 0) {
      markerY = (startRects[0]?.top ?? listRect.top) - 1;
    } else if (insertBefore >= items.length) {
      markerY = (startRects[items.length - 1]?.bottom ?? listRect.bottom) + 1;
    } else {
      const prev = startRects[insertBefore - 1];
      const next = startRects[insertBefore];
      markerY = (prev.bottom + next.top) / 2;
    }
    rackSlotsEl.setAttribute('data-drop', 'true');
    rackSlotsEl.style.setProperty('--drop-x', `${listRect.left + 8}px`);
    rackSlotsEl.style.setProperty('--drop-y', `${markerY}px`);
    rackSlotsEl.style.setProperty('--drop-w', `${Math.max(120, listRect.width - 16)}px`);
  };

  const onMove = (e) => {
    if (e.pointerId !== activePointer) return;
    const dy = e.clientY - startY;
    moduleEl.style.translate = `0 ${dy}px`;
    computeDropSpot(e.clientY);
  };

  const finishDrag = (cancelled) => {
    if (activePointer === null) return;
    const target = dropTargetIdx;
    document.removeEventListener('pointermove', onMove);
    document.removeEventListener('pointerup', onUp);
    document.removeEventListener('pointercancel', onCancel);
    document.removeEventListener('keydown', onKey);
    activePointer = null;
    clearMarker();
    if (!cancelled && target !== slotIdx) {
      const items = [...rackSlotsEl.querySelectorAll('.rack-module')];
      const beforeRects = items.map((it) => it.getBoundingClientRect());
      const refNode = target > slotIdx ? items[target + 1] || null : items[target] || null;
      if ('moveBefore' in Element.prototype) {
        try { rackSlotsEl.moveBefore(moduleEl, refNode); } catch { rackSlotsEl.insertBefore(moduleEl, refNode); }
      } else {
        rackSlotsEl.insertBefore(moduleEl, refNode);
      }
      if (!PREFERS_REDUCED()) {
        const afterItems = [...rackSlotsEl.querySelectorAll('.rack-module')];
        afterItems.forEach((it) => {
          const oldIdx = items.indexOf(it);
          const oldRect = beforeRects[oldIdx];
          if (!oldRect) return;
          const newRect = it.getBoundingClientRect();
          const dx = oldRect.left - newRect.left;
          const dy = oldRect.top - newRect.top;
          if (Math.abs(dx) > 1 || Math.abs(dy) > 1) {
            it.animate([{ translate: `${dx}px ${dy}px` }, { translate: '0 0' }], { duration: 180, easing: 'cubic-bezier(0.2, 0.8, 0.2, 1)' });
          }
        });
      }
      commitRackMove(slotIdx, target, slotName);
    } else if (cancelled) {
      announceRack(`Cancelled moving ${slotName}`);
    }
  };

  const onUp = (e) => { if (e.pointerId === activePointer) finishDrag(false); };
  const onCancel = (e) => { if (e.pointerId === activePointer) finishDrag(true); };
  const onKey = (e) => { if (e.key === 'Escape') { e.preventDefault(); finishDrag(true); } };

  handle.addEventListener('pointerdown', (e) => {
    if (e.button !== 0 || activePointer !== null) return;
    activePointer = e.pointerId;
    startY = e.clientY;
    dropTargetIdx = slotIdx;
    startRects = [...rackSlotsEl.querySelectorAll('.rack-module')].map((it) => it.getBoundingClientRect());
    try { handle.setPointerCapture(e.pointerId); } catch {}
    moduleEl.classList.add('is-drag-source');
    document.documentElement.classList.add('is-dragging-slot');
    document.addEventListener('pointermove', onMove);
    document.addEventListener('pointerup', onUp);
    document.addEventListener('pointercancel', onCancel);
    document.addEventListener('keydown', onKey);
  });

  handle.addEventListener('lostpointercapture', (e) => {
    if (e.pointerId === activePointer) finishDrag(true);
  });
}

function paintRackMiniScope(canvas, meta, slotParams, level = 0, bypassed = false) {
  if (!canvas || !meta) return;
  const ctx = canvas.getContext('2d');
  if (!ctx) return;
  const w = canvas.width;
  const h = canvas.height;
  const accent = bypassed ? '#6e7378' : (meta.accent || '#d48c38');
  const lv = bypassed ? 0 : Math.max(0, Math.min(1.2, level || 0));

  ctx.clearRect(0, 0, w, h);
  const bg = ctx.createLinearGradient(0, 0, 0, h);
  bg.addColorStop(0, '#070a0d');
  bg.addColorStop(1, '#0d1216');
  ctx.fillStyle = bg;
  ctx.fillRect(0, 0, w, h);

  // Graticule lines
  ctx.strokeStyle = 'rgba(236, 230, 216, 0.08)';
  ctx.lineWidth = 1;
  ctx.beginPath();
  ctx.moveTo(0, h * 0.5);
  ctx.lineTo(w, h * 0.5);
  for (let gx = 24; gx < w; gx += 24) {
    ctx.moveTo(gx, 0);
    ctx.lineTo(gx, h);
  }
  ctx.stroke();

  // Normalized parameter preview drivers
  const pNorm = (idx, fallback = 0.5) => {
    const spec = meta.params?.[idx];
    if (!spec) return fallback;
    const raw = Number.isFinite(slotParams?.[idx]) ? slotParams[idx] : spec.def;
    const span = (spec.max - spec.min) || 1;
    return Math.max(0, Math.min(1, (raw - spec.min) / span));
  };
  const a0 = pNorm(0, 0.5);
  const a1 = pNorm(1, 0.5);
  const a2 = pNorm(2, 0.5);
  const padX = 8;
  const padY = 8;
  const pw = w - padX * 2;
  const ph = h - padY * 2;

  // Live energy wash beneath trace
  if (lv > 0.01) {
    ctx.fillStyle = accent;
    ctx.globalAlpha = Math.min(0.24, lv * 0.22);
    const barW = pw * Math.min(1, lv);
    ctx.fillRect(padX, h - 5, barW, 3);
    ctx.globalAlpha = 1;
  }

  // Category-specific phosphor curve
  ctx.save();
  ctx.strokeStyle = accent;
  ctx.lineWidth = 1.9;
  ctx.shadowColor = accent;
  ctx.shadowBlur = bypassed ? 0 : (5 + lv * 8);
  ctx.beginPath();
  const slug = meta.slug || '';
  if (meta.categoryId === 0 || /guillotine|glow|gremlin/.test(slug)) {
    // Nonlinear saturation transfer curve
    const drive = 1.0 + a1 * 4.5 + a0 * 2.0;
    for (let i = 0; i <= 40; i += 1) {
      const t = i / 40;
      const x = (t - 0.5) * 2;
      const y = Math.tanh(x * drive) / Math.tanh(drive * 0.85);
      const px = padX + t * pw;
      const py = padY + ph * (0.5 - y * 0.44);
      if (i === 0) ctx.moveTo(px, py);
      else ctx.lineTo(px, py);
    }
  } else if (/echo|timewarp|pockettap|prism/.test(slug)) {
    // Multi-tap echo impulse decay
    const fb = 0.25 + a1 * 0.65;
    const taps = 6;
    ctx.moveTo(padX, padY + ph);
    for (let i = 0; i < taps; i += 1) {
      const x = padX + ((i + 0.35) / taps) * pw * (0.68 + a0 * 0.32);
      const amp = Math.pow(fb, i) * (0.85 + lv * 0.15);
      ctx.moveTo(x, padY + ph);
      ctx.lineTo(x, padY + ph * (1 - amp));
    }
  } else if (/plate|nebula/.test(slug)) {
    // Reverb decay envelope
    const decay = 0.35 + a1 * 0.62;
    const ampScale = 0.84 + Math.min(0.16, lv * 0.16);
    for (let i = 0; i <= 44; i += 1) {
      const t = i / 44;
      const env = Math.exp(-t * (4.2 - decay * 2.9));
      const rip = 0.82 + 0.18 * Math.sin(t * 28);
      const px = padX + t * pw;
      const py = padY + ph * (1 - env * rip * 0.9 * ampScale);
      if (i === 0) ctx.moveTo(px, py);
      else ctx.lineTo(px, py);
    }
  } else {
    // Filter / EQ / Modulation response curve
    const freq = 0.15 + a1 * 0.72;
    const q = 0.12 + a2 * 0.14;
    const ampScale = 0.88 + Math.min(0.16, lv * 0.14);
    for (let i = 0; i <= 44; i += 1) {
      const t = i / 44;
      const d = (t - freq) / q;
      const bump = Math.exp(-d * d) * (0.55 + a0 * 0.45) * ampScale;
      const wob = 0.06 * Math.sin(t * 14);
      const px = padX + t * pw;
      const py = padY + ph * (0.76 - bump * 0.68 - wob);
      if (i === 0) ctx.moveTo(px, py);
      else ctx.lineTo(px, py);
    }
  }
  ctx.stroke();

  // Crisp bright filament pass
  ctx.shadowBlur = 0;
  ctx.strokeStyle = bypassed ? 'rgba(200,200,200,0.45)' : 'rgba(255, 248, 232, 0.72)';
  ctx.lineWidth = 0.8;
  ctx.stroke();
  ctx.restore();

  // Tiny corner label
  ctx.fillStyle = 'rgba(236, 230, 216, 0.46)';
  ctx.font = '600 8px "JetBrains Mono", monospace';
  ctx.fillText(bypassed ? 'BYP' : 'LIVE', 6, 11);
}

function renderRackSlots() {
  for (const fn of rackSlotCleanups) fn();
  rackSlotCleanups = [];
  rackSlotLadders = [];
  rackSlotMiniScopes = [];
  rackSlotLevels = [];
  rackSlotJewels = [];
  rackSlotParamSync = [];
  rackSlotsEl.replaceChildren();

  const slots = rackState.slots || [];
  slotCountLabel.textContent = `${slots.length} / 8 Slots`;

  slots.forEach((slot, idx) => {
    const meta = catalogBySlug.get(slot.toy);
    if (!meta) return;
    const hw = PLUGIN_HARDWARE[meta.slug] || { finish: 'brushed-anodized-dark', u: 2, style: 'collet', inline: [] };
    const isExpanded = expandedRackSlot === idx;

    const moduleEl = el('article', `rack-module fp-surface${slot.bypass ? ' is-bypassed' : ''}`);
    moduleEl.setAttribute('role', 'listitem');
    moduleEl.dataset.finish = hw.finish;
    moduleEl.dataset.toy = meta.slug;
    moduleEl.dataset.category = String(meta.categoryId);
    moduleEl.dataset.u = String(hw.u);
    moduleEl.style.setProperty('--fp-accent', meta.accent);
    if (meta.slug === 'guillotine') moduleEl.dataset.styleIdx = String(Math.round(slot.params[0] ?? 0));
    if (meta.slug === 'ultraplate' && Math.round(slot.params[0] ?? 0) === 1) moduleEl.dataset.modelTint = 'gold';
    if (meta.slug === 'pocketplate' && (slot.params[4] ?? 0) >= 0.5) moduleEl.dataset.modelTint = 'gold';

    // Left integrated rack ear with rotated #10-32 screws
    const earL = el('div', 'rack-ear');
    earL.setAttribute('aria-hidden', 'true');
    earL.append(
      makeScrew(SCREW_ANGLES[idx % SCREW_ANGLES.length]),
      el('span', 'rack-ear-slotnum', `0${idx + 1}`),
      makeScrew(SCREW_ANGLES[(idx + 2) % SCREW_ANGLES.length]),
    );

    // Module faceplate body
    const body = el('div', 'rack-module-body');
    const strip = el('div', 'rack-module-strip');

    // Identity + Drag Handle + Jewel Pilot Lamp
    const idGroup = el('div', 'rack-unit-id');
    const handle = el('button', 'rack-drag-handle', '⋮⋮');
    handle.type = 'button';
    handle.title = `Drag to reorder ${meta.name}`;
    handle.setAttribute('aria-label', `Drag handle to reorder ${meta.name}`);
    wireRackDragHandle(handle, moduleEl, idx, meta.name);

    const jewel = createHardwareSwitch({ id: `jewel-${idx}`, name: `${meta.name} status`, kind: 2, min: 0, max: 1, def: 1 }, slot.bypass ? 0 : 1, {
      variant: 'jewel',
      color: hw.finish === 'hammered-olive' ? 'amber' : (meta.categoryId === 1 ? 'emerald' : (meta.categoryId === 2 ? 'teal' : 'red')),
      size: 15,
      showLabel: false,
    });
    jewel.setLit(!slot.bypass);
    rackSlotJewels.push(jewel);
    rackSlotCleanups.push(() => jewel.destroy?.());

    const metaWrap = el('div', 'rack-unit-meta');
    const nameRow = el('div', 'rack-unit-name-row');
    nameRow.append(el('h3', 'rack-unit-name', meta.name), el('span', 'rack-unit-code', meta.code));
    metaWrap.append(nameRow, el('p', 'rack-unit-lineage', meta.lineage));
    idGroup.append(handle, jewel.el, metaWrap);

    // Mounted Inline Hero Hardware Controls (3–4 hero params + Mix!)
    const inlineBay = el('div', 'rack-unit-controls-inline rack-module-controls');
    const inlineIds = (hw.inline && hw.inline.length > 0 ? hw.inline : meta.params.slice(0, 3).map((p) => p.id)).slice(0, 4);
    for (const pid of inlineIds) {
      const pi = meta.params.findIndex((p) => p.id === pid);
      if (pi < 0) continue;
      const spec = meta.params[pi];
      const val = slot.params[pi] ?? spec.def;
      const ctrl = makeHardwareControl(spec, val, {
        id: `rack-slot-${idx}-inline-${spec.id}`,
        toySlug: meta.slug,
        accent: meta.accent,
        size: 46,
        style: hw.style || 'collet',
        capColor: hw.capColor,
        compact: true,
        preferSelectForChoice: true,
        readoutTarget: rackReadoutText,
        onChange: (nv) => {
          syncSlotParam(idx, pi, nv, ctrl);
          if (meta.slug === 'guillotine' && pi === 0) moduleEl.dataset.styleIdx = String(Math.round(nv));
          if (meta.slug === 'ultraplate' && pi === 0) moduleEl.dataset.modelTint = Math.round(nv) === 1 ? 'gold' : '';
          if (meta.slug === 'pocketplate' && pi === 4) moduleEl.dataset.modelTint = nv >= 0.5 ? 'gold' : '';
          paintRackMiniScope(rackSlotMiniScopes[idx], meta, slot.params, rackSlotLevels[idx] || 0, slot.bypass);
        },
      });
      registerSlotParamCtrl(idx, pi, ctrl);
      rackSlotCleanups.push(() => ctrl.destroy?.());
      inlineBay.appendChild(ctrl.el);
    }

    // Inline Mix 3D rotary encoder
    const mixSpec = { id: 'slotmix', name: 'Mix', unit: '', kind: 0, min: 0, max: 1, def: 1, step: 0, xmod: false, choices: [] };
    const mixKnob = createRotaryKnob(mixSpec, slot.mix ?? 1, {
      id: `rack-slot-${idx}-mix`,
      toySlug: meta.slug,
      accent: meta.accent,
      size: 46,
      style: hw.style || 'collet',
      label: 'MIX',
      compact: true,
      onChange: (mv) => {
        slot.mix = mv;
        engine.send({ type: 'rackSlotMix', slotIdx: idx, mix: mv });
      },
      onHover: (sp, v) => updateReadout(rackReadoutText, { ...sp, name: `${meta.name} Mix` }, v),
      onFocus: (sp, v) => updateReadout(rackReadoutText, { ...sp, name: `${meta.name} Mix` }, v),
    });
    rackSlotCleanups.push(() => mixKnob.destroy?.());
    inlineBay.appendChild(mixKnob.el);

    // Live per-slot CRT mini-scope
    const miniScope = document.createElement('canvas');
    miniScope.className = 'rack-mini-scope';
    miniScope.width = 148;
    miniScope.height = 50;
    miniScope.setAttribute('aria-hidden', 'true');
    rackSlotMiniScopes.push(miniScope);
    rackSlotLevels.push(0);
    paintRackMiniScope(miniScope, meta, slot.params, 0, slot.bypass);

    // Segmented live LED level ladder
    const meterWrap = el('div', 'rack-unit-meter');
    const ladder = createLedLadder({ segments: 12, orientation: 'vertical', mode: 'level', ledWidth: 9, ledHeight: 3, peakHoldMs: 900 });
    rackSlotLadders.push(ladder);
    meterWrap.appendChild(ladder.el);

    // Actions: Power/Bypass, Solo, Accessible ▲/▼, Expand, Remove
    const actions = el('div', 'rack-unit-actions');
    const rowTop = el('div', 'rack-unit-action-row');
    const rowBot = el('div', 'rack-unit-action-row');

    const pwrBtn = el('button', 'rk-btn rk-btn--pwr', slot.bypass ? 'BYP' : 'ON');
    pwrBtn.type = 'button';
    pwrBtn.setAttribute('aria-pressed', String(!slot.bypass));
    pwrBtn.setAttribute('aria-label', `${meta.name} power`);
    pwrBtn.addEventListener('click', () => {
      slot.bypass = !slot.bypass;
      pwrBtn.setAttribute('aria-pressed', String(!slot.bypass));
      pwrBtn.textContent = slot.bypass ? 'BYP' : 'ON';
      moduleEl.classList.toggle('is-bypassed', slot.bypass);
      jewel.setLit(!slot.bypass);
      paintRackMiniScope(miniScope, meta, slot.params, rackSlotLevels[idx] || 0, slot.bypass);
      engine.send({ type: 'rackSlotBypass', slotIdx: idx, bypassed: slot.bypass });
    });

    const soloBtn = el('button', 'rk-btn rk-btn--solo', 'S');
    soloBtn.type = 'button';
    soloBtn.setAttribute('aria-pressed', String(Boolean(slot.solo)));
    soloBtn.title = `Solo ${meta.name}`;
    soloBtn.setAttribute('aria-label', `Solo ${meta.name}`);
    soloBtn.addEventListener('click', () => {
      slot.solo = !slot.solo;
      soloBtn.setAttribute('aria-pressed', String(slot.solo));
      engine.send({ type: 'rackSlotSolo', slotIdx: idx, solo: slot.solo });
    });

    const rmBtn = el('button', 'rk-btn', '×');
    rmBtn.type = 'button';
    rmBtn.title = `Remove ${meta.name}`;
    rmBtn.setAttribute('aria-label', `Remove ${meta.name}`);
    rmBtn.addEventListener('click', () => {
      if (expandedRackSlot === idx) expandedRackSlot = -1;
      engine.send({ type: 'rackRemoveSlot', slotIdx: idx });
    });

    const upBtn = el('button', 'rk-btn', '▲');
    upBtn.type = 'button';
    upBtn.title = `Move ${meta.name} up`;
    upBtn.setAttribute('aria-label', `Move ${meta.name} up`);
    upBtn.disabled = idx === 0;
    upBtn.addEventListener('click', () => commitRackMove(idx, idx - 1, meta.name));

    const dnBtn = el('button', 'rk-btn', '▼');
    dnBtn.type = 'button';
    dnBtn.title = `Move ${meta.name} down`;
    dnBtn.setAttribute('aria-label', `Move ${meta.name} down`);
    dnBtn.disabled = idx === slots.length - 1;
    dnBtn.addEventListener('click', () => commitRackMove(idx, idx + 1, meta.name));

    const expBtn = el('button', 'rk-btn rk-btn--expand', isExpanded ? 'Hide' : 'Expand');
    expBtn.type = 'button';
    expBtn.setAttribute('aria-expanded', String(isExpanded));
    expBtn.setAttribute('aria-label', `${isExpanded ? 'Collapse' : 'Expand'} full controls for ${meta.name}`);
    expBtn.addEventListener('click', () => {
      expandedRackSlot = isExpanded ? -1 : idx;
      renderRackSlots();
    });

    rowTop.append(pwrBtn, soloBtn, rmBtn);
    rowBot.append(upBtn, dnBtn, expBtn);
    actions.append(rowTop, rowBot);

    strip.append(idGroup, inlineBay, miniScope, meterWrap, actions);
    body.appendChild(strip);

    // Inline Hinged Expanded Full Controls Drawer (never floating over knobs!)
    if (isExpanded) {
      const drawer = el('div', 'rack-module-drawer');
      const coreHeading = el('h4', 'fp-section-head', `${meta.name} // Full Circuit Controls`);
      const coreGrid = el('div', 'rack-drawer-grid');
      const xmodHeading = el('h4', 'fp-section-head', `X-MOD Upgrades // ${meta.upgrade}`);
      const xmodGrid = el('div', 'rack-drawer-grid');
      let hasXmod = false;

      meta.params.forEach((p, pi) => {
        const val = slot.params[pi] ?? p.def;
        const ctrl = makeHardwareControl(p, val, {
          id: `rack-slot-${idx}-full-${p.id}`,
          toySlug: meta.slug,
          accent: meta.accent,
          size: p.xmod ? 48 : 54,
          style: hw.style || 'collet',
          capColor: hw.capColor,
          readoutTarget: rackReadoutText,
          onChange: (nv) => {
            syncSlotParam(idx, pi, nv, ctrl);
            if (meta.slug === 'guillotine' && pi === 0) moduleEl.dataset.styleIdx = String(Math.round(nv));
            if (meta.slug === 'ultraplate' && pi === 0) moduleEl.dataset.modelTint = Math.round(nv) === 1 ? 'gold' : '';
            if (meta.slug === 'pocketplate' && pi === 4) moduleEl.dataset.modelTint = nv >= 0.5 ? 'gold' : '';
            paintRackMiniScope(miniScope, meta, slot.params, rackSlotLevels[idx] || 0, slot.bypass);
          },
        });
        registerSlotParamCtrl(idx, pi, ctrl);
        rackSlotCleanups.push(() => ctrl.destroy?.());
        if (p.xmod) {
          hasXmod = true;
          xmodGrid.appendChild(ctrl.el);
        } else {
          coreGrid.appendChild(ctrl.el);
        }
      });

      drawer.append(coreHeading, coreGrid);
      if (hasXmod) {
        const xmWrap = el('div', 'rack-drawer-xmod');
        xmWrap.append(xmodHeading, xmodGrid);
        drawer.appendChild(xmWrap);
      }
      body.appendChild(drawer);
    }

    // Right integrated rack ear
    const earR = el('div', 'rack-ear rack-ear--right');
    earR.setAttribute('aria-hidden', 'true');
    earR.append(
      makeScrew(SCREW_ANGLES[(idx + 4) % SCREW_ANGLES.length]),
      el('span', 'rack-ear-slotnum', `${hw.u}U`),
      makeScrew(SCREW_ANGLES[(idx + 6) % SCREW_ANGLES.length]),
    );

    moduleEl.append(earL, body, earR);
    rackSlotsEl.appendChild(moduleEl);
  });

  renderVentPlates(slots.length);
}

// ---------------------------------------------------------------------------
// Single Toy Pedestal — A/B Snapshots, 64-Step Undo/Redo & Preset Helpers
// ---------------------------------------------------------------------------
function ensureAbState(meta) {
  if (!abStore.has(meta.id)) {
    const def = meta.params.map((p) => p.def);
    abStore.set(meta.id, { active: 'A', A: [...def], B: [...def] });
  }
  return abStore.get(meta.id);
}

function ensureUndoState(meta) {
  if (!undoStore.has(meta.id)) {
    const def = meta.params.map((p) => p.def);
    undoStore.set(meta.id, { stack: [[...def]], index: 0 });
  }
  return undoStore.get(meta.id);
}

function pushUndoSnapshot(meta) {
  const u = ensureUndoState(meta);
  const current = singleParams.slice();
  const top = u.stack[u.index];
  if (top && top.length === current.length && top.every((v, i) => Math.abs(v - current[i]) < 1e-5)) return;
  u.stack = u.stack.slice(0, u.index + 1);
  u.stack.push(current);
  if (u.stack.length > MAX_UNDO) u.stack.shift();
  u.index = u.stack.length - 1;
  syncUndoButtons(meta);
}

function syncUndoButtons(meta) {
  const u = ensureUndoState(meta);
  if (pedestalUndoBtn) pedestalUndoBtn.disabled = u.index <= 0;
  if (pedestalRedoBtn) pedestalRedoBtn.disabled = u.index >= u.stack.length - 1;
}

function applySingleParamsVector(meta, nextVec, markDirty = false) {
  singleParams = nextVec.slice();
  singleParams.forEach((val, idx) => {
    engine.send({ type: 'singleParam', paramIdx: idx, val });
    pedestalWidgetsByIdx.get(idx)?.setValue(val);
  });
  singleDirty = markDirty;
  updateFaceplateTints(meta);
  visualizer.setParams(singleParams);
  refreshPresetButtonLabel(meta);
}

function updateFaceplateTints(meta) {
  if (!meta) return;
  if (meta.slug === 'guillotine') {
    pedestalFaceplate.dataset.styleIdx = String(Math.round(singleParams[0] ?? 0));
  } else {
    delete pedestalFaceplate.dataset.styleIdx;
  }
  if (meta.slug === 'ultraplate' && Math.round(singleParams[0] ?? 0) === 1) {
    pedestalFaceplate.dataset.modelTint = 'gold';
  } else if (meta.slug === 'pocketplate' && (singleParams[4] ?? 0) >= 0.5) {
    pedestalFaceplate.dataset.modelTint = 'gold';
  } else {
    delete pedestalFaceplate.dataset.modelTint;
  }
}

function refreshPresetButtonLabel(meta) {
  if (!pedestalActivePresetBtn) return;
  const label = pedestalActivePresetBtn.querySelector('.preset-label');
  const dot = pedestalActivePresetBtn.querySelector('.preset-dirty-dot');
  const pr = activeSinglePreset >= 0 ? meta.presets[activeSinglePreset] : null;
  if (label) label.textContent = pr ? pr.name : 'Default Init';
  if (dot) dot.classList.toggle('hidden', !singleDirty);
}

function loadSinglePreset(meta, idx, pushHistory = true) {
  const lockedSet = lockedParamsByToy.get(meta.slug);
  const savedLocked = [];
  if (lockedSet && lockedSet.size > 0) {
    meta.params.forEach((p, i) => {
      if (lockedSet.has(p.id) && Number.isFinite(singleParams[i])) {
        savedLocked.push([i, singleParams[i]]);
      }
    });
  }

  if (idx >= 0 && meta.presets[idx]) {
    singleParams = [...meta.presets[idx].values];
    engine.send({ type: 'singleLoadPreset', presetIdx: idx });
    activeSinglePreset = idx;
  } else {
    singleParams = meta.params.map((p) => p.def);
    singleParams.forEach((v, i) => engine.send({ type: 'singleParam', paramIdx: i, val: v }));
    activeSinglePreset = -1;
  }

  for (const [i, val] of savedLocked) {
    singleParams[i] = val;
    engine.send({ type: 'singleParam', paramIdx: i, val });
  }

  singleDirty = false;
  const ab = ensureAbState(meta);
  ab[ab.active] = [...singleParams];

  if (pushHistory) pushUndoSnapshot(meta);
  singleParams.forEach((v, i) => pedestalWidgetsByIdx.get(i)?.setValue(v));
  updateFaceplateTints(meta);
  visualizer.setParams(singleParams);
  refreshPresetButtonLabel(meta);
  updateReadout(pedestalReadoutEl, meta.params[0], singleParams[0], `Loaded preset: ${idx >= 0 ? meta.presets[idx].name : 'Default Init'}`);
}

function stepSinglePreset(meta, dir) {
  const total = meta.presets.length;
  if (total === 0) return;
  const next = activeSinglePreset < 0
    ? (dir > 0 ? 0 : total - 1)
    : (activeSinglePreset + dir + total) % total;
  loadSinglePreset(meta, next, true);
}

function renderCatalogSidebar() {
  catalogSidebar.replaceChildren();
  const head = el('div', 'sidebar-head');
  head.append(
    el('h2', 'sidebar-title', '22 Individual Processors'),
    el('p', 'sidebar-sub', '01–22 standalone pedals (+ ToyBox Rack)'),
  );
  catalogSidebar.appendChild(head);

  const groups = new Map();
  for (const m of catalog) {
    if (m.slug === 'toyboxrack') continue;
    if (!groups.has(m.category)) groups.set(m.category, []);
    groups.get(m.category).push(m);
  }

  let indexNum = 0;
  for (const [catName, toys] of groups.entries()) {
    catalogSidebar.appendChild(el('h3', 'cat-group-title', `${catName} (${toys.length})`));
    const grid = el('div', 'cat-group-grid');
    for (const m of toys) {
      indexNum += 1;
      const btn = el('button', 'toy-pick-btn');
      btn.type = 'button';
      btn.id = `pick-toy-${m.slug}`;
      btn.title = `${String(indexNum).padStart(2, '0')} · ${m.name} — ${m.lineage}`;
      btn.setAttribute('aria-pressed', String(m.id === selectedToyId));
      btn.style.setProperty('--pick-accent', m.accent);

      const numBadge = el('span', 'toy-pick-num', String(indexNum).padStart(2, '0'));
      const textWrap = el('span', 'toy-pick-text');
      textWrap.append(el('span', 'toy-pick-name', m.name), el('span', 'toy-pick-sub', m.lineage));
      btn.append(numBadge, textWrap, el('span', 'toy-dot'));
      btn.addEventListener('click', () => selectSingleToy(m.id));
      grid.appendChild(btn);
    }
    catalogSidebar.appendChild(grid);
  }
}

function selectSingleToy(toyId, presetIdx = -1) {
  if (closePresetPopoverFn) closePresetPopoverFn();
  selectedToyId = toyId;
  const meta = catalog.find((m) => m.id === toyId);
  if (!meta) return;

  activeSinglePreset = presetIdx;
  singleDirty = false;
  presetActiveTag = 'All';
  presetSearchQuery = '';
  singleParams = meta.params.map((p) => p.def);
  engine.send({ type: 'singleSelect', toyId });
  if (presetIdx >= 0 && meta.presets[presetIdx]) {
    singleParams = [...meta.presets[presetIdx].values];
    engine.send({ type: 'singleLoadPreset', presetIdx });
  }
  const ab = ensureAbState(meta);
  ab[ab.active] = [...singleParams];
  const u = ensureUndoState(meta);
  u.stack = [[...singleParams]];
  u.index = 0;

  visualizer.setAccent(meta.accent);
  renderCatalogSidebar();
  renderPedestalFaceplate(meta);
  telemetry.step(`Selected toy: ${meta.name}`);
}

function buildPresetBrowser(meta) {
  const wrap = el('div', 'preset-pill-wrap');

  const prevBtn = el('button', 'fp-util-btn', '◀');
  prevBtn.type = 'button';
  prevBtn.title = 'Previous preset ([)';
  prevBtn.setAttribute('aria-label', 'Previous preset');
  prevBtn.addEventListener('click', () => stepSinglePreset(meta, -1));

  const mainBtn = el('button', 'fp-util-btn preset-main-btn');
  mainBtn.type = 'button';
  mainBtn.setAttribute('aria-expanded', 'false');
  mainBtn.setAttribute('aria-label', `Preset browser for ${meta.name}`);
  const lblWrap = el('span', 'preset-label');
  const dot = el('span', 'preset-dirty-dot hidden', '•');
  const arrow = el('span', '', '▾');
  mainBtn.append(lblWrap, dot, arrow);
  pedestalActivePresetBtn = mainBtn;
  refreshPresetButtonLabel(meta);

  const favBtn = el('button', 'fp-util-btn', '★');
  favBtn.type = 'button';
  favBtn.title = 'Toggle favorite preset';
  favBtn.setAttribute('aria-label', 'Favorite current preset');
  const syncFavBtn = () => {
    const pr = activeSinglePreset >= 0 ? meta.presets[activeSinglePreset] : null;
    const isFav = pr ? favoritesSet.has(favKey(meta.slug, pr.name)) : false;
    favBtn.setAttribute('aria-pressed', String(isFav));
    favBtn.disabled = !pr;
  };
  favBtn.addEventListener('click', () => {
    const pr = activeSinglePreset >= 0 ? meta.presets[activeSinglePreset] : null;
    if (!pr) return;
    const k = favKey(meta.slug, pr.name);
    if (favoritesSet.has(k)) favoritesSet.delete(k);
    else favoritesSet.add(k);
    saveFavorites();
    syncFavBtn();
  });
  syncFavBtn();

  const nextBtn = el('button', 'fp-util-btn', '▶');
  nextBtn.type = 'button';
  nextBtn.title = 'Next preset (])';
  nextBtn.setAttribute('aria-label', 'Next preset');
  nextBtn.addEventListener('click', () => stepSinglePreset(meta, 1));

  // Popover panel
  const pop = el('div', 'preset-popover hidden');
  pop.setAttribute('role', 'region');
  pop.setAttribute('aria-label', `${meta.name} presets`);

  const search = document.createElement('input');
  search.type = 'search';
  search.className = 'preset-search';
  search.placeholder = 'Search presets, category, archetype…';
  search.value = presetSearchQuery;

  const tagsRow = el('div', 'preset-tags');
  const listEl = el('div', 'preset-list');

  const categories = ['All', '★ Favorites', ...new Set(meta.presets.map((p) => p.category))];
  const renderList = () => {
    tagsRow.replaceChildren();
    for (const cat of categories) {
      const chip = el('button', 'preset-tag', cat);
      chip.type = 'button';
      chip.setAttribute('aria-pressed', String(presetActiveTag === cat));
      chip.addEventListener('click', () => {
        presetActiveTag = cat;
        renderList();
      });
      tagsRow.appendChild(chip);
    }

    listEl.replaceChildren();
    const q = presetSearchQuery.trim().toLowerCase();
    const rows = [
      { idx: -1, name: 'Default Init', category: 'Init' },
      ...meta.presets.map((pr, idx) => ({ idx, name: pr.name, category: pr.category })),
    ].filter((r) => {
      if (presetActiveTag === '★ Favorites' && !favoritesSet.has(favKey(meta.slug, r.name))) return false;
      if (presetActiveTag !== 'All' && presetActiveTag !== '★ Favorites' && r.category !== presetActiveTag) return false;
      if (q && !`${r.name} ${r.category}`.toLowerCase().includes(q)) return false;
      return true;
    });

    if (rows.length === 0) {
      listEl.appendChild(el('p', 'preset-item-cat', 'No matching presets.'));
      return;
    }
    for (const r of rows) {
      const item = el('div', 'preset-item');
      const loadBtn = el('button', `preset-item-load${r.idx === activeSinglePreset ? ' is-active' : ''}`);
      loadBtn.type = 'button';
      loadBtn.append(el('span', '', r.name), el('span', 'preset-item-cat', r.category));
      loadBtn.addEventListener('click', () => {
        loadSinglePreset(meta, r.idx, true);
        syncFavBtn();
        closePop();
      });
      item.appendChild(loadBtn);

      if (r.idx >= 0) {
        const star = el('button', 'preset-fav-btn', '★');
        star.type = 'button';
        const k = favKey(meta.slug, r.name);
        star.setAttribute('aria-pressed', String(favoritesSet.has(k)));
        star.setAttribute('aria-label', `Favorite ${r.name}`);
        star.addEventListener('click', (e) => {
          e.stopPropagation();
          if (favoritesSet.has(k)) favoritesSet.delete(k);
          else favoritesSet.add(k);
          saveFavorites();
          syncFavBtn();
          renderList();
        });
        item.appendChild(star);
      } else {
        item.appendChild(el('span'));
      }
      listEl.appendChild(item);
    }
  };

  search.addEventListener('input', () => {
    presetSearchQuery = search.value;
    renderList();
  });

  const onOutsideClick = (e) => {
    if (!wrap.contains(e.target)) closePop();
  };
  const onEsc = (e) => {
    if (e.key === 'Escape') {
      e.preventDefault();
      closePop();
      mainBtn.focus();
    }
  };
  const closePop = () => {
    presetPopoverOpen = false;
    pop.classList.add('hidden');
    mainBtn.setAttribute('aria-expanded', 'false');
    document.removeEventListener('pointerdown', onOutsideClick);
    document.removeEventListener('keydown', onEsc);
  };
  closePresetPopoverFn = closePop;

  let presetWheelAcc = 0;
  mainBtn.addEventListener('wheel', (e) => {
    const rawDy = Math.abs(e.deltaY) >= Math.abs(e.deltaX) ? e.deltaY : -e.deltaX;
    if (Math.abs(rawDy) < 0.01) return;
    e.preventDefault();
    presetWheelAcc += rawDy;
    if (Math.abs(presetWheelAcc) < 30) return;
    const step = presetWheelAcc > 0 ? 1 : -1;
    presetWheelAcc = 0;
    stepSinglePreset(meta, step);
    syncFavBtn();
  }, { passive: false });

  mainBtn.addEventListener('click', () => {
    if (presetPopoverOpen) {
      closePop();
    } else {
      presetPopoverOpen = true;
      renderList();
      pop.classList.remove('hidden');
      mainBtn.setAttribute('aria-expanded', 'true');
      search.focus();
      document.addEventListener('pointerdown', onOutsideClick);
      document.addEventListener('keydown', onEsc);
    }
  });

  pop.append(search, tagsRow, listEl);
  wrap.append(prevBtn, mainBtn, favBtn, nextBtn, pop);
  pedestalCleanups.push(() => {
    document.removeEventListener('pointerdown', onOutsideClick);
    document.removeEventListener('keydown', onEsc);
  });
  return wrap;
}

function setSingleBypass(bypassed, metaArg = null) {
  singleBypassed = Boolean(bypassed);
  engine.send({ type: 'singleBypass', bypassed: singleBypassed });
  const meta = metaArg || catalog.find((m) => m.id === selectedToyId);
  if (pedestalBypassBtn) {
    pedestalBypassBtn.setAttribute('aria-pressed', String(singleBypassed));
    const txt = pedestalBypassBtn.querySelector('.fp-bypass-text');
    if (txt) txt.textContent = singleBypassed ? 'BYPASSED' : 'BYPASS';
  }
  pedestalFaceplate?.classList.toggle('is-bypassed', singleBypassed);
  pedestalJewel?.setLit(!singleBypassed);
  if (pedestalReadoutEl && meta) {
    pedestalReadoutEl.textContent = singleBypassed
      ? `${meta.name.toUpperCase()} — BYPASSED (dry input pass-through)`
      : `${meta.name.toUpperCase()} — ACTIVE (${meta.tagline})`;
  }
  telemetry.step(`${meta ? meta.name : 'Single Toy'} ${singleBypassed ? 'bypassed' : 'engaged'}`);
}

function setRackBypass(bypassed) {
  rackBypassed = Boolean(bypassed);
  engine.send({ type: 'rackBypass', bypassed: rackBypassed });
  if (btnRackBypass) {
    btnRackBypass.setAttribute('aria-pressed', String(rackBypassed));
    btnRackBypass.textContent = rackBypassed ? 'Chain Bypassed' : 'Bypass Chain';
  }
  viewRack?.classList.toggle('is-chain-bypassed', rackBypassed);
  if (rackReadoutText) {
    rackReadoutText.textContent = rackBypassed
      ? 'TOYBOX RACK — CHAIN BYPASSED (dry input pass-through)'
      : 'TOYBOX RACK — CHAIN ACTIVE';
  }
  telemetry.step(`ToyBox Rack chain ${rackBypassed ? 'bypassed' : 'engaged'}`);
}

function renderPedestalFaceplate(meta) {
  for (const fn of pedestalCleanups) fn();
  pedestalCleanups = [];
  pedestalWidgetsByIdx = new Map();

  const hw = PLUGIN_HARDWARE[meta.slug] || { finish: 'wrinkle-black', u: 2, layout: 'hero-center', hero: [], style: 'collet', meterKind: 'level' };
  const ab = ensureAbState(meta);

  pedestalFaceplate.dataset.finish = hw.finish;
  pedestalFaceplate.dataset.toy = meta.slug;
  pedestalFaceplate.dataset.category = String(meta.categoryId);
  pedestalFaceplate.classList.toggle('is-bypassed', singleBypassed);
  pedestalFaceplate.style.setProperty('--fp-accent', meta.accent);
  // IMPORTANT: pass CSS vars only — never clobber material texture with inline background!
  updateFaceplateTints(meta);
  pedestalFaceplate.replaceChildren();

  // ZONE 5 created early so controls can reference readoutEl directly
  const readoutBar = el('div', 'readout-bar');
  const readoutText = el('span', '', singleBypassed ? `${meta.name.toUpperCase()} — BYPASSED (dry input pass-through)` : `${meta.name.toUpperCase()} — ${meta.tagline}`);
  const readoutHint = el('span', 'readout-bar-hint', 'B = bypass · Wheel = adjust · Shift = 5× fine · Mid/Dbl-click = reset · Right-click = menu');
  readoutBar.append(readoutText, readoutHint);
  pedestalReadoutEl = readoutText;

  // ZONE 1: Slim Utility Header
  const header = el('header', 'fp-zone-header');
  const identity = el('div', 'fp-identity');
  const jewel = createHardwareSwitch({ id: `fp-jewel-${meta.slug}`, name: `${meta.name} active`, kind: 2, min: 0, max: 1, def: 1 }, singleBypassed ? 0 : 1, {
    variant: 'jewel',
    color: hw.finish === 'hammered-olive' ? 'amber' : (meta.categoryId === 1 ? 'emerald' : (meta.categoryId === 2 ? 'teal' : 'red')),
    size: 17,
    showLabel: false,
  });
  jewel.setLit(!singleBypassed);
  jewel.el.style.cursor = 'pointer';
  jewel.el.title = 'Click to toggle Bypass (Shortcut: B)';
  const onJewelClick = () => setSingleBypass(!singleBypassed, meta);
  jewel.el.addEventListener('click', onJewelClick);
  pedestalJewel = jewel;
  pedestalCleanups.push(() => {
    jewel.el.removeEventListener('click', onJewelClick);
    jewel.destroy?.();
  });

  const titleBlock = el('div', 'fp-title-block');
  const titleLine = el('div', 'fp-title-line');
  titleLine.append(el('h2', 'fp-title', meta.name), el('span', 'fp-code', meta.code));
  titleBlock.append(titleLine, el('p', 'fp-lineage', meta.lineage));
  identity.append(jewel.el, titleBlock);

  const utilBar = el('div', 'fp-utility-bar');

  const bypassBtn = el('button', 'fp-util-btn fp-bypass-btn');
  bypassBtn.id = 'btn-single-bypass';
  bypassBtn.type = 'button';
  bypassBtn.setAttribute('aria-pressed', String(singleBypassed));
  bypassBtn.title = `Bypass ${meta.name} (Shortcut: B)`;
  bypassBtn.append(
    el('span', 'fp-bypass-led'),
    el('span', 'fp-bypass-text', singleBypassed ? 'BYPASSED' : 'BYPASS'),
  );
  bypassBtn.firstElementChild.setAttribute('aria-hidden', 'true');
  bypassBtn.addEventListener('click', () => setSingleBypass(!singleBypassed, meta));
  pedestalBypassBtn = bypassBtn;
  utilBar.appendChild(bypassBtn);

  utilBar.appendChild(buildPresetBrowser(meta));

  // Segmented A | B + Copy A->B
  const abSeg = el('div', 'fp-seg');
  const btnA = el('button', '', 'A');
  const btnB = el('button', '', 'B');
  btnA.type = 'button';
  btnB.type = 'button';
  const syncAbUi = () => {
    btnA.setAttribute('aria-pressed', String(ab.active === 'A'));
    btnB.setAttribute('aria-pressed', String(ab.active === 'B'));
    copyBtn.textContent = ab.active === 'A' ? 'A→B' : 'B→A';
  };
  btnA.addEventListener('click', () => {
    if (ab.active === 'A') return;
    ab.B = [...singleParams];
    ab.active = 'A';
    applySingleParamsVector(meta, ab.A, true);
    syncAbUi();
  });
  btnB.addEventListener('click', () => {
    if (ab.active === 'B') return;
    ab.A = [...singleParams];
    ab.active = 'B';
    applySingleParamsVector(meta, ab.B, true);
    syncAbUi();
  });
  abSeg.append(btnA, btnB);

  const copyBtn = el('button', 'fp-util-btn', 'A→B');
  copyBtn.type = 'button';
  copyBtn.title = 'Copy active snapshot to alternate slot';
  copyBtn.addEventListener('click', () => {
    const dest = ab.active === 'A' ? 'B' : 'A';
    ab[dest] = [...singleParams];
    readoutText.textContent = `Copied snapshot ${ab.active} → ${dest}`;
  });
  syncAbUi();

  // Undo / Redo (64-step history)
  const undoBtn = el('button', 'fp-util-btn', '↶');
  undoBtn.type = 'button';
  undoBtn.title = 'Undo (Ctrl/Cmd+Z)';
  undoBtn.setAttribute('aria-label', 'Undo');
  undoBtn.addEventListener('click', () => {
    const u = ensureUndoState(meta);
    if (u.index <= 0) return;
    u.index -= 1;
    applySingleParamsVector(meta, u.stack[u.index], true);
    syncUndoButtons(meta);
  });

  const redoBtn = el('button', 'fp-util-btn', '↷');
  redoBtn.type = 'button';
  redoBtn.title = 'Redo (Ctrl/Cmd+Shift+Z)';
  redoBtn.setAttribute('aria-label', 'Redo');
  redoBtn.addEventListener('click', () => {
    const u = ensureUndoState(meta);
    if (u.index >= u.stack.length - 1) return;
    u.index += 1;
    applySingleParamsVector(meta, u.stack[u.index], true);
    syncUndoButtons(meta);
  });
  pedestalUndoBtn = undoBtn;
  pedestalRedoBtn = redoBtn;
  syncUndoButtons(meta);

  // Mix Lock toggle (synced with per-toy parameter lock map)
  const mixLockBtn = el('button', 'fp-util-btn', 'Mix Lock');
  mixLockBtn.type = 'button';
  const hasMixParam = meta.params.some((p) => p.id === 'mix');
  mixLockBtn.disabled = !hasMixParam;
  mixLockBtn.setAttribute('aria-pressed', String(isToyParamLocked(meta.slug, 'mix')));
  mixLockBtn.title = 'Lock Mix knob while switching presets (or right-click any control to lock it)';
  mixLockBtn.addEventListener('click', () => {
    if (!hasMixParam) return;
    toggleToyParamLock(meta.slug, 'mix', readoutText);
  });
  pedestalMixLockBtn = mixLockBtn;

  utilBar.append(abSeg, copyBtn, undoBtn, redoBtn, mixLockBtn);
  header.append(identity, utilBar);

  // ZONE 2: Hero 210px+ Interactive Visualizer flanked by Analog VU / GR Meter Bay
  const zoneViz = el('section', 'fp-zone-viz');
  zoneViz.setAttribute('aria-label', `${meta.name} interactive visualizer and meters`);

  const leftWing = el('div', 'fp-meter-wing');
  pedestalVuL = createVuMeter({ variant: hw.vuVariant || 'weston', label: 'IN VU', width: 98, height: 64 });
  leftWing.append(el('span', 'fp-meter-label', 'Input'), pedestalVuL.el);

  const vizFrame = el('div', 'fp-viz-frame');
  const vizMeta = el('div', 'fp-viz-meta');
  vizMeta.append(el('span', '', `${meta.name.toUpperCase()} // DIRECT-MANIPULATION DISPLAY`), el('span', '', 'DRAG · WHEEL · SHIFT FINE · MID/DBL/RIGHT RESET'));
  pedestalVizMount = el('div', 'viz-canvas-slot');
  pedestalVizMount.style.minHeight = '210px';
  vizFrame.append(vizMeta, pedestalVizMount);

  const rightWing = el('div', 'fp-meter-wing');
  pedestalVuR = createVuMeter({ variant: hw.vuVariant || 'weston', label: 'OUT VU', width: 98, height: 64 });
  pedestalGrLadder = createLedLadder({
    segments: 12,
    orientation: 'horizontal',
    mode: hw.meterKind === 'gr' || meta.slug === 'guillotine' || meta.slug === 'klangq' || meta.slug === 'echokid' ? 'gr' : 'level',
    maxGrDb: 18,
    ledWidth: 6,
    ledHeight: 7,
  });
  rightWing.append(el('span', 'fp-meter-label', hw.meterKind === 'gr' ? 'GR dB' : 'Output'), pedestalVuR.el, pedestalGrLadder.el);
  zoneViz.append(leftWing, vizFrame, rightWing);

  // ZONE 3: Category-Distinct Core Analog Circuit Faceplate
  const zoneCore = el('section', 'fp-zone-core');
  zoneCore.appendChild(el('h3', 'fp-section-head', 'Core Analog Circuit'));
  const stage = el('div', 'fp-controls-stage');
  stage.dataset.layout = hw.layout || 'hero-center';

  const coreParams = [];
  const xmodParams = [];
  meta.params.forEach((p, idx) => {
    if (p.xmod) xmodParams.push({ p, idx });
    else coreParams.push({ p, idx });
  });

  const makePedestalCtrl = (p, idx, size) => {
    const val = singleParams[idx] ?? p.def;
    const ctrl = makeHardwareControl(p, val, {
      id: `fp-${meta.slug}-${p.id}`,
      toySlug: meta.slug,
      accent: meta.accent,
      size,
      style: hw.style || 'collet',
      capColor: hw.capColor,
      allowLock: true,
      readoutTarget: readoutText,
      onChange: (nv) => {
        singleParams[idx] = nv;
        singleDirty = true;
        refreshPresetButtonLabel(meta);
        engine.send({ type: 'singleParam', paramIdx: idx, val: nv });
        updateFaceplateTints(meta);
        visualizer.setParams(singleParams);
      },
      onCommit: () => pushUndoSnapshot(meta),
    });
    pedestalWidgetsByIdx.set(idx, ctrl);
    pedestalCleanups.push(() => ctrl.destroy?.());
    return ctrl;
  };

  if (hw.layout === 'console-eq') {
    // Horizontal broadcast console bays
    const bays = [
      { title: 'LOW · 60 Hz', ids: ['low'] },
      { title: 'MID · PROP-Q', ids: ['mid', 'midfreq'] },
      { title: 'HIGH · 15 kHz AIR', ids: ['high'] },
      { title: 'IRON DRIVE / OUT', ids: ['drive', 'output'] },
    ];
    for (const b of bays) {
      const bayEl = el('div', 'fp-eq-bay');
      bayEl.appendChild(el('span', 'fp-eq-bay-label', b.title));
      for (const pid of b.ids) {
        const entry = coreParams.find((c) => c.p.id === pid);
        if (entry) bayEl.appendChild(makePedestalCtrl(entry.p, entry.idx, entry.p.id === 'midfreq' ? 56 : 72).el);
      }
      stage.appendChild(bayEl);
    }
  } else if (hw.layout === 'dual-hero') {
    const dualRow = el('div', 'fp-dual-row');
    const secondaryRow = el('div', 'fp-secondary-row');
    const heroSet = new Set(hw.hero || []);
    const heroSwSet = new Set(hw.heroSwitches || []);

    const heroItems = coreParams.filter((c) => heroSet.has(c.p.id));
    if (heroItems.length === 2) {
      dualRow.appendChild(makePedestalCtrl(heroItems[0].p, heroItems[0].idx, 86).el);
      for (const sw of coreParams.filter((c) => heroSwSet.has(c.p.id))) {
        dualRow.appendChild(makePedestalCtrl(sw.p, sw.idx, 60).el);
      }
      dualRow.appendChild(makePedestalCtrl(heroItems[1].p, heroItems[1].idx, 86).el);
    } else {
      for (const c of heroItems) dualRow.appendChild(makePedestalCtrl(c.p, c.idx, 86).el);
    }
    for (const c of coreParams) {
      if (heroSet.has(c.p.id) || heroSwSet.has(c.p.id)) continue;
      secondaryRow.appendChild(makePedestalCtrl(c.p, c.idx, c.p.id === 'mix' ? 62 : 58).el);
    }
    stage.append(dualRow);
    if (secondaryRow.childElementCount > 0) stage.append(secondaryRow);
  } else {
    // Hero center stage: left bank | centerpiece hero knob(s) + high-drama switch | right bank
    const heroSet = new Set(hw.hero || []);
    const heroSwSet = new Set(hw.heroSwitches || []);
    const bankL = el('div', 'fp-bank-left');
    const bankH = el('div', 'fp-bank-hero');
    const heroRow = el('div', 'fp-bank-hero-row');
    const bankR = el('div', 'fp-bank-right');

    const others = coreParams.filter((c) => !heroSet.has(c.p.id) && !heroSwSet.has(c.p.id));
    const heroes = coreParams.filter((c) => heroSet.has(c.p.id) || heroSwSet.has(c.p.id));
    for (const h of heroes) {
      heroRow.appendChild(makePedestalCtrl(h.p, h.idx, heroSet.has(h.p.id) ? 86 : 58).el);
    }
    bankH.appendChild(heroRow);

    const midSplit = Math.ceil(others.length / 2);
    others.forEach((c, i) => {
      const target = i < midSplit ? bankL : bankR;
      target.appendChild(makePedestalCtrl(c.p, c.idx, c.p.id === 'mix' ? 62 : 58).el);
    });
    stage.append(bankL, bankH, bankR);
  }

  zoneCore.appendChild(stage);

  // ZONE 4: Hinged Push-Down X-MOD Upgrades Drawer (open by default!)
  let zoneXmod = null;
  if (xmodParams.length > 0) {
    zoneXmod = el('section', 'fp-zone-xmod');
    const toggleBtn = el('button', 'fp-xmod-toggle');
    toggleBtn.type = 'button';
    toggleBtn.setAttribute('aria-expanded', String(xmodOpen));
    const labelSpan = el('span', '', `X-MOD Upgrades // ${meta.upgrade}`);
    const chevron = el('span', '', xmodOpen ? '▾ Hide' : '▸ Expand');
    toggleBtn.append(labelSpan, chevron);

    const xBody = el('div', `fp-xmod-body${xmodOpen ? '' : ' is-collapsed'}`);
    for (const c of xmodParams) {
      xBody.appendChild(makePedestalCtrl(c.p, c.idx, 52).el);
    }

    toggleBtn.addEventListener('click', () => {
      xmodOpen = !xmodOpen;
      toggleBtn.setAttribute('aria-expanded', String(xmodOpen));
      chevron.textContent = xmodOpen ? '▾ Hide' : '▸ Expand';
      xBody.classList.toggle('is-collapsed', !xmodOpen);
    });
    zoneXmod.append(toggleBtn, xBody);
  }

  pedestalFaceplate.append(header, zoneViz, zoneCore);
  if (zoneXmod) pedestalFaceplate.appendChild(zoneXmod);
  pedestalFaceplate.appendChild(readoutBar);

  // Mount shared StudioVisualizer into Zone 2 centerpiece display
  if (modeSingle) {
    visualizer.mount(pedestalVizMount);
    visualizer.setContext({
      mode: 'single',
      toyMeta: meta,
      params: singleParams,
      bpm: getCurrentBpm(),
      onParamChange: (paramIdx, nv) => {
        singleParams[paramIdx] = nv;
        singleDirty = true;
        refreshPresetButtonLabel(meta);
        engine.send({ type: 'singleParam', paramIdx, val: nv });
        pedestalWidgetsByIdx.get(paramIdx)?.setValue(nv);
        updateFaceplateTints(meta);
        updateReadout(readoutText, meta.params[paramIdx], nv);
      },
    });
  }
}

// ---------------------------------------------------------------------------
// Mode Switching & Keyboard Shortcuts
// ---------------------------------------------------------------------------
function setMode(isSingle) {
  modeSingle = isSingle;
  modeRackBtn.setAttribute('aria-pressed', String(!isSingle));
  modeSingleBtn.setAttribute('aria-pressed', String(isSingle));
  viewRack.classList.toggle('hidden', isSingle);
  viewSingle.classList.toggle('hidden', !isSingle);
  engine.send({ type: 'mode', single: isSingle });

  if (isSingle) {
    selectSingleToy(selectedToyId);
  } else {
    if (closePresetPopoverFn) closePresetPopoverFn();
    visualizer.mount(scopeCanvas);
    visualizer.setAccent(rackMeta?.accent || '#d48c38');
    visualizer.setContext({
      mode: 'rack',
      toyMeta: rackMeta,
      params: rackState.globals,
      bpm: getCurrentBpm(),
      onRackGlobalChange: (globalIdx, nv) => {
        rackState.globals[globalIdx] = nv;
        engine.send({ type: 'rackGlobal', idx: globalIdx, val: nv });
        rackGlobalByIdx.get(globalIdx)?.setValue(nv);
        if (globalIdx === 3) syncBpmFromGlobal(nv, true);
        updateRackLoopReadout();
      },
      onSelectSlot: (slotIdx) => focusRackSlot(slotIdx),
    });
  }
}

document.addEventListener('keydown', (e) => {
  if (!modeSingle) return;
  const tag = e.target?.tagName;
  if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') return;
  const meta = catalog.find((m) => m.id === selectedToyId);
  if (!meta) return;

  if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 'z') {
    e.preventDefault();
    if (e.shiftKey) pedestalRedoBtn?.click();
    else pedestalUndoBtn?.click();
  } else if (e.key === '[') {
    stepSinglePreset(meta, -1);
  } else if (e.key === ']') {
    stepSinglePreset(meta, 1);
  } else if ((e.key === 'b' || e.key === 'B') && !e.metaKey && !e.ctrlKey && !e.altKey) {
    e.preventDefault();
    setSingleBypass(!singleBypassed, meta);
  }
});

// ---------------------------------------------------------------------------
// Telemetry & Diagnostics (Report / Feedback dialog + auto-crash hooks)
// ---------------------------------------------------------------------------
const telemetry = createWebTelemetry({
  surface: 'studio',
  version: '1.0.0-beta',
  getContext: () => {
    const meta = modeSingle ? catalog.find((m) => m.id === selectedToyId) : null;
    return {
      sampleRate: engine.ctx?.sampleRate ?? null,
      engineTier: engine.engineTier,
      stem: engine.currentStem,
      bpm: getCurrentBpm(),
      modeSingle,
      bypassed: modeSingle ? singleBypassed : rackBypassed,
      playing: engine.playing,
      selectedToy: meta?.slug ?? null,
      selectedToyName: meta?.name ?? null,
      stateJson: modeSingle
        ? JSON.stringify({
            kind: 'toys-single-preset',
            toy: meta ? meta.slug : '',
            name: meta ? `${meta.name} Custom` : 'Custom',
            params: [...singleParams],
          })
        : JSON.stringify(rackState),
    };
  },
});
telemetry.installErrorHooks();
telemetry.wireDialog(dialogReport, btnReportModal);

// ---------------------------------------------------------------------------
// Modern Web Guidance: Native <dialog> close reset + closedby="any" fallback
// ---------------------------------------------------------------------------
for (const dlg of [dialogPatch, dialogInstall, dialogReport]) {
  dlg.addEventListener('close', () => {
    dlg.returnValue = '';
  });
}

if (!('closedBy' in HTMLDialogElement.prototype)) {
  const outside = (e, dialog) => {
    const r = dialog.getBoundingClientRect();
    return e.clientX < r.left || e.clientX > r.right || e.clientY < r.top || e.clientY > r.bottom;
  };
  for (const dlg of document.querySelectorAll('dialog[closedby="any"]')) {
    let pressedOutside = false;
    dlg.addEventListener('pointerdown', (e) => { pressedOutside = outside(e, dlg); });
    dlg.addEventListener('pointerup', (e) => { if (pressedOutside && outside(e, dlg)) dlg.close(); });
  }
}

// ---------------------------------------------------------------------------
// Event Wiring (ALL mutations route exclusively through engine.send — no double-mutation!)
// ---------------------------------------------------------------------------
modeRackBtn.addEventListener('click', () => {
  setMode(false);
  telemetry.step('Switched to ToyBox Rack');
});
modeSingleBtn.addEventListener('click', () => {
  setMode(true);
  const meta = catalog.find((m) => m.id === selectedToyId);
  telemetry.step(`Switched to Single Toy Pedestal${meta ? `: ${meta.name}` : ''}`);
});
const btnBrowseAllToys = document.getElementById('btn-browse-all-toys');
if (btnBrowseAllToys) {
  btnBrowseAllToys.addEventListener('click', () => {
    setMode(true);
    telemetry.step('Clicked Browse All 22 Pedals');
  });
}

btnPlay.addEventListener('click', async () => {
  try {
    if (engine.playing) {
      engine.stop();
      syncPlayButton(false);
      telemetry.step('Stopped audio');
    } else {
      btnPlay.disabled = true;
      btnPlay.textContent = 'Starting DSP…';
      setStatus('Starting WebAssembly audio engine…');
      await engine.start(sourceSelect.value);
      syncPlayButton(engine.playing);
      telemetry.step(`Started audio (${engine.currentStem} @ ${getCurrentBpm()} BPM, ${engine.engineTier})`);
    }
  } catch (err) {
    syncPlayButton(false);
    setStatus(`Audio start failed: ${err.message}`, true);
    telemetry.step(`Audio start failed: ${err.message}`);
    console.error(err);
  } finally {
    btnPlay.disabled = false;
  }
});

sourceSelect.addEventListener('change', async () => {
  try {
    if (engine.audioUnlocked || engine.playing) {
      await engine.start(sourceSelect.value);
      syncPlayButton(engine.playing);
    } else {
      engine.currentStem = sourceSelect.value;
    }
    telemetry.step(`Selected stem: ${engine.currentStem}`);
  } catch (err) {
    setStatus(`Audio start failed: ${err.message}`, true);
    telemetry.step(`Stem switch failed: ${err.message}`);
    console.error(err);
  }
});

// Bidirectional BPM sync (#bpm-input <-> rackGlobal[3])
function applyBpmValue(rawVal) {
  const clamped = Math.max(40, Math.min(240, Number(rawVal) || 120));
  bpmInput.value = String(Math.round(clamped));
  engine.setBpm(clamped);
  rackState.globals[3] = clamped;
  engine.send({ type: 'rackGlobal', idx: 3, val: clamped });
  rackGlobalByIdx.get(3)?.setValue(clamped);
  visualizer.setContext({ bpm: clamped });
}
bpmInput.addEventListener('change', () => applyBpmValue(bpmInput.value));
bpmInput.addEventListener('wheel', (e) => {
  const rawDy = Math.abs(e.deltaY) >= Math.abs(e.deltaX) ? e.deltaY : -e.deltaX;
  if (Math.abs(rawDy) < 0.01) return;
  e.preventDefault();
  const fine = e.shiftKey || e.ctrlKey || e.metaKey;
  const dir = rawDy < 0 ? 1 : -1;
  applyBpmValue(getCurrentBpm() + dir * (fine ? 5 : 1));
}, { passive: false });
bpmInput.addEventListener('mousedown', (e) => {
  if (e.button === 1 || (e.button === 0 && e.altKey)) {
    e.preventDefault();
    applyBpmValue(120);
  }
});
bpmInput.addEventListener('auxclick', (e) => { if (e.button === 1) e.preventDefault(); });
wireToolbarWheelSelect(sourceSelect);
wireToolbarWheelSelect(rackPresetSelect);
wireToolbarWheelSelect(addToySelect);

fileUpload.addEventListener('change', async (e) => {
  const file = e.target.files?.[0];
  if (!file) return;
  await engine.loadAudioFile(file);
  sourceSelect.value = 'file';
  if (engine.playing) syncPlayButton(true);
  telemetry.step(`Loaded audio file (${file.type || 'audio'})`);
});

btnBounce.addEventListener('click', () => {
  const blob = engine.bounceWav(modeSingle, JSON.stringify(rackState), selectedToyId, singleParams);
  if (!blob) return;
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = modeSingle
    ? `toys-${(catalog.find((m) => m.id === selectedToyId)?.slug) || 'plugin'}.wav`
    : 'toys-rack-bounce.wav';
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 2500);
  setStatus('Bounced stereo 16-bit 48 kHz WAV!');
  telemetry.step(`Bounced WAV (${modeSingle ? 'single' : 'rack'})`);
});

let pendingRackLockedGlobals = null;

function loadRackPresetIndex(idx) {
  expandedRackSlot = 0;
  rackPresetSelect.value = String(idx);
  const lockedSet = lockedParamsByToy.get('toyboxrack');
  pendingRackLockedGlobals = null;
  if (lockedSet && lockedSet.size > 0 && rackMeta) {
    const saved = [];
    rackMeta.params.forEach((p, gIdx) => {
      if (lockedSet.has(p.id) && Number.isFinite(rackState.globals?.[gIdx])) {
        saved.push([gIdx, rackState.globals[gIdx]]);
      }
    });
    if (saved.length > 0) pendingRackLockedGlobals = saved;
  }
  engine.send({ type: 'rackLoadPreset', presetIdx: idx });
  setStatus(`Loaded rack preset: ${rackPresets[idx]?.name || idx}`);
  telemetry.step(`Loaded rack preset: ${rackPresets[idx]?.name || idx}`);
}

rackPresetSelect.addEventListener('change', () => {
  loadRackPresetIndex(Number(rackPresetSelect.value));
});

btnRackPrev.addEventListener('click', () => {
  if (!rackPresets.length) return;
  const cur = Number(rackPresetSelect.value) || 0;
  loadRackPresetIndex((cur - 1 + rackPresets.length) % rackPresets.length);
});

btnRackNext.addEventListener('click', () => {
  if (!rackPresets.length) return;
  const cur = Number(rackPresetSelect.value) || 0;
  loadRackPresetIndex((cur + 1) % rackPresets.length);
});

btnAddSlot.addEventListener('click', () => {
  const id = Number(addToySelect.value);
  expandedRackSlot = Math.min(7, rackState.slots?.length || 0);
  engine.send({ type: 'rackAddSlot', toyId: id });
  const meta = catalog.find((m) => m.id === id);
  telemetry.step(`Added rack slot: ${meta?.name || id}`);
});

if (btnRackBypass) {
  btnRackBypass.addEventListener('click', () => {
    setRackBypass(!rackBypassed);
  });
}

btnClearRack.addEventListener('click', () => {
  expandedRackSlot = -1;
  engine.send({ type: 'rackClear' });
  telemetry.step('Cleared rack slots');
});

document.getElementById('btn-patch-modal').addEventListener('click', () => {
  const titleEl = document.getElementById('dialog-patch-title');
  if (modeSingle) {
    const meta = catalog.find((m) => m.id === selectedToyId);
    if (titleEl) titleEl.textContent = meta ? `${meta.name} Preset JSON` : 'Single Toy Preset JSON';
    patchArea.value = JSON.stringify({
      kind: 'toys-single-preset',
      toy: meta ? meta.slug : '',
      name: meta ? `${meta.name} Custom` : 'Custom',
      params: [...singleParams]
    }, null, 2);
  } else {
    if (titleEl) titleEl.textContent = 'ToyBox Rack Patch JSON';
    patchArea.value = JSON.stringify(rackState, null, 2);
  }
  patchMsg.textContent = '';
  patchMsg.classList.remove('is-error');
  dialogPatch.showModal();
});

document.getElementById('btn-copy-patch').addEventListener('click', async () => {
  try {
    await navigator.clipboard.writeText(patchArea.value);
    patchMsg.classList.remove('is-error');
    patchMsg.textContent = 'Copied patch JSON to clipboard!';
  } catch {
    patchMsg.classList.add('is-error');
    patchMsg.textContent = 'Select and copy the JSON manually.';
  }
});

document.getElementById('btn-load-patch').addEventListener('click', () => {
  try {
    const parsed = JSON.parse(patchArea.value);
    if (parsed && parsed.kind === 'toys-single-preset' && typeof parsed.toy === 'string' && Array.isArray(parsed.params)) {
      const meta = catalogBySlug.get(parsed.toy) || catalog.find((t) => t.slug === parsed.toy);
      if (!meta || meta.slug === 'toyboxrack') {
        patchMsg.classList.add('is-error');
        patchMsg.textContent = `Unknown plugin slug: ${parsed.toy}`;
        return;
      }
      if (!modeSingle) {
        selectedToyId = meta.id;
        setMode(true);
      } else {
        selectSingleToy(meta.id, -1);
      }
      const nextVec = meta.params.map((p, i) => {
        const raw = Number(parsed.params[i]);
        return Number.isFinite(raw) ? Math.max(p.min, Math.min(p.max, raw)) : p.def;
      });
      applySingleParamsVector(meta, nextVec, true);
      const ab = ensureAbState(meta);
      ab[ab.active] = [...singleParams];
      pushUndoSnapshot(meta);
      if (pedestalReadoutEl && meta.params[0]) {
        updateReadout(pedestalReadoutEl, meta.params[0], singleParams[0], `Imported preset: ${typeof parsed.name === 'string' && parsed.name ? parsed.name : meta.name}`);
      }
      patchMsg.classList.remove('is-error');
      patchMsg.textContent = `Imported preset for ${meta.name}!`;
      setStatus(`Imported preset for ${meta.name}`);
      dialogPatch.close();
      return;
    }
    if (!parsed || typeof parsed !== 'object' || (!Array.isArray(parsed.slots) && !Array.isArray(parsed.globals))) {
      patchMsg.classList.add('is-error');
      patchMsg.textContent = 'Import failed: JSON must be a ToyBox Rack state or a toys-single-preset object.';
      return;
    }
    if (modeSingle) setMode(false);
    const json = JSON.stringify(parsed);
    patchMsg.classList.remove('is-error');
    patchMsg.textContent = 'Validating & importing patch…';
    engine.send({ type: 'rackSetState', json });
  } catch (err) {
    patchMsg.classList.add('is-error');
    patchMsg.textContent = `Invalid JSON: ${err.message}`;
  }
});

document.getElementById('btn-install-modal').addEventListener('click', () => {
  dialogInstall.showModal();
});

// ---------------------------------------------------------------------------
// Real-Time Meter Telemetry Dispatch (strictly ignores slot bars in Single mode!)
// ---------------------------------------------------------------------------
visualizer.onSlotLevels = (levels) => {
  if (modeSingle) return;
  const slots = rackState.slots || [];
  rackSlotLadders.forEach((ladder, i) => {
    const lv = Math.max(0, Math.min(1.5, levels[i] || 0));
    ladder.setLevel(lv);
    rackSlotLevels[i] = lv;
    const sc = rackSlotMiniScopes[i];
    const slot = slots[i];
    if (sc && slot) {
      const meta = catalogBySlug.get(slot.toy);
      if (meta) paintRackMiniScope(sc, meta, slot.params, lv, slot.bypass);
    }
  });
};

engine.onMeters = (data) => {
  visualizer.updateMeters(data);
  if (!data || data.length < 12) return;

  lastMeters = {
    inPeak: Math.max(data[0] || 0, data[1] || 0),
    outPeak: Math.max(data[2] || 0, data[3] || 0),
    inRms: Math.max(data[4] || 0, data[5] || 0),
    outRms: Math.max(data[6] || 0, data[7] || 0),
    inPeakL: data[0] || 0,
    inPeakR: data[1] || 0,
    outPeakL: data[2] || 0,
    outPeakR: data[3] || 0,
    inRmsL: data[4] || 0,
    inRmsR: data[5] || 0,
    outRmsL: data[6] || 0,
    outRmsR: data[7] || 0,
    grDb: data[8] || 0,
    corr: data[9] || 0,
    mod: data[10] || 0,
    aux: data[11] || 0,
  };

  tInL.setLevel(data[0] || 0);
  tInR.setLevel(data[1] || 0);
  tOutL.setLevel(data[2] || 0);
  tOutR.setLevel(data[3] || 0);

  const grDb = data[8] || 0;
  const modVal = data[10] || 0;

  if (modeSingle) {
    pedestalVuL?.setLevel(Math.max(data[4] || 0, data[5] || 0));
    pedestalVuR?.setLevel(Math.max(data[6] || 0, data[7] || 0));
    if (pedestalGrLadder) {
      const meta = catalog.find((m) => m.id === selectedToyId);
      const hw = meta ? PLUGIN_HARDWARE[meta.slug] : null;
      if (hw && (hw.meterKind === 'gr' || meta.slug === 'guillotine' || meta.slug === 'klangq' || meta.slug === 'echokid')) {
        pedestalGrLadder.setGrDb(grDb);
      } else {
        pedestalGrLadder.setLevel(Math.max(data[2] || 0, data[3] || 0));
      }
    }
    const meta = catalog.find((m) => m.id === selectedToyId);
    if (meta) {
      if (meta.slug === 'guillotine') pedestalWidgetsByIdx.get(1)?.setMod?.(modVal * 0.18);
      else if (meta.slug === 'tremolobox') pedestalWidgetsByIdx.get(0)?.setMod?.((modVal - 0.5) * 0.3);
      else if (meta.slug === 'phasequeen') pedestalWidgetsByIdx.get(1)?.setMod?.((modVal - 0.5) * 0.28);
      else if (meta.slug === 'panbox') pedestalWidgetsByIdx.get(0)?.setMod?.((modVal - 0.5) * 0.35);
      else if (meta.slug === 'klangq') pedestalWidgetsByIdx.get(7)?.setMod?.(modVal * 0.35);
      if (!singleBypassed && pedestalJewel && meta.slug === 'glowtube') {
        pedestalJewel.setLit(Math.max(0.35, 1 - Math.min(0.6, modVal * 0.6)));
      }
    }
  } else {
    masterVuL.setLevel(data[6] || 0);
    masterVuR.setLevel(data[7] || 0);
    masterGrLadder.setGrDb(grDb);
  }
};

engine.onEngineReady = () => {
  engine.send({ type: 'bpm', bpm: getCurrentBpm() });
  engine.send({ type: 'rackSetState', json: JSON.stringify(rackState), silent: true });
  engine.send({ type: 'singleSelect', toyId: selectedToyId });
  singleParams.forEach((v, i) => engine.send({ type: 'singleParam', paramIdx: i, val: v }));
  engine.send({ type: 'singleBypass', bypassed: singleBypassed });
  engine.send({ type: 'rackBypass', bypassed: rackBypassed });
  engine.send({ type: 'mode', single: modeSingle });
};

engine.onStatus = (text, isErr) => setStatus(text, isErr);

engine.onError = (err) => {
  telemetry.step(`AudioWorklet Wasm error: ${err?.message || err}`);
  void telemetry.sendAutoCrash('AudioWorklet Wasm error', err);
};

// Dynamic studio overhead spotlight tracking across hardware faceplates
let spotRaf = 0;
let spotEvent = null;
document.addEventListener('pointermove', (e) => {
  spotEvent = e;
  if (spotRaf) return;
  spotRaf = requestAnimationFrame(() => {
    spotRaf = 0;
    const ev = spotEvent;
    if (!ev) return;
    const surface = ev.target?.closest?.('.fp-surface');
    if (!surface) return;
    const rect = surface.getBoundingClientRect();
    if (rect.width < 1 || rect.height < 1) return;
    const xPct = Math.max(0, Math.min(100, ((ev.clientX - rect.left) / rect.width) * 100));
    const yPct = Math.max(0, Math.min(100, ((ev.clientY - rect.top) / rect.height) * 100));
    surface.style.setProperty('--spot-x', `${xPct.toFixed(1)}%`);
    surface.style.setProperty('--spot-y', `${yPct.toFixed(1)}%`);
  });
}, { passive: true });

Object.defineProperty(window, '__toysDebug', {
  enumerable: false,
  configurable: false,
  get: () => Object.freeze({
    engineTier: engine.engineTier,
    sampleRate: engine.ctx?.sampleRate ?? null,
    playing: engine.playing,
    modeSingle,
    singleBypassed,
    rackBypassed,
    selectedToyId,
    gpuCrtActive: Boolean(visualizer.isGpuAccelerated?.()),
    gpuStats: visualizer.getGpuStats ? visualizer.getGpuStats() : null,
    lastMeters: lastMeters ? Object.freeze({ ...lastMeters }) : null,
    hasFatalError: engine.hasFatalError,
    statusText: statusEl.textContent?.trim() || '',
  }),
});

engine.onImportResult = (ok) => {
  if (ok) {
    patchMsg.classList.remove('is-error');
    patchMsg.textContent = 'Patch imported successfully!';
    setStatus('Imported rack patch JSON');
    telemetry.step('Imported rack patch JSON');
  } else {
    patchMsg.classList.add('is-error');
    patchMsg.textContent = 'Import rejected by Wasm rack engine — check JSON schema and slot names.';
    setStatus('Rack patch import failed (invalid schema)', true);
    telemetry.step('Rack patch import failed');
  }
};

engine.onRackState = (st) => {
  rackState = st;
  if (pendingRackLockedGlobals) {
    const saved = pendingRackLockedGlobals;
    pendingRackLockedGlobals = null;
    for (const [gIdx, val] of saved) {
      rackState.globals[gIdx] = val;
      engine.send({ type: 'rackGlobal', idx: gIdx, val });
    }
  }
  if (Number.isFinite(rackState.globals?.[3])) {
    syncBpmFromGlobal(rackState.globals[3], false);
  }
  renderRackGlobals();
  renderRackSlots();
};

// ---------------------------------------------------------------------------
// Boot
// ---------------------------------------------------------------------------
async function boot() {
  try {
    const data = await engine.loadMetadata();
    catalog = data.catalog;
    rackPresets = data.rackPresets;
    rackState = data.initialRackState;
    catalogBySlug = new Map(catalog.map((m) => [m.slug, m]));
    rackMeta = catalogBySlug.get('toyboxrack');

    rackPresets.forEach((p) => {
      const opt = document.createElement('option');
      opt.value = String(p.index);
      opt.textContent = `${p.name} — ${p.category}`;
      rackPresetSelect.appendChild(opt);
    });

    catalog.forEach((m) => {
      if (m.slug === 'toyboxrack') return;
      const opt = document.createElement('option');
      opt.value = String(m.id);
      opt.textContent = `${m.name} (${m.lineage})`;
      addToySelect.appendChild(opt);
    });

    if (Number.isFinite(rackState.globals?.[3])) {
      bpmInput.value = String(Math.round(rackState.globals[3]));
    }

    renderRackGlobals();
    renderRackSlots();
    renderCatalogSidebar();
    setStatus(`Loaded ${catalog.length - 1} processors + ToyBox Rack (${rackPresets.length} chains) — press Start Audio`);
    telemetry.step(`Studio ready (${catalog.length - 1} processors, ${rackPresets.length} rack chains)`);
  } catch (err) {
    setStatus(`Failed to load WebAssembly DSP: ${err.message}`, true);
    telemetry.step(`Wasm metadata load failed: ${err.message}`);
    console.error(err);
  }
}

boot();
