// TOYS Wave 2 Interactive Direct-Manipulation Visualizer Engine
// Pure ES module, zero external dependencies, HiDPI ResizeObserver + idle RAF throttle.
// Preserves 100% v1 StudioVisualizer API compatibility plus mount/setContext/setParams/destroy.

import { createWebGlCrtOverlay } from './webgl-crt.js?v=1.0.0-b24';

const FONT_MONO = '"JetBrains Mono", ui-monospace, SFMono-Regular, monospace';
const FONT_DISP = '"Space Grotesk", system-ui, -apple-system, sans-serif';

const SILENCE_LIN = 0.00025118864; // -72 dBFS
const TWO_PI = Math.PI * 2;
const DIVISIONS = ['1/32', '1/16T', '1/16', '1/8T', '1/16D', '1/8', '1/4T', '1/8D', '1/4', '1/2T', '1/4D', '1/2', '1/1', '2/1'];
const DIV_BEATS = [0.125, 1 / 6, 0.25, 1 / 3, 0.375, 0.5, 2 / 3, 0.75, 1.0, 4 / 3, 1.5, 2.0, 4.0, 8.0];
const PRE_DIVISIONS = ['1/64T', '1/64', '1/32T', '1/64D', '1/32', '1/16T', '1/32D', '1/16', '1/8T', '1/16D', '1/8', '1/4T', '1/8D', '1/4', '1/2'];
const PRE_DIV_BEATS = [1 / 24, 0.0625, 1 / 12, 0.09375, 0.125, 1 / 6, 0.1875, 0.25, 1 / 3, 0.375, 0.5, 2 / 3, 0.75, 1.0, 2.0];
const KLANGQ_MID_FREQS = [700, 1000, 1500, 2300, 3500, 5600];
const KLANGQ_MID_LABELS = ['700 Hz', '1.0 kHz', '1.5 kHz', '2.3 kHz', '3.5 kHz', '5.6 kHz'];
const GUILLOTINE_MODELS = ['I', 'II', 'III', 'IV', 'V'];
const GUILLOTINE_SUBS = ['TAPE', 'GERM', 'IRON', 'TRI', 'PENT'];
const GUILLOTINE_TINTS = ['#c98a42', '#b8864d', '#9a8570', '#d96839', '#c84336'];
const NEBULA_LABELS = ['GATE', 'REV', 'DECAY', 'BLOOM'];
const NEBULA_POS = [0, 1 / 3, 2 / 3, 1];
const PRISM_CLOUDS = ['UNI', '+5TH', '+OCT', 'MAJ7', 'MIN7', '5+8'];
const PRISM_INTERVALS = [0, 7, 12, 11, 10, 19];
const ALTER_MODES = ['TRANS', 'QUANT', 'ROBOT'];
const ALTER_SCALES = ['CHROM', 'MAJOR', 'MINOR'];
const ALTER_HARMS = [0, -12, 7, 12];
const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const PLATE_MODELS = ['STEEL', 'GOLD', 'BRIGHT', 'DARK', 'WIDE'];
const ECHO_MODES = ['SINGLE', 'DUAL', 'PING-PONG', 'RHYTHM'];
const KLANGQ_CHMODES = ['STEREO', 'MID', 'SIDE', 'WIDE AIR'];
const PHASE_STAGES = [2, 4, 6, 8, 12, 18, 24];
const MULT_LABELS = ['1x', '2x', '4x', '8x'];
const TREM_SHAPES = ['OPTO', 'BIAS', 'VIBRO', 'GATE'];
const TREM_PATTERNS = [
  [1, 0.2, 0.85, 0.2, 1, 0.35, 0.9, 0.2, 0.8, 0.25, 1, 0.3, 0.65, 0.2, 0.9, 0.4],
  [1, 0.1, 0.15, 0.95, 0.1, 0.15, 0.9, 0.1, 0.15, 0.1, 0.85, 0.1, 0.9, 0.1, 0.15, 0.1],
  [1, 0.93, 0.86, 0.8, 0.73, 0.67, 0.6, 0.53, 0.47, 0.4, 0.33, 0.27, 0.2, 0.14, 0.08, 0.04],
  [0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1],
  [1, 0.2, 0.6, 0.9, 0.15, 0.8, 0.2, 0.55, 1, 0.2, 0.95, 0.3, 0.7, 0.15, 0.85, 0.25],
  [0.1, 0.2, 0.35, 0.52, 0.7, 0.86, 0.96, 1, 0.92, 0.8, 0.65, 0.5, 0.36, 0.24, 0.15, 0.1],
  [1, 0.15, 0.15, 1, 0.15, 0.15, 1, 0.15, 0.15, 1, 0.15, 0.15, 1, 0.15, 0.15, 0.15],
  [0.9, 0.3, 0.75, 0.1, 0.95, 0.45, 0.2, 0.85, 0.6, 0.15, 1, 0.35, 0.5, 0.8, 0.25, 0.7],
];

// Exact skew table from ToyCatalog.cpp (toys_get_catalog_json omits skew).
const PARAM_SKEW = {
  guillotine: { lowcut: 0.4, highcut: 0.4 },
  gremlindeluxe: { subguard: 0.5 },
  echokid: { time: 0.45, lowcut: 0.5, highcut: 0.45 },
  echokidjr: { time: 0.45 },
  timewarp93: { delayA: 0.55, delayB: 0.55, vcorate: 0.5, rolloff: 0.45 },
  pockettap: { time: 0.55 },
  prismgrain: { splice: 0.5, delay: 0.5, lowcut: 0.5, highcut: 0.45 },
  ultraplate: { decay: 0.35, modrate: 0.5, lowcut: 0.5 },
  pocketplate: { decay: 0.35, lowcut: 0.5 },
  nebulablender: { time: 0.4 },
  wideshift: { focus: 0.5 },
  freakfilter1: { freq: 0.35, rate: 0.45 },
  freakfilter2: { freq1: 0.35, freq2: 0.35, rate: 0.45 },
  phasequeen: { center: 0.45, rate: 0.45, subbypass: 0.5 },
  panbox: { rate: 0.45, anchor: 0.5 },
  tremolobox: { rate: 0.45 },
  toyboxrack: { reclc: 0.5, rechc: 0.45 },
};

// Fallback parameter bounds & defaults keyed by slug -> paramIdx (for standalone use without full toyMeta).
const FALLBACK_DEFS = {
  guillotine: { 0: [0, 4, 0], 1: [0, 10, 3.5], 2: [0, 1, 0], 5: [-1, 1, 0], 10: [0, 1, 1], 11: [-0.5, 0.5, 0], 12: [-1, 1, 0] },
  glowtube: { 0: [0, 10, 4], 6: [0, 1, 1], 7: [0, 1, 0.25], 8: [0, 1, 0.35] },
  pocketglow: { 0: [0, 10, 3.5], 1: [0, 1, 1], 2: [0, 1, 0], 4: [0, 1, 0.3] },
  gremlindeluxe: { 0: [0, 10, 5.5], 1: [0, 10, 4], 2: [0, 1, 0], 3: [0, 10, 3], 4: [0, 1, 1], 5: [20, 250, 80, 0.5], 6: [0, 1, 0] },
  gremlin: { 0: [0, 10, 5], 1: [0, 10, 3.5], 2: [0, 1, 0.65], 3: [0, 1, 0.3], 4: [0, 1, 0] },
  echokid: { 0: [0, 3, 2], 1: [10, 2000, 375, 0.45], 2: [0, 1, 1], 3: [0, 13, 7], 4: [0, 1.05, 0.45], 5: [0, 11, 1], 6: [-1, 1, 0], 7: [-1, 1, 0], 8: [0, 1, 0.25], 12: [0, 1, 0.22], 13: [0, 1, 0.38], 14: [0, 1, 0.25], 15: [-1, 1, 0] },
  echokidjr: { 0: [0, 6, 1], 1: [10, 2000, 320, 0.45], 2: [0, 1, 1], 3: [0, 13, 5], 4: [0, 0.98, 0.42], 5: [0, 1, 0.3], 6: [0, 2, 2], 8: [0, 1, 0.35], 9: [0, 1, 0.25], 10: [0, 1, 0] },
  timewarp93: { 0: [20, 1024, 256, 0.55], 1: [20, 1024, 384, 0.55], 2: [0, 3, 1], 4: [0, 1.08, 0.55], 5: [0, 2, 1], 7: [0, 1, 0.28], 9: [0, 1, 0], 10: [0, 1, 0.42], 11: [0, 1, 0], 12: [0, 1, 0.2] },
  pockettap: { 0: [20, 1024, 300, 0.55], 1: [0, 1.05, 0.5], 2: [0, 1, 0.5], 3: [0, 3, 1], 4: [0, 1, 0], 5: [0, 1, 0.4], 6: [0, 1, 0], 7: [0, 1, 0.3] },
  prismgrain: { 0: [-2400, 2400, 1200], 1: [25, 700, 180, 0.5], 2: [0, 1500, 240, 0.5], 3: [0, 0.96, 0.48], 4: [0, 1, 1], 5: [-1, 1, 0], 8: [0, 1, 0.45], 9: [0, 5, 2], 10: [0, 1, 0.55] },
  ultraplate: { 0: [0, 4, 0], 2: [0.5, 30, 2.8, 0.35], 3: [0, 250, 24], 5: [0, 1, 0.35], 6: [0, 1, 0], 8: [-1, 1, 0.1], 10: [0, 1, 0.34], 12: [0, 1, 0.12], 13: [0, 1, 0], 14: [0, 1, 0], 15: [0, 14, 4] },
  pocketplate: { 0: [0.5, 30, 2.4, 0.35], 2: [0, 1, 1], 3: [0, 1, 0.35], 4: [0, 1, 0], 5: [0, 1, 0.2], 6: [0, 1, 0], 7: [0, 14, 4] },
  nebulablender: { 0: [0, 1, 0.33], 1: [0.1, 20, 2.2, 0.4], 2: [0, 1, 0.25], 3: [-1, 1, 0.15], 4: [0, 1, 0.35], 5: [0, 1, 0], 6: [0, 1, 0.45], 7: [0, 12, 0], 8: [0, 1, 0.35], 9: [0, 250, 0], 10: [0, 1, 0], 11: [0, 14, 7] },
  alterkid: { 0: [-12, 12, 0], 1: [-12, 12, 0], 2: [0, 1, 0], 3: [0, 2, 0], 4: [0, 10, 1.5], 5: [0, 1, 1], 6: [0, 2, 0], 7: [0, 3, 0], 8: [0, 1, 0] },
  wideshift: { 0: [0, 2, 0], 1: [0, 1, 0.65], 2: [80, 2000, 160, 0.5], 3: [0, 1, 0.45], 4: [0, 1, 0.55], 5: [0, 1, 0.6] },
  pocketshift: { 0: [0, 2, 1], 1: [0, 1, 0.55], 2: [0, 1, 0.5], 3: [0, 1, 0] },
  freakfilter1: { 0: [0, 3, 0], 1: [0, 3, 1], 2: [40, 16000, 900, 0.35], 3: [0, 0.99, 0.45], 4: [0, 1, 0.25], 6: [0.05, 16, 1.6, 0.45], 9: [-1, 1, 0.65], 11: [0, 1, 1], 12: [0, 2, 0], 13: [-1, 1, 0.2] },
  freakfilter2: { 0: [40, 16000, 480, 0.35], 1: [0, 0.99, 0.55], 2: [0, 3, 0], 3: [40, 16000, 1850, 0.35], 4: [0, 0.99, 0.55], 5: [0, 3, 1], 6: [0, 1, 1], 11: [-1, 1, 0.55], 12: [-1, 1, -0.5], 13: [0, 1, 0.25], 14: [0, 1, 1], 15: [0, 1, 0], 16: [0, 1, 0] },
  phasequeen: { 0: [0, 6, 2], 1: [80, 4500, 820, 0.45], 2: [-0.95, 0.95, 0.62], 4: [0.05, 12, 0.65, 0.45], 7: [0, 1, 0.72], 10: [0, 1, 0.55], 11: [0, 2, 1] },
  panbox: { 0: [-1, 1, 0], 1: [0, 1, 0.85], 2: [0.05, 16, 1.4, 0.45], 5: [0, 3, 0], 6: [0, 1, 0.25], 9: [0, 1, 0.35], 10: [20, 250, 140, 0.5] },
  tremolobox: { 0: [0, 1, 0.72], 1: [0.2, 18, 4.2, 0.45], 2: [0, 1, 1], 3: [0, 13, 5], 4: [0, 1, 0.25], 5: [-1, 1, 0], 6: [0, 3, 0], 7: [0, 7, 0], 11: [0, 1, 0.35], 12: [0, 1, 0.25] },
  klangq: { 0: [-15, 15, 0], 1: [-12, 12, 0], 2: [0, 5, 2], 3: [-15, 15, 0], 4: [0, 10, 1.5], 5: [-15, 15, 0], 6: [0, 3, 0], 7: [0, 1, 0.35] },
  toyboxrack: { 0: [-24, 24, 0], 1: [-24, 24, 0], 2: [0, 1, 1], 3: [40, 240, 120], 4: [0, 1, 1], 5: [0, 0.96, 0], 6: [20, 1500, 140, 0.5], 7: [800, 18000, 6500, 0.45], 8: [-12, 12, 0], 9: [0, 1, 0.5], 10: [0, 1, 0] },
};

const BG_TINTS = {
  nebulablender: '#0c1616',
  ultraplate: '#141516',
  pocketplate: '#141516',
  klangq: '#13171a',
  echokid: '#101511',
  echokidjr: '#101511',
  timewarp93: '#0e1418',
  pockettap: '#0e1418',
  prismgrain: '#14120d',
  alterkid: '#161110',
  wideshift: '#10151b',
  pocketshift: '#10151b',
  freakfilter1: '#16120e',
  freakfilter2: '#16120e',
  phasequeen: '#161010',
  panbox: '#0f1418',
  tremolobox: '#16130e',
  guillotine: '#12100f',
  glowtube: '#13110e',
  pocketglow: '#13110e',
  gremlindeluxe: '#150f0f',
  gremlin: '#150f0f',
  toyboxrack: '#101214',
};

function clamp(v, lo, hi) {
  return v < lo ? lo : v > hi ? hi : v;
}

function lerp(a, b, t) {
  return a + (b - a) * t;
}

function fastTanh(x) {
  return Math.tanh(x);
}

function dbToGain(db) {
  return Math.pow(10, db / 20);
}

function toNorm(val, min, max, skew = 1) {
  if (max <= min) return 0;
  const lin = clamp((val - min) / (max - min), 0, 1);
  return skew && skew !== 1 ? Math.pow(lin, skew) : lin;
}

function fromNorm(norm, min, max, skew = 1) {
  const n = clamp(norm, 0, 1);
  const lin = skew && skew !== 1 ? Math.pow(n, 1 / skew) : n;
  return min + (max - min) * lin;
}

function logPos(freq, minF, maxF) {
  return clamp(Math.log(Math.max(1e-3, freq) / minF) / Math.log(maxF / minF), 0, 1);
}

function logFreq(pos, minF, maxF) {
  return minF * Math.pow(maxF / minF, clamp(pos, 0, 1));
}

function fmtHz(hz) {
  if (hz >= 1000) return `${(hz / 1000).toFixed(hz >= 10000 ? 1 : 2)} kHz`;
  return `${Math.round(hz)} Hz`;
}

function fmtMs(ms) {
  if (ms >= 1000) return `${(ms / 1000).toFixed(2)} s`;
  if (ms >= 100) return `${Math.round(ms)} ms`;
  return `${ms.toFixed(1)} ms`;
}

function fmtSec(s) {
  return s >= 10 ? `${s.toFixed(1)} s` : `${s.toFixed(2)} s`;
}

function fmtSigned(v, dec = 1, unit = '') {
  const sign = v > 0.005 ? '+' : v < -0.005 ? '\u2212' : '';
  const body = Math.abs(v).toFixed(dec);
  return unit ? `${sign}${body} ${unit}` : `${sign}${body}`;
}

function hzToNoteLabel(hz) {
  if (!Number.isFinite(hz) || hz < 25 || hz > 4200) return '--';
  const midi = 69 + 12 * Math.log2(hz / 440);
  const rounded = Math.round(midi);
  const idx = ((rounded % 12) + 12) % 12;
  const oct = Math.floor(rounded / 12) - 1;
  const ct = Math.round((midi - rounded) * 100);
  const ctStr = ct === 0 ? '0ct' : ct > 0 ? `+${ct}ct` : `\u2212${Math.abs(ct)}ct`;
  return `${NOTE_NAMES[idx]}${oct} ${ctStr}`;
}

function hexToRgba(hex, alpha) {
  if (!hex || typeof hex !== 'string') return `rgba(212,140,56,${alpha})`;
  const clean = hex.replace('#', '').trim();
  const full = clean.length === 3
    ? clean[0] + clean[0] + clean[1] + clean[1] + clean[2] + clean[2]
    : clean.padEnd(6, '0').slice(0, 6);
  const n = parseInt(full, 16);
  if (Number.isNaN(n)) return `rgba(212,140,56,${alpha})`;
  const r = (n >> 16) & 255;
  const g = (n >> 8) & 255;
  const b = n & 255;
  return `rgba(${r},${g},${b},${alpha})`;
}

// Mix hex colors linearly for warm hardware era/model shifts (no purple).
function mixHex(a, b, t) {
  const pa = parseInt(a.replace('#', ''), 16);
  const pb = parseInt(b.replace('#', ''), 16);
  const f = clamp(t, 0, 1);
  const r = Math.round(lerp((pa >> 16) & 255, (pb >> 16) & 255, f));
  const g = Math.round(lerp((pa >> 8) & 255, (pb >> 8) & 255, f));
  const bl = Math.round(lerp(pa & 255, pb & 255, f));
  return `#${((1 << 24) + (r << 16) + (g << 8) + bl).toString(16).slice(1)}`;
}

// Exact mirror of SaturationToys.cpp evalAnalogCircuit / evalMorphedCircuit.
function evalAnalogCircuit(x, model) {
  switch (model) {
    case 0: { // A: Tape
      const asym = x + (0.14 * x * x) / (1 + Math.abs(x));
      return fastTanh(asym * 1.15);
    }
    case 1: { // E: Germanium TG
      const g = x * 1.25;
      return fastTanh(g - (0.12 * g * g * Math.sign(g || 1)) / (1 + Math.abs(g)));
    }
    case 2: { // III: Class-A iron
      const y = x * 1.1;
      const cl = clamp(y, -1.5, 1.5);
      const cubic = y - (cl * cl * cl * 0.25) / 3;
      return fastTanh(cubic * 1.2) * 0.96;
    }
    case 3: { // T: Asymmetric triode
      const pos = x >= 0 ? 1 - Math.exp(-1.55 * x) : 0;
      const neg = x < 0 ? -(1 - Math.exp(0.95 * x)) * 1.12 : 0;
      return fastTanh((pos + neg) * 1.05);
    }
    default: { // P: Pentode odd-harmonic
      const s = clamp(x * 1.45, -3.5, 3.5);
      return s / Math.sqrt(1 + s * s * 0.9);
    }
  }
}

function evalMorphedCircuit(x, modelPos) {
  const pos = clamp(modelPos, 0, 4);
  const i0 = clamp(Math.floor(pos), 0, 4);
  const i1 = clamp(i0 + 1, 0, 4);
  return lerp(evalAnalogCircuit(x, i0), evalAnalogCircuit(x, i1), pos - i0);
}

// Exact mirror of ReverbToys.cpp evalShapeEnvelope.
function evalNebulaEnvelope(t, shapeMorph) {
  const u = clamp(t, 0, 1);
  const gate = u < 0.72 ? 1 : Math.max(0, 1 - (u - 0.72) / 0.28);
  const rev = Math.pow(u, 2.4) * (u < 0.92 ? 1 : (1 - u) / 0.08);
  const dec = Math.exp(-u * 3.4);
  const bloom = Math.sin(Math.PI * Math.pow(u, 0.78));
  const m = clamp(shapeMorph, 0, 1) * 3;
  if (m <= 1) return lerp(gate, rev, m);
  if (m <= 2) return lerp(rev, dec, m - 1);
  return lerp(dec, bloom, m - 2);
}

function roundRectPath(c, x, y, w, h, r) {
  const rad = Math.min(r, w * 0.5, h * 0.5);
  c.beginPath();
  c.moveTo(x + rad, y);
  c.arcTo(x + w, y, x + w, y + h, rad);
  c.arcTo(x + w, y + h, x, y + h, rad);
  c.arcTo(x, y + h, x, y, rad);
  c.arcTo(x, y, x + w, y, rad);
  c.closePath();
}

export class StudioVisualizer {
  constructor(canvasOrContainer = null, readoutEl = null) {
    this.canvas = null;
    this.ctx = null;
    this.containerEl = null;
    this.ownedCanvas = false;
    this.readoutEl = readoutEl || null;

    this.accent = '#d48c38';
    this.meters = new Float32Array(52);
    this.meters[9] = 1.0; // default correlation
    this.smoothMeters = new Float32Array(52);
    this.smoothMeters[9] = 1.0;
    this._snapMeters = true;
    this._lastReadoutUpdateMs = 0;
    this._lastReadoutText = '';
    this.onSlotLevels = null;

    // Wave 2 context
    this.mode = 'rack';
    this.toyMeta = null;
    this.params = [];
    this.bpm = 120;
    this.onParamChange = null;
    this.onRackGlobalChange = null;
    this.onSelectSlot = null;

    // HiDPI & sizing state
    this.width = 640;
    this.height = 76;
    this.dpr = 1;
    this._ro = null;
    this._crt = null;
    this._lastDt = 1 / 60;
    this._audioSampler = null;
    this._outBins64 = new Uint8Array(64);
    this._inBins64 = new Uint8Array(64);
    this._wave256 = new Uint8Array(256);
    this._wave256.fill(128);

    // Ballistic & idle RAF state
    this.rafId = 0;
    this._destroyed = false;
    this._dirty = true;
    this._lastTs = 0;
    this._animPhase = 0;
    this._lastModSeen = -1;
    this._lastMeterTs = 0;
    this._smoothPeak = new Float32Array(4);
    this._holdPeak = new Float32Array(4);
    this._holdTimer = new Float32Array(4);
    this._smoothGr = 0;
    this._holdGr = 0;
    this._holdGrTimer = 0;

    // Interaction state
    this._handles = []; // populated per frame with hit targets { id, x, y, r, label, axis, ... }
    this._pills = [];   // populated per frame with clickable canvas pills { x, y, w, h, onClick }
    this._slotRects = []; // populated in toyboxrack mode for clickable 8-slot activity bars
    this._hoverId = null;
    this._drag = null;  // { id, pointerId, button, moved, lastX, lastY, accX }
    this._pointerX = -1;
    this._pointerY = -1;
    this._crosshair = '';
    this._focused = false;
    this._reducedMotion = typeof window !== 'undefined' && window.matchMedia
      ? window.matchMedia('(prefers-reduced-motion: reduce)').matches
      : false;
    this._mq = typeof window !== 'undefined' && window.matchMedia
      ? window.matchMedia('(prefers-reduced-motion: reduce)')
      : null;

    // Zero-GC fixed pools
    this._eqSamples = new Float32Array(96);
    this._grains = Array.from({ length: 24 }, (_, i) => ({
      seed: ((i * 73 + 19) % 97) / 97,
      pan: (((i * 37) % 101) / 50) - 1,
      phaseOff: i / 24,
      voiceB: i % 3 === 0,
      amp: 0.45 + ((i * 29) % 17) / 30,
    }));
    this._shimmer = Array.from({ length: 18 }, (_, i) => ({
      x: (i + 0.5) / 18,
      yOff: ((i * 53) % 100) / 100,
      speed: 0.4 + ((i * 19) % 11) / 14,
      size: 1.2 + (i % 3) * 0.65,
    }));
    this._satTrail = Array.from({ length: 6 }, () => ({ x: 0, y: 0 }));
    this._satTrailIdx = 0;

    // Bound event handlers for clean removal
    this._onPointerDown = this._handlePointerDown.bind(this);
    this._onPointerMove = this._handlePointerMove.bind(this);
    this._onPointerUp = this._handlePointerUp.bind(this);
    this._onPointerLeave = this._handlePointerLeave.bind(this);
    this._onDoubleClick = this._handleDoubleClick.bind(this);
    this._onMouseDownGuard = (e) => { if (e.button === 1) e.preventDefault(); };
    this._onAuxClick = (e) => { if (e.button === 1) e.preventDefault(); };
    this._onContextMenu = this._handleContextMenu.bind(this);
    this._onWheel = this._handleWheel.bind(this);
    this._onKeyDown = this._handleKeyDown.bind(this);
    this._onFocus = () => { this._focused = true; this._wake(); };
    this._onBlur = () => { this._focused = false; this._wake(); };
    this._onMotionChange = (e) => {
      this._reducedMotion = e.matches;
      this._crt?.setReducedMotion(this._reducedMotion);
      this._wake();
    };

    if (this._mq && this._mq.addEventListener) {
      this._mq.addEventListener('change', this._onMotionChange);
    }

    if (canvasOrContainer) {
      this.mount(canvasOrContainer);
    }
  }

  mount(containerOrCanvas) {
    if (!containerOrCanvas) return this;
    this._unmountCanvas();
    this._destroyed = false;

    if (containerOrCanvas.tagName === 'CANVAS') {
      this.canvas = containerOrCanvas;
      this.containerEl = containerOrCanvas.parentElement || null;
      this.ownedCanvas = false;
    } else {
      this.containerEl = containerOrCanvas;
      let existing = containerOrCanvas.querySelector('canvas[data-toys-viz="true"]');
      if (!existing) {
        existing = document.createElement('canvas');
        existing.setAttribute('data-toys-viz', 'true');
        existing.style.width = '100%';
        existing.style.height = '100%';
        existing.style.display = 'block';
        containerOrCanvas.appendChild(existing);
      }
      this.canvas = existing;
      this.ownedCanvas = true;
    }

    this.ctx = this.canvas.getContext('2d');
    this.canvas.style.touchAction = 'none';
    this.canvas.tabIndex = 0;
    this.canvas.setAttribute('role', 'group');
    this._updateAriaLabel();

    if (this.containerEl) {
      const pos = typeof getComputedStyle === 'function' ? getComputedStyle(this.containerEl).position : '';
      if (!pos || pos === 'static') this.containerEl.style.position = 'relative';
      this._crt = createWebGlCrtOverlay(this.canvas);
      this._crt.setAccent(this.accent);
      this._crt.setReducedMotion(this._reducedMotion);
      if (this._crt.canvas && this._crt.canvas.parentElement !== this.containerEl) {
        this.containerEl.appendChild(this._crt.canvas);
      }
    }

    this.canvas.addEventListener('pointerdown', this._onPointerDown);
    this.canvas.addEventListener('pointermove', this._onPointerMove);
    this.canvas.addEventListener('pointerup', this._onPointerUp);
    this.canvas.addEventListener('pointercancel', this._onPointerUp);
    this.canvas.addEventListener('pointerleave', this._onPointerLeave);
    this.canvas.addEventListener('dblclick', this._onDoubleClick);
    this.canvas.addEventListener('mousedown', this._onMouseDownGuard);
    this.canvas.addEventListener('auxclick', this._onAuxClick);
    this.canvas.addEventListener('contextmenu', this._onContextMenu);
    this.canvas.addEventListener('wheel', this._onWheel, { passive: false });
    this.canvas.addEventListener('keydown', this._onKeyDown);
    this.canvas.addEventListener('focus', this._onFocus);
    this.canvas.addEventListener('blur', this._onBlur);

    this._syncSize();
    if (typeof ResizeObserver !== 'undefined') {
      this._ro = new ResizeObserver(() => {
        if (this._syncSize()) {
          this._dirty = true;
          this._wake();
        }
      });
      this._ro.observe(this.ownedCanvas && this.containerEl ? this.containerEl : this.canvas);
    }

    this._dirty = true;
    this._wake();
    return this;
  }

  _unmountCanvas() {
    if (this.rafId) {
      cancelAnimationFrame(this.rafId);
      this.rafId = 0;
    }
    if (this._ro) {
      this._ro.disconnect();
      this._ro = null;
    }
    if (this._crt) {
      this._crt.destroy();
      this._crt = null;
    }
    if (this.canvas) {
      this.canvas.removeEventListener('pointerdown', this._onPointerDown);
      this.canvas.removeEventListener('pointermove', this._onPointerMove);
      this.canvas.removeEventListener('pointerup', this._onPointerUp);
      this.canvas.removeEventListener('pointercancel', this._onPointerUp);
      this.canvas.removeEventListener('pointerleave', this._onPointerLeave);
      this.canvas.removeEventListener('dblclick', this._onDoubleClick);
      this.canvas.removeEventListener('mousedown', this._onMouseDownGuard);
      this.canvas.removeEventListener('auxclick', this._onAuxClick);
      this.canvas.removeEventListener('contextmenu', this._onContextMenu);
      this.canvas.removeEventListener('wheel', this._onWheel);
      this.canvas.removeEventListener('keydown', this._onKeyDown);
      this.canvas.removeEventListener('focus', this._onFocus);
      this.canvas.removeEventListener('blur', this._onBlur);
      if (this.ownedCanvas && this.canvas.parentElement) {
        this.canvas.parentElement.removeChild(this.canvas);
      }
    }
    this.canvas = null;
    this.ctx = null;
    this.ownedCanvas = false;
  }

  destroy() {
    this._destroyed = true;
    this._drag = null;
    if (this._mq && this._mq.removeEventListener) {
      this._mq.removeEventListener('change', this._onMotionChange);
    }
    this._unmountCanvas();
  }

  setAudioSampler(fn) {
    this._audioSampler = typeof fn === 'function' ? fn : null;
  }

  isGpuAccelerated() {
    return Boolean(this._crt && this._crt.isActive());
  }

  getGpuStats() {
    if (this._crt && typeof this._crt.getGpuStats === 'function') {
      return this._crt.getGpuStats();
    }
    return { active: false, liveAudioFrames: 0, maxSpectrumEnergy: 0 };
  }

  setAccent(hex) {
    this.accent = hex || '#d48c38';
    this._crt?.setAccent(this.accent);
    this._dirty = true;
    this._wake();
  }

  setContext(ctxObj = {}) {
    if (ctxObj.mode && ctxObj.mode !== this.mode) {
      this.mode = ctxObj.mode;
      this._snapMeters = true;
    } else if (ctxObj.mode) {
      this.mode = ctxObj.mode;
    }
    if ('toyMeta' in ctxObj) {
      const prevSlug = this.toyMeta?.slug;
      this.toyMeta = ctxObj.toyMeta || null;
      if (this.toyMeta?.slug !== prevSlug) {
        this._snapMeters = true;
        this._lastReadoutUpdateMs = 0;
      }
      if (this.toyMeta && this.toyMeta.accent) this.accent = this.toyMeta.accent;
    }
    if (Array.isArray(ctxObj.params)) {
      this.params = ctxObj.params.slice();
    }
    if (typeof ctxObj.bpm === 'number' && Number.isFinite(ctxObj.bpm)) {
      this.bpm = clamp(ctxObj.bpm, 40, 240);
    }
    if ('onParamChange' in ctxObj) this.onParamChange = ctxObj.onParamChange || null;
    if ('onRackGlobalChange' in ctxObj) this.onRackGlobalChange = ctxObj.onRackGlobalChange || null;
    if ('onSelectSlot' in ctxObj) this.onSelectSlot = ctxObj.onSelectSlot || null;
    this._crt?.setAccent(this.accent);
    this._updateAriaLabel();
    this._dirty = true;
    this._wake();
  }

  setParams(paramsArray) {
    if (!Array.isArray(paramsArray)) return;
    this.params = paramsArray.slice();
    if (this._slug() === 'toyboxrack' && Number.isFinite(this.params[3])) {
      this.bpm = clamp(this.params[3], 40, 240);
    }
    this._dirty = true;
    this._wake();
  }

  updateMeters(arr) {
    if (!arr || arr.length < 52) return;
    this.meters.set(arr);
    if (this._snapMeters) {
      this.smoothMeters.set(arr);
    }
    if (this.onSlotLevels) this.onSlotLevels(this.smoothMeters.subarray(44, 52));
    this._lastMeterTs = typeof performance !== 'undefined' ? performance.now() : Date.now();
    this._wake();
  }

  start() {
    this._wake();
  }

  _slug() {
    if (this.toyMeta && this.toyMeta.slug) return this.toyMeta.slug;
    return this.mode === 'rack' ? 'toyboxrack' : '';
  }

  _preDelayMs(divIdx) {
    const idx = clamp(Math.round(Number(divIdx) || 0), 0, PRE_DIV_BEATS.length - 1);
    const bpm = this.bpm && this.bpm > 1 ? clamp(this.bpm, 30, 300) : 120;
    return clamp((60000 / bpm) * PRE_DIV_BEATS[idx], 0, 2000);
  }

  _updateAriaLabel() {
    if (!this.canvas) return;
    const name = this.toyMeta ? this.toyMeta.name : (this.mode === 'rack' ? 'ToyBox Rack' : 'Studio Scope');
    this.canvas.setAttribute(
      'aria-label',
      `${name} interactive visualizer. Drag handles or scroll wheel to adjust parameters, hold Shift or middle-drag for fine tuning, middle-click, double-click, or right-click handle to reset, or use arrow keys.`,
    );
  }

  _syncSize() {
    if (!this.canvas) return false;
    const target = this.ownedCanvas && this.containerEl ? this.containerEl : this.canvas;
    const rect = target.getBoundingClientRect ? target.getBoundingClientRect() : { width: 0, height: 0 };
    const attrW = parseInt(this.canvas.getAttribute('width') || '640', 10) || 640;
    const attrH = parseInt(this.canvas.getAttribute('height') || '76', 10) || 76;
    const w = Math.max(1, Math.round(rect.width > 0 ? rect.width : attrW));
    const h = Math.max(1, Math.round(rect.height > 0 ? rect.height : attrH));
    const dpr = clamp(typeof window !== 'undefined' ? (window.devicePixelRatio || 1) : 1, 1, 2);
    const pxW = Math.max(1, Math.round(w * dpr));
    const pxH = Math.max(1, Math.round(h * dpr));
    const changed = this.canvas.width !== pxW || this.canvas.height !== pxH || this.width !== w || this.height !== h || this.dpr !== dpr;
    this.width = w;
    this.height = h;
    this.dpr = dpr;
    if (this.canvas.width !== pxW) this.canvas.width = pxW;
    if (this.canvas.height !== pxH) this.canvas.height = pxH;
    this._crt?.resize(w, h, dpr);
    return changed;
  }

  _wake() {
    if (this._destroyed || !this.canvas || !this.ctx || this.rafId) return;
    this._lastTs = 0;
    this.rafId = requestAnimationFrame((ts) => this._tick(ts));
  }

  _tick(ts) {
    this.rafId = 0;
    if (this._destroyed || !this.canvas || !this.ctx) return;

    const dt = this._lastTs ? clamp((ts - this._lastTs) / 1000, 0.001, 0.1) : 1 / 60;
    this._lastTs = ts;
    this._lastDt = dt;

    let audioLive = false;
    if (this._audioSampler && this._crt) {
      const sample = this._audioSampler(this._outBins64, this._inBins64, this._wave256);
      audioLive = Boolean(sample && sample.active);
      this._crt.setAudioData(this._outBins64, this._inBins64, this._wave256, sample ? sample.energy : 0);
    }

    // Update smoothed peaks & peak hold
    let maxSmoothed = 0;
    let maxRaw = 0;
    for (let i = 0; i < 4; i++) {
      const raw = Math.max(0, this.meters[i] || 0);
      if (raw > maxRaw) maxRaw = raw;
      if (raw >= this._smoothPeak[i]) {
        this._smoothPeak[i] = raw;
      } else {
        this._smoothPeak[i] *= Math.exp(-dt * 7.5);
        if (this._smoothPeak[i] < SILENCE_LIN * 0.5) this._smoothPeak[i] = 0;
      }
      if (this._smoothPeak[i] > maxSmoothed) maxSmoothed = this._smoothPeak[i];

      if (raw >= this._holdPeak[i]) {
        this._holdPeak[i] = raw;
        this._holdTimer[i] = 1.1;
      } else if (this._holdTimer[i] > 0) {
        this._holdTimer[i] -= dt;
      } else {
        this._holdPeak[i] *= Math.exp(-dt * 2.2);
        if (this._holdPeak[i] < SILENCE_LIN * 0.5) this._holdPeak[i] = 0;
      }
    }

    const gr = Math.max(0, this.meters[8] || 0);
    if (gr >= this._smoothGr) this._smoothGr = gr;
    else this._smoothGr *= Math.exp(-dt * 6.5);
    if (this._smoothGr < 0.03) this._smoothGr = 0;

    if (gr >= this._holdGr) {
      this._holdGr = gr;
      this._holdGrTimer = 1.1;
    } else if (this._holdGrTimer > 0) {
      this._holdGrTimer -= dt;
    } else {
      this._holdGr *= Math.exp(-dt * 2.0);
      if (this._holdGr < 0.03) this._holdGr = 0;
    }

    const mod = this.meters[10] || 0;
    const modMoving = Math.abs(mod - this._lastModSeen) > 1e-4;
    this._lastModSeen = mod;

    // Frame-rate-independent smoothing for correlation, mod phases, pitch Hz, vizCurve[32], and slotLevels[8]
    const aMod = this._snapMeters ? 1 : (1 - Math.exp(-dt * 26));
    const aCorr = this._snapMeters ? 1 : (1 - Math.exp(-dt * 18));
    this.smoothMeters[9] += (this.meters[9] - this.smoothMeters[9]) * aCorr;
    this.smoothMeters[10] += (this.meters[10] - this.smoothMeters[10]) * aMod;
    const targetHz = this.meters[11] || 0;
    const curHz = this.smoothMeters[11] || 0;
    if (this._snapMeters || (curHz <= 20 && targetHz > 20) || targetHz <= 20) {
      this.smoothMeters[11] = targetHz;
    } else {
      this.smoothMeters[11] = curHz + (targetHz - curHz) * (1 - Math.exp(-dt * 20));
    }
    let smoothDiff = 0;
    for (let i = 12; i < 52; i += 1) {
      const target = this.meters[i] || 0;
      const next = this.smoothMeters[i] + (target - this.smoothMeters[i]) * aMod;
      smoothDiff = Math.max(smoothDiff, Math.abs(next - this.smoothMeters[i]));
      this.smoothMeters[i] = next;
    }
    this._snapMeters = false;

    const slug = this._slug();
    const isFrozen = (slug === 'timewarp93' && this._getP(9) >= 0.5)
      || (slug === 'pockettap' && this._getP(4) >= 0.5)
      || (slug === 'ultraplate' && this._getP(13) >= 0.5)
      || (slug === 'nebulablender' && this._getP(5) >= 0.5);

    const activeAudio = audioLive || maxRaw > SILENCE_LIN || maxSmoothed > SILENCE_LIN || this._smoothGr > 0.05 || modMoving || smoothDiff > 0.002 || isFrozen;
    if (activeAudio && !this._reducedMotion) {
      this._animPhase = (this._animPhase + dt) % 1000;
    }

    this.render();
    this._dirty = false;

    const keepRunning = activeAudio || this._drag !== null || this._hoverId !== null || this._dirty;
    if (keepRunning && !this._destroyed) {
      this.rafId = requestAnimationFrame((nextTs) => this._tick(nextTs));
    }
  }

  _paramSpec(idx) {
    if (this.toyMeta && Array.isArray(this.toyMeta.params) && this.toyMeta.params[idx]) {
      const p = this.toyMeta.params[idx];
      const skewMap = PARAM_SKEW[this._slug()];
      const skew = skewMap && skewMap[p.id] ? skewMap[p.id] : 1;
      return { min: p.min, max: p.max, def: p.def, skew, step: p.step || 0, kind: p.kind || 0, name: p.name, unit: p.unit || '', choices: p.choices || [] };
    }
    const fb = FALLBACK_DEFS[this._slug()] && FALLBACK_DEFS[this._slug()][idx];
    if (fb) {
      return { min: fb[0], max: fb[1], def: fb[2], skew: fb[3] || 1, step: 0, kind: 0, name: '', unit: '', choices: [] };
    }
    return { min: 0, max: 1, def: 0.5, skew: 1, step: 0, kind: 0, name: '', unit: '', choices: [] };
  }

  _getP(idx) {
    const v = this.params[idx];
    if (Number.isFinite(v)) return v;
    return this._paramSpec(idx).def;
  }

  _emitParam(idx, val) {
    const sp = this._paramSpec(idx);
    let next = clamp(val, sp.min, sp.max);
    if (sp.kind === 1 || sp.kind === 2 || sp.step === 1) {
      next = Math.round(next);
    } else if (sp.step > 0) {
      next = clamp(Math.round((next - sp.min) / sp.step) * sp.step + sp.min, sp.min, sp.max);
    }
    this.params[idx] = next;
    if (this._slug() === 'toyboxrack' && idx === 3) {
      this.bpm = clamp(next, 40, 240);
    }
    if (this._slug() === 'toyboxrack' && this.onRackGlobalChange) {
      this.onRackGlobalChange(idx, next);
    } else if (this.onParamChange) {
      this.onParamChange(idx, next);
    }
    this._dirty = true;
  }

  _getMixFactor() {
    const slug = this._slug();
    const mixIdx = {
      guillotine: 10, glowtube: 6, pocketglow: 1, gremlindeluxe: 4, gremlin: 2,
      echokid: 13, echokidjr: 8, timewarp93: 10, pockettap: 5, prismgrain: 8,
      ultraplate: 10, pocketplate: 3, nebulablender: 6, alterkid: 5, wideshift: 1,
      pocketshift: 1, freakfilter1: 11, freakfilter2: 14, phasequeen: 10, toyboxrack: 2,
    }[slug];
    if (mixIdx === undefined) return 1;
    return clamp(this._getP(mixIdx), 0, 1);
  }

  _effectiveAccent(baseHex = null) {
    const hex = baseHex || this.accent || '#d48c38';
    const mix = this._getMixFactor();
    return mixHex('#6f7276', hex, 0.35 + 0.65 * mix);
  }

  render() {
    if (!this.canvas || !this.ctx) return;
    if (this.width <= 0 || this.height <= 0) this._syncSize();

    const c = this.ctx;
    const w = this.width;
    const h = this.height;
    const slug = this._slug();

    c.save();
    c.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);

    this._handles.length = 0;
    this._pills.length = 0;
    this._slotRects.length = 0;

    // Warm mineral CRT backdrop (zero purple)
    const bgHex = BG_TINTS[slug] || '#0d0f11';
    c.fillStyle = bgHex;
    c.fillRect(0, 0, w, h);

    // Subtle top-left glass reflection gradient + inner shadow bevel
    const glassGrad = c.createLinearGradient(0, 0, w * 0.45, h);
    glassGrad.addColorStop(0, 'rgba(255,248,232,0.045)');
    glassGrad.addColorStop(0.45, 'rgba(255,248,232,0)');
    glassGrad.addColorStop(1, 'rgba(0,0,0,0.22)');
    c.fillStyle = glassGrad;
    c.fillRect(0, 0, w, h);

    // Compact fallback layout for narrow/short legacy transport ribbon (< 108px height)
    if (h < 108) {
      this._renderCompactScope(c, w, h, slug);
    } else {
      const showMeters = w >= 280 && slug !== 'toyboxrack';
      const meterGutter = showMeters ? 36 : 8;
      const plot = {
        x: meterGutter,
        y: 8,
        w: Math.max(80, w - meterGutter * 2),
        h: Math.max(60, h - 16),
      };

      if (slug === 'klangq') {
        this._renderKlangQ(c, plot);
      } else if (slug === 'nebulablender') {
        this._renderNebulaBlender(c, plot);
      } else if (slug === 'guillotine' || slug === 'glowtube' || slug === 'pocketglow' || slug === 'gremlindeluxe' || slug === 'gremlin') {
        this._renderSaturation(c, plot, slug);
      } else if (slug === 'echokid' || slug === 'echokidjr') {
        this._renderEchoTimeline(c, plot, slug);
      } else if (slug === 'timewarp93' || slug === 'pockettap') {
        this._renderTimeWarp(c, plot, slug);
      } else if (slug === 'prismgrain') {
        this._renderPrismGrain(c, plot);
      } else if (slug === 'alterkid') {
        this._renderAlterKid(c, plot);
      } else if (slug === 'wideshift' || slug === 'pocketshift') {
        this._renderStereoWidth(c, plot, slug);
      } else if (slug === 'freakfilter1' || slug === 'freakfilter2') {
        this._renderFilter(c, plot, slug);
      } else if (slug === 'phasequeen') {
        this._renderPhaseQueen(c, plot);
      } else if (slug === 'panbox') {
        this._renderPanBox(c, plot);
      } else if (slug === 'tremolobox') {
        this._renderTremoloBox(c, plot);
      } else if (slug === 'ultraplate' || slug === 'pocketplate') {
        this._renderPlate(c, plot, slug);
      } else if (slug === 'toyboxrack') {
        this._renderToyBoxRack(c, { x: 10, y: 8, w: w - 20, h: h - 16 });
      } else {
        this._renderFallbackCurve(c, plot);
      }

      if (showMeters) {
        this._drawLedColumn(c, 7, 10, 9, h - 30, this._smoothPeak[0], this._holdPeak[0], '#7fa66d', 'IL');
        this._drawLedColumn(c, 19, 10, 9, h - 30, this._smoothPeak[1], this._holdPeak[1], '#7fa66d', 'IR');
        const outCol = this._effectiveAccent();
        this._drawLedColumn(c, w - 28, 10, 9, h - 30, this._smoothPeak[2], this._holdPeak[2], outCol, 'OL');
        this._drawLedColumn(c, w - 16, 10, 9, h - 30, this._smoothPeak[3], this._holdPeak[3], outCol, 'OR');
      }
    }

    // Draw interactive crosshair readout pill when dragging or hovering a handle
    if (this._crosshair && (this._drag || this._hoverId)) {
      this._drawTooltip(c, this._pointerX, this._pointerY, this._crosshair, w, h);
    }

    // Subtle center Tektronix graticule ticks & 4 corner bezel screws on full displays
    if (h >= 108) {
      c.save();
      c.strokeStyle = 'rgba(255,248,232,0.085)';
      c.lineWidth = 1;
      const cx = w * 0.5;
      const cy = h * 0.5;
      for (let t = -3; t <= 3; t++) {
        if (t === 0) continue;
        const gx = cx + t * (w * 0.12);
        c.beginPath();
        c.moveTo(gx, cy - 3);
        c.lineTo(gx, cy + 3);
        c.stroke();
      }
      for (let t = -2; t <= 2; t++) {
        if (t === 0) continue;
        const gy = cy + t * (h * 0.16);
        c.beginPath();
        c.moveTo(cx - 3, gy);
        c.lineTo(cx + 3, gy);
        c.stroke();
      }
      const screwPts = [[7, 7], [w - 7, 7], [7, h - 7], [w - 7, h - 7]];
      for (let i = 0; i < screwPts.length; i++) {
        const [sx, sy] = screwPts[i];
        c.beginPath();
        c.arc(sx, sy, 2.7, 0, TWO_PI);
        c.fillStyle = '#25282c';
        c.fill();
        c.strokeStyle = 'rgba(0,0,0,0.75)';
        c.lineWidth = 0.8;
        c.stroke();
        const ang = (i * 0.9) - 0.5;
        c.beginPath();
        c.moveTo(sx - Math.cos(ang) * 1.9, sy - Math.sin(ang) * 1.9);
        c.lineTo(sx + Math.cos(ang) * 1.9, sy + Math.sin(ang) * 1.9);
        c.strokeStyle = 'rgba(12,13,15,0.9)';
        c.lineWidth = 0.9;
        c.stroke();
      }
      c.restore();
    }

    // Crisp recessed CRT bezel + keyboard focus ring
    c.strokeStyle = 'rgba(0,0,0,0.85)';
    c.lineWidth = 2;
    c.strokeRect(1, 1, w - 2, h - 2);
    c.strokeStyle = this._focused ? hexToRgba(this.accent, 0.85) : 'rgba(255,248,232,0.08)';
    c.lineWidth = this._focused ? 2 : 1;
    c.strokeRect(0.5, 0.5, w - 1, h - 1);

    c.restore();

    // Composite WebGL2 GPU phosphor persistence + halation bloom overlay
    this._crt?.compositeFrame(this._lastDt || 1 / 60);

    // Update external readout element (always keeping tabular format)
    this._updateReadoutEl(slug);
  }

  _drawPhosphorPath(c, color, width = 2.2) {
    c.save();
    c.lineJoin = 'round';
    c.lineCap = 'round';
    c.strokeStyle = hexToRgba(color, 0.16);
    c.lineWidth = width * 3.4;
    c.stroke();
    c.strokeStyle = color;
    c.lineWidth = width;
    c.stroke();
    c.strokeStyle = hexToRgba(mixHex(color, '#fff6e4', 0.55), 0.72);
    c.lineWidth = Math.max(1, width * 0.45);
    c.stroke();
    c.restore();
  }

  _updateReadoutEl(slug) {
    if (!this.readoutEl) return;
    if (this._crosshair && this._drag) {
      if (this._crosshair !== this._lastReadoutText) {
        this._lastReadoutText = this._crosshair;
        this.readoutEl.textContent = this._crosshair;
      }
      return;
    }
    const now = typeof performance !== 'undefined' ? performance.now() : Date.now();
    if (this._lastReadoutUpdateMs > 0 && now - this._lastReadoutUpdateMs < 80) return;
    this._lastReadoutUpdateMs = now;
    const corr = this.smoothMeters[9];
    const corrTxt = (corr >= 0 ? '+' : '') + corr.toFixed(2);
    const gr = this._smoothGr;
    let txt;
    if (slug === 'alterkid' && this.smoothMeters[11] > 20) {
      txt = `IN ${hzToNoteLabel(this.smoothMeters[11])} | ${Math.round(this.smoothMeters[11])} Hz | GR ${gr.toFixed(1)} dB`;
    } else if (slug === 'klangq') {
      txt = `MID ${KLANGQ_MID_LABELS[clamp(Math.round(this._getP(2)), 0, 5)]} | SILK GR ${gr.toFixed(1)} dB`;
    } else if (slug === 'toyboxrack') {
      txt = `MACRO ${Math.round(this._getP(9) * 100)}% | RECYCLE ${Math.round(this._getP(5) * 100)}% | CORR ${corrTxt}`;
    } else {
      txt = `CORR ${corrTxt} | GR ${gr.toFixed(1)} dB`;
    }
    if (txt !== this._lastReadoutText) {
      this._lastReadoutText = txt;
      this.readoutEl.textContent = txt;
    }
  }

  // ---------------------------------------------------------------------------
  // Shared drawing primitives
  // ---------------------------------------------------------------------------

  _drawCompactBar(c, x, y, w, h, level, col, lbl) {
    const lv = clamp(level, 0, 1);
    const segs = 10;
    const gap = 1.5;
    const sh = (h - gap * (segs - 1)) / segs;
    for (let i = 0; i < segs; i++) {
      const thresh = (i + 1) / segs;
      const sy = y + h - (i + 1) * sh - i * gap;
      const lit = lv >= thresh - 0.04;
      const segCol = i >= 9 ? '#d94236' : i >= 7 ? '#e5a93b' : col;
      c.fillStyle = lit ? segCol : 'rgba(255,255,255,0.06)';
      c.fillRect(x, sy, w, Math.max(1.5, sh));
    }
    c.fillStyle = '#9c968b';
    c.font = `600 8px ${FONT_MONO}`;
    c.textAlign = 'center';
    c.fillText(lbl, x + w * 0.5, y + h + 9);
  }

  _drawLedColumn(c, x, y, w, h, level, hold, col, lbl) {
    const segs = 14;
    const gap = 2;
    const sh = (h - gap * (segs - 1)) / segs;
    c.fillStyle = 'rgba(0,0,0,0.55)';
    c.fillRect(x - 1, y - 1, w + 2, h + 2);
    const lv = clamp(level, 0, 1);
    const hv = clamp(hold, 0, 1);
    const holdIdx = hv > SILENCE_LIN ? Math.min(segs - 1, Math.floor(hv * segs)) : -1;
    for (let i = 0; i < segs; i++) {
      const thresh = (i + 1) / segs;
      const sy = y + h - (i + 1) * sh - i * gap;
      const lit = lv >= thresh - 0.035;
      const isHold = i === holdIdx && !lit;
      const segCol = i >= 12 ? '#d94236' : i >= 10 ? '#e5a93b' : col;
      c.fillStyle = (lit || isHold) ? segCol : (i >= 12 ? '#291716' : i >= 10 ? '#272216' : '#191d19');
      c.fillRect(x, sy, w, Math.max(2, sh));
    }
    c.fillStyle = '#9c968b';
    c.font = `600 8px ${FONT_MONO}`;
    c.textAlign = 'center';
    c.fillText(lbl, x + w * 0.5, y + h + 11);
  }

  _drawHandle(c, hDef) {
    this._handles.push(hDef);
    const active = this._drag && this._drag.id === hDef.id;
    const hover = this._hoverId === hDef.id;
    const r = active ? 8 : hover ? 7 : (hDef.r || 6);
    const col = hDef.color || this._effectiveAccent();

    c.save();
    // Subtle dark backing ring
    c.beginPath();
    c.arc(hDef.x, hDef.y, r + 2.5, 0, TWO_PI);
    c.fillStyle = 'rgba(0,0,0,0.62)';
    c.fill();

    // Outer ring
    c.beginPath();
    c.arc(hDef.x, hDef.y, r, 0, TWO_PI);
    c.fillStyle = active ? '#f2eee6' : hexToRgba(col, hover ? 0.96 : 0.85);
    c.fill();
    c.lineWidth = active ? 2 : 1.5;
    c.strokeStyle = active ? col : '#f2eee6';
    c.stroke();

    // Inner dot
    c.beginPath();
    c.arc(hDef.x, hDef.y, active ? 2.5 : 2, 0, TWO_PI);
    c.fillStyle = '#0d0e10';
    c.fill();

    if (hDef.tag) {
      c.font = `700 8px ${FONT_MONO}`;
      c.textAlign = 'center';
      c.fillStyle = active || hover ? '#f2eee6' : 'rgba(242,238,230,0.72)';
      c.fillText(hDef.tag, hDef.x, hDef.y - r - 5);
    }
    c.restore();
  }

  _drawPill(c, x, y, text, active, accentCol, onClick, align = 'left') {
    c.save();
    c.font = `600 9px ${FONT_MONO}`;
    const padX = 7;
    const tw = Math.ceil(c.measureText(text).width);
    const pw = tw + padX * 2;
    const ph = 18;
    const px = align === 'right' ? x - pw : align === 'center' ? x - pw * 0.5 : x;

    roundRectPath(c, px, y, pw, ph, 3);
    c.fillStyle = active ? hexToRgba(accentCol, 0.28) : 'rgba(255,248,232,0.05)';
    c.fill();
    c.lineWidth = 1;
    c.strokeStyle = active ? accentCol : 'rgba(255,248,232,0.16)';
    c.stroke();

    c.fillStyle = active ? '#f2eee6' : 'rgba(242,238,230,0.68)';
    c.textAlign = 'center';
    c.textBaseline = 'middle';
    c.fillText(text, px + pw * 0.5, y + ph * 0.5 + 0.5);
    c.restore();

    this._pills.push({ x: px, y, w: pw, h: ph, onClick, label: text });
    return pw;
  }

  _drawTooltip(c, px, py, text, cw, ch) {
    c.save();
    c.font = `600 10px ${FONT_MONO}`;
    const tw = Math.ceil(c.measureText(text).width);
    const bw = tw + 14;
    const bh = 20;
    let bx = px - bw * 0.5;
    let by = py - 30;
    if (by < 6) by = py + 14;
    bx = clamp(bx, 6, Math.max(6, cw - bw - 6));
    by = clamp(by, 6, Math.max(6, ch - bh - 6));

    roundRectPath(c, bx, by, bw, bh, 4);
    c.fillStyle = 'rgba(13,14,16,0.92)';
    c.fill();
    c.strokeStyle = hexToRgba(this.accent, 0.72);
    c.lineWidth = 1;
    c.stroke();

    c.fillStyle = '#f2eee6';
    c.textAlign = 'center';
    c.textBaseline = 'middle';
    c.fillText(text, bx + bw * 0.5, by + bh * 0.5 + 0.5);
    c.restore();
  }

  // ---------------------------------------------------------------------------
  // Compact ribbon scope (< 108px height, backward compatible)
  // ---------------------------------------------------------------------------

  _renderCompactScope(c, w, h, slug) {
    const m = this.meters;
    const col = this._effectiveAccent();
    const padL = 44;
    const padR = 44;
    const cw = Math.max(40, w - padL - padR);
    const padY = 8;
    const ch = Math.max(20, h - padY * 2);

    // Subtle graticule
    c.strokeStyle = 'rgba(255,248,232,0.06)';
    c.lineWidth = 1;
    c.beginPath();
    c.moveTo(padL, h * 0.5);
    c.lineTo(padL + cw, h * 0.5);
    c.stroke();

    c.beginPath();
    for (let i = 0; i < 32; i++) {
      const v = clamp(m[12 + i], 0, 1);
      const x = padL + (i / 31) * cw;
      const y = h - padY - v * ch;
      if (i === 0) c.moveTo(x, y);
      else c.lineTo(x, y);
    }
    this._drawPhosphorPath(c, col, 2.0);
    c.lineTo(padL + cw, h - padY);
    c.lineTo(padL, h - padY);
    c.closePath();
    c.fillStyle = hexToRgba(col, 0.18);
    c.fill();

    // Live mod indicator pip
    const modX = padL + clamp(m[10], 0, 1) * cw;
    c.fillStyle = hexToRgba('#f2eee6', 0.45);
    c.fillRect(modX - 0.5, padY, 1, ch);

    if (slug === 'toyboxrack' && this.onSelectSlot) {
      // Allow quick-clicking mini slot zones in compact mode too
      const sw = cw / 8;
      for (let s = 0; s < 8; s++) {
        this._slotRects.push({ slot: s, x: padL + s * sw, y: 0, w: sw, h });
      }
    }

    this._drawCompactBar(c, 8, 6, 10, h - 22, this._smoothPeak[0], '#7fa66d', 'IL');
    this._drawCompactBar(c, 22, 6, 10, h - 22, this._smoothPeak[1], '#7fa66d', 'IR');
    this._drawCompactBar(c, w - 32, 6, 10, h - 22, this._smoothPeak[2], col, 'OL');
    this._drawCompactBar(c, w - 18, 6, 10, h - 22, this._smoothPeak[3], col, 'OR');
  }

  // ---------------------------------------------------------------------------
  // 1. Klang-Q: 20 Hz - 20 kHz log EQ + draggable Low/Mid/High + Dynamic Silk GR
  // ---------------------------------------------------------------------------

  _renderKlangQ(c, plot) {
    const pL = plot.x + 34;
    const pR = plot.x + plot.w - 30;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 22;
    const pw = Math.max(40, pR - pL);
    const ph = Math.max(40, pB - pT);

    const lowDb = this._getP(0);
    const midDb = this._getP(1);
    const midIdx = clamp(Math.round(this._getP(2)), 0, 5);
    const midHz = KLANGQ_MID_FREQS[midIdx];
    const highDb = this._getP(3);
    const drive = this._getP(4);
    const chMode = clamp(Math.round(this._getP(6)), 0, 3);
    const silk = this._getP(7);
    const silkGrDb = clamp(this._smoothGr, 0, 8);

    const freqToX = (f) => pL + logPos(f, 20, 20000) * pw;
    const dbToY = (db) => pT + (1 - (db + 16) / 32) * ph;

    // Grid: log frequencies
    c.strokeStyle = 'rgba(242,238,230,0.06)';
    c.lineWidth = 1;
    c.font = `500 8.5px ${FONT_MONO}`;
    c.textAlign = 'center';
    c.fillStyle = 'rgba(242,238,230,0.44)';
    [50, 100, 200, 500, 1000, 2000, 5000, 10000].forEach((f) => {
      const gx = freqToX(f);
      c.beginPath();
      c.moveTo(gx, pT);
      c.lineTo(gx, pB);
      c.stroke();
      c.fillText(f >= 1000 ? `${f / 1000}k` : String(f), gx, pB + 12);
    });

    // Grid: dB rows
    c.textAlign = 'right';
    [-12, -6, 0, 6, 12].forEach((db) => {
      const gy = dbToY(db);
      c.strokeStyle = db === 0 ? 'rgba(242,238,230,0.18)' : 'rgba(242,238,230,0.06)';
      c.beginPath();
      c.moveTo(pL, gy);
      c.lineTo(pR, gy);
      c.stroke();
      c.fillStyle = 'rgba(242,238,230,0.44)';
      c.fillText(db > 0 ? `+${db}` : String(db), pL - 5, gy + 3);
    });

    // Mid discrete detent ticks along 0 dB centerline
    const y0 = dbToY(0);
    KLANGQ_MID_FREQS.forEach((mf, i) => {
      const mx = freqToX(mf);
      c.fillStyle = i === midIdx ? '#d48c38' : 'rgba(242,238,230,0.28)';
      c.fillRect(mx - 1, y0 - (i === midIdx ? 5 : 3), 2, i === midIdx ? 10 : 6);
    });

    // Right axis Silk GR ticks
    c.textAlign = 'left';
    c.fillStyle = 'rgba(212,140,56,0.65)';
    c.fillText('0', pR + 4, pT + 4);
    c.fillText('-8', pR + 4, pB - 2);

    // Exact proportional-Q curve matching EqToys.cpp:72,134-142
    const midQ = lerp(0.75, 1.9, Math.abs(midDb) / 12);
    const strokeCol = mixHex('#8a939b', '#c69d5e', clamp(drive / 10, 0, 1));
    const samples = this._eqSamples;

    for (let i = 0; i < 96; i++) {
      const f = 20 * Math.pow(1000, i / 95);
      const lW = 1 / (1 + Math.pow(f / 110, 2));
      const hW = 1 / (1 + Math.pow(9500 / f, 1.8));
      const mDist = Math.log2(f / midHz);
      const mW = Math.exp(-mDist * mDist * midQ * 1.4);
      samples[i] = clamp(lowDb * lW + midDb * mW + highDb * hW, -16, 16);
    }

    // Dynamic Silk attenuation ribbon (pulls down around 6.4 kHz bell)
    if (silk > 0.01 && highDb > 1) {
      c.beginPath();
      for (let i = 0; i < 96; i++) {
        const f = 20 * Math.pow(1000, i / 95);
        const x = freqToX(f);
        const y = dbToY(samples[i]);
        if (i === 0) c.moveTo(x, y);
        else c.lineTo(x, y);
      }
      for (let i = 95; i >= 0; i--) {
        const f = 20 * Math.pow(1000, i / 95);
        const dSilk = Math.log2(f / 6400);
        const bell = Math.exp(-dSilk * dSilk * 1.8);
        const cut = silkGrDb > 0.05 ? silkGrDb * bell : silk * (highDb / 15) * 2.2 * bell;
        const x = freqToX(f);
        const y = dbToY(clamp(samples[i] - cut, -16, 16));
        c.lineTo(x, y);
      }
      c.closePath();
      c.fillStyle = silkGrDb > 0.05 ? 'rgba(217,140,56,0.34)' : 'rgba(217,140,56,0.14)';
      c.fill();
    }

    // Wide Air dashed Side curve (+3 dB high shelf)
    if (chMode === 3) {
      c.save();
      c.setLineDash([4, 3]);
      c.beginPath();
      for (let i = 0; i < 96; i++) {
        const f = 20 * Math.pow(1000, i / 95);
        const hW = 1 / (1 + Math.pow(9500 / f, 1.8));
        const x = freqToX(f);
        const y = dbToY(clamp(samples[i] + 3 * hW, -16, 16));
        if (i === 0) c.moveTo(x, y);
        else c.lineTo(x, y);
      }
      c.strokeStyle = 'rgba(242,238,230,0.42)';
      c.lineWidth = 1.3;
      c.stroke();
      c.restore();
    }

    // Main filled EQ curve
    c.beginPath();
    for (let i = 0; i < 96; i++) {
      const f = 20 * Math.pow(1000, i / 95);
      const x = freqToX(f);
      const y = dbToY(samples[i]);
      if (i === 0) c.moveTo(x, y);
      else c.lineTo(x, y);
    }
    this._drawPhosphorPath(c, strokeCol, 2.4);

    c.lineTo(pR, y0);
    c.lineTo(pL, y0);
    c.closePath();
    c.fillStyle = hexToRgba(strokeCol, 0.14);
    c.fill();

    // Channel mode pill
    this._drawPill(c, pL, plot.y + 1, KLANGQ_CHMODES[chMode], chMode > 0, '#c69d5e', () => {
      this._emitParam(6, (chMode + 1) % 4);
    });
    // Silk readout badge
    c.fillStyle = 'rgba(212,140,56,0.82)';
    c.font = `600 9px ${FONT_MONO}`;
    c.textAlign = 'right';
    c.fillText(`SILK ${Math.round(silk * 100)}%${silkGrDb > 0.05 ? ` (−${silkGrDb.toFixed(1)} dB)` : ''}`, pR, plot.y + 13);

    // Draggable handles: Low (0), Mid (1 Y / 2 X snap), High (3), and Silk bracket (7)
    const lx = freqToX(60);
    const ly = dbToY(lowDb);
    const mx = freqToX(midHz);
    const my = dbToY(midDb);
    const hx = freqToX(12000);
    const hy = dbToY(highDb);

    this._drawHandle(c, {
      id: 'kq-low', x: lx, y: ly, tag: 'LOW', color: '#8a939b',
      drag: (dx, dy, fine) => {
        const next = this._getP(0) - (dy / ph) * 32 * (fine ? 0.2 : 1);
        this._emitParam(0, next);
        return `LOW ${fmtSigned(this._getP(0), 1, 'dB')} @ 60 Hz`;
      },
      reset: () => this._emitParam(0, 0),
    });

    this._drawHandle(c, {
      id: 'kq-mid', x: mx, y: my, tag: 'MID', color: '#5f6e7a',
      onDown: () => { this._drag.accX = mx; },
      drag: (dx, dy, fine) => {
        const nextDb = this._getP(1) - (dy / ph) * 24 * (fine ? 0.2 : 1);
        this._emitParam(1, nextDb);
        if (!fine) {
          const base = this._drag ? this._drag.accX : mx;
          const acc = clamp(base + dx, freqToX(500), freqToX(8000));
          if (this._drag) this._drag.accX = acc;
          const targetHz = logFreq((acc - pL) / pw, 20, 20000);
          let bestIdx = 0;
          let bestDist = Infinity;
          for (let i = 0; i < KLANGQ_MID_FREQS.length; i++) {
            const d = Math.abs(Math.log2(targetHz / KLANGQ_MID_FREQS[i]));
            if (d < bestDist) { bestDist = d; bestIdx = i; }
          }
          if (bestIdx !== Math.round(this._getP(2))) this._emitParam(2, bestIdx);
        }
        return `MID ${fmtSigned(this._getP(1), 1, 'dB')} · ${KLANGQ_MID_LABELS[clamp(Math.round(this._getP(2)), 0, 5)]}`;
      },
      wheel: (dir) => {
        const next = clamp(Math.round(this._getP(2)) + dir, 0, 5);
        this._emitParam(2, next);
        return `MID FREQ ${KLANGQ_MID_LABELS[next]}`;
      },
      reset: () => { this._emitParam(1, 0); this._emitParam(2, 2); },
    });

    this._drawHandle(c, {
      id: 'kq-high', x: hx, y: hy, tag: 'AIR', color: '#b84238',
      drag: (dx, dy, fine) => {
        const next = this._getP(3) - (dy / ph) * 32 * (fine ? 0.2 : 1);
        this._emitParam(3, next);
        return `HIGH ${fmtSigned(this._getP(3), 1, 'dB')} · AIR`;
      },
      wheel: (dir, fine) => {
        const next = clamp(this._getP(7) + dir * (fine ? 0.02 : 0.06), 0, 1);
        this._emitParam(7, next);
        return `SILK ${Math.round(next * 100)}%`;
      },
      reset: () => this._emitParam(3, 0),
    });

    if (highDb > 1) {
      const sx = freqToX(6400);
      const syTop = dbToY(samples[Math.round(logPos(6400, 20, 20000) * 95)]);
      const syBot = clamp(syTop + silk * 46, pT + 8, pB - 4);
      c.strokeStyle = 'rgba(212,140,56,0.72)';
      c.lineWidth = 1.5;
      c.beginPath();
      c.moveTo(sx, syTop);
      c.lineTo(sx, syBot);
      c.stroke();
      this._drawHandle(c, {
        id: 'kq-silk', x: sx, y: syBot, r: 5, tag: 'SILK', color: '#d48c38',
        drag: (dx, dy, fine) => {
          const next = this._getP(7) + (dy / 56) * (fine ? 0.2 : 1);
          this._emitParam(7, next);
          return `DYNAMIC SILK ${Math.round(this._getP(7) * 100)}%`;
        },
        reset: () => this._emitParam(7, 0.35),
      });
    }
  }

  // ---------------------------------------------------------------------------
  // 2. NebulaBlender: 2D Gate→Reverse→Decay→Bloom morph pad (seafoam + amber)
  // ---------------------------------------------------------------------------

  _renderNebulaBlender(c, plot) {
    const pL = plot.x + 12;
    const pR = plot.x + plot.w - 12;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 26;
    const pw = Math.max(40, pR - pL);
    const ph = Math.max(40, pB - pT);

    const shape = clamp(this._getP(0), 0, 1);
    const timeSec = clamp(this._getP(1), 0.1, 20);
    const texture = clamp(this._getP(2), 0, 1);
    const evo = clamp(this._getP(3), -1, 1);
    const freeze = this._getP(5) >= 0.5;
    const tuned = clamp(Math.round(this._getP(7)), 0, 12);
    const orbit = clamp(this._getP(8), 0, 1);
    const pdMs = clamp(this._getP(9), 0, 250);
    const pdSync = this._getP(10) >= 0.5;
    const pdDiv = clamp(Math.round(this._getP(11)), 0, PRE_DIVISIONS.length - 1);
    const effPdMs = this._preDelayMs(pdDiv);
    const orbitPhase = this.smoothMeters[10] || 0;
    const col = this._effectiveAccent('#3e9b8f');
    const colBright = mixHex('#5cc2b3', '#e8a348', clamp((evo + 1) * 0.5, 0, 1) * 0.35);

    // Subtle polar/time graticule
    c.strokeStyle = 'rgba(92,194,179,0.09)';
    c.lineWidth = 1;
    for (let i = 0; i < 4; i++) {
      const gx = pL + NEBULA_POS[i] * pw;
      c.beginPath();
      c.moveTo(gx, pT);
      c.lineTo(gx, pB);
      c.stroke();
    }
    for (let r = 1; r <= 3; r++) {
      const gy = pT + (r / 4) * ph;
      c.beginPath();
      c.moveTo(pL, gy);
      c.lineTo(pR, gy);
      c.stroke();
    }

    // Ghost adjacent landmark silhouettes
    const mIdx = clamp(Math.floor(shape * 3), 0, 2);
    [mIdx, mIdx + 1].forEach((lm) => {
      c.beginPath();
      for (let i = 0; i < 48; i++) {
        const u = i / 47;
        const env = evalNebulaEnvelope(u, NEBULA_POS[lm]);
        const gx = pL + u * pw;
        const gy = pB - env * (ph - 8);
        if (i === 0) c.moveTo(gx, gy);
        else c.lineTo(gx, gy);
      }
      c.strokeStyle = 'rgba(92,194,179,0.16)';
      c.lineWidth = 1;
      c.stroke();
    });

    // Primary morph envelope + live texture ripple blended with vizCurve[32]
    const grad = c.createLinearGradient(0, pT, 0, pB);
    grad.addColorStop(0, hexToRgba(evo > 0.15 ? '#e8a348' : colBright, 0.38));
    grad.addColorStop(1, hexToRgba(col, 0.04));

    c.beginPath();
    c.moveTo(pL, pB);
    for (let i = 0; i < 64; i++) {
      const u = i / 63;
      const base = freeze ? 0.85 : evalNebulaEnvelope(u, shape);
      const rip = texture * 0.11 * Math.sin(u * 40 + this._animPhase * 4.2) * base;
      const vcIdx = Math.min(31, Math.floor(u * 31));
      const live = this._smoothPeak[2] > SILENCE_LIN * 2 ? lerp(base, this.smoothMeters[12 + vcIdx], 0.35) : base;
      const v = clamp(live + rip, 0, 1);
      c.lineTo(pL + u * pw, pB - v * (ph - 8));
    }
    c.lineTo(pR, pB);
    c.closePath();
    c.fillStyle = grad;
    c.fill();

    c.beginPath();
    for (let i = 0; i < 64; i++) {
      const u = i / 63;
      const base = freeze ? 0.85 : evalNebulaEnvelope(u, shape);
      const rip = texture * 0.11 * Math.sin(u * 40 + this._animPhase * 4.2) * base;
      const v = clamp(base + rip, 0, 1);
      const gx = pL + u * pw;
      const gy = pB - v * (ph - 8);
      if (i === 0) c.moveTo(gx, gy);
      else c.lineTo(gx, gy);
    }
    this._drawPhosphorPath(c, freeze ? '#e8a348' : colBright, 2.2);

    // Grain texture stipples (deterministic)
    if (texture > 0.08) {
      c.fillStyle = hexToRgba('#e8a348', 0.25 + texture * 0.35);
      const count = Math.floor(texture * 18);
      for (let i = 0; i < count; i++) {
        const u = ((i * 0.38196 + this._animPhase * 0.03) % 1);
        const env = evalNebulaEnvelope(u, shape);
        const sx = pL + u * pw;
        const sy = pB - env * (ph - 8) * (((i * 19) % 10) / 12 + 0.15);
        c.fillRect(sx, sy, 2, 2);
      }
    }

    // Top-right FREEZE toggle pill (draw first so readout clears its actual measured width)
    const freezeW = this._drawPill(c, pR, plot.y + 1, 'FREEZE', freeze, '#e8a348', () => {
      this._emitParam(5, freeze ? 0 : 1);
    }, 'right');

    // Top-left Pre-Delay / Sync pill
    const pdLabel = pdSync
      ? `PD ${PRE_DIVISIONS[pdDiv]} (${Math.round(effPdMs)}ms)`
      : (pdMs > 0.5 ? `PD ${Math.round(pdMs)}ms` : 'PD SYNC');
    const pdPillW = this._drawPill(c, pL, plot.y + 1, pdLabel, pdSync || pdMs > 0.5, '#3e9b8f', () => {
      this._emitParam(10, pdSync ? 0 : 1);
    });

    // Time ruler
    c.fillStyle = 'rgba(242,238,230,0.45)';
    c.font = `500 8.5px ${FONT_MONO}`;
    c.textAlign = 'right';
    c.fillText(`0 .. ${fmtSec(timeSec)}`, pR - freezeW - 10, plot.y + 13);

    if (tuned > 0) {
      c.textAlign = 'left';
      c.fillStyle = '#e8a348';
      c.fillText(`SWARM: ${NOTE_NAMES[(tuned - 1) % 12]}+5th`, pL + pdPillW + 8, plot.y + 13);
    }

    // Bottom shape snap pills
    let pillX = pL;
    NEBULA_LABELS.forEach((lbl, i) => {
      const target = NEBULA_POS[i];
      const active = Math.abs(shape - target) < 0.12;
      const pwUsed = this._drawPill(c, pillX, pB + 6, lbl, active, col, () => {
        this._emitParam(0, target);
      });
      pillX += pwUsed + 4;
    });

    // Bottom-right Binaural Orbit radar inset
    const orbR = 16;
    const orbX = pR - orbR - 2;
    const orbY = pB - orbR - 4;
    c.save();
    c.beginPath();
    c.arc(orbX, orbY, orbR, 0, TWO_PI);
    c.fillStyle = 'rgba(8,14,14,0.82)';
    c.fill();
    c.strokeStyle = 'rgba(92,194,179,0.34)';
    c.lineWidth = 1;
    c.stroke();
    c.beginPath();
    c.arc(orbX, orbY, orbR * Math.max(0.2, orbit * 0.8), 0, TWO_PI);
    c.strokeStyle = 'rgba(232,163,72,0.28)';
    c.stroke();
    const oa = orbitPhase * TWO_PI + this._animPhase * orbit * 0.5;
    const odx = orbX + Math.cos(oa) * orbR * 0.72 * Math.max(0.15, orbit);
    const ody = orbY + Math.sin(oa) * orbR * 0.72 * Math.max(0.15, orbit);
    c.beginPath();
    c.arc(odx, ody, 3, 0, TWO_PI);
    c.fillStyle = '#e8a348';
    c.fill();
    c.fillStyle = 'rgba(242,238,230,0.45)';
    c.font = `600 7.5px ${FONT_MONO}`;
    c.textAlign = 'center';
    c.fillText('ORBIT', orbX, orbY + orbR + 10);
    c.restore();

    // Primary 2D morph puck (Shape X x Time Y)
    const timeNorm = toNorm(timeSec, 0.1, 20, 0.4);
    const hx = pL + shape * pw;
    const hy = pB - timeNorm * ph;

    // Crosshair lines
    c.strokeStyle = 'rgba(232,163,72,0.24)';
    c.lineWidth = 1;
    c.beginPath();
    c.moveTo(hx, pT); c.lineTo(hx, pB);
    c.moveTo(pL, hy); c.lineTo(pR, hy);
    c.stroke();

    this._drawHandle(c, {
      id: 'nb-morph', x: hx, y: hy, r: 7, color: '#e8a348',
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const nShape = clamp(this._getP(0) + (dx / pw) * s, 0, 1);
        const curTimeN = toNorm(this._getP(1), 0.1, 20, 0.4);
        const nTime = fromNorm(clamp(curTimeN - (dy / ph) * s, 0, 1), 0.1, 20, 0.4);
        this._emitParam(0, nShape);
        this._emitParam(1, nTime);
        const nearest = NEBULA_LABELS[clamp(Math.round(nShape * 3), 0, 3)];
        return `${nearest} · ${fmtSec(nTime)}`;
      },
      wheel: (dir, fine) => {
        if (this._getP(10) >= 0.5) {
          const nDiv = clamp(Math.round(this._getP(11)) + dir, 0, PRE_DIVISIONS.length - 1);
          this._emitParam(11, nDiv);
          return `PRE-DELAY ${PRE_DIVISIONS[nDiv]} (${Math.round(this._preDelayMs(nDiv))} ms)`;
        }
        const nextPd = clamp(this._getP(9) + dir * (fine ? 5 : 15), 0, 250);
        this._emitParam(9, nextPd);
        return `PRE-DELAY ${Math.round(nextPd)} ms`;
      },
      reset: () => { this._emitParam(0, 0.33); this._emitParam(1, 2.2); },
    });

    // Click-anywhere drag target on pad
    this._handles.push({
      id: 'nb-pad', x: pL + pw * 0.5, y: pT + ph * 0.5, isPad: true,
      rect: { x: pL, y: pT, w: pw, h: ph },
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const nShape = clamp(this._getP(0) + (dx / pw) * s, 0, 1);
        const curTimeN = toNorm(this._getP(1), 0.1, 20, 0.4);
        const nTime = fromNorm(clamp(curTimeN - (dy / ph) * s, 0, 1), 0.1, 20, 0.4);
        this._emitParam(0, nShape);
        this._emitParam(1, nTime);
        return `${NEBULA_LABELS[clamp(Math.round(nShape * 3), 0, 3)]} · ${fmtSec(nTime)}`;
      },
      onDown: (px, py) => {
        if (Math.hypot(px - orbX, py - orbY) <= orbR + 4) {
          this._drag.id = 'nb-orbit';
          return;
        }
        const nShape = clamp((px - pL) / pw, 0, 1);
        const nTime = fromNorm(clamp(1 - (py - pT) / ph, 0, 1), 0.1, 20, 0.4);
        this._emitParam(0, nShape);
        this._emitParam(1, nTime);
      },
      wheel: (dir, fine) => {
        const next = clamp(this._getP(2) + dir * (fine ? 0.02 : 0.06), 0, 1);
        this._emitParam(2, next);
        return `TEXTURE ${Math.round(next * 100)}%`;
      },
      reset: () => { this._emitParam(0, 0.33); this._emitParam(1, 2.2); },
    });
  }

  // ---------------------------------------------------------------------------
  // 3. Saturation Family: Guillotine / GlowTube / PocketGlow / Gremlin(Deluxe)
  // ---------------------------------------------------------------------------

  _renderSaturation(c, plot, slug) {
    const isGremlin = slug === 'gremlin' || slug === 'gremlindeluxe';
    const isGuill = slug === 'guillotine';
    const hasSideStrip = plot.w >= 260;
    const stripW = hasSideStrip ? Math.min(118, plot.w * 0.3) : 0;
    const scopeW = plot.w - (hasSideStrip ? stripW + 14 : 0);
    const pL = plot.x + 12;
    const pT = plot.y + 22;
    const pB = plot.y + plot.h - 24;
    const pw = Math.max(60, scopeW - 20);
    const ph = Math.max(40, pB - pT);
    const pR = pL + pw;
    const grDb = this._smoothGr;

    let accent = this._effectiveAccent();
    let curveVal = (x) => x;
    let hx = pL + pw * 0.5;
    let hy = pT + ph * 0.5;
    let primaryIdx = 0;
    let secondaryIdx = 1;
    let primaryName = 'DRIVE';
    let secondaryName = 'TONE';
    let punish = false;

    if (isGuill) {
      const style = clamp(Math.round(this._getP(0)), 0, 4);
      const drive = this._getP(1);
      punish = this._getP(2) >= 0.5;
      const tone = this._getP(5);
      const morph = this._getP(11);
      const modelPos = clamp(style + morph, 0, 4);
      accent = mixHex('#6f7276', GUILLOTINE_TINTS[style], 0.35 + 0.65 * this._getMixFactor());
      const g = dbToGain(drive * 2.7 + (punish ? 18 : 0)) * 0.65;
      curveVal = (x) => evalMorphedCircuit(x * g, modelPos);
      primaryIdx = 1;
      secondaryIdx = 5;
      hx = pL + ((tone + 1) * 0.5) * pw;
      hy = pB - (drive / 10) * ph;

      // Interlocked circuit indicator pills along top
      let px = pL;
      GUILLOTINE_MODELS.forEach((lbl, i) => {
        const used = this._drawPill(c, px, plot.y + 1, `${lbl}`, i === style, GUILLOTINE_TINTS[i], () => {
          this._emitParam(0, i);
        });
        px += used + 3;
      });
      this._drawPill(c, pR, plot.y + 1, 'CHOP', punish, '#d94a3a', () => {
        this._emitParam(2, punish ? 0 : 1);
      }, 'right');
      // Circuit subtitle
      c.fillStyle = 'rgba(242,238,230,0.45)';
      c.font = `500 8px ${FONT_MONO}`;
      c.textAlign = 'left';
      c.fillText(`${GUILLOTINE_SUBS[style]} · MORPH ${fmtSigned(morph, 2)}`, pL, pB + 14);
    } else if (slug === 'glowtube') {
      const inp = this._getP(0);
      const bias = this._getP(8);
      primaryIdx = 0; secondaryIdx = 8; primaryName = 'INPUT'; secondaryName = 'BIAS';
      const b = bias * 0.28;
      const g = 1 + inp * 0.22;
      curveVal = (x) => fastTanh(x * g + b) - fastTanh(b);
      hx = pL + bias * pw;
      hy = pB - (inp / 10) * ph;
      c.fillStyle = 'rgba(242,238,230,0.5)';
      c.font = `600 8.5px ${FONT_MONO}`;
      c.textAlign = 'left';
      c.fillText(`TRIODE SAG ${(this.smoothMeters[10] * 100).toFixed(0)}% · BIAS ${Math.round(bias * 100)}%`, pL, plot.y + 13);
    } else if (slug === 'pocketglow') {
      const heat = this._getP(0);
      const hotBias = this._getP(2) >= 0.5;
      const air = this._getP(4);
      primaryIdx = 0; secondaryIdx = 4; primaryName = 'HEAT'; secondaryName = 'AIR';
      const off = hotBias ? 0.22 : 0.08;
      curveVal = (x) => fastTanh(x * (1 + heat * 0.22) + off) - fastTanh(off);
      hx = pL + air * pw;
      hy = pB - (heat / 10) * ph;
      this._drawPill(c, pR, plot.y + 1, 'HOT BIAS', hotBias, '#e28e36', () => {
        this._emitParam(2, hotBias ? 0 : 1);
      }, 'right');
    } else {
      const crush = this._getP(0);
      const crunch = this._getP(1);
      primaryIdx = 0; secondaryIdx = 1; primaryName = 'CRUSH'; secondaryName = 'CRUNCH';
      const thresh = lerp(0.55, 0.04, crush * 0.1);
      const makeup = 1 + crush * 0.22;
      const cDrive = dbToGain(crunch * 2.2);
      const ratio = lerp(2, 20, crush * 0.1);
      curveVal = (x) => {
        const ax = Math.max(0, x);
        let y = ax;
        if (ax > thresh && crush > 0.05) y = thresh * Math.pow(ax / thresh, 1 / ratio);
        return clamp(fastTanh(y * makeup * cDrive * 0.85), 0, 1);
      };
      hx = pL + (crunch / 10) * pw;
      hy = pB - (crush / 10) * ph;
      const fastIdx = slug === 'gremlindeluxe' ? 2 : 4;
      const fast = this._getP(fastIdx) >= 0.5;
      this._drawPill(c, pR, plot.y + 1, fast ? 'FAST REL' : 'SLOW REL', fast, '#c83e3b', () => {
        this._emitParam(fastIdx, fast ? 0 : 1);
      }, 'right');
      c.fillStyle = 'rgba(242,238,230,0.45)';
      c.font = `500 8px ${FONT_MONO}`;
      c.textAlign = 'left';
      c.fillText(`GATE ${Math.round((this.smoothMeters[11] || 1) * 100)}% · RATIO ${ratio.toFixed(1)}:1`, pL, pB + 14);
    }

    // Background grid
    c.strokeStyle = 'rgba(242,238,230,0.06)';
    c.lineWidth = 1;
    for (let i = 1; i < 4; i++) {
      const gx = pL + (i / 4) * pw;
      const gy = pT + (i / 4) * ph;
      c.beginPath(); c.moveTo(gx, pT); c.lineTo(gx, pB); c.stroke();
      c.beginPath(); c.moveTo(pL, gy); c.lineTo(pR, gy); c.stroke();
    }

    // 1:1 linear diagonal reference
    c.save();
    c.setLineDash([4, 4]);
    c.strokeStyle = 'rgba(242,238,230,0.22)';
    c.beginPath();
    c.moveTo(pL, pB);
    c.lineTo(pR, pT);
    c.stroke();
    c.restore();

    // Transfer curve points + warm harmonic glow (zero neon box-shadow)
    const glowAlpha = clamp(0.08 + (grDb / 20) * 0.28 + (punish ? 0.14 : 0), 0.08, 0.42);
    const drawCurvePath = () => {
      c.beginPath();
      for (let i = 0; i < 64; i++) {
        const u = i / 63;
        const x = isGremlin ? u : u * 2 - 1;
        const y = curveVal(x);
        const cx = pL + u * pw;
        const cy = isGremlin ? pB - y * ph : pB - (0.5 + 0.46 * y) * ph;
        if (i === 0) c.moveTo(cx, cy);
        else c.lineTo(cx, cy);
      }
    };

    // Warm inner bloom stroke
    drawCurvePath();
    c.strokeStyle = hexToRgba(punish ? '#e85a34' : accent, glowAlpha);
    c.lineWidth = 5 + clamp(grDb / 24, 0, 1) * 7;
    c.lineCap = 'round';
    c.stroke();

    // Crisp primary curve
    drawCurvePath();
    c.strokeStyle = punish ? '#f59f58' : accent;
    c.lineWidth = 2.3;
    c.stroke();

    // Live peak excursion dot + comet trail
    const inPk = clamp(Math.max(this._smoothPeak[0], this._smoothPeak[1]), 0, 1);
    if (inPk > SILENCE_LIN * 2) {
      const eu = isGremlin ? inPk : 0.5 + inPk * 0.5;
      const ey = curveVal(isGremlin ? inPk : inPk);
      const ex = pL + eu * pw;
      const ecy = isGremlin ? pB - ey * ph : pB - (0.5 + 0.46 * ey) * ph;
      const slot = this._satTrail[this._satTrailIdx];
      slot.x = ex;
      slot.y = ecy;
      this._satTrailIdx = (this._satTrailIdx + 1) % this._satTrail.length;
      for (let i = 0; i < this._satTrail.length; i++) {
        const idx = (this._satTrailIdx + i) % this._satTrail.length;
        const pt = this._satTrail[idx];
        if (pt.x <= 0) continue;
        c.beginPath();
        c.arc(pt.x, pt.y, 1.5 + i * 0.55, 0, TWO_PI);
        c.fillStyle = hexToRgba('#f2eee6', (i + 1) / this._satTrail.length * 0.65);
        c.fill();
      }
    }

    // Draggable handle (Y = Drive/Input/Heat/Crush, X = Tone/Bias/Air/Crunch)
    this._drawHandle(c, {
      id: 'sat-main', x: hx, y: hy, r: 7, color: accent,
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const spY = this._paramSpec(primaryIdx);
        const spX = this._paramSpec(secondaryIdx);
        const ny = clamp(this._getP(primaryIdx) - (dy / ph) * (spY.max - spY.min) * s, spY.min, spY.max);
        const nx = clamp(this._getP(secondaryIdx) + (dx / pw) * (spX.max - spX.min) * s, spX.min, spX.max);
        this._emitParam(primaryIdx, ny);
        this._emitParam(secondaryIdx, nx);
        const xStr = spX.min < 0 ? `${fmtSigned(nx * 100, 0)}%` : spX.max > 1 ? nx.toFixed(1) : `${Math.round(nx * 100)}%`;
        return `${primaryName} ${ny.toFixed(1)} · ${secondaryName} ${xStr}`;
      },
      reset: () => {
        this._emitParam(primaryIdx, this._paramSpec(primaryIdx).def);
        this._emitParam(secondaryIdx, this._paramSpec(secondaryIdx).def);
      },
    });

    // Right side Harmonic / GR telemetry strip
    if (hasSideStrip) {
      const sx = pR + 14;
      const sw = stripW - 8;
      const sy = pT;
      const sh = ph;
      c.fillStyle = 'rgba(0,0,0,0.34)';
      c.fillRect(sx, sy, sw, sh);
      c.strokeStyle = 'rgba(242,238,230,0.08)';
      c.strokeRect(sx + 0.5, sy + 0.5, sw - 1, sh - 1);

      // Even vs Odd harmonic balance estimated from transfer asymmetry
      const yPos = Math.abs(curveVal(0.65));
      const yNeg = Math.abs(curveVal(-0.65));
      const asym = isGremlin ? 0.35 : clamp(Math.abs(yPos - yNeg) * 4.5, 0.1, 0.9);
      const odd = clamp(1 - asym * 0.65, 0.15, 0.95);
      const barH = Math.max(24, sh - 46);
      const bw = Math.min(18, (sw - 28) / 3);
      c.fillStyle = '#d48c38';
      c.fillRect(sx + 10, sy + 20 + barH * (1 - asym), bw, barH * asym);
      c.fillStyle = accent;
      c.fillRect(sx + 16 + bw, sy + 20 + barH * (1 - odd), bw, barH * odd);

      // GR top-down mini ladder
      const grNorm = clamp(grDb / 24, 0, 1);
      const grX = sx + sw - 16;
      for (let i = 0; i < 10; i++) {
        const lit = grNorm >= (i + 0.5) / 10;
        const gy = sy + 20 + (i / 10) * barH;
        c.fillStyle = lit ? (i > 7 ? '#d94236' : '#e5a93b') : 'rgba(255,255,255,0.06)';
        c.fillRect(grX, gy, 8, Math.max(2, barH / 10 - 2));
      }

      c.fillStyle = 'rgba(242,238,230,0.52)';
      c.font = `600 7.5px ${FONT_MONO}`;
      c.textAlign = 'center';
      c.fillText('2ND', sx + 10 + bw * 0.5, sy + 20 + barH + 10);
      c.fillText('3RD', sx + 16 + bw * 1.5, sy + 20 + barH + 10);
      c.fillText('GR', grX + 4, sy + 20 + barH + 10);
      c.fillStyle = '#f2eee6';
      c.fillText(`${grDb.toFixed(1)} dB`, sx + sw * 0.5, sy + 12);
    }
  }

  // ---------------------------------------------------------------------------
  // 4. EchoKid / EchoKid Jr.: Rhythm echo tap timeline + beat grid + wobble/duck
  // ---------------------------------------------------------------------------

  _renderEchoTimeline(c, plot, slug) {
    const isFull = slug === 'echokid';
    const pL = plot.x + 14;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 24;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);
    const midY = pT + ph * 0.5;

    const mode = isFull ? clamp(Math.round(this._getP(0)), 0, 3) : clamp(Math.round(this._getP(6)), 0, 2);
    const timeMs = clamp(this._getP(1), 10, 2000);
    const sync = this._getP(2) >= 0.5;
    const divIdx = clamp(Math.round(this._getP(3)), 0, 13);
    const fb = clamp(this._getP(4), 0, 1.05);
    const groove = isFull ? this._getP(6) : 0;
    const feel = isFull ? this._getP(7) : 0;
    const wobble = isFull ? this._getP(12) : this._getP(7) * 0.6;
    const duckAmt = isFull ? this._getP(14) : this._getP(9);
    const hold = !isFull && this._getP(10) >= 0.5;

    const effTimeMs = sync ? DIV_BEATS[divIdx] * (60000 / this.bpm) : timeMs;
    const windowMs = Math.max(1200, effTimeMs * 5.2);
    const tToX = (ms) => pL + clamp(ms / windowMs, 0, 1) * pw;
    const col = this._effectiveAccent('#7fa36e');
    const wobPhase = this.smoothMeters[10] || 0;
    const duckDepth = clamp(this.smoothMeters[11] || 0, 0, 1);

    // Beat grid lines
    const beatMs = 60000 / this.bpm;
    c.strokeStyle = 'rgba(127,163,110,0.09)';
    c.lineWidth = 1;
    c.font = `500 8px ${FONT_MONO}`;
    c.textAlign = 'center';
    for (let b = 0; b * beatMs <= windowMs && b <= 24; b++) {
      const bx = tToX(b * beatMs);
      c.beginPath();
      c.moveTo(bx, pT);
      c.lineTo(bx, pB);
      c.stroke();
      if (b % 2 === 0) {
        c.fillStyle = 'rgba(242,238,230,0.38)';
        c.fillText(`${Math.round(b * beatMs)}ms`, bx, pB + 12);
      }
    }

    // Centerline (L above, R below for Ping-Pong/Dual)
    const isStereo = isFull ? (mode === 1 || mode === 2 || mode === 3) : (mode === 2);
    c.strokeStyle = 'rgba(242,238,230,0.18)';
    c.beginPath();
    c.moveTo(pL, isStereo ? midY : pB);
    c.lineTo(pR, isStereo ? midY : pB);
    c.stroke();

    // Auto-duck envelope curtain dipping down from top
    if (duckAmt > 0.02) {
      const dip = duckDepth * (ph * 0.42);
      c.fillStyle = `rgba(227,167,59,${0.08 + duckDepth * 0.16})`;
      c.fillRect(pL, pT, pw, Math.max(4, dip));
      c.strokeStyle = 'rgba(227,167,59,0.55)';
      c.beginPath();
      c.moveTo(pL, pT + dip);
      c.lineTo(pR, pT + dip);
      c.stroke();
    }

    // Wobble playhead sweep line
    const playX = pL + ((wobPhase + (this._reducedMotion ? 0 : this._animPhase * 0.15)) % 1) * pw;
    c.strokeStyle = hexToRgba(col, 0.25);
    c.beginPath();
    c.moveTo(playX, pT);
    c.lineTo(playX, pB);
    c.stroke();

    // Draw 6 exponentially decaying echo stems
    const feelScale = 1 + feel * 0.06;
    const effFb = hold ? 1.0 : fb;
    const runaway = effFb > 0.94;
    let tap1X = tToX(effTimeMs * feelScale);
    let tap1Y = (isStereo ? midY : pB) - clamp(effFb, 0, 1) * (isStereo ? ph * 0.44 : ph * 0.88);
    for (let k = 1; k <= 6; k++) {
      const wobbleShift = Math.sin(TWO_PI * (wobPhase + k * 0.17)) * wobble * 4.5;
      const amp = Math.pow(clamp(effFb, 0.08, 1.0), k - 1);
      const tL = effTimeMs * k * feelScale;
      const xL = tToX(tL) + wobbleShift;
      const stemCol = runaway ? '#e3a73b' : mixHex(col, '#7c6f59', (k - 1) / 7);
      const baseLine = isStereo ? midY : pB;
      const hL = amp * (isStereo ? ph * 0.44 : ph * 0.88);

      c.strokeStyle = stemCol;
      c.lineWidth = k === 1 ? 3 : 2;
      c.beginPath();
      c.moveTo(xL, baseLine);
      c.lineTo(xL, baseLine - hL);
      c.stroke();
      c.fillStyle = stemCol;
      c.beginPath();
      c.arc(xL, baseLine - hL, k === 1 ? 3.5 : 2.3, 0, TWO_PI);
      c.fill();

      if (isStereo) {
        const rOff = isFull && mode === 1 ? (1.333 + groove * 0.16) : (1 + groove * 0.14);
        const xR = tToX(effTimeMs * (k - 0.5 * (mode === 2 ? 0 : 0.25)) * rOff * feelScale) - wobbleShift;
        const hR = amp * ph * 0.42;
        c.strokeStyle = hexToRgba('#e3a73b', 0.82 - k * 0.08);
        c.beginPath();
        c.moveTo(xR, midY);
        c.lineTo(xR, midY + hR);
        c.stroke();
        c.fillStyle = hexToRgba('#e3a73b', 0.85 - k * 0.08);
        c.beginPath();
        c.arc(xR, midY + hR, 2.2, 0, TWO_PI);
        c.fill();
      }
    }

    // Mode & SYNC pills
    const modeLbl = isFull ? ECHO_MODES[mode] : ['NORM', 'WIDE', 'PING-PONG'][mode];
    let px = pL;
    px += this._drawPill(c, px, plot.y + 1, modeLbl, true, col, () => {
      this._emitParam(isFull ? 0 : 6, (mode + 1) % (isFull ? 4 : 3));
    }) + 4;
    this._drawPill(c, px, plot.y + 1, sync ? `SYNC ${DIVISIONS[divIdx]}` : `${fmtMs(timeMs)}`, sync, '#d48c38', () => {
      this._emitParam(2, sync ? 0 : 1);
    });
    if (!isFull) {
      this._drawPill(c, pR, plot.y + 1, 'DUB HOLD', hold, '#e3a73b', () => {
        this._emitParam(10, hold ? 0 : 1);
      }, 'right');
    } else if (runaway) {
      c.fillStyle = '#e3a73b';
      c.font = `700 8.5px ${FONT_MONO}`;
      c.textAlign = 'right';
      c.fillText('RUNAWAY FEEDBACK', pR, plot.y + 13);
    }

    // Primary draggable Tap 1 handle
    this._drawHandle(c, {
      id: 'echo-tap1', x: tap1X, y: tap1Y, r: 7, color: runaway ? '#e3a73b' : col, tag: sync ? DIVISIONS[divIdx] : 'TAP',
      onDown: () => { this._drag.accX = tap1X; },
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const maxFb = isFull ? 1.05 : 0.98;
        const span = isStereo ? ph * 0.44 : ph * 0.88;
        const nextFb = clamp(this._getP(4) - (dy / span) * s, 0, maxFb);
        this._emitParam(4, nextFb);
        if (this._getP(2) >= 0.5) {
          if (this._drag) {
            this._drag.accX = clamp(this._drag.accX + dx * (fine ? 0.35 : 1), pL, pR);
            const ms = ((this._drag.accX - pL) / pw) * windowMs;
            let best = 0;
            let dist = Infinity;
            for (let i = 0; i < DIV_BEATS.length; i++) {
              const d = Math.abs(DIV_BEATS[i] * beatMs - ms);
              if (d < dist) { dist = d; best = i; }
            }
            if (best !== Math.round(this._getP(3))) this._emitParam(3, best);
            return `${DIVISIONS[best]} · FB ${Math.round(nextFb * 100)}%`;
          }
          const stepDiv = dx > 0 ? 1 : dx < 0 ? -1 : 0;
          const best = clamp(Math.round(this._getP(3)) + stepDiv, 0, DIV_BEATS.length - 1);
          this._emitParam(3, best);
          return `${DIVISIONS[best]} · FB ${Math.round(nextFb * 100)}%`;
        }
        const curN = toNorm(this._getP(1), 10, 2000, 0.45);
        const nextMs = fromNorm(clamp(curN + (dx / pw) * s, 0, 1), 10, 2000, 0.45);
        this._emitParam(1, nextMs);
        return `${fmtMs(nextMs)} · FB ${Math.round(nextFb * 100)}%`;
      },
      reset: () => {
        this._emitParam(1, this._paramSpec(1).def);
        this._emitParam(4, this._paramSpec(4).def);
      },
    });
  }

  // ---------------------------------------------------------------------------
  // 5. TimeWarp 93 / PocketTap: Dual A/B taps, clock multiply, VCO & Freeze
  // ---------------------------------------------------------------------------

  _renderTimeWarp(c, plot, slug) {
    const isFull = slug === 'timewarp93';
    const pL = plot.x + 14;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 24;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);
    const midY = pT + ph * 0.5;

    const dA = clamp(this._getP(0), 20, 1024);
    const dB = isFull ? clamp(this._getP(1), 20, 1024) : dA * 1.125;
    const multIdx = clamp(Math.round(this._getP(isFull ? 2 : 3)), 0, 3);
    const mult = 1 << multIdx;
    const fb = clamp(this._getP(isFull ? 4 : 1), 0, 1.08);
    const freeze = this._getP(isFull ? 9 : 4) >= 0.5 || (this.smoothMeters[11] || 0) >= 0.5;
    const vco = this.smoothMeters[10] || 0;
    const grit = isFull ? this._getP(12) : 0.25;
    const col = this._effectiveAccent('#4e8e9e');

    // Stair-step retro digital wave background
    c.beginPath();
    const steps = grit > 0.35 ? 20 : 48;
    let prevWy = pT;
    for (let i = 0; i <= steps; i++) {
      const u = i / steps;
      const wave = freeze
        ? 0.5 + 0.36 * Math.sin(u * 25 + this._animPhase * 4)
        : 0.5 + 0.34 * Math.sin(TWO_PI * (u * 2.5 + vco)) * (1 - u * 0.35);
      const wx = pL + u * pw;
      const wy = pT + (1 - wave) * ph;
      if (i === 0) c.moveTo(wx, wy);
      else if (grit > 0.35) { c.lineTo(wx, prevWy); c.lineTo(wx, wy); }
      else c.lineTo(wx, wy);
      prevWy = wy;
    }
    c.strokeStyle = freeze ? 'rgba(227,167,59,0.55)' : hexToRgba(col, 0.36);
    c.lineWidth = 1.6;
    c.stroke();

    // Divider lanes
    c.strokeStyle = 'rgba(242,238,230,0.16)';
    c.beginPath(); c.moveTo(pL, midY); c.lineTo(pR, midY); c.stroke();

    const maxMs = 1024;
    const ax = pL + ((dA - 20) / (maxMs - 20)) * pw;
    const ay = midY - clamp(fb / 1.08, 0, 1) * (ph * 0.44);
    const bx = pL + ((dB - 20) / (maxMs - 20)) * pw;
    const by = midY + clamp(fb / 1.08, 0, 1) * (ph * 0.44);

    // Stem A
    c.strokeStyle = col;
    c.lineWidth = 3;
    c.beginPath(); c.moveTo(ax, midY); c.lineTo(ax, ay); c.stroke();
    // Stem B
    if (isFull) {
      c.strokeStyle = '#d47238';
      c.beginPath(); c.moveTo(bx, midY); c.lineTo(bx, by); c.stroke();
    }

    // Multiply selector pills
    let px = pL;
    MULT_LABELS.forEach((lbl, i) => {
      px += this._drawPill(c, px, plot.y + 1, lbl, i === multIdx, col, () => {
        this._emitParam(isFull ? 2 : 3, i);
      }) + 3;
    });
    // Freeze toggle pill
    this._drawPill(c, pR, plot.y + 1, freeze ? 'FROZEN' : 'FREEZE', freeze, '#e3a73b', () => {
      this._emitParam(isFull ? 9 : 4, freeze ? 0 : 1);
    }, 'right');

    // Bottom numeric readout
    c.fillStyle = '#f2eee6';
    c.font = `600 8.5px ${FONT_MONO}`;
    c.textAlign = 'left';
    c.fillText(isFull ? `A ${Math.round(dA * mult)} ms · B ${Math.round(dB * mult)} ms` : `${Math.round(dA * mult)} ms (×${mult})`, pL, pB + 14);

    this._drawHandle(c, {
      id: 'tw-a', x: ax, y: ay, r: 7, color: col, tag: isFull ? 'A' : 'TIME',
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const nA = clamp(this._getP(0) + (dx / pw) * 1004 * s, 20, 1024);
        const fbIdx = isFull ? 4 : 1;
        const nFb = clamp(this._getP(fbIdx) - (dy / (ph * 0.44)) * 1.08 * s, 0, isFull ? 1.08 : 1.05);
        this._emitParam(0, nA);
        this._emitParam(fbIdx, nFb);
        return `${Math.round(nA * mult)} ms · FB ${Math.round(nFb * 100)}%`;
      },
      reset: () => { this._emitParam(0, this._paramSpec(0).def); this._emitParam(isFull ? 4 : 1, this._paramSpec(isFull ? 4 : 1).def); },
    });

    if (isFull) {
      this._drawHandle(c, {
        id: 'tw-b', x: bx, y: by, r: 6.5, color: '#d47238', tag: 'B',
        drag: (dx, dy, fine) => {
          const s = fine ? 0.2 : 1;
          const nB = clamp(this._getP(1) + (dx / pw) * 1004 * s, 20, 1024);
          const nFb = clamp(this._getP(4) + (dy / (ph * 0.44)) * 1.08 * s, 0, 1.08);
          this._emitParam(1, nB);
          this._emitParam(4, nFb);
          return `TAP B ${Math.round(nB * mult)} ms · FB ${Math.round(nFb * 100)}%`;
        },
        reset: () => { this._emitParam(1, 384); this._emitParam(4, 0.55); },
      });
    }
  }

  // ---------------------------------------------------------------------------
  // 6. PrismGrain: Zero-GC 24-particle stereo grain cloud (Pitch 0 x Delay 2)
  // ---------------------------------------------------------------------------

  _renderPrismGrain(c, plot) {
    const pL = plot.x + 30;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 22;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);

    const pitchCt = clamp(this._getP(0), -2400, 2400);
    const spliceMs = clamp(this._getP(1), 25, 700);
    const delayMs = clamp(this._getP(2), 0, 1500);
    const rev = this._getP(4) >= 0.5;
    const cloud = clamp(Math.round(this._getP(9)), 0, 5);
    const scatter = clamp(this._getP(10), 0, 1);
    const phaseA = this.smoothMeters[10] || 0;
    const col = this._effectiveAccent('#c99b3b');

    // Octave/5th pitch guide lines
    c.strokeStyle = 'rgba(201,155,59,0.09)';
    c.lineWidth = 1;
    c.font = `500 8px ${FONT_MONO}`;
    c.textAlign = 'right';
    [-1200, 0, 700, 1200, 2400].forEach((ct) => {
      const gy = pB - ((ct + 2400) / 4800) * ph;
      c.beginPath(); c.moveTo(pL, gy); c.lineTo(pR, gy); c.stroke();
      c.fillStyle = ct === 0 ? 'rgba(242,238,230,0.6)' : 'rgba(242,238,230,0.38)';
      c.fillText(`${ct > 0 ? '+' : ''}${ct / 100}st`, pL - 4, gy + 3);
    });

    const delNorm = toNorm(delayMs, 0, 1500, 0.5);
    const hx = pL + delNorm * pw;
    const hy = pB - ((pitchCt + 2400) / 4800) * ph;
    const pitch2Ct = clamp(pitchCt + PRISM_INTERVALS[cloud] * 100, -2400, 2400);
    const hy2 = pB - ((pitch2Ct + 2400) / 4800) * ph;

    // Zero-GC 24-particle stereo grain pool
    const capLen = lerp(8, 30, (spliceMs - 25) / 675);
    const liveAmp = clamp(0.32 + this._smoothPeak[2] * 1.1, 0.32, 1.0);
    const dir = rev ? -1 : 1;
    for (let i = 0; i < this._grains.length; i++) {
      const g = this._grains[i];
      const u = (g.phaseOff + phaseA + this._animPhase * (0.28 + g.seed * 0.25)) % 1;
      const hann = Math.sin(Math.PI * u);
      const isB = g.voiceB && cloud > 0;
      const baseY = isB ? hy2 : hy;
      const spreadX = (g.pan * scatter * 0.34 + (u - 0.5) * 0.16 * dir) * pw;
      const gx = clamp(hx + spreadX, pL + 6, pR - 6);
      const gy = clamp(baseY + (g.seed - 0.5) * (isB ? 16 : 12), pT + 4, pB - 4);
      const len = capLen * (0.65 + 0.5 * hann);

      c.fillStyle = isB
        ? hexToRgba('#f2eee6', hann * 0.42 * liveAmp)
        : hexToRgba(col, hann * 0.72 * liveAmp);
      c.fillRect(gx - len * 0.5, gy - 2, len, 4);
    }

    // Harmonic cloud badges + Reverse pill
    let px = pL;
    PRISM_CLOUDS.forEach((lbl, i) => {
      px += this._drawPill(c, px, plot.y + 1, lbl, i === cloud, col, () => {
        this._emitParam(9, i);
      }) + 3;
    });
    this._drawPill(c, pR, plot.y + 1, rev ? '\u2190 REV' : 'FWD \u2192', rev, '#e3a73b', () => {
      this._emitParam(4, rev ? 0 : 1);
    }, 'right');

    c.fillStyle = 'rgba(242,238,230,0.45)';
    c.font = `500 8px ${FONT_MONO}`;
    c.textAlign = 'center';
    c.fillText(`DELAY ${fmtMs(delayMs)} · SPLICE ${Math.round(spliceMs)} ms · SCAT ${Math.round(scatter * 100)}%`, pL + pw * 0.5, pB + 13);

    this._drawHandle(c, {
      id: 'pg-main', x: hx, y: hy, r: 7, color: col, tag: `${(pitchCt / 100).toFixed(0)}st`,
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const curDN = toNorm(this._getP(2), 0, 1500, 0.5);
        const nDelay = fromNorm(clamp(curDN + (dx / pw) * s, 0, 1), 0, 1500, 0.5);
        let nPitch = clamp(this._getP(0) - (dy / ph) * 4800 * s, -2400, 2400);
        if (!fine) {
          const snapped = Math.round(nPitch / 100) * 100;
          if (Math.abs(nPitch - snapped) < 42) nPitch = snapped;
        }
        this._emitParam(0, nPitch);
        this._emitParam(2, nDelay);
        return `PITCH ${fmtSigned(nPitch / 100, 1, 'st')} · DELAY ${fmtMs(nDelay)}`;
      },
      wheel: (dir, fine) => {
        const n = clamp(this._getP(1) + dir * (fine ? 8 : 30), 25, 700);
        this._emitParam(1, n);
        return `SPLICE ${Math.round(n)} ms`;
      },
      reset: () => { this._emitParam(0, 1200); this._emitParam(2, 240); },
    });
  }

  // ---------------------------------------------------------------------------
  // 7. AlterKid: Pitch (0) x Formant (1) target HUD + detected Hz (m[11])
  // ---------------------------------------------------------------------------

  _renderAlterKid(c, plot) {
    const pL = plot.x + 30;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 24;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);

    const pitch = clamp(this._getP(0), -12, 12);
    const formant = clamp(this._getP(1), -12, 12);
    const link = this._getP(2) >= 0.5;
    const mode = clamp(Math.round(this._getP(3)), 0, 2);
    const scale = clamp(Math.round(this._getP(6)), 0, 2);
    const harmIdx = clamp(Math.round(this._getP(7)), 0, 3);
    const harmMix = clamp(this._getP(8), 0, 1);
    const detHz = this.smoothMeters[11] || 0;
    const col = this._effectiveAccent('#cf6a4e');

    // Spectral formant silhouette from vizCurve[32]
    c.beginPath();
    c.moveTo(pL, pB);
    for (let i = 0; i < 32; i++) {
      const gx = pL + (i / 31) * pw;
      const gy = pB - clamp(this.smoothMeters[12 + i], 0, 1) * ph * 0.72;
      c.lineTo(gx, gy);
    }
    c.lineTo(pR, pB);
    c.closePath();
    c.fillStyle = 'rgba(230,222,200,0.08)';
    c.fill();

    // Semitone Y grid
    c.font = `500 8px ${FONT_MONO}`;
    c.textAlign = 'right';
    [-12, -7, -5, 0, 5, 7, 12].forEach((st) => {
      const gy = pB - ((st + 12) / 24) * ph;
      c.strokeStyle = st === 0 ? 'rgba(242,238,230,0.22)' : 'rgba(242,238,230,0.07)';
      c.beginPath(); c.moveTo(pL, gy); c.lineTo(pR, gy); c.stroke();
      c.fillStyle = 'rgba(242,238,230,0.44)';
      c.fillText(`${st > 0 ? '+' : ''}${st}`, pL - 5, gy + 3);
    });
    const cx0 = pL + pw * 0.5;
    c.strokeStyle = 'rgba(242,238,230,0.2)';
    c.beginPath(); c.moveTo(cx0, pT); c.lineTo(cx0, pB); c.stroke();

    // Link diagonal guide
    if (link) {
      c.save();
      c.setLineDash([4, 4]);
      c.strokeStyle = hexToRgba('#e6dec8', 0.36);
      c.beginPath(); c.moveTo(pL, pB); c.lineTo(pR, pT); c.stroke();
      c.restore();
    }

    const hx = pL + ((formant + 12) / 24) * pw;
    const hy = pB - ((pitch + 12) / 24) * ph;

    // Twin harmony ghost reticle
    if (harmIdx > 0 && harmMix > 0.02) {
      const hY = pB - ((clamp(pitch + ALTER_HARMS[harmIdx], -12, 12) + 12) / 24) * ph;
      c.save();
      c.setLineDash([3, 3]);
      c.beginPath();
      c.arc(hx, hY, 8, 0, TWO_PI);
      c.strokeStyle = hexToRgba('#e6dec8', 0.3 + harmMix * 0.6);
      c.lineWidth = 1.4;
      c.stroke();
      c.restore();
    }

    // Crosshairs
    c.strokeStyle = hexToRgba(col, 0.25);
    c.beginPath();
    c.moveTo(hx, pT); c.lineTo(hx, pB);
    c.moveTo(pL, hy); c.lineTo(pR, hy);
    c.stroke();

    // Mode & Link pills
    let px = pL;
    ALTER_MODES.forEach((lbl, i) => {
      px += this._drawPill(c, px, plot.y + 1, lbl, i === mode, col, () => {
        this._emitParam(3, i);
      }) + 3;
    });
    px += this._drawPill(c, px, plot.y + 1, 'LINK', link, '#e6dec8', () => {
      this._emitParam(2, link ? 0 : 1);
    });

    // Detected Hz note readout top-right (respect pill clearance on narrow widths)
    const availW = pR - px - 10;
    if (availW >= 46) {
      const fullTxt = detHz > 25 ? `IN ${hzToNoteLabel(detHz)} (${Math.round(detHz)} Hz)` : 'IN -- Hz';
      const shortTxt = detHz > 25 ? `IN ${Math.round(detHz)}Hz` : '-- Hz';
      c.fillStyle = detHz > 25 ? '#e6dec8' : 'rgba(242,238,230,0.45)';
      c.font = `600 9px ${FONT_MONO}`;
      c.textAlign = 'right';
      const txt = c.measureText(fullTxt).width <= availW ? fullTxt : shortTxt;
      if (c.measureText(txt).width <= availW) c.fillText(txt, pR, plot.y + 13);
    }

    c.fillStyle = 'rgba(242,238,230,0.42)';
    c.font = `500 8px ${FONT_MONO}`;
    c.textAlign = 'left';
    c.fillText('DARK / CHEST', pL, pB + 13);
    c.textAlign = 'right';
    c.fillText(`${mode === 1 ? ALTER_SCALES[scale] + ' · ' : ''}BRIGHT / HEAD`, pR, pB + 13);

    this._drawHandle(c, {
      id: 'ak-hud', x: hx, y: hy, r: 7.5, color: col, tag: `${fmtSigned(pitch, 1)}st`,
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const linked = this._getP(2) >= 0.5;
        let np = clamp(this._getP(0) - (dy / ph) * 24 * s, -12, 12);
        let nf = clamp(this._getP(1) + (dx / pw) * 24 * s, -12, 12);
        if (linked) nf = np;
        this._emitParam(0, Math.round(np * 10) / 10);
        this._emitParam(1, Math.round(nf * 10) / 10);
        return `PITCH ${fmtSigned(np, 1, 'st')} · FORMANT ${fmtSigned(nf, 1, 'st')}`;
      },
      reset: () => { this._emitParam(0, 0); this._emitParam(1, 0); },
    });
  }

  // ---------------------------------------------------------------------------
  // 8. WideShift / PocketShift: Stereo ADT spread halo + MonoSafe correlation arc
  // ---------------------------------------------------------------------------

  _renderStereoWidth(c, plot, slug) {
    const isFull = slug === 'wideshift';
    const pL = plot.x + 14;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 22;
    const pB = plot.y + plot.h - 24;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);
    const cx = pL + pw * 0.5;
    const cy = pB - 8;
    const R = Math.min(pw * 0.42, ph * 0.92);

    const style = clamp(Math.round(this._getP(0)), 0, 2);
    const mix = clamp(this._getP(1), 0, 1);
    const xIdx = isFull ? 4 : 2; // detune / bassfocus
    const xVal = clamp(this._getP(xIdx), 0, 1);
    const monoSafe = isFull ? this._getP(5) : 0.7;
    const corr = clamp(this.smoothMeters[9], -1, 1);
    const col = this._effectiveAccent('#4c86a8');

    // Semicircular stereo spread halo
    c.save();
    const grad = c.createRadialGradient(cx, cy, R * 0.1, cx, cy, R);
    grad.addColorStop(0, hexToRgba(col, 0.06 + mix * 0.25));
    grad.addColorStop(1, hexToRgba(col, 0.01));
    c.beginPath();
    c.arc(cx, cy, R, Math.PI, TWO_PI);
    c.closePath();
    c.fillStyle = grad;
    c.fill();

    // Spread wing arcs from vizCurve / mix*xVal
    const spreadAng = lerp(0.18, Math.PI * 0.46, mix * (0.35 + xVal * 0.65));
    c.beginPath();
    c.arc(cx, cy, R * 0.78, -Math.PI * 0.5 - spreadAng, -Math.PI * 0.5 + spreadAng);
    c.strokeStyle = col;
    c.lineWidth = 4;
    c.lineCap = 'round';
    c.stroke();

    // MonoSafe phase correlation arc (-1..+1)
    c.beginPath();
    c.arc(cx, cy, R * 0.96, Math.PI, TWO_PI);
    c.strokeStyle = 'rgba(242,238,230,0.12)';
    c.lineWidth = 2;
    c.stroke();

    const corrAng = -Math.PI * 0.5 + (1 - corr) * Math.PI * 0.25 * (corr < 0 ? 1.5 : 1);
    const corrCol = corr < 0 ? '#d94236' : corr < 0.35 ? '#e5a93b' : '#7fa66d';
    const nx = cx + Math.cos(Math.PI + ((corr + 1) * 0.5) * Math.PI) * R * 0.96;
    const ny = cy + Math.sin(Math.PI + ((corr + 1) * 0.5) * Math.PI) * R * 0.96;
    c.beginPath();
    c.moveTo(cx, cy);
    c.lineTo(nx, ny);
    c.strokeStyle = corrCol;
    c.lineWidth = 2;
    c.stroke();
    c.beginPath();
    c.arc(nx, ny, 4, 0, TWO_PI);
    c.fillStyle = corrCol;
    c.fill();
    void corrAng;
    c.restore();

    // Labels & pills
    let px = pL;
    ['I', 'II', 'III'].forEach((lbl, i) => {
      px += this._drawPill(c, px, plot.y + 1, lbl, i === style, col, () => {
        this._emitParam(0, i);
      }) + 3;
    });
    if (!isFull) {
      const mono = this._getP(3) >= 0.5;
      this._drawPill(c, pR, plot.y + 1, 'MONO', mono, '#e3a73b', () => {
        this._emitParam(3, mono ? 0 : 1);
      }, 'right');
    }

    c.fillStyle = corrCol;
    c.font = `600 9px ${FONT_MONO}`;
    c.textAlign = 'center';
    c.fillText(`CORR ${corr >= 0 ? '+' : ''}${corr.toFixed(2)} · MONOSAFE ${Math.round(monoSafe * 100)}%`, cx, pB + 13);

    const hx = cx + (xVal - 0.5) * R * 1.4;
    const hy = cy - mix * R * 0.78;
    this._drawHandle(c, {
      id: 'ws-main', x: hx, y: hy, r: 7, color: col, tag: `${Math.round(mix * 100)}%`,
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const nMix = clamp(this._getP(1) - (dy / (R * 0.78)) * s, 0, 1);
        const nX = clamp(this._getP(xIdx) + (dx / (R * 1.4)) * s, 0, 1);
        this._emitParam(1, nMix);
        this._emitParam(xIdx, nX);
        return `MIX ${Math.round(nMix * 100)}% · ${isFull ? 'DETUNE' : 'FOCUS'} ${Math.round(nX * 100)}%`;
      },
      wheel: (dir, fine) => {
        if (!isFull) return '';
        const next = clamp(this._getP(5) + dir * (fine ? 0.02 : 0.06), 0, 1);
        this._emitParam(5, next);
        return `MONOSAFE ${Math.round(next * 100)}%`;
      },
      reset: () => { this._emitParam(1, this._paramSpec(1).def); this._emitParam(xIdx, this._paramSpec(xIdx).def); },
    });
  }

  // ---------------------------------------------------------------------------
  // 9. FreakFilter 1 & 2: Resonant response curve + live m[10] mod cursor
  // ---------------------------------------------------------------------------

  _renderFilter(c, plot, slug) {
    const isDual = slug === 'freakfilter2';
    const pL = plot.x + 14;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 22;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);
    const col = this._effectiveAccent('#c67b35');
    const mod = clamp(this.smoothMeters[10] || 0.5, 0, 1);

    // Log grid
    c.strokeStyle = 'rgba(242,238,230,0.06)';
    c.font = `500 8px ${FONT_MONO}`;
    c.textAlign = 'center';
    [80, 200, 500, 1000, 2500, 6000, 12000].forEach((f) => {
      const gx = pL + logPos(f, 40, 16000) * pw;
      c.beginPath(); c.moveTo(gx, pT); c.lineTo(gx, pB); c.stroke();
      c.fillStyle = 'rgba(242,238,230,0.42)';
      c.fillText(f >= 1000 ? `${(f / 1000).toFixed(f % 1000 ? 1 : 0)}k` : String(f), gx, pB + 12);
    });

    const evalBand = (normX, fcNorm, type, res) => {
      const d = normX - fcNorm;
      let resp = 0.5;
      if (type === 0) resp = 1 / (1 + Math.exp(d * 18));
      else if (type === 2) resp = 1 / (1 + Math.exp(-d * 18));
      else resp = Math.exp(-d * d * 28);
      return clamp(resp * 0.72 + res * 0.45 * Math.exp(-d * d * 95), 0.02, 1);
    };

    if (!isDual) {
      const fType = clamp(Math.round(this._getP(0)), 0, 3);
      const freq = clamp(this._getP(2), 40, 16000);
      const res = clamp(this._getP(3), 0, 0.99);
      const depth = clamp(this._getP(9), -1, 1);
      const nCut = logPos(freq, 40, 16000);
      const modFreq = clamp(freq * Math.pow(2, (mod * 2 - 1) * depth * 3.8), 40, 16000);
      const nMod = logPos(modFreq, 40, 16000);

      // Response fill
      c.beginPath();
      c.moveTo(pL, pB);
      for (let i = 0; i < 96; i++) {
        const u = i / 95;
        const r = evalBand(u, nMod, fType, res);
        c.lineTo(pL + u * pw, pB - r * ph);
      }
      c.lineTo(pR, pB);
      c.closePath();
      c.fillStyle = hexToRgba(col, 0.16);
      c.fill();
      c.beginPath();
      for (let i = 0; i < 96; i++) {
        const u = i / 95;
        const r = evalBand(u, nMod, fType, res);
        const x = pL + u * pw;
        const y = pB - r * ph;
        if (i === 0) c.moveTo(x, y); else c.lineTo(x, y);
      }
      c.strokeStyle = col;
      c.lineWidth = 2.2;
      c.stroke();

      // Mod cursor line
      c.strokeStyle = 'rgba(227,167,59,0.65)';
      c.beginPath(); c.moveTo(pL + nMod * pw, pT); c.lineTo(pL + nMod * pw, pB); c.stroke();

      this._drawPill(c, pL, plot.y + 1, ['LP', 'BP', 'HP', 'PEAK'][fType], true, col, () => {
        this._emitParam(0, (fType + 1) % 4);
      });

      this._drawHandle(c, {
        id: 'ff1-main', x: pL + nCut * pw, y: pB - res * ph, r: 7, color: col, tag: fmtHz(freq),
        drag: (dx, dy, fine) => {
          const s = fine ? 0.2 : 1;
          const nF = logFreq(clamp(logPos(this._getP(2), 40, 16000) + (dx / pw) * s, 0, 1), 40, 16000);
          const nR = clamp(this._getP(3) - (dy / ph) * s, 0, 0.99);
          this._emitParam(2, nF);
          this._emitParam(3, nR);
          return `FREQ ${fmtHz(nF)} · RES ${Math.round(nR * 100)}%`;
        },
        wheel: (dir, fine) => {
          const n = clamp(this._getP(4) + dir * (fine ? 0.02 : 0.06), 0, 1);
          this._emitParam(4, n);
          return `DIRT ${Math.round(n * 100)}%`;
        },
        reset: () => { this._emitParam(2, 900); this._emitParam(3, 0.45); },
      });
    } else {
      const f1 = clamp(this._getP(0), 40, 16000);
      const r1 = clamp(this._getP(1), 0, 0.99);
      const t1 = clamp(Math.round(this._getP(2)), 0, 3);
      const f2 = clamp(this._getP(3), 40, 16000);
      const r2 = clamp(this._getP(4), 0, 0.99);
      const t2 = clamp(Math.round(this._getP(5)), 0, 3);
      const par = this._getP(6) >= 0.5;
      const vowel = clamp(this._getP(15), 0, 1);

      const n1 = logPos(f1, 40, 16000);
      const n2 = logPos(f2, 40, 16000);

      c.beginPath();
      c.moveTo(pL, pB);
      for (let i = 0; i < 96; i++) {
        const u = i / 95;
        const a = evalBand(u, n1, t1, r1);
        const b = evalBand(u, n2, t2, r2);
        const comb = clamp(par ? Math.max(a, b) * 0.92 : a * b * 1.15, 0.02, 1);
        c.lineTo(pL + u * pw, pB - comb * ph);
      }
      c.lineTo(pR, pB);
      c.closePath();
      c.fillStyle = hexToRgba(col, 0.16);
      c.fill();

      c.beginPath();
      for (let i = 0; i < 96; i++) {
        const u = i / 95;
        const a = evalBand(u, n1, t1, r1);
        const b = evalBand(u, n2, t2, r2);
        const comb = clamp(par ? Math.max(a, b) * 0.92 : a * b * 1.15, 0.02, 1);
        const x = pL + u * pw;
        const y = pB - comb * ph;
        if (i === 0) c.moveTo(x, y); else c.lineTo(x, y);
      }
      c.strokeStyle = col;
      c.lineWidth = 2.2;
      c.stroke();

      // Live mod cursor
      c.strokeStyle = 'rgba(227,167,59,0.55)';
      c.beginPath();
      c.moveTo(pL + mod * pw, pT);
      c.lineTo(pL + mod * pw, pB);
      c.stroke();

      this._drawPill(c, pL, plot.y + 1, par ? 'PARALLEL' : 'SERIAL', par, col, () => {
        this._emitParam(6, par ? 0 : 1);
      });
      if (vowel > 0.05) {
        c.fillStyle = '#e3a73b';
        c.font = `600 8.5px ${FONT_MONO}`;
        c.textAlign = 'right';
        c.fillText(`VOWEL ${['A', 'E', 'I', 'O', 'U'][clamp(Math.floor(vowel * 4.99), 0, 4)]}`, pR, plot.y + 13);
      }

      this._drawHandle(c, {
        id: 'ff2-1', x: pL + n1 * pw, y: pB - r1 * ph, r: 6.5, color: col, tag: 'F1',
        drag: (dx, dy, fine) => {
          const s = fine ? 0.2 : 1;
          const nF = logFreq(clamp(logPos(this._getP(0), 40, 16000) + (dx / pw) * s, 0, 1), 40, 16000);
          const nR = clamp(this._getP(1) - (dy / ph) * s, 0, 0.99);
          this._emitParam(0, nF); this._emitParam(1, nR);
          return `F1 ${fmtHz(nF)} · RES ${Math.round(nR * 100)}%`;
        },
        reset: () => { this._emitParam(0, 480); this._emitParam(1, 0.55); },
      });
      this._drawHandle(c, {
        id: 'ff2-2', x: pL + n2 * pw, y: pB - r2 * ph, r: 6.5, color: '#e3a73b', tag: 'F2',
        drag: (dx, dy, fine) => {
          const s = fine ? 0.2 : 1;
          const nF = logFreq(clamp(logPos(this._getP(3), 40, 16000) + (dx / pw) * s, 0, 1), 40, 16000);
          const nR = clamp(this._getP(4) - (dy / ph) * s, 0, 0.99);
          this._emitParam(3, nF); this._emitParam(4, nR);
          return `F2 ${fmtHz(nF)} · RES ${Math.round(nR * 100)}%`;
        },
        reset: () => { this._emitParam(3, 1850); this._emitParam(4, 0.55); },
      });
    }
  }

  // ---------------------------------------------------------------------------
  // 10. PhaseQueen: Multi-notch comb sweep + Barberpole arrow
  // ---------------------------------------------------------------------------

  _renderPhaseQueen(c, plot) {
    const pL = plot.x + 14;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 22;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);
    const midY = pT + ph * 0.5;

    const stagesIdx = clamp(Math.round(this._getP(0)), 0, 6);
    const stages = PHASE_STAGES[stagesIdx];
    const notches = Math.max(1, stages / 2);
    const centerHz = clamp(this._getP(1), 80, 4500);
    const res = clamp(this._getP(2), -0.95, 0.95);
    const barber = clamp(Math.round(this._getP(11)), 0, 2);
    const phMod = this.smoothMeters[10] || 0;
    const col = this._effectiveAccent('#a8584d');

    c.strokeStyle = 'rgba(242,238,230,0.14)';
    c.beginPath(); c.moveTo(pL, midY); c.lineTo(pR, midY); c.stroke();

    c.beginPath();
    for (let i = 0; i < 96; i++) {
      const u = i / 95;
      const wv = 0.5 + 0.44 * Math.abs(res) * Math.cos(TWO_PI * (u * notches * 0.5 + phMod));
      const x = pL + u * pw;
      const y = pB - clamp(wv, 0.04, 0.96) * ph;
      if (i === 0) c.moveTo(x, y); else c.lineTo(x, y);
    }
    c.strokeStyle = col;
    c.lineWidth = 2.2;
    c.stroke();

    this._drawPill(c, pL, plot.y + 1, `${stages}-STAGE`, true, col, () => {
      this._emitParam(0, (stagesIdx + 1) % 7);
    });
    const bTxt = barber === 0 ? '\u2190 BP DOWN' : barber === 2 ? 'BP UP \u2192' : 'BP OFF';
    this._drawPill(c, pR, plot.y + 1, bTxt, barber !== 1, '#e3a73b', () => {
      this._emitParam(11, (barber + 1) % 3);
    }, 'right');

    const hx = pL + logPos(centerHz, 80, 4500) * pw;
    const hy = midY - (res / 0.95) * (ph * 0.44);
    this._drawHandle(c, {
      id: 'pq-main', x: hx, y: hy, r: 7, color: col, tag: fmtHz(centerHz),
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const nF = logFreq(clamp(logPos(this._getP(1), 80, 4500) + (dx / pw) * s, 0, 1), 80, 4500);
        const nR = clamp(this._getP(2) - (dy / (ph * 0.44)) * 0.95 * s, -0.95, 0.95);
        this._emitParam(1, nF);
        this._emitParam(2, nR);
        return `CENTER ${fmtHz(nF)} · RES ${fmtSigned(nR * 100, 0)}%`;
      },
      reset: () => { this._emitParam(1, 820); this._emitParam(2, 0.62); },
    });
  }

  // ---------------------------------------------------------------------------
  // 11. PanBox: 180-deg overhead stereo radar arc + Haas halo + live dot (m[10])
  // ---------------------------------------------------------------------------

  _renderPanBox(c, plot) {
    const pL = plot.x + 14;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 22;
    const pB = plot.y + plot.h - 24;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);
    const cx = pL + pw * 0.5;
    const cy = pB - 6;
    const R = Math.min(pw * 0.44, ph * 0.92);

    const offset = clamp(this._getP(0), -1, 1);
    const width = clamp(this._getP(1), 0, 1);
    const haas = clamp(this._getP(9), 0, 1);
    const pan = clamp(this.smoothMeters[10] || 0.5, 0, 1);
    const col = this._effectiveAccent('#6b8fa3');

    // Radar arc
    c.strokeStyle = 'rgba(242,238,230,0.14)';
    c.lineWidth = 2;
    c.beginPath(); c.arc(cx, cy, R, Math.PI, TWO_PI); c.stroke();

    // Active pan width bracket
    const cAng = Math.PI + ((offset + 1) * 0.5) * Math.PI;
    const span = width * Math.PI * 0.48;
    c.strokeStyle = col;
    c.lineWidth = 5;
    c.lineCap = 'round';
    c.beginPath();
    c.arc(cx, cy, R, clamp(cAng - span, Math.PI, TWO_PI), clamp(cAng + span, Math.PI, TWO_PI));
    c.stroke();

    // Haas ITD inner ring
    if (haas > 0.05) {
      c.strokeStyle = hexToRgba('#e3a73b', 0.25 + haas * 0.35);
      c.lineWidth = 1.5;
      c.beginPath(); c.arc(cx, cy, R * (0.45 + haas * 0.25), Math.PI, TWO_PI); c.stroke();
    }

    // Live pan dot from m[10]
    const dotAng = Math.PI + pan * Math.PI;
    const dxDot = cx + Math.cos(dotAng) * R;
    const dyDot = cy + Math.sin(dotAng) * R;
    c.beginPath(); c.arc(dxDot, dyDot, 6, 0, TWO_PI);
    c.fillStyle = '#f2eee6';
    c.fill();
    c.strokeStyle = col;
    c.lineWidth = 2;
    c.stroke();

    c.fillStyle = 'rgba(242,238,230,0.5)';
    c.font = `600 9px ${FONT_MONO}`;
    c.textAlign = 'left'; c.fillText('L', cx - R - 10, cy + 2);
    c.textAlign = 'right'; c.fillText('R', cx + R + 10, cy + 2);
    c.textAlign = 'center';
    c.fillText(`OFFSET ${offset > 0.02 ? 'R' : offset < -0.02 ? 'L' : 'C'}${Math.abs(offset) > 0.02 ? Math.round(Math.abs(offset) * 100) : ''} · WIDTH ${Math.round(width * 100)}%`, cx, pB + 13);

    const hx = cx + offset * R * 0.72;
    const hy = cy - width * R * 0.72;
    this._drawHandle(c, {
      id: 'pb-main', x: hx, y: hy, r: 7, color: col,
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const nOff = clamp(this._getP(0) + (dx / (R * 0.72)) * s, -1, 1);
        const nW = clamp(this._getP(1) - (dy / (R * 0.72)) * s, 0, 1);
        this._emitParam(0, nOff);
        this._emitParam(1, nW);
        return `OFFSET ${fmtSigned(nOff * 100, 0)}% · WIDTH ${Math.round(nW * 100)}%`;
      },
      wheel: (dir, fine) => {
        const n = clamp(this._getP(9) + dir * (fine ? 0.02 : 0.06), 0, 1);
        this._emitParam(9, n);
        return `3D HAAS ${Math.round(n * 100)}%`;
      },
      reset: () => { this._emitParam(0, 0); this._emitParam(1, 0.85); },
    });
  }

  // ---------------------------------------------------------------------------
  // 12. TremoloBox: Opto/Bias/Vibro/Gate amplitude wave + live m[10] pulse
  // ---------------------------------------------------------------------------

  _renderTremoloBox(c, plot) {
    const pL = plot.x + 14;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 22;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);

    const depth = clamp(this._getP(0), 0, 1);
    const rate = clamp(this._getP(1), 0.2, 18);
    const sync = this._getP(2) >= 0.5;
    const divIdx = clamp(Math.round(this._getP(3)), 0, 13);
    const shape = clamp(Math.round(this._getP(6)), 0, 3);
    const pat = clamp(Math.round(this._getP(7)), 0, 7);
    const harm = clamp(this._getP(11), 0, 1);
    const liveGain = clamp(this.smoothMeters[10] || 1, 0, 1);
    const col = this._effectiveAccent('#9c8444');

    const evalWave = (t) => {
      const ph0 = ((t % 1) + 1) % 1;
      if (shape === 3) return TREM_PATTERNS[pat][clamp(Math.floor(ph0 * 16), 0, 15)];
      if (shape === 0) return 0.5 + 0.5 * Math.sin(TWO_PI * ph0);
      if (shape === 1) return Math.pow(0.5 + 0.5 * Math.sin(TWO_PI * ph0), 1.8);
      return ph0 < 0.5 ? ph0 * 2 : 2 - ph0 * 2;
    };

    // High-band harmonic inverse overlay
    if (harm > 0.05) {
      c.beginPath();
      for (let i = 0; i < 64; i++) {
        const u = i / 63;
        const g = 1 - depth * evalWave(u + this._animPhase * 0.45);
        const x = pL + u * pw;
        const y = pB - g * ph;
        if (i === 0) c.moveTo(x, y); else c.lineTo(x, y);
      }
      c.strokeStyle = hexToRgba('#d95d39', 0.35 * harm);
      c.lineWidth = 1.5;
      c.stroke();
    }

    // Main amplitude envelope
    c.beginPath();
    c.moveTo(pL, pB);
    for (let i = 0; i < 64; i++) {
      const u = i / 63;
      const g = 1 - depth * (1 - evalWave(u + this._animPhase * 0.45));
      c.lineTo(pL + u * pw, pB - g * ph);
    }
    c.lineTo(pR, pB);
    c.closePath();
    c.fillStyle = hexToRgba(col, 0.2);
    c.fill();
    c.strokeStyle = col;
    c.lineWidth = 2.2;
    c.stroke();

    // Pulsating amber jewel dot tracking m[10] (lastGain)
    c.beginPath();
    c.arc(pR - 10, plot.y + 10, 5, 0, TWO_PI);
    c.fillStyle = hexToRgba('#f5b24c', 0.25 + liveGain * 0.75);
    c.fill();

    let px = pL;
    px += this._drawPill(c, px, plot.y + 1, TREM_SHAPES[shape], true, col, () => {
      this._emitParam(6, (shape + 1) % 4);
    }) + 4;
    this._drawPill(c, px, plot.y + 1, sync ? `SYNC ${DIVISIONS[divIdx]}` : `${rate.toFixed(1)} Hz`, sync, '#d48c38', () => {
      this._emitParam(2, sync ? 0 : 1);
    });

    const hx = sync ? pL + (divIdx / 13) * pw : pL + toNorm(rate, 0.2, 18, 0.45) * pw;
    const hy = pB - depth * ph;
    this._drawHandle(c, {
      id: 'tb-main', x: hx, y: hy, r: 7, color: col, tag: `${Math.round(depth * 100)}%`,
      onDown: () => { if (this._drag) this._drag.accX = hx; },
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const nD = clamp(this._getP(0) - (dy / ph) * s, 0, 1);
        this._emitParam(0, nD);
        if (this._getP(2) >= 0.5) {
          if (this._drag) {
            this._drag.accX = clamp(this._drag.accX + dx * (fine ? 0.35 : 1), pL, pR);
            const nDiv = clamp(Math.round(((this._drag.accX - pL) / pw) * 13), 0, 13);
            this._emitParam(3, nDiv);
            return `DEPTH ${Math.round(nD * 100)}% · ${DIVISIONS[nDiv]}`;
          }
          const stepDiv = dx > 0 ? 1 : dx < 0 ? -1 : 0;
          const nDiv = clamp(Math.round(this._getP(3)) + stepDiv, 0, 13);
          this._emitParam(3, nDiv);
          return `DEPTH ${Math.round(nD * 100)}% · ${DIVISIONS[nDiv]}`;
        }
        const nR = fromNorm(clamp(toNorm(this._getP(1), 0.2, 18, 0.45) + (dx / pw) * s, 0, 1), 0.2, 18, 0.45);
        this._emitParam(1, nR);
        return `DEPTH ${Math.round(nD * 100)}% · ${nR.toFixed(1)} Hz`;
      },
      reset: () => { this._emitParam(0, 0.72); this._emitParam(1, 4.2); },
    });
  }

  // ---------------------------------------------------------------------------
  // 13. UltraPlate / PocketPlate: Steel vs Gold decay envelope + shimmer pool
  // ---------------------------------------------------------------------------

  _renderPlate(c, plot, slug) {
    const isFull = slug === 'ultraplate';
    const pL = plot.x + 14;
    const pR = plot.x + plot.w - 14;
    const pT = plot.y + 24;
    const pB = plot.y + plot.h - 22;
    const pw = Math.max(60, pR - pL);
    const ph = Math.max(40, pB - pT);

    const model = isFull ? clamp(Math.round(this._getP(0)), 0, 4) : (this._getP(4) >= 0.5 ? 1 : 0);
    const isGold = model === 1;
    const decayIdx = isFull ? 2 : 0;
    const xIdx = isFull ? 3 : 5; // predelay ms vs pdduck 0..1
    const pdSyncIdx = isFull ? 14 : 6;
    const pdDivIdx = isFull ? 15 : 7;
    const pdSync = this._getP(pdSyncIdx) >= 0.5;
    const pdDiv = clamp(Math.round(this._getP(pdDivIdx)), 0, PRE_DIVISIONS.length - 1);
    const effPdMs = this._preDelayMs(pdDiv);
    const decay = clamp(this._getP(decayIdx), 0.5, 30);
    const xRaw = this._getP(xIdx);
    const xNorm = pdSync
      ? clamp(effPdMs / 500, 0, 1)
      : (isFull ? clamp(xRaw / 250, 0, 1) : clamp(xRaw, 0, 1));
    const freeze = isFull && this._getP(13) >= 0.5;
    const tilt = isFull ? clamp(this._getP(8), -1, 1) : 0;
    const col = this._effectiveAccent(isGold ? '#ceb472' : '#9ca3a6');

    const pdX = pL + xNorm * pw * 0.38;
    const decay01 = toNorm(decay, 0.5, 30, 0.35);
    const expK = lerp(6.0, 0.7, decay01);

    // Decay tail fill
    const grad = c.createLinearGradient(0, pT, 0, pB);
    grad.addColorStop(0, hexToRgba(col, 0.36 + tilt * 0.08));
    grad.addColorStop(1, hexToRgba(col, 0.03));

    c.beginPath();
    c.moveTo(pdX, pB);
    for (let i = 0; i < 64; i++) {
      const u = i / 63;
      const v = freeze ? 0.85 : Math.exp(-u * expK);
      c.lineTo(pdX + u * (pR - pdX), pB - v * ph);
    }
    c.lineTo(pR, pB);
    c.closePath();
    c.fillStyle = grad;
    c.fill();
    this._drawPhosphorPath(c, freeze ? '#e3a73b' : col, 2.2);

    // Zero-GC shimmer particles
    const shimAmt = isFull ? clamp(this._getP(12) + 0.15, 0, 1) : 0.25;
    for (let i = 0; i < this._shimmer.length; i++) {
      const sp = this._shimmer[i];
      const u = (sp.x + this._animPhase * 0.08 * sp.speed) % 1;
      const env = freeze ? 0.85 : Math.exp(-u * expK);
      const sx = pdX + u * (pR - pdX);
      const sy = pB - env * ph * (0.25 + sp.yOff * 0.7);
      c.fillStyle = hexToRgba(isGold ? '#f2df9e' : '#ece6d8', shimAmt * env * 0.6);
      c.fillRect(sx, sy, sp.size, sp.size);
    }

    if (isFull) {
      let px = pL;
      PLATE_MODELS.forEach((lbl, i) => {
        px += this._drawPill(c, px, plot.y + 1, lbl, i === model, i === 1 ? '#ceb472' : '#9ca3a6', () => {
          this._emitParam(0, i);
        }) + 3;
      });
      const freezeW = this._drawPill(c, pR, plot.y + 1, 'FREEZE', freeze, '#e3a73b', () => {
        this._emitParam(13, freeze ? 0 : 1);
      }, 'right');
      this._drawPill(c, pR - freezeW - 4, plot.y + 1, pdSync ? `SYNC ${PRE_DIVISIONS[pdDiv]}` : 'PD SYNC', pdSync, '#3e9b8f', () => {
        this._emitParam(pdSyncIdx, pdSync ? 0 : 1);
      }, 'right');
    } else {
      let px = pL;
      px += this._drawPill(c, px, plot.y + 1, isGold ? 'GOLD 240' : 'STEEL 140', isGold, '#ceb472', () => {
        this._emitParam(4, isGold ? 0 : 1);
      }) + 4;
      this._drawPill(c, px, plot.y + 1, pdSync ? `SYNC ${PRE_DIVISIONS[pdDiv]}` : 'PD SYNC', pdSync, '#3e9b8f', () => {
        this._emitParam(pdSyncIdx, pdSync ? 0 : 1);
      });
    }

    c.fillStyle = 'rgba(242,238,230,0.48)';
    c.font = `500 8px ${FONT_MONO}`;
    c.textAlign = 'center';
    const pdText = pdSync
      ? `PRE-DELAY ${PRE_DIVISIONS[pdDiv]} (${Math.round(effPdMs)} ms)`
      : (isFull ? `PRE-DELAY ${Math.round(xRaw)} ms` : `PD/DUCK ${Math.round(xRaw * 100)}%`);
    c.fillText(`${pdText} · DECAY ${fmtSec(decay)}`, pL + pw * 0.5, pB + 13);

    const hx = pdX;
    const hy = pB - decay01 * ph;
    this._drawHandle(c, {
      id: 'pl-main', x: hx, y: hy, r: 7, color: col, tag: pdSync ? PRE_DIVISIONS[pdDiv] : fmtSec(decay),
      onDown: () => { if (this._drag) this._drag.accX = hx; },
      drag: (dx, dy, fine) => {
        const s = fine ? 0.2 : 1;
        const nD = fromNorm(clamp(toNorm(this._getP(decayIdx), 0.5, 30, 0.35) - (dy / ph) * s, 0, 1), 0.5, 30, 0.35);
        this._emitParam(decayIdx, nD);
        if (this._getP(pdSyncIdx) >= 0.5) {
          if (this._drag) {
            this._drag.accX = clamp(this._drag.accX + dx * (fine ? 0.35 : 1), pL, pL + pw * 0.38);
            const nDiv = clamp(Math.round(((this._drag.accX - pL) / Math.max(1, pw * 0.38)) * (PRE_DIVISIONS.length - 1)), 0, PRE_DIVISIONS.length - 1);
            this._emitParam(pdDivIdx, nDiv);
            return `DECAY ${fmtSec(nD)} · PD ${PRE_DIVISIONS[nDiv]} (${Math.round(this._preDelayMs(nDiv))} ms)`;
          }
          const nDiv = clamp(Math.round(this._getP(pdDivIdx)) + (dx > 0 ? 1 : dx < 0 ? -1 : 0), 0, PRE_DIVISIONS.length - 1);
          this._emitParam(pdDivIdx, nDiv);
          return `DECAY ${fmtSec(nD)} · PD ${PRE_DIVISIONS[nDiv]} (${Math.round(this._preDelayMs(nDiv))} ms)`;
        }
        if (isFull) {
          const nPd = clamp(this._getP(3) + (dx / (pw * 0.38)) * 250 * s, 0, 250);
          this._emitParam(3, nPd);
          return `DECAY ${fmtSec(nD)} · PRE-DELAY ${Math.round(nPd)} ms`;
        }
        const nPd = clamp(this._getP(5) + (dx / (pw * 0.38)) * s, 0, 1);
        this._emitParam(5, nPd);
        return `DECAY ${fmtSec(nD)} · PD/DUCK ${Math.round(nPd * 100)}%`;
      },
      wheel: (dir, fine) => {
        if (this._getP(pdSyncIdx) >= 0.5) {
          const nDiv = clamp(Math.round(this._getP(pdDivIdx)) + dir, 0, PRE_DIVISIONS.length - 1);
          this._emitParam(pdDivIdx, nDiv);
          return `PRE-DELAY ${PRE_DIVISIONS[nDiv]} (${Math.round(this._preDelayMs(nDiv))} ms)`;
        }
        const s = fine ? 0.2 : 1;
        const nD = fromNorm(clamp(toNorm(this._getP(decayIdx), 0.5, 30, 0.35) + dir * 0.04 * s, 0, 1), 0.5, 30, 0.35);
        this._emitParam(decayIdx, nD);
        return `DECAY ${fmtSec(nD)}`;
      },
      reset: () => {
        this._emitParam(decayIdx, this._paramSpec(decayIdx).def);
        this._emitParam(xIdx, this._paramSpec(xIdx).def);
      },
    });
  }

  // ---------------------------------------------------------------------------
  // 14. ToyBox Rack: Damped Macro Morph (9) x Recycle (5) XY pad + 8-slot bars
  // ---------------------------------------------------------------------------

  _renderToyBoxRack(c, plot) {
    const slotW = plot.w >= 340 ? Math.min(200, plot.w * 0.42) : 0;
    const padW = plot.w - (slotW > 0 ? slotW + 14 : 0);
    const pL = plot.x + 6;
    const pT = plot.y + 18;
    const pB = plot.y + plot.h - 20;
    const pw = Math.max(80, padW - 12);
    const ph = Math.max(50, pB - pT);
    const pR = pL + pw;

    const macro = clamp(this._getP(9), 0, 1);
    const recycle = clamp(this._getP(5), 0, 0.96);
    const mix = clamp(this._getP(2), 0, 1);
    const reclc = clamp(this._getP(6), 20, 1500);
    const rechc = clamp(this._getP(7), 800, 18000);
    const recshift = this._getP(8);
    const parallel = clamp(this._getP(10), 0, 1);
    const col = mixHex('#75787d', '#d48c38', 0.25 + 0.75 * mix);

    // XY pad backdrop
    c.fillStyle = '#0c0d0f';
    c.fillRect(pL, pT, pw, ph);
    c.strokeStyle = 'rgba(242,238,230,0.12)';
    c.strokeRect(pL + 0.5, pT + 0.5, pw - 1, ph - 1);

    // Subtle concentric reticle rings + caution band above 80% Recycle
    const warnY = pB - (0.8 / 0.96) * ph;
    c.fillStyle = 'rgba(217,74,58,0.1)';
    c.fillRect(pL, pT, pw, Math.max(2, warnY - pT));
    c.strokeStyle = 'rgba(217,74,58,0.38)';
    c.beginPath(); c.moveTo(pL, warnY); c.lineTo(pR, warnY); c.stroke();

    // Soft detent center guide (macro = 0.5)
    c.strokeStyle = 'rgba(212,140,56,0.16)';
    c.beginPath(); c.moveTo(pL + pw * 0.5, pT); c.lineTo(pL + pw * 0.5, pB); c.stroke();

    const hx = pL + macro * pw;
    const hy = pB - (recycle / 0.96) * ph;

    // Live orbital feedback rings proportional to recycle & auxValue
    const ringCount = recycle > 0.04 ? 3 : 1;
    for (let i = 0; i < ringCount; i++) {
      const rp = ((this._animPhase * (0.4 + recycle * 1.1) + i / ringCount) % 1);
      const rad = 10 + rp * (24 + recycle * 52);
      c.beginPath();
      c.arc(hx, hy, rad, 0, TWO_PI);
      c.strokeStyle = hexToRgba(recycle > 0.8 ? '#d94a3a' : col, (1 - rp) * (0.14 + recycle * 0.34));
      c.lineWidth = 1.3;
      c.stroke();
    }

    if (parallel > 0.05) {
      c.strokeStyle = hexToRgba('#f2eee6', 0.25 + parallel * 0.35);
      c.beginPath();
      c.moveTo(hx - 14 - parallel * 16, hy);
      c.lineTo(hx + 14 + parallel * 16, hy);
      c.stroke();
    }

    // Header & loop readout
    c.fillStyle = 'rgba(242,238,230,0.68)';
    c.font = `600 8.5px ${FONT_MONO}`;
    c.textAlign = 'left';
    c.fillText('MACRO \u00d7 RECYCLE DUB PAD', pL, plot.y + 11);
    c.textAlign = 'right';
    c.fillStyle = col;
    c.fillText(`MIX ${Math.round(mix * 100)}%`, pR, plot.y + 11);

    c.textAlign = 'center';
    c.fillStyle = 'rgba(242,238,230,0.44)';
    c.fillText(`LOOP ${fmtHz(reclc)} \u2013 ${fmtHz(rechc)} · ${fmtSigned(recshift, 0, 'st')}`, pL + pw * 0.5, pB + 13);

    const setFromPad = (dx, dy, fine, absolutePx, absolutePy) => {
      let nM;
      let nR;
      if (absolutePx !== undefined && !fine) {
        nM = clamp((absolutePx - pL) / pw, 0, 1);
        nR = clamp((1 - (absolutePy - pT) / ph) * 0.96, 0, 0.96);
      } else {
        const s = fine ? 0.2 : 0.72; // damped feel fixing Spaced Out sensitivity
        nM = clamp(this._getP(9) + (dx / pw) * s, 0, 1);
        nR = clamp(this._getP(5) - (dy / ph) * 0.96 * s, 0, 0.96);
      }
      if (!fine) {
        if (Math.abs(nM - 0.5) < 0.032) nM = 0.5;
        if (nR < 0.025) nR = 0;
      }
      this._emitParam(9, nM);
      this._emitParam(5, nR);
      return `MACRO ${Math.round(nM * 100)}% · RECYCLE ${Math.round(nR * 100)}%`;
    };

    this._drawHandle(c, {
      id: 'rk-xy', x: hx, y: hy, r: 7.5, color: recycle > 0.8 ? '#d94a3a' : col,
      drag: (dx, dy, fine) => setFromPad(dx, dy, fine),
      reset: () => { this._emitParam(9, 0.5); this._emitParam(5, 0); },
    });

    this._handles.push({
      id: 'rk-pad', x: pL + pw * 0.5, y: pT + ph * 0.5, isPad: true,
      rect: { x: pL, y: pT, w: pw, h: ph },
      onDown: (px, py) => setFromPad(0, 0, false, px, py),
      drag: (dx, dy, fine) => setFromPad(dx, dy, fine),
      reset: () => { this._emitParam(9, 0.5); this._emitParam(5, 0); },
    });

    // Clickable 8-slot activity strip (m[44..51])
    if (slotW > 0) {
      const sx0 = pR + 14;
      const bw = Math.floor((slotW - 7 * 4) / 8);
      c.fillStyle = 'rgba(242,238,230,0.68)';
      c.font = `600 8.5px ${FONT_MONO}`;
      c.textAlign = 'left';
      c.fillText('SLOTS 1\u20138 (CLICK)', sx0, plot.y + 11);

      for (let s = 0; s < 8; s++) {
        const bx = sx0 + s * (bw + 4);
        const lv = clamp(this.smoothMeters[44 + s] || 0, 0, 1);
        c.fillStyle = 'rgba(0,0,0,0.5)';
        c.fillRect(bx, pT, bw, ph);
        c.strokeStyle = 'rgba(242,238,230,0.12)';
        c.strokeRect(bx + 0.5, pT + 0.5, bw - 1, ph - 1);

        const segs = 12;
        const gap = 2;
        const sh = (ph - 4 - gap * (segs - 1)) / segs;
        for (let k = 0; k < segs; k++) {
          const lit = lv >= (k + 1) / segs - 0.04;
          const sy = pB - 2 - (k + 1) * sh - k * gap;
          c.fillStyle = lit ? (k >= 10 ? '#d94236' : k >= 8 ? '#e5a93b' : '#7fa66d') : 'rgba(255,255,255,0.05)';
          c.fillRect(bx + 2, sy, Math.max(2, bw - 4), Math.max(2, sh));
        }

        c.fillStyle = 'rgba(242,238,230,0.62)';
        c.font = `600 8.5px ${FONT_MONO}`;
        c.textAlign = 'center';
        c.fillText(String(s + 1), bx + bw * 0.5, pB + 13);

        this._slotRects.push({ slot: s, x: bx, y: pT, w: bw, h: ph + 16 });
      }
    }
  }

  _renderFallbackCurve(c, plot) {
    const col = this._effectiveAccent();
    c.beginPath();
    for (let i = 0; i < 32; i++) {
      const v = clamp(this.smoothMeters[12 + i], 0, 1);
      const x = plot.x + (i / 31) * plot.w;
      const y = plot.y + plot.h - v * plot.h;
      if (i === 0) c.moveTo(x, y); else c.lineTo(x, y);
    }
    c.strokeStyle = col;
    c.lineWidth = 2.2;
    c.stroke();
  }

  // ---------------------------------------------------------------------------
  // Pointer, Wheel & Keyboard Interaction
  // ---------------------------------------------------------------------------

  _canvasCoords(e) {
    const r = this.canvas.getBoundingClientRect();
    return { x: e.clientX - r.left, y: e.clientY - r.top };
  }

  _hitTestHandle(x, y) {
    for (let i = 0; i < this._handles.length; i++) {
      const h = this._handles[i];
      if (!h.isPad && Math.hypot(x - h.x, y - h.y) <= (h.r || 7) + 12) {
        return h;
      }
    }
    for (let i = 0; i < this._handles.length; i++) {
      const h = this._handles[i];
      if (h.isPad && h.rect && x >= h.rect.x && x <= h.rect.x + h.rect.w && y >= h.rect.y && y <= h.rect.y + h.rect.h) {
        return h;
      }
    }
    return null;
  }

  _handlePointerDown(e) {
    if (!this.canvas || (e.button !== 0 && e.button !== 1)) return;
    const { x, y } = this._canvasCoords(e);
    this._pointerX = x;
    this._pointerY = y;

    if (e.button === 1) {
      e.preventDefault();
    }

    // 1. Clickable pills (left click only)
    if (e.button === 0) {
      for (let i = 0; i < this._pills.length; i++) {
        const p = this._pills[i];
        if (x >= p.x && x <= p.x + p.w && y >= p.y && y <= p.y + p.h) {
          p.onClick();
          this._dirty = true;
          this._wake();
          return;
        }
      }

      // 2. Clickable ToyBox Rack 8-slot bars
      for (let i = 0; i < this._slotRects.length; i++) {
        const sr = this._slotRects[i];
        if (x >= sr.x && x <= sr.x + sr.w && y >= sr.y && y <= sr.y + sr.h) {
          if (this.onSelectSlot) this.onSelectSlot(sr.slot);
          return;
        }
      }
    }

    // 3. Draggable handle or pad
    const hit = this._hitTestHandle(x, y);
    if (!hit) return;

    if (e.button === 0 && (e.altKey || e.ctrlKey || e.metaKey) && hit.reset) {
      e.preventDefault();
      hit.reset();
      this._crosshair = 'RESET TO DEFAULT';
      this._dirty = true;
      this._wake();
      return;
    }

    this._drag = {
      id: hit.id,
      pointerId: e.pointerId,
      button: e.button,
      moved: false,
      lastX: x,
      lastY: y,
      accX: x,
    };
    try { this.canvas.setPointerCapture(e.pointerId); } catch (_) { /* noop */ }
    if (e.button === 0 && hit.onDown) hit.onDown(x, y);
    this.canvas.style.cursor = 'grabbing';
    this._dirty = true;
    this._wake();
  }

  _handlePointerMove(e) {
    if (!this.canvas) return;
    const { x, y } = this._canvasCoords(e);
    this._pointerX = x;
    this._pointerY = y;
    this._crt?.setCursor(x / Math.max(1, this.width), y / Math.max(1, this.height));

    if (this._drag && this._drag.pointerId === e.pointerId) {
      const dx = x - this._drag.lastX;
      const dy = y - this._drag.lastY;
      this._drag.lastX = x;
      this._drag.lastY = y;
      if (Math.hypot(dx, dy) > 0.5) this._drag.moved = true;
      const fine = this._drag.button === 1 || e.shiftKey || e.ctrlKey || e.metaKey;

      if (this._drag.id === 'nb-orbit') {
        const next = clamp(this._getP(8) - (dy / 80) * (fine ? 0.2 : 1), 0, 1);
        this._emitParam(8, next);
        this._crosshair = `ORBIT ${Math.round(next * 100)}%`;
      } else {
        const active = this._handles.find((h) => h.id === this._drag.id);
        if (active && active.drag) {
          this._crosshair = active.drag(dx, dy, fine) || '';
        }
      }
      this._dirty = true;
      this._wake();
      return;
    }

    // Hover feedback
    let cursor = 'default';
    let overPill = this._pills.some((p) => x >= p.x && x <= p.x + p.w && y >= p.y && y <= p.y + p.h);
    let overSlot = this._slotRects.some((sr) => x >= sr.x && x <= sr.x + sr.w && y >= sr.y && y <= sr.y + sr.h);
    const hit = this._hitTestHandle(x, y);
    const nextHover = hit ? hit.id : null;
    if (overPill || overSlot) cursor = 'pointer';
    else if (hit) cursor = hit.isPad ? 'crosshair' : 'grab';
    this.canvas.style.cursor = cursor;

    if (nextHover !== this._hoverId) {
      this._hoverId = nextHover;
      this._crosshair = hit && hit.tag ? `${hit.tag} (drag · wheel · Shift=fine · mid/dbl/right=reset)` : '';
      this._dirty = true;
      this._wake();
    }
  }

  _handlePointerUp(e) {
    if (!this._drag || this._drag.pointerId !== e.pointerId) return;
    const endedDrag = this._drag;
    if (this.canvas && this.canvas.hasPointerCapture && this.canvas.hasPointerCapture(e.pointerId)) {
      try { this.canvas.releasePointerCapture(e.pointerId); } catch (_) { /* noop */ }
    }
    this._drag = null;
    if (endedDrag.button === 1 && !endedDrag.moved) {
      const active = this._handles.find((h) => h.id === endedDrag.id);
      if (active && active.reset) {
        active.reset();
        this._crosshair = 'RESET TO DEFAULT';
      } else {
        this._crosshair = '';
      }
    } else {
      this._crosshair = '';
    }
    if (this.canvas) this.canvas.style.cursor = 'default';
    this._dirty = true;
    this._wake();
  }

  _handlePointerLeave() {
    this._crt?.setCursor(-1, -1);
    if (this._drag) return;
    if (this._hoverId !== null) {
      this._hoverId = null;
      this._crosshair = '';
      this._dirty = true;
      this._wake();
    }
  }

  _handleContextMenu(e) {
    if (!this.canvas) return;
    const { x, y } = this._canvasCoords(e);
    const hit = this._hitTestHandle(x, y);
    if (hit && hit.reset) {
      e.preventDefault();
      e.stopPropagation();
      hit.reset();
      this._crosshair = 'RESET TO DEFAULT';
      this._pointerX = x;
      this._pointerY = y;
      this._dirty = true;
      this._wake();
    }
  }

  _handleDoubleClick(e) {
    const { x, y } = this._canvasCoords(e);
    const hit = this._hitTestHandle(x, y);
    if (hit && hit.reset) {
      hit.reset();
      this._crosshair = 'RESET TO DEFAULT';
      this._dirty = true;
      this._wake();
    }
  }

  _handleWheel(e) {
    const rawDelta = Math.abs(e.deltaY) >= Math.abs(e.deltaX) ? e.deltaY : e.deltaX;
    if (Math.abs(rawDelta) < 0.01) return;
    const { x, y } = this._canvasCoords(e);
    const hit = this._hitTestHandle(x, y)
      || this._handles.find((h) => !h.isPad && (h.wheel || h.drag))
      || this._handles.find((h) => h.wheel || h.drag);
    if (!hit) return;
    e.preventDefault();
    const dir = rawDelta < 0 ? 1 : -1;
    const fine = e.shiftKey || e.ctrlKey || e.metaKey;
    const msg = hit.wheel
      ? hit.wheel(dir, fine)
      : (hit.drag ? hit.drag(0, -dir * (fine ? 3 : 14), fine) : '');
    if (msg) this._crosshair = msg;
    this._pointerX = x;
    this._pointerY = y;
    this._dirty = true;
    this._wake();
  }

  _handleKeyDown(e) {
    const primary = this._handles.find((h) => !h.isPad && h.drag) || this._handles.find((h) => h.drag);
    if (!primary) return;
    const step = e.shiftKey ? 3 : 12;
    let dx = 0;
    let dy = 0;
    if (e.key === 'ArrowLeft') dx = -step;
    else if (e.key === 'ArrowRight') dx = step;
    else if (e.key === 'ArrowUp') dy = -step;
    else if (e.key === 'ArrowDown') dy = step;
    else if ((e.key === 'r' || e.key === 'R' || e.key === 'Home') && primary.reset) {
      e.preventDefault();
      primary.reset();
      this._crosshair = 'RESET TO DEFAULT';
      this._dirty = true;
      this._wake();
      return;
    } else {
      return;
    }
    e.preventDefault();
    this._crosshair = primary.drag(dx, dy, e.shiftKey) || '';
    this._dirty = true;
    this._wake();
  }
}
