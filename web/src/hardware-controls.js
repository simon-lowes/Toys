/**
 * TOYS Hardware Controls — Zero-Dependency ES Module
 * Tactile SVG/DOM rotary encoders, ANSI C16.5 ballistic VU meters,
 * segmented LED level/GR ladders, mechanical switches, and jewel pilot lamps.
 *
 * Lighting law: 315° (10:30 o'clock) overhead tungsten key light everywhere.
 * Palette rule: zero purple-on-dark, zero neon outer box-shadows.
 */

const SVG_NS = 'http://www.w3.org/2000/svg';
const STYLE_ID = 'hw-controls-style';

let uidCounter = 0;
const nextUid = (prefix = 'hw') => `${prefix}-${++uidCounter}`;

// ---------------------------------------------------------------------------
// 1. Parameter Skew, Bipolar & Formatting Utilities (§2.5 & §3.1)
// ---------------------------------------------------------------------------

/** Exact non-linear skew table mirrored from dsp/processors/ToyCatalog.cpp. */
const PARAM_SKEW_TABLE = Object.freeze({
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
});

const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);

const getNumericRange = (spec) => ({
  min: Number.isFinite(spec?.min) ? spec.min : 0,
  max: Number.isFinite(spec?.max) ? spec.max : 1,
  def: Number.isFinite(spec?.def) ? spec.def : (Number.isFinite(spec?.min) ? spec.min : 0),
  step: Number.isFinite(spec?.step) && spec.step > 0 ? spec.step : 0,
});

const isChoiceSpec = (spec) =>
  spec?.kind === 1 || (Array.isArray(spec?.choices) && spec.choices.length > 0 && spec?.kind !== 0 && spec?.kind !== 2);

const isBoolSpec = (spec) => spec?.kind === 2;

const roundToDecimals = (val, decimals) => {
  const f = Math.pow(10, decimals);
  return Math.round(val * f) / f;
};

const stepDecimals = (step) => {
  if (!step || step >= 1) return 0;
  const s = String(step);
  const dot = s.indexOf('.');
  if (dot >= 0) return Math.min(6, s.length - dot - 1);
  if (s.includes('e-')) return Math.min(6, Number(s.split('e-')[1]) || 2);
  return 2;
};

const quantizeValue = (val, spec) => {
  const { min, max, step } = getNumericRange(spec);
  let out = clamp(val, min, max);
  if (isChoiceSpec(spec) || isBoolSpec(spec)) {
    return clamp(Math.round(out), min, max);
  }
  if (step > 0) {
    const snapped = min + Math.round((out - min) / step) * step;
    out = clamp(roundToDecimals(snapped, stepDecimals(step)), min, max);
  }
  return Math.abs(out) < 1e-7 ? 0 : out;
};

/** Returns JUCE NormalisableRange skew factor for a given toy slug & param id. */
export function getParamSkew(toySlug, paramId) {
  if (!toySlug || !paramId) return 1.0;
  const key = String(toySlug).toLowerCase();
  const table = PARAM_SKEW_TABLE[key];
  if (!table) return 1.0;
  const skew = table[paramId];
  return Number.isFinite(skew) && skew > 0 ? skew : 1.0;
}

/** Returns true for continuous parameters spanning negative and positive values. */
export function isBipolarParam(spec) {
  if (!spec || isChoiceSpec(spec) || isBoolSpec(spec)) return false;
  const { min, max } = getNumericRange(spec);
  return min < 0 && max > 0;
}

/** Converts raw parameter value to normalized [0..1] using JUCE skew math. */
export function toNorm(val, spec, skew = 1) {
  const { min, max } = getNumericRange(spec);
  if (max <= min) return 0;
  const lin = clamp((Number(val) - min) / (max - min), 0, 1);
  const k = Number.isFinite(skew) && skew > 0 ? skew : 1;
  return k === 1 ? lin : Math.pow(lin, k);
}

/** Converts normalized [0..1] back to raw parameter value using inverse JUCE skew math. */
export function fromNorm(norm, spec, skew = 1) {
  const { min, max } = getNumericRange(spec);
  if (max <= min) return min;
  const t = clamp(Number(norm), 0, 1);
  const k = Number.isFinite(skew) && skew > 0 ? skew : 1;
  const curved = k === 1 ? t : Math.pow(t, 1 / k);
  return quantizeValue(min + (max - min) * curved, spec);
}

const fmtMinus = (str) => str.replace(/-/g, '\u2212');

const fmtSigned = (v, decimals) => {
  const clean = Math.abs(v) < 0.5 * Math.pow(10, -decimals) ? 0 : v;
  const abs = Math.abs(clean).toFixed(decimals);
  if (clean > 0) return `+${abs}`;
  if (clean < 0) return `\u2212${abs}`;
  return abs;
};

/** Formats a parameter value with studio typography & tabular precision. */
export function formatParamValue(spec, val) {
  if (!spec) return String(val ?? '');
  const num = Number.isFinite(Number(val)) ? Number(val) : getNumericRange(spec).def;

  if (isChoiceSpec(spec)) {
    const idx = clamp(Math.round(num), 0, Math.max(0, (spec.choices?.length || 1) - 1));
    return spec.choices?.[idx] ?? String(idx);
  }
  if (isBoolSpec(spec)) {
    return num >= 0.5 ? 'ON' : 'OFF';
  }

  const unit = (spec.unit || '').trim();
  const { min, max, step } = getNumericRange(spec);

  if (unit === 'Hz') {
    if (num >= 10000) return `${(num / 1000).toFixed(1)} kHz`;
    if (num >= 1000) return `${(num / 1000).toFixed(2)} kHz`;
    if (num >= 100) return `${Math.round(num)} Hz`;
    return `${num.toFixed(1)} Hz`;
  }
  if (unit === 'ms') {
    if (num >= 1000) return `${(num / 1000).toFixed(2)} s`;
    if (num >= 100) return `${Math.round(num)} ms`;
    return `${num.toFixed(1)} ms`;
  }
  if (unit === 's') {
    return num >= 10 ? `${num.toFixed(1)} s` : `${num.toFixed(2)} s`;
  }
  if (unit === 'dB') {
    return `${fmtSigned(num, 1)} dB`;
  }
  if (unit === 'st') {
    return `${fmtSigned(num, 1)} st`;
  }
  if (unit === 'ct') {
    return `${fmtSigned(Math.round(num), 0)} ct`;
  }
  if (unit === 'BPM') {
    return Math.abs(num - Math.round(num)) < 0.05
      ? `${Math.round(num)} BPM`
      : `${num.toFixed(1)} BPM`;
  }

  if (spec.id === 'offset' && min === -1 && max === 1) {
    const pct = Math.round(num * 100);
    if (Math.abs(pct) < 1) return 'C';
    return pct < 0 ? `L${Math.abs(pct)}` : `R${pct}`;
  }

  if (min === 0 && max <= 1.15) {
    return `${Math.round(num * 100)}%`;
  }
  if (min === -1 && max === 1) {
    return `${fmtSigned(Math.round(num * 100), 0)}%`;
  }
  if (spec.id === 'morph' && min === -0.5 && max === 0.5) {
    return `${fmtSigned(Math.round(num * 100), 0)}%`;
  }
  if (min === 0 && max === 10) {
    return num.toFixed(1);
  }
  if (step >= 1) return fmtMinus(String(Math.round(num)));
  if (step >= 0.1) return fmtMinus(num.toFixed(1));
  return fmtMinus(num.toFixed(2));
}

const NOTE_SEMITONES = Object.freeze({
  C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11,
});

function parseNoteToHz(raw) {
  const m = raw.match(/^([a-gA-G])([#b]?)(-?\d)\s*([+-]\d+(?:\.\d+)?)?$/);
  if (!m) return null;
  let semi = NOTE_SEMITONES[m[1].toUpperCase()];
  if (m[2] === '#') semi += 1;
  else if (m[2] === 'b') semi -= 1;
  const octave = Number(m[3]);
  const cents = m[4] ? Number(m[4]) : 0;
  const midi = (octave + 1) * 12 + semi + cents / 100;
  return 440 * Math.pow(2, (midi - 69) / 12);
}

function parseMusicalDivisionMs(raw, bpm) {
  const m = raw.match(/^(\d+)\s*\/\s*(\d+)\s*([tdTD.])?$/);
  if (!m) return null;
  const num = Number(m[1]);
  const den = Number(m[2]);
  if (!num || !den) return null;
  const safeBpm = Number.isFinite(bpm) && bpm > 0 ? bpm : 120;
  let mult = 1;
  const mod = (m[3] || '').toUpperCase();
  if (mod === 'T') mult = 2 / 3;
  else if (mod === 'D' || mod === '.') mult = 1.5;
  const quarterMs = 60000 / safeBpm;
  return quarterMs * (4 / den) * num * mult;
}

/**
 * Parses FabFilter/Goodhertz-style smart parameter text input.
 * Supports: `1k`, `2.4kHz`, `-3.5dB`, `250ms`, `1.2s`, `2x`, `0.5x`, `50%`,
 * `-25%`, `A4`, `C#3+13`, `1/8T`, `1/4D`, `+1oct`, `L50`, `R30`, `center`, choice labels.
 */
export function parseSmartParamInput(text, spec, ctx = {}) {
  if (text == null || !spec) return null;
  const raw = String(text).trim().replace(/\u2212/g, '-').replace(/,/g, '');
  if (!raw) return null;

  const { min, max, def } = getNumericRange(spec);
  const unit = (spec.unit || '').trim();
  const lower = raw.toLowerCase();
  const bpm = Number.isFinite(ctx?.bpm) ? ctx.bpm : 120;
  const currentVal = Number.isFinite(ctx?.currentValue) ? ctx.currentValue : def;

  if (isBoolSpec(spec)) {
    if (['on', '1', 'true', 'yes', 'y', 'active', 'enable', 'enabled'].includes(lower)) return 1;
    if (['off', '0', 'false', 'no', 'n', 'bypass', 'disable', 'disabled'].includes(lower)) return 0;
    return null;
  }

  if (isChoiceSpec(spec)) {
    const choices = spec.choices || [];
    const exact = choices.findIndex((c) => c.toLowerCase() === lower);
    if (exact >= 0) return exact;
    const prefix = choices.findIndex((c) => c.toLowerCase().startsWith(lower));
    if (prefix >= 0) return prefix;
    const substr = choices.findIndex((c) => c.toLowerCase().includes(lower));
    if (substr >= 0) return substr;
    const idxNum = Number(raw);
    if (Number.isInteger(idxNum) && idxNum >= min && idxNum <= max) return idxNum;
    return null;
  }

  // Named shortcuts
  if (['def', 'default', 'reset', 'init'].includes(lower)) return quantizeValue(def, spec);
  if (['min', 'minimum'].includes(lower)) return quantizeValue(min, spec);
  if (['max', 'maximum'].includes(lower)) return quantizeValue(max, spec);
  if (['center', 'centre', 'c', 'flat', 'zero', 'unity'].includes(lower)) {
    return quantizeValue(min <= 0 && max >= 0 ? 0 : def, spec);
  }

  // Pan shortcuts (L50 / R50)
  const panMatch = raw.match(/^([lLrR])\s*(\d+(?:\.\d+)?)\s*%?$/);
  if (panMatch && (spec.id === 'offset' || (min === -1 && max === 1))) {
    const sign = panMatch[1].toLowerCase() === 'l' ? -1 : 1;
    return quantizeValue(sign * (Number(panMatch[2]) / 100), spec);
  }

  // Octave shortcuts for pitch controls (+1oct, -2oct)
  const octMatch = raw.match(/^([+-]?\d+(?:\.\d+)?)\s*oct(?:ave)?s?$/i);
  if (octMatch && (unit === 'st' || unit === 'ct')) {
    const oct = Number(octMatch[1]);
    return quantizeValue(unit === 'ct' ? oct * 1200 : oct * 12, spec);
  }

  // Musical divisions (1/4, 1/8T, 1/4D, 1/16.)
  const divMs = parseMusicalDivisionMs(raw, bpm);
  if (divMs !== null) {
    if (unit === 'ms') return quantizeValue(divMs, spec);
    if (unit === 's') return quantizeValue(divMs / 1000, spec);
    if (unit === 'Hz') return quantizeValue(1000 / Math.max(divMs, 1), spec);
    return null;
  }

  // Musical note names (A4, C#3+13, Db4-5)
  if (unit === 'Hz') {
    const noteHz = parseNoteToHz(raw);
    if (noteHz !== null) return quantizeValue(noteHz, spec);
  }

  // Value + optional suffix
  const numMatch = raw.match(/^([+-]?(?:\d+\.?\d*|\.\d+))\s*([a-zA-Z%]*)$/);
  if (!numMatch) return null;

  const num = Number(numMatch[1]);
  if (!Number.isFinite(num)) return null;
  const suffix = (numMatch[2] || '').toLowerCase();

  let out = num;
  if (suffix === 'x') {
    if (num <= 0) return null;
    if (unit === 'dB') out = 20 * Math.log10(num);
    else if (unit === 'Hz' || unit === 'ms' || unit === 's' || unit === 'BPM') out = (currentVal || def || 1) * num;
    else out = num * (max <= 1.15 ? 1 : (def || 1));
  } else if (suffix === '%') {
    if (min === 0 && max <= 1.15) out = num / 100;
    else if (min === -1 && max === 1) out = num / 100;
    else if (spec.id === 'morph' && min === -0.5 && max === 0.5) out = num / 100;
    else out = min + (num / 100) * (max - min);
  } else if (suffix === 'k' || suffix === 'khz') {
    out = num * 1000;
  } else if (suffix === 'hz') {
    out = num;
  } else if (suffix === 'db') {
    out = num;
  } else if (suffix === 'ms') {
    out = unit === 's' ? num / 1000 : num;
  } else if (suffix === 's' || suffix === 'sec' || suffix === 'secs') {
    out = unit === 'ms' ? num * 1000 : num;
  } else if (suffix === 'st' || suffix === 'semi') {
    out = unit === 'ct' ? num * 100 : num;
  } else if (suffix === 'ct' || suffix === 'cent' || suffix === 'cents') {
    out = unit === 'st' ? num / 100 : num;
  } else if (suffix === 'bpm' || suffix === '') {
    out = num;
  } else {
    return null;
  }

  return quantizeValue(out, spec);
}

// ---------------------------------------------------------------------------
// 1b. Tempo-Synced Pre-Delay Divisions, Wheel Normalization & Context Menu
// ---------------------------------------------------------------------------

/** Exact 15 musical divisions mirrored from dsp/include/toys/DspPrimitives.h. */
export const PRE_DELAY_DIVISIONS = Object.freeze([
  '1/64T', '1/64', '1/32T', '1/64D', '1/32',
  '1/16T', '1/32D', '1/16', '1/8T', '1/16D',
  '1/8', '1/4T', '1/8D', '1/4', '1/2',
]);

export const PRE_DELAY_DIV_BEATS = Object.freeze([
  1 / 24, 0.0625, 1 / 12, 0.09375, 0.125,
  1 / 6, 0.1875, 0.25, 1 / 3, 0.375,
  0.5, 2 / 3, 0.75, 1.0, 2.0,
]);

/** Converts pre-delay division index [0..14] and BPM to milliseconds clamped [0..2000]. */
export function preDelayDivisionToMs(idx, bpm = 120) {
  const safeIdx = clamp(Math.round(Number(idx) || 0), 0, PRE_DELAY_DIV_BEATS.length - 1);
  const rawBpm = Number(bpm);
  const safeBpm = Number.isFinite(rawBpm) && rawBpm > 1 ? clamp(rawBpm, 30, 300) : 120;
  return clamp((60000 / safeBpm) * PRE_DELAY_DIV_BEATS[safeIdx], 0, 2000);
}

/** Normalizes wheel delta across vertical/OS Shift+Wheel deltaX swaps and delta modes. */
function normalizeWheelDelta(e) {
  let d = Math.abs(e.deltaY) >= Math.abs(e.deltaX) ? e.deltaY : e.deltaX;
  if (e.deltaMode === 1) d *= 16;
  else if (e.deltaMode === 2) d *= 100;
  return d;
}

function createLockBadge() {
  const badge = document.createElement('span');
  badge.className = 'hw-knob-lock-badge';
  badge.setAttribute('aria-hidden', 'true');
  badge.textContent = '\uD83D\uDD12';
  return badge;
}

let paramClipboard = null; // { rawValue, formatted, unit }
let activeCtxMenuEl = null;
let activeCtxCleanup = null;

function closeParamContextMenu(restoreFocus = false) {
  const menu = activeCtxMenuEl;
  const cleanup = activeCtxCleanup;
  activeCtxCleanup = null;
  if (cleanup) cleanup(restoreFocus);
  if (menu) {
    try {
      if (typeof menu.hidePopover === 'function' && menu.matches(':popover-open')) {
        menu.hidePopover();
      }
    } catch (_) { /* noop */ }
    menu.classList.remove('is-open-fallback');
  }
}

/**
 * Opens a singleton top-layer pro-audio context menu for a hardware parameter.
 * Supports Reset, Exact Value entry, Choice/Bool radios, Tempo Divisions, Landmarks,
 * Copy/Paste, and Lock Parameter Across Preset Changes.
 */
export function openParamContextMenu(triggerEl, clientX, clientY, spec, currentVal, opts = {}) {
  if (typeof document === 'undefined') return;
  ensureStyles();
  closeParamContextMenu(false);

  let menu = document.getElementById('hw-param-ctx-menu');
  if (!menu) {
    menu = document.createElement('div');
    menu.id = 'hw-param-ctx-menu';
    menu.className = 'hw-ctx-menu';
    menu.setAttribute('popover', 'manual');
    menu.setAttribute('role', 'menu');
    menu.tabIndex = -1;
    document.body.appendChild(menu);
  }
  activeCtxMenuEl = menu;
  menu.replaceChildren();

  const { min, max, def } = getNumericRange(spec);
  const bpm = Number.isFinite(opts.bpm) ? opts.bpm : 120;
  const skew = Number.isFinite(opts.skew) && opts.skew > 0 ? opts.skew : 1;
  const formattedCurrent = formatParamValue(spec, currentVal);
  const locked = Boolean(typeof opts.isLocked === 'function' ? opts.isLocked() : opts.isLocked);

  const addHeader = (text) => {
    const h = document.createElement('div');
    h.className = 'hw-ctx-header';
    h.setAttribute('role', 'presentation');
    h.textContent = text;
    menu.appendChild(h);
  };
  const addSubhead = (text) => {
    const s = document.createElement('div');
    s.className = 'hw-ctx-subhead';
    s.setAttribute('role', 'presentation');
    s.textContent = text;
    menu.appendChild(s);
  };
  const addSep = () => {
    const sep = document.createElement('div');
    sep.className = 'hw-ctx-sep';
    sep.setAttribute('role', 'separator');
    menu.appendChild(sep);
  };
  const addItem = ({ label, hint = '', role = 'menuitem', checked = null, disabled = false, onPick }) => {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'hw-ctx-item';
    btn.setAttribute('role', role);
    if (role === 'menuitemcheckbox' || role === 'menuitemradio') {
      btn.setAttribute('aria-checked', checked ? 'true' : 'false');
    }
    if (disabled) btn.disabled = true;

    const left = document.createElement('span');
    left.style.cssText = 'display:inline-flex;align-items:center;gap:6px;min-width:0;';
    if (role === 'menuitemcheckbox' || role === 'menuitemradio') {
      const check = document.createElement('span');
      check.className = 'hw-ctx-check';
      check.setAttribute('aria-hidden', 'true');
      check.textContent = checked ? (role === 'menuitemradio' ? '\u25CF' : '\u2713') : '';
      left.appendChild(check);
    }
    const textSpan = document.createElement('span');
    textSpan.textContent = label;
    left.appendChild(textSpan);
    btn.appendChild(left);

    if (hint) {
      const h = document.createElement('span');
      h.className = 'hw-ctx-hint';
      h.textContent = hint;
      btn.appendChild(h);
    }

    if (!disabled) {
      btn.addEventListener('click', (ev) => {
        ev.preventDefault();
        ev.stopPropagation();
        closeParamContextMenu(true);
        if (typeof onPick === 'function') onPick();
      });
    }
    menu.appendChild(btn);
    return btn;
  };

  addHeader(`${spec?.name || 'Parameter'} \u00B7 ${formattedCurrent}`);
  addItem({
    label: `Reset to Default (${formatParamValue(spec, def)})`,
    hint: 'Mid/Dbl',
    onPick: () => opts.onSelect?.(def),
  });

  if (typeof opts.onEnterValue === 'function') {
    addItem({
      label: 'Enter Exact Value\u2026',
      hint: 'Enter',
      onPick: () => opts.onEnterValue(),
    });
  }

  addSep();

  if (isChoiceSpec(spec) && Array.isArray(spec.choices) && spec.choices.length <= 16) {
    addSubhead('Select Option');
    const curIdx = Math.round(Number(currentVal) || 0);
    spec.choices.forEach((choiceText, idx) => {
      addItem({
        label: choiceText,
        role: 'menuitemradio',
        checked: idx === curIdx,
        onPick: () => opts.onSelect?.(idx),
      });
    });
  } else if (isBoolSpec(spec)) {
    addSubhead('State');
    const isOn = Number(currentVal) >= 0.5;
    addItem({ label: 'ON', role: 'menuitemradio', checked: isOn, onPick: () => opts.onSelect?.(1) });
    addItem({ label: 'OFF', role: 'menuitemradio', checked: !isOn, onPick: () => opts.onSelect?.(0) });
  } else if (spec?.unit === 'ms' || spec?.unit === 's') {
    const safeBpm = Math.round(clamp(bpm > 1 ? bpm : 120, 30, 300));
    addSubhead(`Tempo Divisions @ ${safeBpm} BPM`);
    if (min === 0) {
      addItem({ label: formatParamValue(spec, 0), hint: 'Zero', onPick: () => opts.onSelect?.(0) });
    }
    const quickDivs = ['1/64', '1/32', '1/16T', '1/16', '1/8T', '1/16D', '1/8', '1/4T', '1/8D', '1/4', '1/2'];
    for (const dLabel of quickDivs) {
      const dIdx = PRE_DELAY_DIVISIONS.indexOf(dLabel);
      if (dIdx < 0) continue;
      const ms = preDelayDivisionToMs(dIdx, safeBpm);
      const val = spec.unit === 's' ? ms / 1000 : ms;
      if (val >= min - 1e-6 && val <= max + 1e-6) {
        addItem({
          label: dLabel,
          hint: formatParamValue(spec, quantizeValue(val, spec)),
          onPick: () => opts.onSelect?.(quantizeValue(val, spec)),
        });
      }
    }
  } else if (isBipolarParam(spec)) {
    addSubhead('Quick Set');
    const midNeg = quantizeValue(min * 0.5, spec);
    const midPos = quantizeValue(max * 0.5, spec);
    addItem({ label: 'Minimum', hint: formatParamValue(spec, min), onPick: () => opts.onSelect?.(min) });
    addItem({ label: '\u221250%', hint: formatParamValue(spec, midNeg), onPick: () => opts.onSelect?.(midNeg) });
    addItem({ label: 'Center', hint: formatParamValue(spec, 0), onPick: () => opts.onSelect?.(0) });
    addItem({ label: '+50%', hint: formatParamValue(spec, midPos), onPick: () => opts.onSelect?.(midPos) });
    addItem({ label: 'Maximum', hint: formatParamValue(spec, max), onPick: () => opts.onSelect?.(max) });
  } else {
    addSubhead('Quick Set');
    for (const frac of [0, 0.25, 0.5, 0.75, 1]) {
      const qv = fromNorm(frac, spec, skew);
      addItem({
        label: `${Math.round(frac * 100)}%`,
        hint: formatParamValue(spec, qv),
        onPick: () => opts.onSelect?.(qv),
      });
    }
  }

  addSep();
  addItem({
    label: 'Copy Value',
    hint: formattedCurrent,
    onPick: () => {
      paramClipboard = { rawValue: Number(currentVal), formatted: formattedCurrent, unit: spec?.unit || '' };
      try { navigator.clipboard?.writeText?.(formattedCurrent)?.catch?.(() => {}); } catch (_) { /* noop */ }
    },
  });
  addItem({
    label: 'Paste Value',
    hint: paramClipboard ? paramClipboard.formatted : 'Empty',
    disabled: !paramClipboard,
    onPick: () => {
      if (!paramClipboard) return;
      const parsed = parseSmartParamInput(paramClipboard.formatted, spec, { bpm, currentValue: currentVal });
      if (parsed !== null) {
        opts.onSelect?.(parsed);
      } else if (Number.isFinite(paramClipboard.rawValue)) {
        opts.onSelect?.(quantizeValue(paramClipboard.rawValue, spec));
      }
    },
  });

  if (typeof opts.onToggleLock === 'function') {
    addSep();
    addItem({
      label: 'Lock Parameter (Preset Safe)',
      role: 'menuitemcheckbox',
      checked: locked,
      onPick: () => opts.onToggleLock(),
    });
    if (typeof opts.onUnlockAll === 'function') {
      addItem({
        label: 'Unlock All Parameters',
        onPick: () => opts.onUnlockAll(),
      });
    }
  }

  // Show top-layer popover (or CSS class fallback) and viewport-clamp position.
  menu.style.left = '0px';
  menu.style.top = '0px';
  try {
    if (typeof menu.showPopover === 'function') menu.showPopover();
    else menu.classList.add('is-open-fallback');
  } catch (_) {
    menu.classList.add('is-open-fallback');
  }

  const vw = window.innerWidth || 1024;
  const vh = window.innerHeight || 768;
  const rect = menu.getBoundingClientRect();
  let left = clientX;
  let top = clientY;
  if (left + rect.width > vw - 8) left = Math.max(8, clientX - rect.width);
  if (top + rect.height > vh - 8) top = Math.max(8, clientY - rect.height);
  left = clamp(left, 8, Math.max(8, vw - rect.width - 8));
  top = clamp(top, 8, Math.max(8, vh - rect.height - 8));
  menu.style.left = `${Math.round(left)}px`;
  menu.style.top = `${Math.round(top)}px`;

  const enabledItems = () => Array.from(menu.querySelectorAll('button.hw-ctx-item:not(:disabled)'));
  const onMenuKey = (e) => {
    const items = enabledItems();
    const cur = items.indexOf(document.activeElement);
    if (e.key === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      closeParamContextMenu(true);
    } else if (e.key === 'ArrowDown') {
      e.preventDefault();
      items[(cur + 1 + items.length) % Math.max(1, items.length)]?.focus();
    } else if (e.key === 'ArrowUp') {
      e.preventDefault();
      items[(cur - 1 + items.length) % Math.max(1, items.length)]?.focus();
    } else if (e.key === 'Home') {
      e.preventDefault();
      items[0]?.focus();
    } else if (e.key === 'End') {
      e.preventDefault();
      items[items.length - 1]?.focus();
    } else if (e.key === 'Tab') {
      closeParamContextMenu(false);
    } else if ((e.key === 'Enter' || e.key === ' ') && cur >= 0) {
      e.preventDefault();
      items[cur].click();
    }
  };
  const onOutsidePointer = (e) => {
    if (!menu.contains(e.target)) closeParamContextMenu(false);
  };
  const onViewportChange = () => closeParamContextMenu(false);

  document.addEventListener('pointerdown', onOutsidePointer, true);
  menu.addEventListener('keydown', onMenuKey);
  window.addEventListener('scroll', onViewportChange, true);
  window.addEventListener('resize', onViewportChange);

  activeCtxCleanup = (restoreFocus) => {
    document.removeEventListener('pointerdown', onOutsidePointer, true);
    menu.removeEventListener('keydown', onMenuKey);
    window.removeEventListener('scroll', onViewportChange, true);
    window.removeEventListener('resize', onViewportChange);
    if (restoreFocus && triggerEl && typeof triggerEl.focus === 'function') {
      try { triggerEl.focus({ preventScroll: true }); } catch (_) { /* noop */ }
    }
  };

  requestAnimationFrame(() => {
    enabledItems()[0]?.focus({ preventScroll: true });
  });
}

// ---------------------------------------------------------------------------
// 1c. 3D Raytraced Hardware Sprite Preloader (Blender Cycles WebP Strips)
// ---------------------------------------------------------------------------

const HW_ASSET_VER = 'v=1.0.0-b24';
let spritesPreloaded = false;
const SPRITE_ASSETS = Object.freeze({
  bakelite: `./assets/hardware/knob-bakelite.webp?${HW_ASSET_VER}`,
  collet: `./assets/hardware/knob-collet.webp?${HW_ASSET_VER}`,
  fluted: `./assets/hardware/knob-fluted.webp?${HW_ASSET_VER}`,
  chickenhead: `./assets/hardware/knob-chickenhead.webp?${HW_ASSET_VER}`,
  toggle: `./assets/hardware/switch-toggle.webp?${HW_ASSET_VER}`,
  vu: `./assets/hardware/vu-frame.webp?${HW_ASSET_VER}`,
});

function preload3dSprites() {
  if (spritesPreloaded || typeof document === 'undefined' || typeof Image === 'undefined') return;
  spritesPreloaded = true;
  for (const [key, url] of Object.entries(SPRITE_ASSETS)) {
    const img = new Image();
    img.decoding = 'async';
    img.onload = () => {
      document.documentElement.dataset[`hw3d${key[0].toUpperCase()}${key.slice(1)}`] = '1';
    };
    img.onerror = () => {
      /* SVG fallback stays visible if asset is unavailable */
    };
    img.src = url;
  }
}

// ---------------------------------------------------------------------------
// 2. Singleton Stylesheet Injection (.hw-* prefix, CSS var themed)
// ---------------------------------------------------------------------------

function ensureStyles() {
  if (typeof document === 'undefined') return;
  preload3dSprites();
  if (document.getElementById(STYLE_ID)) return;

  const style = document.createElement('style');
  style.id = STYLE_ID;
  style.textContent = `
.hw-knob,
.hw-vu,
.hw-ladder,
.hw-switch,
.hw-jewel {
  --hw-ink: var(--ink-primary, #f2eee6);
  --hw-ink-2: var(--ink-secondary, #bbb5aa);
  --hw-ink-muted: var(--ink-muted, #8a857b);
  --hw-accent: var(--fp-accent, var(--accent, #d95d39));
  --hw-warm: var(--accent-warm, #d48c38);
  --hw-recess: var(--bg-recess, #0d0e10);
  --hw-led-ok: var(--led-ok, #68b25e);
  --hw-led-amber: var(--led-amber, #e5a93b);
  --hw-led-hot: var(--led-hot, #d94236);
  --hw-font-ui: var(--font-display, 'Space Grotesk', system-ui, -apple-system, sans-serif);
  --hw-font-mono: var(--font-mono, 'JetBrains Mono', ui-monospace, SFMono-Regular, monospace);
  box-sizing: border-box;
  font-family: var(--hw-font-ui);
}

.hw-knob *,
.hw-vu *,
.hw-ladder *,
.hw-switch *,
.hw-jewel * {
  box-sizing: border-box;
}

/* ---- Rotary Knob ---- */
.hw-knob {
  display: inline-flex;
  flex-direction: column;
  align-items: center;
  gap: 3px;
  min-width: 48px;
  contain: layout style;
  user-select: none;
  -webkit-user-select: none;
  color: var(--hw-ink);
}

.hw-knob.is-compact {
  min-width: 40px;
  gap: 2px;
}

.hw-knob-label {
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.1em;
  text-transform: uppercase;
  color: var(--fp-ink, var(--hw-ink));
  opacity: 0.88;
  text-align: center;
  line-height: 1.15;
  max-width: 100%;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  text-shadow: 0 1px 0 rgba(0, 0, 0, 0.55);
}

.hw-knob.is-compact .hw-knob-label {
  font-size: 8.5px;
  letter-spacing: 0.08em;
}

.hw-knob-dial {
  position: relative;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  min-width: 44px;
  min-height: 44px;
  border-radius: 50%;
  cursor: ns-resize;
  touch-action: pan-x;
  padding: 0;
  background: transparent;
  outline: none;
}

.hw-knob.is-compact .hw-knob-dial {
  min-width: 34px;
  min-height: 34px;
}

.hw-knob-dial:focus-visible {
  outline: 2px solid var(--hw-ink);
  outline-offset: 2px;
}

.hw-knob-dial[data-dragging="true"] {
  cursor: grabbing;
}

.hw-knob-svg {
  display: block;
  overflow: visible;
  pointer-events: none;
  position: relative;
  z-index: 1;
}

.hw-knob-sprite {
  position: absolute;
  inset: -2%;
  background-repeat: no-repeat;
  background-size: 4900% 100%;
  background-position: 0% 0%;
  pointer-events: none;
  z-index: 2;
  opacity: 0;
  transition: opacity 140ms ease;
}

html[data-hw3d-bakelite="1"] .hw-style-bakelite .hw-knob-sprite,
html[data-hw3d-collet="1"] .hw-style-collet .hw-knob-sprite,
html[data-hw3d-collet="1"] .hw-style-mini .hw-knob-sprite,
html[data-hw3d-fluted="1"] .hw-style-fluted .hw-knob-sprite,
html[data-hw3d-chickenhead="1"] .hw-style-chickenhead .hw-knob-sprite {
  opacity: 1;
}

html[data-hw3d-bakelite="1"] .hw-style-bakelite :is(.hw-knob-rotor, .hw-knob-shadow-wrap, .hw-knob-aniso),
html[data-hw3d-collet="1"] .hw-style-collet :is(.hw-knob-rotor, .hw-knob-shadow-wrap, .hw-knob-aniso),
html[data-hw3d-collet="1"] .hw-style-mini :is(.hw-knob-rotor, .hw-knob-shadow-wrap, .hw-knob-aniso),
html[data-hw3d-fluted="1"] .hw-style-fluted :is(.hw-knob-rotor, .hw-knob-shadow-wrap, .hw-knob-aniso),
html[data-hw3d-chickenhead="1"] .hw-style-chickenhead :is(.hw-knob-rotor, .hw-knob-shadow-wrap, .hw-knob-aniso) {
  opacity: 0;
}

.hw-knob-lock-badge {
  z-index: 4;
}

.hw-knob-readout {
  appearance: none;
  background: rgba(10, 11, 13, 0.55);
  border: 1px solid rgba(255, 248, 232, 0.08);
  border-radius: 3px;
  color: var(--hw-ink);
  font-family: var(--hw-font-mono);
  font-variant-numeric: tabular-nums;
  font-size: 10.5px;
  font-weight: 500;
  line-height: 1.15;
  min-height: 20px;
  width: 100%;
  min-width: 0;
  max-width: 100%;
  overflow: hidden;
  text-overflow: ellipsis;
  padding: 2px 4px;
  text-align: center;
  white-space: nowrap;
  cursor: text;
  box-shadow: inset 0 1px 2px rgba(0, 0, 0, 0.6);
  transition: border-color 120ms ease, background-color 120ms ease;
}

.hw-knob-readout:hover {
  border-color: var(--hw-knob-accent, var(--hw-accent));
  background: rgba(14, 15, 18, 0.78);
}

.hw-knob-readout:focus-visible {
  outline: 2px solid var(--hw-ink);
  outline-offset: 1px;
}

.hw-knob.is-compact .hw-knob-readout {
  font-size: 9px;
  min-height: 16px;
  width: 100%;
  min-width: 0;
  max-width: 100%;
  padding: 1px 3px;
}

.hw-knob-input {
  width: 100%;
  max-width: 100%;
  min-height: 20px;
  padding: 1px 4px;
  border-radius: 3px;
  border: 1px solid var(--hw-knob-accent, var(--hw-accent));
  background: #0d0e10;
  color: #f6f0e4;
  font-family: var(--hw-font-mono);
  font-variant-numeric: tabular-nums;
  font-size: 10.5px;
  text-align: center;
  outline: none;
}

.hw-knob-input:focus-visible {
  outline: 2px solid var(--hw-ink);
  outline-offset: 1px;
}

/* ---- Analog Ballistic VU Meter ---- */
.hw-vu {
  display: inline-flex;
  flex-direction: column;
  align-items: center;
  gap: 3px;
}

.hw-vu-bezel {
  position: relative;
  border-radius: 5px;
  padding: 4px;
  background: linear-gradient(155deg, #27292c 0%, #17181a 55%, #0d0e10 100%);
  border: 1px solid rgba(0, 0, 0, 0.85);
  box-shadow:
    inset 0 1px 0 rgba(255, 248, 232, 0.14),
    inset 0 -1px 0 rgba(0, 0, 0, 0.75),
    0 2px 6px rgba(0, 0, 0, 0.55);
}

.hw-vu-screen {
  position: relative;
  border-radius: 3px;
  overflow: hidden;
  border: 1px solid rgba(0, 0, 0, 0.9);
  box-shadow: inset 0 3px 9px rgba(0, 0, 0, 0.72);
}

.hw-vu-svg {
  display: block;
}

.hw-vu-3d-frame {
  position: absolute;
  inset: -2px;
  pointer-events: none;
  background-repeat: no-repeat;
  background-size: 100% 100%;
  background-position: center;
  z-index: 3;
  opacity: 0;
  transition: opacity 160ms ease;
}

html[data-hw3d-vu="1"] .hw-vu-3d-frame {
  opacity: 1;
}

.hw-vu-label {
  font-family: var(--hw-font-mono);
  font-size: 8.5px;
  font-weight: 600;
  letter-spacing: 0.14em;
  text-transform: uppercase;
  color: var(--hw-ink-2);
  opacity: 0.85;
}

/* ---- Segmented LED Ladder ---- */
.hw-ladder {
  display: inline-flex;
  flex-direction: column;
  align-items: center;
  gap: 3px;
}

.hw-ladder-wrap {
  display: inline-flex;
  align-items: stretch;
  gap: 4px;
}

.hw-ladder-trough {
  display: flex;
  flex-direction: column-reverse;
  gap: 2px;
  padding: 3px;
  border-radius: 3px;
  background: #0d0c0b;
  border: 1px solid rgba(0, 0, 0, 0.85);
  box-shadow:
    inset 0 2px 5px rgba(0, 0, 0, 0.88),
    inset 0 -1px 0 rgba(255, 248, 232, 0.08),
    0 1px 0 rgba(255, 248, 232, 0.06);
}

.hw-ladder.is-gr .hw-ladder-trough {
  flex-direction: column;
}

.hw-ladder.is-horizontal .hw-ladder-trough {
  flex-direction: row;
  align-items: center;
}

.hw-ladder.is-horizontal.is-gr .hw-ladder-trough {
  flex-direction: row-reverse;
}

.hw-led {
  display: block;
  width: 12px;
  height: 4px;
  border-radius: 1px;
  border: 1px solid rgba(0, 0, 0, 0.55);
  background: #1f241d;
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.05);
  transition: background-color 45ms linear;
}

.hw-ladder.is-horizontal .hw-led {
  width: 6px;
  height: 10px;
}

.hw-led[data-zone="ok"] { background: #1c271b; }
.hw-led[data-zone="amber"] { background: #2c2414; }
.hw-led[data-zone="hot"] { background: #2d1614; }

.hw-led.is-lit[data-zone="ok"] {
  background: linear-gradient(180deg, #98dc8a 0%, var(--hw-led-ok) 65%, #427d3a 100%);
  border-color: rgba(152, 220, 138, 0.35);
}

.hw-led.is-lit[data-zone="amber"] {
  background: linear-gradient(180deg, #ffd47a 0%, var(--hw-led-amber) 65%, #a87119 100%);
  border-color: rgba(255, 212, 122, 0.38);
}

.hw-led.is-lit[data-zone="hot"] {
  background: linear-gradient(180deg, #ff806e 0%, var(--hw-led-hot) 65%, #8f2219 100%);
  border-color: rgba(255, 136, 118, 0.42);
}

.hw-led.is-peak {
  filter: brightness(1.22);
}

.hw-ladder-scale {
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  font-family: var(--hw-font-mono);
  font-variant-numeric: tabular-nums;
  font-size: 7.5px;
  line-height: 1;
  color: var(--hw-ink-muted);
  padding: 2px 0;
}

.hw-ladder-label {
  font-family: var(--hw-font-mono);
  font-size: 8px;
  font-weight: 600;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  color: var(--hw-ink-2);
  opacity: 0.85;
}

/* ---- Hardware Switches ---- */
.hw-switch {
  display: inline-flex;
  flex-direction: column;
  align-items: center;
  gap: 4px;
  user-select: none;
  -webkit-user-select: none;
}

.hw-switch-legend {
  font-size: 9px;
  font-weight: 600;
  letter-spacing: 0.11em;
  text-transform: uppercase;
  color: var(--fp-ink, var(--hw-ink));
  opacity: 0.86;
  text-shadow: 0 1px 0 rgba(0, 0, 0, 0.55);
  white-space: nowrap;
}

/* Illuminated Switchcraft Pushbutton */
.hw-pb-bezel {
  display: inline-flex;
  padding: 3px;
  border-radius: 4px;
  background: #0b0c0e;
  border: 1px solid rgba(0, 0, 0, 0.85);
  box-shadow:
    inset 0 2px 4px rgba(0, 0, 0, 0.88),
    0 1px 0 rgba(255, 248, 232, 0.1);
}

.hw-sw-btn {
  appearance: none;
  min-width: 58px;
  min-height: 30px;
  padding: 5px 10px;
  border-radius: 2px;
  border: 1px solid rgba(0, 0, 0, 0.72);
  font-family: var(--hw-font-ui);
  font-size: 9.5px;
  font-weight: 700;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  color: rgba(242, 238, 230, 0.68);
  cursor: pointer;
  background: linear-gradient(180deg, var(--hw-cap-hi, #3a2b18) 0%, var(--hw-cap-lo, #21180e) 100%);
  box-shadow:
    inset 0 1px 0 rgba(255, 248, 232, 0.2),
    0 3px 0 #070809,
    0 5px 8px rgba(0, 0, 0, 0.55);
  transition: transform 65ms ease, box-shadow 65ms ease, color 90ms ease;
}

.hw-sw-btn.is-compact {
  min-width: 44px;
  min-height: 24px;
  padding: 3px 7px;
  font-size: 8.5px;
}

.hw-sw-btn[aria-pressed="true"] {
  transform: translateY(1.5px);
  color: #fff8eb;
  text-shadow: 0 1px 2px rgba(0, 0, 0, 0.55);
  background: radial-gradient(circle at 50% 48%, var(--hw-lit-core, #ffe4b5) 0%, var(--hw-lit-mid, #d98c28) 46%, var(--hw-lit-edge, #6b3c0c) 100%);
  box-shadow:
    inset 0 1px 0 rgba(255, 248, 232, 0.42),
    inset 0 0 8px rgba(255, 232, 180, 0.3),
    0 1px 0 #070809,
    0 2px 4px rgba(0, 0, 0, 0.6);
}

.hw-sw-btn:focus-visible {
  outline: 2px solid var(--hw-ink);
  outline-offset: 3px;
}

/* Chrome Bat-Handle Toggle */
.hw-toggle-row {
  display: inline-flex;
  flex-direction: column;
  align-items: center;
  gap: 2px;
}

.hw-toggle-pos-label {
  font-family: var(--hw-font-mono);
  font-size: 7.5px;
  font-weight: 600;
  letter-spacing: 0.08em;
  text-transform: uppercase;
  color: var(--hw-ink-muted);
  line-height: 1;
}

.hw-toggle-pos-label.is-active {
  color: var(--hw-ink);
}

.hw-sw-toggle {
  appearance: none;
  position: relative;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 38px;
  height: 44px;
  padding: 0;
  margin: 0;
  border: 0;
  background: transparent;
  cursor: pointer;
  border-radius: 6px;
}

.hw-switch.is-compact .hw-sw-toggle {
  width: 30px;
  height: 36px;
}

.hw-sw-toggle:focus-visible {
  outline: 2px solid var(--hw-ink);
  outline-offset: 1px;
}

.hw-sw-toggle svg {
  display: block;
  overflow: visible;
  pointer-events: none;
  position: relative;
  z-index: 2;
}

.hw-toggle-sprite {
  position: absolute;
  inset: 0;
  background-repeat: no-repeat;
  background-size: 200% 100%;
  background-position: 0% 0%;
  pointer-events: none;
  z-index: 1;
  opacity: 0;
  transition: opacity 140ms ease;
  filter: drop-shadow(0 2px 3px rgba(0, 0, 0, 0.55));
}

html[data-hw3d-toggle="1"] .hw-toggle-sprite {
  opacity: 1;
}

html[data-hw3d-toggle="1"] .hw-sw-toggle svg .hw-toggle-svg-body {
  opacity: 0;
}

/* Interlocked Ratio / Selector Bank */
.hw-bank-wrap {
  display: inline-flex;
  flex-direction: column;
  align-items: stretch;
  gap: 2px;
}

.hw-bank-sublabels {
  display: flex;
  gap: 2px;
  padding: 0 3px;
}

.hw-bank-sublabel {
  flex: 1 1 0;
  min-width: 28px;
  text-align: center;
  font-family: var(--hw-font-mono);
  font-size: 7.5px;
  letter-spacing: 0.06em;
  text-transform: uppercase;
  color: var(--hw-ink-muted);
}

.hw-bank-trough {
  display: inline-flex;
  flex-wrap: wrap;
  gap: 2px;
  padding: 3px;
  border-radius: 4px;
  background: #0e0f11;
  border: 1px solid rgba(0, 0, 0, 0.85);
  box-shadow:
    inset 0 2px 4px rgba(0, 0, 0, 0.85),
    0 1px 0 rgba(255, 248, 232, 0.09);
}

.hw-bank-key {
  appearance: none;
  position: relative;
  flex: 1 1 auto;
  min-width: 30px;
  min-height: 26px;
  padding: 4px 8px 6px;
  border-radius: 2px;
  border: 1px solid rgba(0, 0, 0, 0.72);
  font-family: var(--hw-font-ui);
  font-size: 9px;
  font-weight: 700;
  letter-spacing: 0.06em;
  text-transform: uppercase;
  color: rgba(236, 230, 216, 0.72);
  cursor: pointer;
  background: linear-gradient(180deg, #323438 0%, #232528 60%, #1b1d20 100%);
  box-shadow:
    inset 0 1px 0 rgba(255, 248, 232, 0.14),
    0 2px 0 #070809;
  transition: transform 60ms ease, background 80ms ease, color 80ms ease;
}

.hw-bank-key.is-compact {
  min-width: 24px;
  min-height: 22px;
  padding: 2px 5px 5px;
  font-size: 8px;
}

.hw-bank-key::after {
  content: '';
  position: absolute;
  left: 5px;
  right: 5px;
  bottom: 2px;
  height: 2px;
  border-radius: 1px;
  background: rgba(20, 20, 22, 0.85);
}

.hw-bank-key[aria-checked="true"] {
  transform: translateY(1.2px);
  color: #fff6e6;
  background: linear-gradient(180deg, #212224 0%, #161719 100%);
  box-shadow:
    inset 0 2px 3px rgba(0, 0, 0, 0.78),
    0 0.5px 0 #070809;
}

.hw-bank-key[aria-checked="true"]::after {
  background: var(--hw-bank-accent, var(--hw-accent));
  box-shadow: 0 0 4px var(--hw-bank-accent, var(--hw-accent));
}

.hw-bank-key:focus-visible {
  outline: 2px solid var(--hw-ink);
  outline-offset: 2px;
  z-index: 1;
}

/* Jewel Pilot Lamp */
.hw-jewel {
  display: inline-flex;
  align-items: center;
  gap: 5px;
}

.hw-jewel-svg {
  display: block;
  overflow: visible;
}

.hw-jewel-label {
  font-family: var(--hw-font-mono);
  font-size: 8px;
  font-weight: 600;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  color: var(--hw-ink-2);
}

@media (pointer: coarse) {
  .hw-knob-dial {
    min-width: 44px;
    min-height: 44px;
  }
  .hw-sw-btn {
    min-height: 36px;
  }
  .hw-bank-key {
    min-height: 34px;
  }
}

@media (prefers-reduced-motion: reduce) {
  .hw-knob-readout,
  .hw-led,
  .hw-sw-btn,
  .hw-bank-key {
    transition: none !important;
  }
}

/* Locked Parameter Brass Padlock Badge */
.hw-knob,
.hw-switch {
  position: relative;
}

.hw-knob-lock-badge {
  position: absolute;
  top: 2px;
  right: 2px;
  width: 14px;
  height: 14px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  border-radius: 999px;
  background: rgba(16, 14, 11, 0.92);
  border: 1px solid rgba(212, 140, 56, 0.78);
  color: #e5a93b;
  font-size: 8px;
  line-height: 1;
  pointer-events: none;
  opacity: 0;
  transition: opacity 110ms ease;
  z-index: 3;
}

.hw-knob.is-locked .hw-knob-lock-badge,
.hw-switch.is-locked::after {
  opacity: 1;
}

.hw-switch.is-locked {
  outline: 1px solid rgba(212, 140, 56, 0.55);
  outline-offset: 2px;
  border-radius: 4px;
}

.hw-switch.is-locked::after {
  content: 'LOCK';
  position: absolute;
  top: -7px;
  right: -2px;
  padding: 1px 3px;
  border-radius: 2px;
  background: #14120e;
  border: 1px solid rgba(212, 140, 56, 0.72);
  color: #e5a93b;
  font-family: var(--hw-font-mono);
  font-size: 6.5px;
  font-weight: 700;
  letter-spacing: 0.06em;
  line-height: 1;
  pointer-events: none;
  z-index: 3;
}

/* Singleton Top-Layer Hardware Parameter Context Menu */
.hw-ctx-menu {
  position: fixed;
  inset: auto;
  margin: 0;
  padding: 5px;
  min-width: 228px;
  max-width: min(300px, calc(100vw - 16px));
  max-height: min(460px, calc(100vh - 16px));
  overflow-y: auto;
  background: linear-gradient(180deg, #1d2025 0%, #111316 100%);
  color: #ece6d8;
  border: 1px solid rgba(255, 248, 232, 0.16);
  border-radius: 6px;
  box-shadow:
    0 20px 48px rgba(0, 0, 0, 0.82),
    0 4px 12px rgba(0, 0, 0, 0.6),
    inset 0 1px 0 rgba(255, 248, 232, 0.14);
  font-family: var(--hw-font-mono);
  font-size: 11px;
  z-index: 9999;
}

.hw-ctx-menu:not(:popover-open):not(.is-open-fallback) {
  display: none;
}

.hw-ctx-header {
  padding: 5px 8px 6px;
  font-size: 9.5px;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
  color: #d48c38;
  border-bottom: 1px solid rgba(255, 248, 232, 0.10);
  margin-bottom: 3px;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.hw-ctx-subhead {
  padding: 4px 8px 2px;
  font-size: 8.5px;
  letter-spacing: 0.1em;
  text-transform: uppercase;
  color: #8a8376;
}

.hw-ctx-sep {
  height: 1px;
  background: rgba(255, 248, 232, 0.09);
  margin: 4px 3px;
}

.hw-ctx-item {
  appearance: none;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  width: 100%;
  border: 0;
  border-radius: 4px;
  background: transparent;
  color: #ece6d8;
  font-family: inherit;
  font-size: 11px;
  text-align: left;
  padding: 5px 8px;
  cursor: pointer;
}

.hw-ctx-item:hover,
.hw-ctx-item:focus-visible {
  background: rgba(212, 140, 56, 0.22);
  color: #fff6e6;
  outline: none;
}

.hw-ctx-item:disabled {
  color: #6b655c;
  cursor: default;
  background: transparent;
}

.hw-ctx-check {
  color: #d48c38;
  font-weight: 700;
  min-width: 12px;
  display: inline-block;
}

.hw-ctx-hint {
  font-size: 9.5px;
  color: #9e978a;
  font-variant-numeric: tabular-nums;
}

@media (forced-colors: active) {
  .hw-knob-dial:focus-visible,
  .hw-sw-btn:focus-visible,
  .hw-sw-toggle:focus-visible,
  .hw-bank-key:focus-visible,
  .hw-ctx-item:focus-visible {
    outline: 2px solid Highlight;
  }
  .hw-bank-key[aria-checked="true"] {
    outline: 2px solid Highlight;
  }
}
`;
  document.head.appendChild(style);
}

// ---------------------------------------------------------------------------
// 3. SVG Helpers
// ---------------------------------------------------------------------------

function svgEl(tag, attrs = {}) {
  const node = document.createElementNS(SVG_NS, tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (v !== undefined && v !== null) node.setAttribute(k, String(v));
  }
  return node;
}

function polar(cx, cy, r, degFrom12) {
  const rad = ((degFrom12 - 90) * Math.PI) / 180;
  return { x: cx + r * Math.cos(rad), y: cy + r * Math.sin(rad) };
}

function arcPath(cx, cy, r, startDeg, endDeg) {
  if (Math.abs(endDeg - startDeg) < 0.1) return '';
  const s = polar(cx, cy, r, startDeg);
  const e = polar(cx, cy, r, endDeg);
  const large = Math.abs(endDeg - startDeg) > 180 ? 1 : 0;
  const sweep = endDeg >= startDeg ? 1 : 0;
  return `M ${s.x.toFixed(2)} ${s.y.toFixed(2)} A ${r} ${r} 0 ${large} ${sweep} ${e.x.toFixed(2)} ${e.y.toFixed(2)}`;
}

const LAMP_PALETTES = Object.freeze({
  red: {
    offHi: '#4a1b17', offLo: '#250c0a',
    core: '#ffe0ba', mid: '#e84a2a', edge: '#8f1e14',
    jewelOff: '#621918', jewelLit: '#ff5a42', jewelCore: '#ffd6ba',
  },
  amber: {
    offHi: '#443218', offLo: '#21170a',
    core: '#fff0c4', mid: '#d98c28', edge: '#6b3c0c',
    jewelOff: '#5e3d12', jewelLit: '#ffb84a', jewelCore: '#fff2c9',
  },
  emerald: {
    offHi: '#1c3a25', offLo: '#0d1d12',
    core: '#dcffe4', mid: '#4fae68', edge: '#1b4a28',
    jewelOff: '#194a29', jewelLit: '#58cf79', jewelCore: '#dcffe4',
  },
  teal: {
    offHi: '#183838', offLo: '#0b1d1d',
    core: '#d8faf6', mid: '#3e9b8f', edge: '#16423d',
    jewelOff: '#154244', jewelLit: '#52c0b6', jewelCore: '#dcfffb',
  },
});

function resolveLampPreset(color, nameHint = '') {
  if (color && LAMP_PALETTES[color]) return LAMP_PALETTES[color];
  if (color && typeof color === 'string' && color.startsWith('#')) {
    return {
      offHi: '#2f2d2a',
      offLo: '#171614',
      core: '#fff2d8',
      mid: color,
      edge: '#2b1e16',
      jewelOff: '#36302a',
      jewelLit: color,
      jewelCore: '#fff3d6',
    };
  }
  const lower = String(nameHint).toLowerCase();
  if (lower.includes('chop') || lower.includes('punish') || lower.includes('clip') || lower.includes('hot')) return LAMP_PALETTES.red;
  if (lower.includes('freeze') || lower.includes('hold') || lower.includes('solo')) return LAMP_PALETTES.amber;
  if (lower.includes('sync') || lower.includes('orbit') || lower.includes('link') || lower.includes('mono')) {
    return LAMP_PALETTES.teal;
  }
  return LAMP_PALETTES.amber;
}

// ---------------------------------------------------------------------------
// 4. Rotary Knob (5 authentic geometries + ARIA slider physics)
// ---------------------------------------------------------------------------

function buildKnobBody(style, defs, uid, capColor, accentColor) {
  const rotor = svgEl('g', { class: 'hw-knob-rotor' });
  const gradMetal = svgEl('radialGradient', { id: `${uid}-metal`, cx: '34%', cy: '28%', r: '72%' });
  gradMetal.append(
    svgEl('stop', { offset: '0%', 'stop-color': '#d8d4cb' }),
    svgEl('stop', { offset: '38%', 'stop-color': '#9c988f' }),
    svgEl('stop', { offset: '78%', 'stop-color': '#565552' }),
    svgEl('stop', { offset: '100%', 'stop-color': '#2b2b2d' }),
  );
  defs.appendChild(gradMetal);

  const gradDark = svgEl('linearGradient', { id: `${uid}-dark`, x1: '18%', y1: '12%', x2: '85%', y2: '90%' });
  gradDark.append(
    svgEl('stop', { offset: '0%', 'stop-color': '#3e4146' }),
    svgEl('stop', { offset: '45%', 'stop-color': '#202226' }),
    svgEl('stop', { offset: '100%', 'stop-color': '#0e0f11' }),
  );
  defs.appendChild(gradDark);

  const gradSkirt = svgEl('radialGradient', { id: `${uid}-skirt`, cx: '32%', cy: '26%', r: '75%' });
  gradSkirt.append(
    svgEl('stop', { offset: '0%', 'stop-color': '#34363b' }),
    svgEl('stop', { offset: '55%', 'stop-color': '#1a1b1e' }),
    svgEl('stop', { offset: '100%', 'stop-color': '#0b0c0e' }),
  );
  defs.appendChild(gradSkirt);

  const shadowGroup = svgEl('g', { class: 'hw-knob-shadow-wrap' });
  let shadowRotor = null;

  if (style === 'chickenhead') {
    shadowRotor = svgEl('g');
    const beakPath = 'M 50 14 C 53 26, 58 38, 63 50 A 13 13 0 1 1 37 50 C 42 38, 47 26, 50 14 Z';
    shadowRotor.appendChild(svgEl('path', { d: beakPath, fill: 'rgba(0,0,0,0.58)' }));
    shadowGroup.setAttribute('transform', 'translate(2.8 4.2)');
    shadowGroup.appendChild(shadowRotor);

    const bodyColor = capColor || '#232325';
    const isLight = /^#[def]/i.test(bodyColor);
    const bodyGrad = svgEl('linearGradient', { id: `${uid}-beak`, x1: '20%', y1: '10%', x2: '82%', y2: '90%' });
    bodyGrad.append(
      svgEl('stop', { offset: '0%', 'stop-color': bodyColor }),
      svgEl('stop', { offset: '100%', 'stop-color': isLight ? '#aba392' : '#0f1012' }),
    );
    defs.appendChild(bodyGrad);

    // Subtle circular mounting flange beneath beak
    rotor.appendChild(svgEl('circle', { cx: 50, cy: 50, r: 16, fill: '#151618', stroke: 'rgba(255,248,232,0.14)', 'stroke-width': 0.9 }));
    // Tapered phenolic beak silhouette
    rotor.appendChild(svgEl('path', {
      d: beakPath,
      fill: `url(#${uid}-beak)`,
      stroke: isLight ? 'rgba(0,0,0,0.45)' : 'rgba(255,248,232,0.18)',
      'stroke-width': 1,
    }));
    // Specular ridge along spine
    rotor.appendChild(svgEl('line', {
      x1: 50, y1: 20, x2: 50, y2: 50,
      stroke: isLight ? 'rgba(255,255,255,0.45)' : 'rgba(255,248,232,0.18)',
      'stroke-width': 2.2, 'stroke-linecap': 'round',
    }));
    // High-contrast tip stripe
    rotor.appendChild(svgEl('line', {
      x1: 50, y1: 16.5, x2: 50, y2: 29,
      stroke: isLight ? '#1a1c1e' : '#f2eee6',
      'stroke-width': 2.4, 'stroke-linecap': 'round',
    }));
    // Center brass screw dot
    rotor.appendChild(svgEl('circle', { cx: 50, cy: 50, r: 4.5, fill: '#b8944a', stroke: '#2c2210', 'stroke-width': 0.9 }));
    rotor.appendChild(svgEl('line', { x1: 47.2, y1: 48.2, x2: 52.8, y2: 51.8, stroke: '#2b2110', 'stroke-width': 1.1 }));
  } else if (style === 'bakelite') {
    // Stationary 315° drop shadow under round skirt
    shadowGroup.appendChild(svgEl('circle', { cx: 52.8, cy: 54.4, r: 32, fill: 'rgba(0,0,0,0.56)' }));

    // Wide beveled phenolic skirt
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 50, r: 32,
      fill: `url(#${uid}-skirt)`,
      stroke: 'rgba(255,248,232,0.12)', 'stroke-width': 0.9,
    }));
    // Engraved skirt lines every 30°
    for (let i = 0; i < 12; i += 1) {
      const a = i * 30;
      const p1 = polar(50, 50, 24.5, a);
      const p2 = polar(50, 50, 31.4, a);
      rotor.appendChild(svgEl('line', {
        x1: p1.x.toFixed(2), y1: p1.y.toFixed(2),
        x2: p2.x.toFixed(2), y2: p2.y.toFixed(2),
        stroke: 'rgba(255,248,232,0.09)', 'stroke-width': 0.7,
      }));
    }
    // Conical scalloped barrel (16 flutes)
    rotor.appendChild(svgEl('circle', { cx: 50, cy: 50, r: 23.5, fill: '#141517', stroke: '#08090a', 'stroke-width': 1 }));
    for (let i = 0; i < 16; i += 1) {
      const a = i * 22.5;
      const p1 = polar(50, 50, 17, a);
      const p2 = polar(50, 50, 23.2, a);
      rotor.appendChild(svgEl('line', {
        x1: p1.x.toFixed(2), y1: p1.y.toFixed(2),
        x2: p2.x.toFixed(2), y2: p2.y.toFixed(2),
        stroke: i % 2 === 0 ? 'rgba(255,248,232,0.11)' : 'rgba(0,0,0,0.65)',
        'stroke-width': 1.9,
      }));
    }
    // Spun aluminum or custom tinted cap
    const capGrad = capColor
      ? svgEl('radialGradient', { id: `${uid}-cap`, cx: '35%', cy: '30%', r: '70%' })
      : null;
    if (capGrad) {
      capGrad.append(
        svgEl('stop', { offset: '0%', 'stop-color': capColor }),
        svgEl('stop', { offset: '100%', 'stop-color': '#181414' }),
      );
      defs.appendChild(capGrad);
    }
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 50, r: 16,
      fill: capGrad ? `url(#${uid}-cap)` : `url(#${uid}-metal)`,
      stroke: 'rgba(255,248,232,0.28)', 'stroke-width': 0.8,
    }));
    // Engraved ivory pointer line from cap down skirt bevel
    rotor.appendChild(svgEl('line', {
      x1: 50, y1: 18.8, x2: 50, y2: 39,
      stroke: '#f2eee6', 'stroke-width': 2.6, 'stroke-linecap': 'round',
    }));
  } else if (style === 'fluted') {
    // Fluted broadcast cylinder knob
    shadowGroup.appendChild(svgEl('circle', { cx: 52.4, cy: 53.8, r: 30, fill: 'rgba(0,0,0,0.52)' }));
    rotor.appendChild(svgEl('circle', { cx: 50, cy: 50, r: 30, fill: '#1a1c1f', stroke: 'rgba(255,248,232,0.1)', 'stroke-width': 0.9 }));
    // 14 crisp vertical flutes
    for (let i = 0; i < 14; i += 1) {
      const a = (i * 360) / 14;
      const p1 = polar(50, 50, 21.5, a);
      const p2 = polar(50, 50, 29.8, a);
      rotor.appendChild(svgEl('line', {
        x1: p1.x.toFixed(2), y1: p1.y.toFixed(2),
        x2: p2.x.toFixed(2), y2: p2.y.toFixed(2),
        stroke: '#363b40', 'stroke-width': 3.2,
      }));
      rotor.appendChild(svgEl('line', {
        x1: p1.x.toFixed(2), y1: p1.y.toFixed(2),
        x2: p2.x.toFixed(2), y2: p2.y.toFixed(2),
        stroke: 'rgba(0,0,0,0.55)', 'stroke-width': 1.0,
      }));
    }
    const cColor = capColor || '#5f6e7a';
    const fGrad = svgEl('radialGradient', { id: `${uid}-flcap`, cx: '34%', cy: '28%', r: '72%' });
    fGrad.append(
      svgEl('stop', { offset: '0%', 'stop-color': cColor }),
      svgEl('stop', { offset: '100%', 'stop-color': '#181a1c' }),
    );
    defs.appendChild(fGrad);
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 50, r: 21,
      fill: `url(#${uid}-flcap)`,
      stroke: 'rgba(255,248,232,0.22)', 'stroke-width': 0.9,
    }));
    // Crisp triangular index wedge
    rotor.appendChild(svgEl('polygon', {
      points: '50,20 46.2,30 53.8,30',
      fill: '#f2eee6',
      stroke: 'rgba(0,0,0,0.45)',
      'stroke-width': 0.6,
    }));
  } else if (style === 'mini') {
    shadowGroup.appendChild(svgEl('circle', { cx: 52.0, cy: 53.2, r: 30, fill: 'rgba(0,0,0,0.52)' }));
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 50, r: 30,
      fill: `url(#${uid}-dark)`,
      stroke: 'rgba(255,248,232,0.22)', 'stroke-width': 1.4,
    }));
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 50, r: 21,
      fill: '#1b1d20',
      stroke: 'rgba(0,0,0,0.68)', 'stroke-width': 1.2,
    }));
    rotor.appendChild(svgEl('line', {
      x1: 50, y1: 21.5, x2: 50, y2: 39,
      stroke: capColor || accentColor || '#f2eee6',
      'stroke-width': 4.4, 'stroke-linecap': 'round',
    }));
  } else {
    // Default: machined brushed-aluminum collet
    shadowGroup.appendChild(svgEl('circle', { cx: 52.2, cy: 53.8, r: 30.5, fill: 'rgba(0,0,0,0.52)' }));
    // Outer knurled chamfer ring (36 fine ticks)
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 50, r: 30.5,
      fill: '#1b1d20', stroke: 'rgba(255,248,232,0.16)', 'stroke-width': 0.8,
    }));
    for (let i = 0; i < 36; i += 1) {
      const a = i * 10;
      const p1 = polar(50, 50, 27.6, a);
      const p2 = polar(50, 50, 30.4, a);
      rotor.appendChild(svgEl('line', {
        x1: p1.x.toFixed(2), y1: p1.y.toFixed(2),
        x2: p2.x.toFixed(2), y2: p2.y.toFixed(2),
        stroke: i % 2 === 0 ? 'rgba(255,248,232,0.14)' : 'rgba(0,0,0,0.55)',
        'stroke-width': 0.9,
      }));
    }
    // Turned aluminum face disc
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 50, r: 26.8,
      fill: `url(#${uid}-metal)`,
      stroke: 'rgba(0,0,0,0.55)', 'stroke-width': 0.8,
    }));
    // Inner lathe ring groove
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 50, r: 19.5,
      fill: 'none', stroke: 'rgba(0,0,0,0.22)', 'stroke-width': 0.8,
    }));
    // Recessed dark center cap
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 50, r: 13.5,
      fill: capColor || `url(#${uid}-dark)`,
      stroke: 'rgba(255,248,232,0.18)', 'stroke-width': 0.8,
    }));
    // Anodized pointer slot + tip dot
    const pColor = accentColor || '#d48c38';
    rotor.appendChild(svgEl('line', {
      x1: 50, y1: 24.8, x2: 50, y2: 36.8,
      stroke: pColor, 'stroke-width': 3.2, 'stroke-linecap': 'round',
    }));
    rotor.appendChild(svgEl('circle', {
      cx: 50, cy: 25.5, r: 1.5,
      fill: '#fff6e8', opacity: 0.78,
    }));
  }

  return { shadowGroup, shadowRotor, rotor };
}

/**
 * Creates a pro-audio SVG rotary knob with full pointer/wheel/keyboard/ARIA physics.
 * @returns {{ el: HTMLElement, setValue(v:number):void, setMod(m01:number):void, getValue():number, destroy():void }}
 */
export function createRotaryKnob(spec, value, opts = {}) {
  ensureStyles();

  const uid = opts.id ? String(opts.id) : nextUid('hw-knob');
  const labelId = `${uid}-lbl`;
  const compact = Boolean(opts.compact);
  const size = Number.isFinite(opts.size) ? opts.size : (compact ? 36 : 56);
  const style = opts.style || (compact ? 'mini' : 'collet');
  const accent = opts.accent || '#d95d39';
  const showLabel = opts.showLabel !== false;
  const showValue = opts.showValue !== false;
  const bipolar = opts.bipolar !== undefined ? Boolean(opts.bipolar) : isBipolarParam(spec);
  const skew = Number.isFinite(opts.skew) && opts.skew > 0
    ? opts.skew
    : getParamSkew(opts.toySlug, spec?.id);
  const { min, max, def } = getNumericRange(spec);
  const isTimeControl = spec?.unit === 'ms' || spec?.unit === 's' ||
    /^(time|delay|delayA|delayB|rate)$/i.test(spec?.id || '');

  const getBpm = () => {
    if (typeof opts.bpm === 'function') return Number(opts.bpm()) || 120;
    return Number.isFinite(opts.bpm) ? opts.bpm : 120;
  };

  let currentVal = quantizeValue(Number.isFinite(value) ? value : def, spec);
  let modValue = 0;
  let editorInput = null;
  let tapTimes = [];

  const el = document.createElement('div');
  el.className = `hw-knob hw-style-${style}${compact ? ' is-compact' : ''}${bipolar ? ' is-bipolar' : ''}`;
  el.dataset.param = spec?.id || '';
  el.dataset.bipolar = bipolar ? 'true' : 'false';
  el.style.setProperty('--hw-knob-accent', accent);
  const slotW = compact ? Math.max(size + 12, 52) : Math.max(size + 20, isChoiceSpec(spec) ? 86 : 74);
  el.style.width = `${slotW}px`;
  el.style.minWidth = `${slotW}px`;
  el.style.maxWidth = `${slotW}px`;
  el.style.flex = `0 0 ${slotW}px`;

  const labelEl = document.createElement('span');
  labelEl.className = 'hw-knob-label';
  labelEl.id = labelId;
  labelEl.textContent = opts.label || spec?.name || '';
  if (!showLabel) {
    labelEl.style.position = 'absolute';
    labelEl.style.width = '1px';
    labelEl.style.height = '1px';
    labelEl.style.overflow = 'hidden';
    labelEl.style.clipPath = 'inset(50%)';
  }
  el.appendChild(labelEl);

  const dial = document.createElement('div');
  dial.className = 'hw-knob-dial';
  dial.setAttribute('role', 'slider');
  dial.setAttribute('tabindex', '0');
  dial.setAttribute('aria-orientation', 'vertical');
  dial.setAttribute('aria-labelledby', labelId);
  dial.setAttribute('aria-valuemin', String(min));
  dial.setAttribute('aria-valuemax', String(max));
  if (spec?.name && opts.label && opts.label !== spec.name) {
    dial.setAttribute('aria-label', spec.name);
  }
  dial.setAttribute(
    'aria-description',
    `${spec?.name || 'Parameter'}. Drag vertically or use arrow keys. Shift for 5x fine tune. Double-click or R to reset. Enter to type value.${isTimeControl ? ' T to tap tempo.' : ''}`,
  );
  dial.style.width = `${Math.max(compact ? 34 : 44, size)}px`;
  dial.style.height = `${Math.max(compact ? 34 : 44, size)}px`;

  const svg = svgEl('svg', {
    class: 'hw-knob-svg',
    viewBox: '0 0 100 100',
    width: size,
    height: size,
    'aria-hidden': 'true',
    focusable: 'false',
  });
  const defs = svgEl('defs');
  svg.appendChild(defs);

  // Layer 1: Dial scale ticks (painted beneath knob, never rotate!)
  const ticksGroup = svgEl('g', { class: 'hw-knob-ticks' });
  const choiceCount = isChoiceSpec(spec) ? (spec.choices?.length || 0) : 0;
  if (choiceCount >= 2 && choiceCount <= 16) {
    for (let i = 0; i < choiceCount; i += 1) {
      const a = -135 + (270 * i) / (choiceCount - 1);
      const p = polar(50, 50, 44.5, a);
      ticksGroup.appendChild(svgEl('circle', {
        cx: p.x.toFixed(2), cy: p.y.toFixed(2), r: 1.5,
        fill: 'rgba(242,238,230,0.5)',
      }));
    }
  } else {
    const tickCount = bipolar ? 13 : 11;
    for (let i = 0; i < tickCount; i += 1) {
      const t = i / (tickCount - 1);
      const a = -135 + 270 * t;
      const isCenter = bipolar && i === (tickCount - 1) / 2;
      const isMajor = i === 0 || i === tickCount - 1 || isCenter;
      const p1 = polar(50, 50, isMajor ? 43.2 : 44.6, a);
      const p2 = polar(50, 50, 48.2, a);
      ticksGroup.appendChild(svgEl('line', {
        x1: p1.x.toFixed(2), y1: p1.y.toFixed(2),
        x2: p2.x.toFixed(2), y2: p2.y.toFixed(2),
        stroke: isCenter ? 'rgba(242,238,230,0.78)' : isMajor ? 'rgba(242,238,230,0.58)' : 'rgba(242,238,230,0.32)',
        'stroke-width': isCenter ? 1.8 : isMajor ? 1.4 : 1.0,
        'stroke-linecap': 'round',
      }));
    }
  }
  svg.appendChild(ticksGroup);

  // Layer 2: Track & value arc
  const trackArc = svgEl('path', {
    d: arcPath(50, 50, 39.5, -135, 135),
    fill: 'none',
    stroke: 'rgba(0,0,0,0.68)',
    'stroke-width': compact ? 4.4 : 3.6,
    'stroke-linecap': 'round',
  });
  const trackRim = svgEl('path', {
    d: arcPath(50, 50, 39.5, -135, 135),
    fill: 'none',
    stroke: 'rgba(255,248,232,0.10)',
    'stroke-width': compact ? 3.2 : 2.6,
    'stroke-linecap': 'round',
  });
  const valueHaloArc = svgEl('path', {
    fill: 'none',
    stroke: accent,
    'stroke-width': compact ? 6.8 : 6.0,
    'stroke-linecap': 'round',
    opacity: '0.22',
  });
  const valueArc = svgEl('path', {
    fill: 'none',
    stroke: accent,
    'stroke-width': compact ? 3.4 : 2.9,
    'stroke-linecap': 'round',
  });
  const zeroDot = svgEl('circle', {
    cx: 50, cy: 10.5, r: 1.8,
    fill: accent,
    opacity: 0,
  });

  // Subtle default marker pip outside track
  const defNorm = toNorm(def, spec, skew);
  const defPos = polar(50, 50, 35.2, -135 + defNorm * 270);
  const defPip = svgEl('circle', {
    cx: defPos.x.toFixed(2),
    cy: defPos.y.toFixed(2),
    r: 1.15,
    fill: 'rgba(242,238,230,0.35)',
  });

  // Layer 3: Outer live modulation / GR ring
  const modArc = svgEl('path', {
    fill: 'none',
    stroke: '#e3b44c',
    'stroke-width': compact ? 2.2 : 1.9,
    'stroke-linecap': 'round',
    opacity: 0,
  });

  // Recessed machined bushing ring sitting flush in faceplate beneath knob skirt
  const bushingRing = svgEl('circle', {
    cx: 50,
    cy: 50,
    r: 33.2,
    fill: '#0a0b0d',
    stroke: 'rgba(255,248,232,0.08)',
    'stroke-width': 0.9,
  });

  svg.append(trackArc, trackRim, defPip, valueHaloArc, valueArc, zeroDot, modArc, bushingRing);

  // Layer 4 & 5: Physical knob shadow + rotating geometry
  const { shadowGroup, shadowRotor, rotor } = buildKnobBody(style, defs, uid, opts.capColor, accent);
  svg.append(shadowGroup, rotor);

  // Layer 6: Stationary world-space 4-lobe conical anisotropic spun-aluminum sheen
  if (style !== 'chickenhead') {
    const capR = style === 'bakelite' ? 16 : (style === 'fluted' ? 21 : (style === 'mini' ? 21 : 26.8));
    const clipId = `${uid}-aniso-clip`;
    const clip = svgEl('clipPath', { id: clipId });
    clip.appendChild(svgEl('circle', { cx: 50, cy: 50, r: capR }));
    defs.appendChild(clip);

    const lightLobeGrad = svgEl('linearGradient', { id: `${uid}-aniso-l`, x1: '0%', y1: '0%', x2: '100%', y2: '100%' });
    lightLobeGrad.append(
      svgEl('stop', { offset: '0%', 'stop-color': 'rgba(255,248,232,0.30)' }),
      svgEl('stop', { offset: '50%', 'stop-color': 'rgba(255,248,232,0.0)' }),
      svgEl('stop', { offset: '100%', 'stop-color': 'rgba(255,248,232,0.20)' }),
    );
    const darkLobeGrad = svgEl('linearGradient', { id: `${uid}-aniso-d`, x1: '100%', y1: '0%', x2: '0%', y2: '100%' });
    darkLobeGrad.append(
      svgEl('stop', { offset: '0%', 'stop-color': 'rgba(0,0,0,0.30)' }),
      svgEl('stop', { offset: '50%', 'stop-color': 'rgba(0,0,0,0.0)' }),
      svgEl('stop', { offset: '100%', 'stop-color': 'rgba(0,0,0,0.28)' }),
    );
    defs.append(lightLobeGrad, darkLobeGrad);

    const aniso = svgEl('g', {
      class: 'hw-knob-aniso',
      'clip-path': `url(#${clipId})`,
      'pointer-events': 'none',
    });
    // Crossed bowtie wedges aligned to 315°/135° bright lobes & 45°/225° dark lobes
    aniso.append(
      svgEl('path', {
        d: `M 50 50 L ${(50 - capR * 1.15).toFixed(1)} ${(50 - capR * 0.25).toFixed(1)} L ${(50 - capR * 0.25).toFixed(1)} ${(50 - capR * 1.15).toFixed(1)} Z M 50 50 L ${(50 + capR * 1.15).toFixed(1)} ${(50 + capR * 0.25).toFixed(1)} L ${(50 + capR * 0.25).toFixed(1)} ${(50 + capR * 1.15).toFixed(1)} Z`,
        fill: `url(#${uid}-aniso-l)`,
      }),
      svgEl('path', {
        d: `M 50 50 L ${(50 + capR * 0.25).toFixed(1)} ${(50 - capR * 1.15).toFixed(1)} L ${(50 + capR * 1.15).toFixed(1)} ${(50 - capR * 0.25).toFixed(1)} Z M 50 50 L ${(50 - capR * 0.25).toFixed(1)} ${(50 + capR * 1.15).toFixed(1)} L ${(50 - capR * 1.15).toFixed(1)} ${(50 + capR * 0.25).toFixed(1)} Z`,
        fill: `url(#${uid}-aniso-d)`,
      }),
    );
    svg.appendChild(aniso);
  }

  dial.appendChild(svg);
  const spriteKey = style === 'bakelite'
    ? 'bakelite'
    : style === 'fluted'
      ? 'fluted'
      : style === 'chickenhead'
        ? 'chickenhead'
        : 'collet';
  const spriteEl = document.createElement('div');
  spriteEl.className = 'hw-knob-sprite';
  spriteEl.setAttribute('aria-hidden', 'true');
  spriteEl.style.backgroundImage = `url("${SPRITE_ASSETS[spriteKey]}")`;
  dial.appendChild(spriteEl);
  const lockBadge = createLockBadge();
  dial.appendChild(lockBadge);
  el.appendChild(dial);

  const setLocked = (flag) => {
    el.classList.toggle('is-locked', Boolean(flag));
  };
  setLocked(Boolean(typeof opts.isLocked === 'function' ? opts.isLocked() : opts.isLocked));

  // Readout pill (clickable for smart inline text entry)
  const readoutBtn = document.createElement('button');
  readoutBtn.type = 'button';
  readoutBtn.className = 'hw-knob-readout';
  readoutBtn.setAttribute('aria-label', `Edit ${spec?.name || 'parameter'} value`);
  if (!showValue) readoutBtn.style.display = 'none';
  el.appendChild(readoutBtn);

  function updateVisuals() {
    const norm = toNorm(currentVal, spec, skew);
    const angle = -135 + norm * 270;
    const frameIdx = clamp(Math.round(norm * 48), 0, 48);
    spriteEl.style.backgroundPosition = `${((frameIdx / 48) * 100).toFixed(4)}% 0%`;
    rotor.setAttribute('transform', `rotate(${angle.toFixed(2)} 50 50)`);
    if (shadowRotor) shadowRotor.setAttribute('transform', `rotate(${angle.toFixed(2)} 50 50)`);

    let arcD = '';
    if (bipolar) {
      const zeroNorm = toNorm(0, spec, skew);
      const zeroAngle = -135 + zeroNorm * 270;
      if (Math.abs(angle - zeroAngle) < 0.8) {
        arcD = '';
        zeroDot.setAttribute('cx', polar(50, 50, 39.5, zeroAngle).x.toFixed(2));
        zeroDot.setAttribute('cy', polar(50, 50, 39.5, zeroAngle).y.toFixed(2));
        zeroDot.setAttribute('opacity', '0.9');
      } else {
        const a0 = Math.min(zeroAngle, angle);
        const a1 = Math.max(zeroAngle, angle);
        arcD = arcPath(50, 50, 39.5, a0, a1);
        zeroDot.setAttribute('opacity', '0');
      }
    } else {
      zeroDot.setAttribute('opacity', '0');
      arcD = norm > 0.004 ? arcPath(50, 50, 39.5, -135, angle) : '';
    }
    valueArc.setAttribute('d', arcD);
    valueHaloArc.setAttribute('d', arcD);

    // Live modulation excursion ring originating at current angle
    if (Math.abs(modValue) > 0.006) {
      const targetNorm = clamp(norm + modValue, 0, 1);
      const modAngle = -135 + targetNorm * 270;
      const a0 = Math.min(angle, modAngle);
      const a1 = Math.max(angle, modAngle);
      if (a1 - a0 > 0.6) {
        modArc.setAttribute('d', arcPath(50, 50, 44.2, a0, a1));
        modArc.setAttribute('opacity', '0.82');
      } else {
        modArc.setAttribute('opacity', '0');
      }
    } else {
      modArc.setAttribute('opacity', '0');
    }

    const formatted = formatParamValue(spec, currentVal);
    dial.setAttribute('aria-valuenow', String(currentVal));
    dial.setAttribute('aria-valuetext', formatted);
    readoutBtn.textContent = formatted;
    readoutBtn.title = formatted;
  }

  function applyValue(nextVal, notify = true, commit = false) {
    const q = quantizeValue(nextVal, spec);
    const changed = Math.abs(q - currentVal) > 1e-7;
    currentVal = q;
    updateVisuals();
    if (notify && changed && typeof opts.onChange === 'function') {
      opts.onChange(currentVal);
    }
    if (commit && typeof opts.onCommit === 'function') {
      opts.onCommit(currentVal);
    }
  }

  function closeEditor(commitText, refocusDial = true) {
    if (!editorInput) return;
    const inp = editorInput;
    editorInput = null;
    const raw = inp.value;
    if (inp.parentNode === el) el.replaceChild(readoutBtn, inp);
    if (commitText) {
      const parsed = parseSmartParamInput(raw, spec, { bpm: getBpm(), currentValue: currentVal });
      if (parsed !== null) applyValue(parsed, true, true);
    }
    if (refocusDial) dial.focus();
  }

  function openEditor() {
    if (!showValue || editorInput) return;
    const inp = document.createElement('input');
    inp.type = 'text';
    inp.className = 'hw-knob-input';
    inp.setAttribute('aria-label', `Enter value for ${spec?.name || 'parameter'}`);
    inp.value = isChoiceSpec(spec)
      ? formatParamValue(spec, currentVal)
      : String(roundToDecimals(currentVal, stepDecimals(spec?.step) || (max <= 1.15 ? 3 : 2)));
    editorInput = inp;
    el.replaceChild(inp, readoutBtn);
    inp.focus();
    inp.select();

    const onKey = (e) => {
      if (e.key === 'Enter') {
        e.preventDefault();
        cleanup();
        closeEditor(true, true);
      } else if (e.key === 'Escape') {
        e.preventDefault();
        cleanup();
        closeEditor(false, true);
      }
      e.stopPropagation();
    };
    const onBlur = () => {
      cleanup();
      closeEditor(true, false);
    };
    const cleanup = () => {
      inp.removeEventListener('keydown', onKey);
      inp.removeEventListener('blur', onBlur);
    };
    inp.addEventListener('keydown', onKey);
    inp.addEventListener('blur', onBlur);
  }

  // Pointer vertical drag physics (200px full sweep, delta-anchored Shift/Ctrl/Cmd/Middle 5x fine tune)
  let dragging = false;
  let middleDrag = false;
  let lastY = 0;
  let dragNorm = 0;
  let moved = false;
  let activePointerId = null;
  let wheelAcc = 0;

  const onPointerDown = (e) => {
    if (e.button !== 0 && e.button !== 1) return;
    e.preventDefault();
    dial.focus();
    activePointerId = e.pointerId;
    dragging = true;
    middleDrag = e.button === 1;
    moved = false;
    lastY = e.clientY;
    dragNorm = toNorm(currentVal, spec, skew);
    dial.dataset.dragging = 'true';
    try { dial.setPointerCapture(e.pointerId); } catch (_) { /* noop */ }
  };

  const onPointerMove = (e) => {
    if (!dragging || e.pointerId !== activePointerId) return;
    const dy = lastY - e.clientY;
    if (Math.abs(dy) < 0.01) return;
    if (Math.abs(dy) > 0.5) moved = true;
    lastY = e.clientY;
    const fine = middleDrag || e.shiftKey || e.ctrlKey || e.metaKey;
    const sensitivity = fine ? 1 / 1000 : 1 / 200;
    dragNorm = clamp(dragNorm + dy * sensitivity, 0, 1);
    const next = fromNorm(dragNorm, spec, skew);
    applyValue(next, true, false);
  };

  const endDrag = (e) => {
    if (!dragging || (e && e.pointerId !== activePointerId)) return;
    const wasMiddle = middleDrag;
    dragging = false;
    middleDrag = false;
    dial.dataset.dragging = 'false';
    try {
      if (activePointerId !== null && dial.hasPointerCapture?.(activePointerId)) {
        dial.releasePointerCapture(activePointerId);
      }
    } catch (_) { /* noop */ }
    activePointerId = null;
    if (!moved && (wasMiddle || (e && (e.altKey || e.ctrlKey || e.metaKey)))) {
      applyValue(def, true, true);
    } else if (moved && typeof opts.onCommit === 'function') {
      opts.onCommit(currentVal);
    }
  };

  const onMouseDownGuard = (e) => {
    if (e.button === 1) e.preventDefault();
  };

  const onAuxClick = (e) => {
    if (e.button === 1) e.preventDefault();
  };

  const onDblClick = (e) => {
    e.preventDefault();
    if (e.shiftKey) openEditor();
    else applyValue(def, true, true);
  };

  const onWheel = (e) => {
    const dy = normalizeWheelDelta(e);
    if (Math.abs(dy) < 0.01) return;
    e.preventDefault();
    e.stopPropagation();

    if (isChoiceSpec(spec) || isBoolSpec(spec)) {
      wheelAcc += dy;
      if (Math.abs(wheelAcc) >= 34) {
        const dir = wheelAcc < 0 ? 1 : -1;
        wheelAcc = Math.abs(wheelAcc) >= 68 ? 0 : wheelAcc - Math.sign(wheelAcc) * 34;
        applyValue(currentVal + dir, true, true);
      }
      return;
    }
    const fine = e.shiftKey || e.ctrlKey || e.metaKey;
    const deltaNorm = clamp(-dy / 100, -1, 1);
    const scale = fine ? 1 / 300 : 1 / 60;
    const nextNorm = clamp(toNorm(currentVal, spec, skew) + deltaNorm * scale, 0, 1);
    applyValue(fromNorm(nextNorm, spec, skew), true, true);
  };

  const onContextMenu = (e) => {
    e.preventDefault();
    e.stopPropagation();
    openParamContextMenu(dial, e.clientX, e.clientY, spec, currentVal, {
      bpm: getBpm(),
      skew,
      onSelect: (v) => applyValue(v, true, true),
      onEnterValue: showValue ? () => openEditor() : undefined,
      isLocked: opts.isLocked,
      onToggleLock: typeof opts.onToggleLock === 'function'
        ? () => {
          opts.onToggleLock();
          if (typeof opts.isLocked === 'function') setLocked(Boolean(opts.isLocked()));
        }
        : undefined,
      onUnlockAll: opts.onUnlockAll,
    });
  };

  const onKeyDown = (e) => {
    const k = e.key;
    if (k === 'Enter' || k === 'e' || k === 'E') {
      e.preventDefault();
      openEditor();
      return;
    }
    if (k === 'r' || k === 'R' || k === 'Backspace' || k === 'Delete') {
      e.preventDefault();
      applyValue(def, true, true);
      return;
    }
    if ((k === 't' || k === 'T') && isTimeControl) {
      e.preventDefault();
      const now = performance.now();
      tapTimes = tapTimes.filter((t) => now - t < 2600);
      tapTimes.push(now);
      if (tapTimes.length >= 2) {
        const intervals = [];
        for (let i = 1; i < tapTimes.length; i += 1) intervals.push(tapTimes[i] - tapTimes[i - 1]);
        const recent = intervals.slice(-3);
        const avgMs = clamp(recent.reduce((a, b) => a + b, 0) / recent.length, 200, 2500);
        if (spec?.unit === 'ms') applyValue(avgMs, true, true);
        else if (spec?.unit === 's') applyValue(avgMs / 1000, true, true);
        else if (spec?.unit === 'Hz') applyValue(1000 / avgMs, true, true);
      }
      return;
    }

    const isStepped = isChoiceSpec(spec) || isBoolSpec(spec);
    const norm = toNorm(currentVal, spec, skew);
    let nextVal = null;

    if (k === 'ArrowUp' || k === 'ArrowRight') {
      nextVal = isStepped
        ? currentVal + 1
        : fromNorm(clamp(norm + (e.shiftKey ? 1 / 250 : 1 / 50), 0, 1), spec, skew);
    } else if (k === 'ArrowDown' || k === 'ArrowLeft') {
      nextVal = isStepped
        ? currentVal - 1
        : fromNorm(clamp(norm - (e.shiftKey ? 1 / 250 : 1 / 50), 0, 1), spec, skew);
    } else if (k === 'PageUp') {
      nextVal = isStepped
        ? currentVal + 2
        : fromNorm(clamp(norm + 0.1, 0, 1), spec, skew);
    } else if (k === 'PageDown') {
      nextVal = isStepped
        ? currentVal - 2
        : fromNorm(clamp(norm - 0.1, 0, 1), spec, skew);
    } else if (k === 'Home') {
      nextVal = min;
    } else if (k === 'End') {
      nextVal = max;
    }

    if (nextVal !== null) {
      e.preventDefault();
      applyValue(nextVal, true, true);
    }
  };

  const onReadoutClick = (e) => {
    e.stopPropagation();
    openEditor();
  };

  const onHoverEnter = () => {
    if (typeof opts.onHover === 'function') opts.onHover(spec, currentVal);
  };
  const onFocusIn = () => {
    if (typeof opts.onFocus === 'function') opts.onFocus(spec, currentVal);
    else if (typeof opts.onHover === 'function') opts.onHover(spec, currentVal);
  };

  dial.addEventListener('pointerdown', onPointerDown);
  dial.addEventListener('pointermove', onPointerMove);
  dial.addEventListener('pointerup', endDrag);
  dial.addEventListener('pointercancel', endDrag);
  dial.addEventListener('dblclick', onDblClick);
  dial.addEventListener('keydown', onKeyDown);
  dial.addEventListener('focus', onFocusIn);
  el.addEventListener('mousedown', onMouseDownGuard);
  el.addEventListener('auxclick', onAuxClick);
  el.addEventListener('wheel', onWheel, { passive: false });
  el.addEventListener('contextmenu', onContextMenu);
  el.addEventListener('pointerenter', onHoverEnter);
  readoutBtn.addEventListener('click', onReadoutClick);

  updateVisuals();

  return {
    el,
    setValue(v) {
      if (dragging || editorInput) return;
      currentVal = quantizeValue(Number(v), spec);
      updateVisuals();
    },
    setMod(m01) {
      const next = Number.isFinite(m01) ? clamp(m01, -1, 1) : 0;
      if (Math.abs(next - modValue) < 0.004) return;
      modValue = next;
      updateVisuals();
    },
    setLocked,
    getValue() {
      return currentVal;
    },
    destroy() {
      dial.removeEventListener('pointerdown', onPointerDown);
      dial.removeEventListener('pointermove', onPointerMove);
      dial.removeEventListener('pointerup', endDrag);
      dial.removeEventListener('pointercancel', endDrag);
      dial.removeEventListener('dblclick', onDblClick);
      dial.removeEventListener('keydown', onKeyDown);
      dial.removeEventListener('focus', onFocusIn);
      el.removeEventListener('mousedown', onMouseDownGuard);
      el.removeEventListener('auxclick', onAuxClick);
      el.removeEventListener('wheel', onWheel);
      el.removeEventListener('contextmenu', onContextMenu);
      el.removeEventListener('pointerenter', onHoverEnter);
      readoutBtn.removeEventListener('click', onReadoutClick);
    },
  };
}

// ---------------------------------------------------------------------------
// 5. Analog Ballistic VU Meter (ANSI C16.5 / IEC 60268-17 & BBC PPM)
// ---------------------------------------------------------------------------

/** Normalized moving-coil scale position [0..1] for VU dB in [-20..+3]. */
function vuDbToScale(db) {
  const minLin = Math.pow(10, -20 / 20); // 0.1
  const maxLin = Math.pow(10, 3 / 20);   // 1.4125
  const valLin = Math.pow(10, clamp(db, -20, 3) / 20);
  return clamp((valLin - minLin) / (maxLin - minLin), 0, 1);
}

/**
 * Creates a warm illuminated analog ballistic VU meter dial.
 * ANSI C16.5 constants: ζ = 0.813, ωn = 13.52 rad/s (~300ms rise to 99%, +1.24% overshoot).
 * @returns {{ el: HTMLElement, setLevel(lin:number):void, setDb(db:number):void, step(dt:number):void, reset():void }}
 */
export function createVuMeter(opts = {}) {
  ensureStyles();

  const uid = opts.id ? String(opts.id) : nextUid('hw-vu');
  const variant = opts.variant || 'weston'; // 'weston' | 'tungsten' | 'bbc'
  const isBbc = variant === 'bbc';
  const width = Number.isFinite(opts.width) ? opts.width : 132;
  const height = Number.isFinite(opts.height) ? opts.height : 84;
  const showPeakLed = opts.showPeakLed !== false;
  const referenceDb = Number.isFinite(opts.referenceDb) ? opts.referenceDb : -12;
  const labelText = opts.label !== undefined ? opts.label : (isBbc ? 'PPM' : 'VU');

  const el = document.createElement('div');
  el.className = `hw-vu hw-vu-${variant}`;
  el.setAttribute('role', 'meter');
  el.setAttribute('aria-label', `${labelText || 'Analog VU'} meter`);
  el.setAttribute('aria-valuemin', '-20');
  el.setAttribute('aria-valuemax', '3');
  el.setAttribute('aria-valuenow', '-20');
  el.title = 'Click to clear peak hold';

  const bezel = document.createElement('div');
  bezel.className = 'hw-vu-bezel';
  const screen = document.createElement('div');
  screen.className = 'hw-vu-screen';

  const svg = svgEl('svg', {
    class: 'hw-vu-svg',
    viewBox: '0 0 132 84',
    width,
    height,
    'aria-hidden': 'true',
    focusable: 'false',
  });
  const defs = svgEl('defs');

  // Dial paper / face background
  const paperGrad = svgEl('linearGradient', { id: `${uid}-paper`, x1: '0%', y1: '0%', x2: '0%', y2: '100%' });
  if (isBbc) {
    paperGrad.append(
      svgEl('stop', { offset: '0%', 'stop-color': '#1d1f22' }),
      svgEl('stop', { offset: '100%', 'stop-color': '#121416' }),
    );
  } else if (variant === 'tungsten') {
    paperGrad.append(
      svgEl('stop', { offset: '0%', 'stop-color': '#dfd0a5' }),
      svgEl('stop', { offset: '100%', 'stop-color': '#ebd9ae' }),
    );
  } else {
    paperGrad.append(
      svgEl('stop', { offset: '0%', 'stop-color': '#efe0bc' }),
      svgEl('stop', { offset: '100%', 'stop-color': '#f5e6c4' }),
    );
  }
  defs.appendChild(paperGrad);

  // Dual #47 tungsten incandescent bottom-corner blooms
  const glowL = svgEl('radialGradient', { id: `${uid}-gl`, cx: '18%', cy: '96%', r: '62%' });
  glowL.append(
    svgEl('stop', { offset: '0%', 'stop-color': variant === 'tungsten' ? '#ffb862' : '#ffc680', 'stop-opacity': isBbc ? '0.10' : '0.48' }),
    svgEl('stop', { offset: '100%', 'stop-color': '#ffc680', 'stop-opacity': '0' }),
  );
  const glowR = svgEl('radialGradient', { id: `${uid}-gr`, cx: '82%', cy: '96%', r: '62%' });
  glowR.append(
    svgEl('stop', { offset: '0%', 'stop-color': variant === 'tungsten' ? '#ffb862' : '#ffc680', 'stop-opacity': isBbc ? '0.10' : '0.48' }),
    svgEl('stop', { offset: '100%', 'stop-color': '#ffc680', 'stop-opacity': '0' }),
  );
  const glassGrad = svgEl('linearGradient', { id: `${uid}-glass`, x1: '10%', y1: '0%', x2: '80%', y2: '90%' });
  glassGrad.append(
    svgEl('stop', { offset: '0%', 'stop-color': '#ffffff', 'stop-opacity': isBbc ? '0.11' : '0.21' }),
    svgEl('stop', { offset: '36%', 'stop-color': '#ffffff', 'stop-opacity': '0.03' }),
    svgEl('stop', { offset: '40%', 'stop-color': '#ffffff', 'stop-opacity': '0' }),
  );
  // Brass rivet & zero-adjust screw gradient
  const brassGrad = svgEl('radialGradient', { id: `${uid}-brass`, cx: '34%', cy: '30%', r: '72%' });
  brassGrad.append(
    svgEl('stop', { offset: '0%', 'stop-color': '#f0d48f' }),
    svgEl('stop', { offset: '55%', 'stop-color': '#b08a3f' }),
    svgEl('stop', { offset: '100%', 'stop-color': '#423011' }),
  );
  // Domed ruby PK lens gradients (lit & unlit)
  const rubyOffGrad = svgEl('radialGradient', { id: `${uid}-pkoff`, cx: '36%', cy: '32%', r: '68%' });
  rubyOffGrad.append(
    svgEl('stop', { offset: '0%', 'stop-color': '#6b2722' }),
    svgEl('stop', { offset: '58%', 'stop-color': '#36100e' }),
    svgEl('stop', { offset: '100%', 'stop-color': '#180605' }),
  );
  const rubyOnGrad = svgEl('radialGradient', { id: `${uid}-pkon`, cx: '38%', cy: '34%', r: '68%' });
  rubyOnGrad.append(
    svgEl('stop', { offset: '0%', 'stop-color': '#ffd0bc' }),
    svgEl('stop', { offset: '44%', 'stop-color': '#ff4833' }),
    svgEl('stop', { offset: '100%', 'stop-color': '#7e120d' }),
  );
  defs.append(glowL, glowR, glassGrad, brassGrad, rubyOffGrad, rubyOnGrad);
  svg.appendChild(defs);

  // Face background + signal-reactive #47 warm bulb bloom layers
  svg.appendChild(svgEl('rect', { x: 0, y: 0, width: 132, height: 84, fill: `url(#${uid}-paper)` }));
  const glowRectL = svgEl('rect', { x: 0, y: 0, width: 132, height: 84, fill: `url(#${uid}-gl)`, opacity: '0.88' });
  const glowRectR = svgEl('rect', { x: 0, y: 0, width: 132, height: 84, fill: `url(#${uid}-gr)`, opacity: '0.88' });
  svg.append(glowRectL, glowRectR);

  // Pivot geometry
  const px = 66;
  const py = 86;
  const sweepHalf = 42; // -42° to +42°
  const scaleToAngle = (s) => -sweepHalf + s * sweepHalf * 2;
  const inkMain = isBbc ? '#ebe8e0' : '#1a1a1a';
  const inkMuted = isBbc ? 'rgba(235,232,224,0.58)' : 'rgba(26,26,26,0.62)';
  const redZone = '#cc3333';

  if (isBbc) {
    // BBC BS 4297 PPM scale (1..7, mark 4 ref)
    svg.appendChild(svgEl('path', {
      d: arcPath(px, py, 59, -sweepHalf, sweepHalf),
      fill: 'none', stroke: inkMain, 'stroke-width': 0.9,
    }));
    for (let m = 1; m <= 7; m += 1) {
      const s = (m - 1) / 6;
      const a = scaleToAngle(s);
      const p1 = polar(px, py, 59, a);
      const p2 = polar(px, py, 64.5, a);
      const pt = polar(px, py, 71, a);
      svg.appendChild(svgEl('line', {
        x1: p1.x.toFixed(2), y1: p1.y.toFixed(2), x2: p2.x.toFixed(2), y2: p2.y.toFixed(2),
        stroke: m >= 6 ? redZone : inkMain, 'stroke-width': m === 4 ? 1.8 : 1.2,
      }));
      const txt = svgEl('text', {
        x: pt.x.toFixed(2), y: pt.y.toFixed(2),
        fill: m >= 6 ? redZone : inkMain,
        'font-family': 'JetBrains Mono, ui-monospace, monospace',
        'font-size': '7.2', 'font-weight': '600',
        'text-anchor': 'middle', 'dominant-baseline': 'middle',
      });
      txt.textContent = String(m);
      svg.appendChild(txt);
    }
  } else {
    // Analog -20..+3 VU scale + red overload band + secondary % modulation arc
    const sZero = vuDbToScale(0);
    const aZero = scaleToAngle(sZero);
    svg.appendChild(svgEl('path', {
      d: arcPath(px, py, 58, -sweepHalf, aZero),
      fill: 'none', stroke: inkMain, 'stroke-width': 1.1,
    }));
    svg.appendChild(svgEl('path', {
      d: arcPath(px, py, 59.5, aZero, sweepHalf),
      fill: 'none', stroke: redZone, 'stroke-width': 3.4,
    }));
    svg.appendChild(svgEl('path', {
      d: arcPath(px, py, 51, -sweepHalf, aZero),
      fill: 'none', stroke: inkMuted, 'stroke-width': 0.7,
    }));

    const vuMarks = [
      { db: -20, lbl: '20' },
      { db: -10, lbl: '10' },
      { db: -7, lbl: '7' },
      { db: -5, lbl: '5' },
      { db: -3, lbl: '3' },
      { db: -1, lbl: '1' },
      { db: 0, lbl: '0' },
      { db: 1, lbl: '1' },
      { db: 2, lbl: '2' },
      { db: 3, lbl: '3' },
    ];
    for (const mark of vuMarks) {
      const a = scaleToAngle(vuDbToScale(mark.db));
      const isRed = mark.db > 0;
      const p1 = polar(px, py, 58, a);
      const p2 = polar(px, py, mark.db === 0 || mark.db === -20 || mark.db === 3 ? 65.5 : 63.5, a);
      const pt = polar(px, py, 72.5, a);
      svg.appendChild(svgEl('line', {
        x1: p1.x.toFixed(2), y1: p1.y.toFixed(2), x2: p2.x.toFixed(2), y2: p2.y.toFixed(2),
        stroke: isRed ? redZone : inkMain,
        'stroke-width': mark.db === 0 ? 1.7 : 1.0,
      }));
      const txt = svgEl('text', {
        x: pt.x.toFixed(2), y: pt.y.toFixed(2),
        fill: isRed ? redZone : inkMain,
        'font-family': 'JetBrains Mono, ui-monospace, monospace',
        'font-size': mark.db === 0 ? '7.5' : '6.3',
        'font-weight': '600',
        'text-anchor': 'middle', 'dominant-baseline': 'middle',
      });
      txt.textContent = mark.lbl;
      svg.appendChild(txt);
    }

    // Small printed % ticks along lower arc
    for (const pct of [0, 20, 40, 60, 80, 100]) {
      const a = scaleToAngle((pct / 100) * sZero);
      const pt = polar(px, py, 44.5, a);
      const txt = svgEl('text', {
        x: pt.x.toFixed(2), y: pt.y.toFixed(2),
        fill: inkMuted,
        'font-family': 'JetBrains Mono, ui-monospace, monospace',
        'font-size': '4.8',
        'text-anchor': 'middle', 'dominant-baseline': 'middle',
      });
      txt.textContent = pct === 100 ? '100%' : String(pct);
      svg.appendChild(txt);
    }
  }

  // Printed center legend
  const legendTxt = svgEl('text', {
    x: px, y: 54,
    fill: isBbc ? 'rgba(235,232,224,0.82)' : 'rgba(26,26,26,0.78)',
    'font-family': 'Space Grotesk, system-ui, sans-serif',
    'font-size': isBbc ? '8.5' : '11.5',
    'font-weight': '700',
    'letter-spacing': isBbc ? '0.16em' : '0.12em',
    'text-anchor': 'middle',
  });
  legendTxt.textContent = isBbc ? 'PPM' : 'VU';
  svg.appendChild(legendTxt);

  // Needle cast shadow + needle pointer
  const shadowNeedle = svgEl('g', { transform: `translate(1.8 2.2) rotate(${-sweepHalf} ${px} ${py})` });
  shadowNeedle.appendChild(svgEl('line', {
    x1: px, y1: py - 10, x2: px, y2: py - 66,
    stroke: isBbc ? 'rgba(0,0,0,0.45)' : 'rgba(20,14,6,0.28)',
    'stroke-width': isBbc ? 1.4 : 2.1, 'stroke-linecap': 'round',
  }));
  const needle = svgEl('g', { transform: `rotate(${-sweepHalf} ${px} ${py})` });
  if (isBbc) {
    // Razor-thin knife-edge white blade
    needle.appendChild(svgEl('line', {
      x1: px, y1: py - 10, x2: px, y2: py - 66,
      stroke: '#f2eee6', 'stroke-width': 1.25, 'stroke-linecap': 'round',
    }));
  } else {
    // Vintage spade/lance pointer
    needle.appendChild(svgEl('polygon', {
      points: `${px},${py - 67} ${px - 1.9},${py - 28} ${px - 1.0},${py - 8} ${px + 1.0},${py - 8} ${px + 1.9},${py - 28}`,
      fill: inkMain,
    }));
    needle.appendChild(svgEl('circle', { cx: px, cy: py - 24, r: 2.3, fill: inkMain }));
  }
  svg.append(shadowNeedle, needle);

  // Lower hinge cap covering needle pivot + brass slotted zero-adjust screw
  svg.appendChild(svgEl('path', {
    d: `M ${px - 23} 84 A 23 19 0 0 1 ${px + 23} 84 Z`,
    fill: '#141517',
    stroke: 'rgba(255,248,232,0.18)', 'stroke-width': 0.9,
  }));
  svg.appendChild(svgEl('circle', {
    cx: px, cy: 78.2, r: 5.0,
    fill: '#0a0b0c', stroke: 'rgba(255,248,232,0.14)', 'stroke-width': 0.6,
  }));
  svg.appendChild(svgEl('circle', {
    cx: px, cy: 78.2, r: 4.1,
    fill: `url(#${uid}-brass)`, stroke: '#2c1f0a', 'stroke-width': 0.7,
  }));
  svg.appendChild(svgEl('line', {
    x1: px - 2.9, y1: 76.7, x2: px + 2.9, y2: 79.7,
    stroke: '#241a08', 'stroke-width': 1.15, 'stroke-linecap': 'round',
  }));

  // Domed ruby peak/clip LED in top-right bezel corner
  let peakDot = null;
  let peakHalo = null;
  if (showPeakLed) {
    // Chrome bezel collar
    svg.appendChild(svgEl('circle', {
      cx: 120.5, cy: 10.5, r: 4.2,
      fill: '#232528', stroke: 'rgba(255,248,232,0.28)', 'stroke-width': 0.7,
    }));
    peakHalo = svgEl('circle', {
      cx: 120.5, cy: 10.5, r: 5.6,
      fill: '#ff4b36', opacity: '0',
    });
    peakDot = svgEl('circle', {
      cx: 120.5, cy: 10.5, r: 3.1,
      fill: `url(#${uid}-pkoff)`,
      stroke: 'rgba(0,0,0,0.68)', 'stroke-width': 0.7,
    });
    const pkGlint = svgEl('path', {
      d: 'M 118.6 9.5 A 2.2 2.2 0 0 1 120.4 8.3',
      fill: 'none', stroke: 'rgba(255,255,255,0.68)', 'stroke-width': 0.85, 'stroke-linecap': 'round',
    });
    svg.append(peakHalo, peakDot, pkGlint);
    const pkTxt = svgEl('text', {
      x: 113.5, y: 11.0,
      fill: isBbc ? 'rgba(235,232,224,0.62)' : 'rgba(26,26,26,0.56)',
      'font-family': 'JetBrains Mono, ui-monospace, monospace',
      'font-size': '4.4', 'font-weight': '600',
      'text-anchor': 'end', 'dominant-baseline': 'middle',
    });
    pkTxt.textContent = 'PK';
    svg.appendChild(pkTxt);
  }

  // Double-bezel Bakelite inner frame + 4 tiny corner brass rivets
  svg.appendChild(svgEl('rect', {
    x: 0.75, y: 0.75, width: 130.5, height: 82.5, rx: 2.2,
    fill: 'none', stroke: 'rgba(18,16,14,0.88)', 'stroke-width': 1.5, 'pointer-events': 'none',
  }));
  svg.appendChild(svgEl('rect', {
    x: 2.1, y: 2.1, width: 127.8, height: 79.8, rx: 1.4,
    fill: 'none', stroke: 'rgba(255,248,232,0.14)', 'stroke-width': 0.6, 'pointer-events': 'none',
  }));
  [[4.8, 4.8], [127.2, 4.8], [4.8, 79.2], [127.2, 79.2]].forEach(([rx, ry]) => {
    svg.appendChild(svgEl('circle', { cx: rx, cy: ry, r: 2.0, fill: '#0b0a09', 'pointer-events': 'none' }));
    svg.appendChild(svgEl('circle', {
      cx: rx, cy: ry, r: 1.45,
      fill: `url(#${uid}-brass)`, stroke: '#2c1f0a', 'stroke-width': 0.4, 'pointer-events': 'none',
    }));
  });

  // Curved glass reflection sheen
  svg.appendChild(svgEl('rect', { x: 0, y: 0, width: 132, height: 84, fill: `url(#${uid}-glass)`, 'pointer-events': 'none' }));

  screen.appendChild(svg);
  bezel.appendChild(screen);
  const vuFrameEl = document.createElement('div');
  vuFrameEl.className = 'hw-vu-3d-frame';
  vuFrameEl.setAttribute('aria-hidden', 'true');
  vuFrameEl.style.backgroundImage = `url("${SPRITE_ASSETS.vu}")`;
  bezel.appendChild(vuFrameEl);
  el.appendChild(bezel);

  if (labelText) {
    const lbl = document.createElement('span');
    lbl.className = 'hw-vu-label';
    lbl.textContent = labelText;
    el.appendChild(lbl);
  }

  // Second-order ODE state (ANSI C16.5: ζ = 0.813, ωn = 13.52 rad/s)
  const ZETA = 0.813;
  const OMEGA_N = 13.52;
  const OMEGA_N2 = OMEGA_N * OMEGA_N;

  let targetPos = 0;
  let pos = 0;
  let vel = 0;
  let currentDb = -20;
  let peakHoldUntil = 0;
  let lastTickMs = typeof performance !== 'undefined' ? performance.now() : 0;

  function renderNeedle() {
    const clampedPos = clamp(pos, -0.04, 1.06);
    const a = scaleToAngle(clampedPos);
    needle.setAttribute('transform', `rotate(${a.toFixed(2)} ${px} ${py})`);
    shadowNeedle.setAttribute('transform', `translate(1.8 2.2) rotate(${a.toFixed(2)} ${px} ${py})`);
    el.setAttribute('aria-valuenow', currentDb.toFixed(1));

    // Signal-reactive #47 incandescent filament warmth
    const level01 = clamp(clampedPos, 0, 1);
    const glowOp = isBbc ? (0.65 + 0.55 * level01) : (0.80 + 0.36 * level01);
    glowRectL.setAttribute('opacity', Math.min(1, glowOp - level01 * 0.08).toFixed(2));
    glowRectR.setAttribute('opacity', Math.min(1, glowOp + level01 * 0.06).toFixed(2));

    if (peakDot) {
      const now = typeof performance !== 'undefined' ? performance.now() : 0;
      const lit = now < peakHoldUntil;
      peakDot.setAttribute('fill', `url(#${uid}-${lit ? 'pkon' : 'pkoff'})`);
      if (peakHalo) peakHalo.setAttribute('opacity', lit ? '0.28' : '0');
    }
  }

  function clearPeakHold() {
    peakHoldUntil = 0;
    renderNeedle();
  }

  el.addEventListener('click', clearPeakHold);
  el.addEventListener('mousedown', (e) => {
    if (e.button === 1) {
      e.preventDefault();
      clearPeakHold();
    }
  });
  el.addEventListener('auxclick', (e) => {
    if (e.button === 1) e.preventDefault();
  });

  function advance(dtSec) {
    const clampedDt = clamp(Number.isFinite(dtSec) ? dtSec : 0.016, 0, 0.25);
    if (isBbc) {
      // BBC PPM: ~10 ms attack, ~2.8 s fallback (-24 dB)
      const rising = targetPos > pos;
      const tau = rising ? 0.012 : 1.02;
      const alpha = 1 - Math.exp(-clampedDt / tau);
      pos += (targetPos - pos) * alpha;
      vel = 0;
    } else {
      // Sub-stepped damped second-order spring-mass ODE (dt <= 4ms)
      const maxSub = 0.004;
      let remaining = clampedDt;
      while (remaining > 1e-6) {
        const h = Math.min(remaining, maxSub);
        const acc = OMEGA_N2 * (targetPos - pos) - 2 * ZETA * OMEGA_N * vel;
        vel += acc * h;
        pos += vel * h;
        remaining -= h;
      }
      if (pos < -0.03) { pos = -0.03; vel *= -0.15; }
      if (pos > 1.055) { pos = 1.055; vel *= -0.15; }
    }
    renderNeedle();
  }

  function applyDb(db, autoStep) {
    currentDb = clamp(Number.isFinite(db) ? db : -20, -20, 3);
    targetPos = vuDbToScale(currentDb);
    if (currentDb >= -0.05) {
      peakHoldUntil = (typeof performance !== 'undefined' ? performance.now() : 0) + 260;
    }
    if (autoStep) {
      const now = typeof performance !== 'undefined' ? performance.now() : lastTickMs + 16;
      const dt = clamp((now - lastTickMs) / 1000, 0.004, 0.05);
      lastTickMs = now;
      advance(dt);
    }
  }

  return {
    el,
    setLevel(lin) {
      const safe = Math.max(Number.isFinite(lin) ? lin : 0, 1e-6);
      const dbFs = 20 * Math.log10(safe);
      if (safe >= 0.98) {
        peakHoldUntil = (typeof performance !== 'undefined' ? performance.now() : 0) + 260;
      }
      applyDb(dbFs - referenceDb, true);
    },
    setDb(db) {
      applyDb(db, true);
    },
    step(dt) {
      lastTickMs = typeof performance !== 'undefined' ? performance.now() : lastTickMs;
      advance(dt);
    },
    reset() {
      targetPos = 0;
      pos = 0;
      vel = 0;
      currentDb = -20;
      peakHoldUntil = 0;
      renderNeedle();
    },
  };
}

// ---------------------------------------------------------------------------
// 6. Segmented LED Level & Gain-Reduction Ladder
// ---------------------------------------------------------------------------

/**
 * Creates a segmented green/amber/red LED ladder (vertical or horizontal).
 * Supports `mode: 'level'` (bottom-up/left-right) or `mode: 'gr'` (fills downward from 0 dB!).
 * @returns {{ el: HTMLElement, setLevel(lin:number):void, setGrDb(db:number):void, reset():void }}
 */
export function createLedLadder(opts = {}) {
  ensureStyles();

  const segments = clamp(Math.round(Number(opts.segments) || 12), 4, 24);
  const orientation = opts.orientation === 'horizontal' ? 'horizontal' : 'vertical';
  const mode = opts.mode === 'gr' ? 'gr' : 'level';
  const minDb = Number.isFinite(opts.minDb) ? opts.minDb : -36;
  const maxDb = Number.isFinite(opts.maxDb) ? opts.maxDb : 3;
  const maxGrDb = Number.isFinite(opts.maxGrDb) ? opts.maxGrDb : 24;
  const peakHoldMs = Number.isFinite(opts.peakHoldMs) ? opts.peakHoldMs : 1000;
  const showScale = Boolean(opts.showScale);

  const el = document.createElement('div');
  el.className = `hw-ladder is-${orientation}${mode === 'gr' ? ' is-gr' : ''}`;
  el.setAttribute('role', 'meter');
  el.setAttribute('aria-label', opts.label ? `${opts.label} meter` : (mode === 'gr' ? 'Gain reduction meter' : 'Level meter'));
  el.setAttribute('aria-valuemin', String(mode === 'gr' ? 0 : minDb));
  el.setAttribute('aria-valuemax', String(mode === 'gr' ? maxGrDb : maxDb));
  el.setAttribute('aria-valuenow', String(mode === 'gr' ? 0 : minDb));

  const wrap = document.createElement('div');
  wrap.className = 'hw-ladder-wrap';

  const trough = document.createElement('div');
  trough.className = 'hw-ladder-trough';

  const leds = [];
  for (let i = 0; i < segments; i += 1) {
    const frac = (i + 1) / segments;
    let zone = 'ok';
    if (mode === 'gr') {
      zone = frac > 0.72 ? 'hot' : 'amber';
    } else {
      zone = frac > 0.84 ? 'hot' : frac > 0.62 ? 'amber' : 'ok';
    }
    const led = document.createElement('span');
    led.className = 'hw-led';
    led.dataset.zone = zone;
    if (Number.isFinite(opts.ledWidth)) led.style.width = `${opts.ledWidth}px`;
    if (Number.isFinite(opts.ledHeight)) led.style.height = `${opts.ledHeight}px`;
    trough.appendChild(led);
    leds.push(led);
  }

  wrap.appendChild(trough);

  if (showScale && orientation === 'vertical') {
    const scale = document.createElement('div');
    scale.className = 'hw-ladder-scale';
    const marks = mode === 'gr' ? ['0', `-${Math.round(maxGrDb / 2)}`, `-${maxGrDb}`] : ['+3', '-6', '-18', `${minDb}`];
    for (const m of marks) {
      const sp = document.createElement('span');
      sp.textContent = m;
      scale.appendChild(sp);
    }
    wrap.appendChild(scale);
  }

  el.appendChild(wrap);

  if (opts.label) {
    const lbl = document.createElement('span');
    lbl.className = 'hw-ladder-label';
    lbl.textContent = opts.label;
    el.appendChild(lbl);
  }

  let peakFrac = 0;
  let peakAtMs = 0;
  let lastUpdateMs = 0;
  let lastFrac = 0;
  let lastAriaVal = mode === 'gr' ? 0 : minDb;

  function render(frac, ariaVal) {
    lastFrac = frac;
    lastAriaVal = ariaVal;
    const now = typeof performance !== 'undefined' ? performance.now() : 0;
    const dtSec = lastUpdateMs > 0 ? clamp((now - lastUpdateMs) / 1000, 0, 0.25) : 0.016;
    lastUpdateMs = now;

    if (frac >= peakFrac) {
      peakFrac = frac;
      peakAtMs = now;
    } else if (now - peakAtMs > peakHoldMs) {
      const decayPerSec = mode === 'gr' ? 12 / maxGrDb : 15 / (maxDb - minDb);
      peakFrac = Math.max(frac, peakFrac - decayPerSec * dtSec);
    }

    const litCount = frac <= 0.005 ? 0 : Math.ceil(frac * segments);
    const peakIdx = peakFrac > 0.02 ? clamp(Math.ceil(peakFrac * segments) - 1, 0, segments - 1) : -1;

    for (let i = 0; i < segments; i += 1) {
      const isPeak = i === peakIdx && i >= litCount;
      const on = i < litCount || isPeak;
      leds[i].classList.toggle('is-lit', on);
      leds[i].classList.toggle('is-peak', isPeak);
    }
    el.setAttribute('aria-valuenow', ariaVal.toFixed(1));
  }

  function clearPeakHold() {
    peakFrac = 0;
    peakAtMs = 0;
    render(lastFrac, lastAriaVal);
  }

  el.title = 'Click to clear peak hold';
  el.addEventListener('click', clearPeakHold);
  el.addEventListener('mousedown', (e) => {
    if (e.button === 1) {
      e.preventDefault();
      clearPeakHold();
    }
  });
  el.addEventListener('auxclick', (e) => {
    if (e.button === 1) e.preventDefault();
  });

  return {
    el,
    setLevel(lin) {
      const safe = Math.max(Number.isFinite(lin) ? lin : 0, 1e-6);
      const db = clamp(20 * Math.log10(safe), minDb, maxDb);
      const frac = safe < 1e-5 ? 0 : clamp((db - minDb) / (maxDb - minDb), 0, 1);
      render(frac, db);
    },
    setGrDb(db) {
      const pos = clamp(Math.abs(Number.isFinite(db) ? db : 0), 0, maxGrDb);
      const frac = pos < 0.05 ? 0 : clamp(pos / maxGrDb, 0, 1);
      render(frac, pos);
    },
    reset() {
      peakFrac = 0;
      peakAtMs = 0;
      lastUpdateMs = 0;
      lastFrac = 0;
      lastAriaVal = mode === 'gr' ? 0 : minDb;
      for (const led of leds) {
        led.classList.remove('is-lit', 'is-peak');
      }
      el.setAttribute('aria-valuenow', String(lastAriaVal));
    },
  };
}

// ---------------------------------------------------------------------------
// 7. Hardware Switches & Faceted Jewel Pilot Lamps
// ---------------------------------------------------------------------------

/**
 * Creates a mechanical hardware switch or jewel pilot lamp.
 * Variants: 'pushbutton' | 'toggle' | 'selector' | 'jewel'.
 * @returns {{ el: HTMLElement, setValue(v:number|boolean):void, setLit(bool:boolean|number, color?:string):void, destroy():void }}
 */
export function createHardwareSwitch(spec, value, opts = {}) {
  ensureStyles();

  const uid = opts.id ? String(opts.id) : nextUid('hw-sw');
  const variant = opts.variant || (isChoiceSpec(spec) ? 'selector' : 'pushbutton');
  const compact = Boolean(opts.compact);
  const label = opts.label ?? spec?.name ?? '';
  const listeners = [];
  const track = (node, ev, fn, opt) => {
    node.addEventListener(ev, fn, opt);
    listeners.push(() => node.removeEventListener(ev, fn, opt));
  };

  if (variant === 'jewel') {
    const size = Number.isFinite(opts.size) ? opts.size : (compact ? 14 : 18);
    const el = document.createElement('div');
    el.className = 'hw-jewel';
    el.setAttribute('role', 'status');
    el.setAttribute('aria-label', `${label || 'Pilot'} lamp`);

    const svg = svgEl('svg', {
      class: 'hw-jewel-svg',
      viewBox: '0 0 24 24',
      width: size,
      height: size,
      'aria-hidden': 'true',
      focusable: 'false',
    });
    const defs = svgEl('defs');
    const grad = svgEl('radialGradient', { id: `${uid}-jw`, cx: '40%', cy: '36%', r: '62%' });
    const s0 = svgEl('stop', { offset: '0%' });
    const s1 = svgEl('stop', { offset: '56%' });
    const s2 = svgEl('stop', { offset: '100%' });
    grad.append(s0, s1, s2);
    defs.appendChild(grad);
    svg.appendChild(defs);

    // Chrome hex collar bezel
    svg.appendChild(svgEl('polygon', {
      points: '12,1 21.5,6.5 21.5,17.5 12,23 2.5,17.5 2.5,6.5',
      fill: '#5c6166', stroke: '#101214', 'stroke-width': 1,
    }));
    svg.appendChild(svgEl('circle', { cx: 12, cy: 12, r: 8.6, fill: '#0c0b09' }));
    const dome = svgEl('polygon', {
      points: '12,4.4 17.4,6.6 19.6,12 17.4,17.4 12,19.6 6.6,17.4 4.4,12 6.6,6.6',
      fill: `url(#${uid}-jw)`,
      stroke: 'rgba(0,0,0,0.48)', 'stroke-width': 0.6,
    });
    const bloom = svgEl('circle', { cx: 12, cy: 12, r: 10.5, fill: 'none', opacity: 0 });
    const facet1 = svgEl('polygon', { points: '12,4.4 17.4,6.6 12,12 6.6,6.6', fill: 'rgba(255,255,255,0.16)' });
    const glint = svgEl('path', {
      d: 'M 7.8 9.2 A 4.8 4.8 0 0 1 11.4 6.6',
      fill: 'none', stroke: 'rgba(255,255,255,0.72)', 'stroke-width': 1.3, 'stroke-linecap': 'round',
    });
    svg.append(bloom, dome, facet1, glint);
    el.appendChild(svg);

    if (opts.showLabel && label) {
      const txt = document.createElement('span');
      txt.className = 'hw-jewel-label';
      txt.textContent = label;
      el.appendChild(txt);
    }

    let litLevel = typeof value === 'number' ? clamp(value, 0, 1) : (value ? 1 : 0);
    let lampColor = opts.color || opts.accent || 'amber';

    const paint = () => {
      const p = resolveLampPreset(lampColor, label);
      const on = litLevel > 0.08;
      s0.setAttribute('stop-color', on ? p.jewelCore : p.offHi);
      s1.setAttribute('stop-color', on ? p.jewelLit : p.jewelOff);
      s2.setAttribute('stop-color', on ? p.edge : '#0e0a08');
      bloom.setAttribute('fill', p.jewelLit);
      bloom.setAttribute('opacity', on ? (0.24 * litLevel).toFixed(2) : '0');
      dome.setAttribute('opacity', on ? (0.65 + 0.35 * litLevel).toFixed(2) : '0.92');
    };
    paint();

    return {
      el,
      setValue(v) {
        litLevel = typeof v === 'number' ? clamp(v, 0, 1) : (v ? 1 : 0);
        paint();
      },
      setLit(on, color) {
        if (color !== undefined) lampColor = color;
        litLevel = typeof on === 'number' ? clamp(on, 0, 1) : (on ? 1 : 0);
        paint();
      },
      destroy() {},
    };
  }

  const getBpm = () => {
    if (typeof opts.bpm === 'function') return Number(opts.bpm()) || 120;
    return Number.isFinite(opts.bpm) ? opts.bpm : 120;
  };
  const readLocked = () => Boolean(typeof opts.isLocked === 'function' ? opts.isLocked() : opts.isLocked);

  if (variant === 'selector') {
    const choices = Array.isArray(spec?.choices) && spec.choices.length > 0 ? spec.choices : ['OFF', 'ON'];
    const defIdx = clamp(Math.round(Number(spec?.def) || 0), 0, choices.length - 1);
    const fullSpec = spec?.choices?.length ? spec : { ...(spec || {}), kind: 1, min: 0, max: choices.length - 1, def: defIdx, choices };
    let activeIdx = clamp(Math.round(Number(value) || 0), 0, choices.length - 1);
    let wheelAcc = 0;

    const el = document.createElement('div');
    el.className = `hw-switch hw-switch-selector${compact ? ' is-compact' : ''}`;
    if (opts.accent) el.style.setProperty('--hw-bank-accent', opts.accent);

    if (label && opts.showLabel !== false) {
      const lbl = document.createElement('span');
      lbl.className = 'hw-switch-legend';
      lbl.id = `${uid}-lbl`;
      lbl.textContent = label;
      el.appendChild(lbl);
    }

    const wrap = document.createElement('div');
    wrap.className = 'hw-bank-wrap';

    if (Array.isArray(opts.subLabels) && opts.subLabels.length > 0) {
      const subRow = document.createElement('div');
      subRow.className = 'hw-bank-sublabels';
      for (let i = 0; i < choices.length; i += 1) {
        const s = document.createElement('span');
        s.className = 'hw-bank-sublabel';
        s.textContent = opts.subLabels[i] || '';
        subRow.appendChild(s);
      }
      wrap.appendChild(subRow);
    }

    const group = document.createElement('div');
    group.className = 'hw-bank-trough';
    group.setAttribute('role', 'radiogroup');
    if (label && opts.showLabel !== false) group.setAttribute('aria-labelledby', `${uid}-lbl`);
    else group.setAttribute('aria-label', spec?.name || label || 'Selector');

    const lockBadge = createLockBadge();
    group.appendChild(lockBadge);

    const setLocked = (flag) => {
      el.classList.toggle('is-locked', Boolean(flag));
    };
    setLocked(readLocked());

    const keys = [];
    const syncKeys = () => {
      for (let i = 0; i < keys.length; i += 1) {
        const active = i === activeIdx;
        keys[i].setAttribute('aria-checked', active ? 'true' : 'false');
        keys[i].setAttribute('tabindex', active ? '0' : '-1');
      }
    };

    const selectIndex = (idx, notify = true, focusBtn = false) => {
      const next = clamp(idx, 0, choices.length - 1);
      const changed = next !== activeIdx;
      activeIdx = next;
      syncKeys();
      if (focusBtn) keys[next]?.focus();
      if (notify && changed && typeof opts.onChange === 'function') opts.onChange(activeIdx);
      if (notify && changed && typeof opts.onCommit === 'function') opts.onCommit(activeIdx);
    };

    choices.forEach((choiceText, idx) => {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = `hw-bank-key${compact ? ' is-compact' : ''}`;
      btn.setAttribute('role', 'radio');
      btn.textContent = choiceText;
      track(btn, 'click', (e) => {
        if (e.altKey || e.ctrlKey || e.metaKey) {
          e.preventDefault();
          selectIndex(defIdx, true, false);
          return;
        }
        selectIndex(idx, true, false);
      });
      track(btn, 'keydown', (e) => {
        if (e.key === 'ArrowRight' || e.key === 'ArrowDown') {
          e.preventDefault();
          selectIndex((idx + 1) % choices.length, true, true);
        } else if (e.key === 'ArrowLeft' || e.key === 'ArrowUp') {
          e.preventDefault();
          selectIndex((idx - 1 + choices.length) % choices.length, true, true);
        } else if (e.key === 'Home') {
          e.preventDefault();
          selectIndex(0, true, true);
        } else if (e.key === 'End') {
          e.preventDefault();
          selectIndex(choices.length - 1, true, true);
        }
      });
      track(btn, 'pointerenter', () => {
        if (typeof opts.onHover === 'function') opts.onHover(fullSpec, idx);
      });
      group.appendChild(btn);
      keys.push(btn);
    });

    track(el, 'wheel', (e) => {
      const dy = normalizeWheelDelta(e);
      if (Math.abs(dy) < 0.01) return;
      e.preventDefault();
      e.stopPropagation();
      wheelAcc += dy;
      if (Math.abs(wheelAcc) >= 34) {
        const dir = wheelAcc < 0 ? 1 : -1;
        wheelAcc = Math.abs(wheelAcc) >= 68 ? 0 : wheelAcc - Math.sign(wheelAcc) * 34;
        selectIndex(activeIdx + dir, true, false);
      }
    }, { passive: false });
    track(el, 'mousedown', (e) => {
      if (e.button === 1) e.preventDefault();
    });
    track(el, 'auxclick', (e) => {
      if (e.button === 1) {
        e.preventDefault();
        selectIndex(defIdx, true, false);
      }
    });
    track(el, 'contextmenu', (e) => {
      e.preventDefault();
      e.stopPropagation();
      openParamContextMenu(keys[activeIdx] || group, e.clientX, e.clientY, fullSpec, activeIdx, {
        bpm: getBpm(),
        onSelect: (v) => selectIndex(Math.round(v), true, false),
        isLocked: opts.isLocked,
        onToggleLock: typeof opts.onToggleLock === 'function'
          ? () => {
            opts.onToggleLock();
            if (typeof opts.isLocked === 'function') setLocked(Boolean(opts.isLocked()));
          }
          : undefined,
        onUnlockAll: opts.onUnlockAll,
      });
    });

    wrap.appendChild(group);
    el.appendChild(wrap);
    syncKeys();

    return {
      el,
      setValue(v) {
        selectIndex(Math.round(Number(v) || 0), false, false);
      },
      setLit(on, color) {
        if (color) el.style.setProperty('--hw-bank-accent', color);
        el.style.opacity = on ? '1' : '0.72';
      },
      setLocked,
      destroy() {
        listeners.forEach((fn) => fn());
      },
    };
  }

  if (variant === 'toggle') {
    const defBool = Number(spec?.def) >= 0.5;
    const fullSpec = { ...(spec || {}), kind: 2, min: 0, max: 1, def: defBool ? 1 : 0 };
    let checked = Number(value) >= 0.5 || value === true;

    const el = document.createElement('div');
    el.className = `hw-switch hw-switch-toggle${compact ? ' is-compact' : ''}`;
    if (label && opts.showLabel !== false) {
      const lbl = document.createElement('span');
      lbl.className = 'hw-switch-legend';
      lbl.id = `${uid}-lbl`;
      lbl.textContent = label;
      el.appendChild(lbl);
    }

    const row = document.createElement('div');
    row.className = 'hw-toggle-row';
    const onText = document.createElement('span');
    onText.className = 'hw-toggle-pos-label';
    onText.textContent = opts.labelOn || 'ON';
    const offText = document.createElement('span');
    offText.className = 'hw-toggle-pos-label';
    offText.textContent = opts.labelOff || 'OFF';

    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'hw-sw-toggle';
    btn.setAttribute('role', 'switch');
    if (label && opts.showLabel !== false) btn.setAttribute('aria-labelledby', `${uid}-lbl`);
    else btn.setAttribute('aria-label', spec?.name || label || 'Toggle');

    const lockBadge = createLockBadge();
    btn.appendChild(lockBadge);

    const setLocked = (flag) => {
      el.classList.toggle('is-locked', Boolean(flag));
    };
    setLocked(readLocked());

    const svg = svgEl('svg', {
      viewBox: '0 0 38 44',
      width: compact ? 28 : 34,
      height: compact ? 32 : 40,
      'aria-hidden': 'true',
      focusable: 'false',
    });
    const defs = svgEl('defs');
    const shaftGrad = svgEl('linearGradient', { id: `${uid}-bat`, x1: '0%', y1: '0%', x2: '100%', y2: '0%' });
    shaftGrad.append(
      svgEl('stop', { offset: '0%', 'stop-color': '#5c6268' }),
      svgEl('stop', { offset: '38%', 'stop-color': '#e6eaee' }),
      svgEl('stop', { offset: '100%', 'stop-color': '#494e54' }),
    );
    defs.appendChild(shaftGrad);
    svg.appendChild(defs);

    // Chrome hex nut & dark threaded bushing (hidden when 3D sprite loaded)
    const toggleSvgBody = svgEl('g', { class: 'hw-toggle-svg-body' });
    toggleSvgBody.appendChild(svgEl('polygon', {
      points: '19,12 29,17.5 29,28.5 19,34 9,28.5 9,17.5',
      fill: '#8b9198', stroke: '#151719', 'stroke-width': 1.2,
    }));
    toggleSvgBody.appendChild(svgEl('circle', { cx: 19, cy: 23, r: 7.4, fill: '#202226', stroke: 'rgba(255,248,232,0.2)', 'stroke-width': 0.8 }));
    toggleSvgBody.appendChild(svgEl('circle', { cx: 19, cy: 23, r: 4.5, fill: '#0b0c0e' }));

    const shadowShaft = svgEl('path', { fill: 'rgba(0,0,0,0.45)' });
    const shaft = svgEl('path', {
      fill: `url(#${uid}-bat)`,
      stroke: 'rgba(0,0,0,0.52)', 'stroke-width': 0.7,
    });
    toggleSvgBody.append(shadowShaft, shaft);
    const led = svgEl('circle', { cx: 19, cy: 3.8, r: 2.3, stroke: '#0c0d0e', 'stroke-width': 0.8 });
    svg.append(led, toggleSvgBody);
    const toggleSprite = document.createElement('span');
    toggleSprite.className = 'hw-toggle-sprite';
    toggleSprite.setAttribute('aria-hidden', 'true');
    toggleSprite.style.backgroundImage = `url("${SPRITE_ASSETS.toggle}")`;
    btn.append(toggleSprite, svg);

    const lamp = resolveLampPreset(opts.color, label) || resolveLampPreset(opts.accent, label);
    const paint = () => {
      btn.setAttribute('aria-checked', checked ? 'true' : 'false');
      onText.classList.toggle('is-active', checked);
      offText.classList.toggle('is-active', !checked);
      toggleSprite.style.backgroundPosition = checked ? '100% 0%' : '0% 0%';
      if (checked) {
        shadowShaft.setAttribute('d', 'M 19 23 L 22 25 L 25.2 9 L 20.4 7 Z');
        shaft.setAttribute('d', 'M 16.5 23 L 15.1 7.6 A 3.9 3.9 0 0 1 22.9 7.6 L 21.5 23 Z');
        led.setAttribute('fill', lamp.jewelLit);
      } else {
        shadowShaft.setAttribute('d', 'M 19 23 L 22.4 25 L 25 39 L 20.2 40.5 Z');
        shaft.setAttribute('d', 'M 16.5 23 L 15.1 38.4 A 3.9 3.9 0 0 0 22.9 38.4 L 21.5 23 Z');
        led.setAttribute('fill', lamp.jewelOff);
      }
    };

    const setBool = (nextVal, notify = true) => {
      const next = Boolean(nextVal);
      const changed = next !== checked;
      checked = next;
      paint();
      if (notify && changed && typeof opts.onChange === 'function') opts.onChange(checked ? 1 : 0);
      if (notify && changed && typeof opts.onCommit === 'function') opts.onCommit(checked ? 1 : 0);
    };

    track(btn, 'click', (e) => {
      if (e.altKey || e.ctrlKey || e.metaKey) {
        e.preventDefault();
        setBool(defBool, true);
        return;
      }
      setBool(!checked, true);
    });
    track(el, 'wheel', (e) => {
      const dy = normalizeWheelDelta(e);
      if (Math.abs(dy) < 0.01) return;
      e.preventDefault();
      e.stopPropagation();
      setBool(dy < 0, true);
    }, { passive: false });
    track(el, 'mousedown', (e) => {
      if (e.button === 1) e.preventDefault();
    });
    track(el, 'auxclick', (e) => {
      if (e.button === 1) {
        e.preventDefault();
        setBool(defBool, true);
      }
    });
    track(el, 'contextmenu', (e) => {
      e.preventDefault();
      e.stopPropagation();
      openParamContextMenu(btn, e.clientX, e.clientY, fullSpec, checked ? 1 : 0, {
        bpm: getBpm(),
        onSelect: (v) => setBool(Number(v) >= 0.5, true),
        isLocked: opts.isLocked,
        onToggleLock: typeof opts.onToggleLock === 'function'
          ? () => {
            opts.onToggleLock();
            if (typeof opts.isLocked === 'function') setLocked(Boolean(opts.isLocked()));
          }
          : undefined,
        onUnlockAll: opts.onUnlockAll,
      });
    });
    track(el, 'pointerenter', () => {
      if (typeof opts.onHover === 'function') opts.onHover(fullSpec, checked ? 1 : 0);
    });

    row.append(onText, btn, offText);
    el.appendChild(row);
    paint();

    return {
      el,
      setValue(v) {
        checked = Number(v) >= 0.5 || v === true;
        paint();
      },
      setLit(on, color) {
        const nextLamp = color ? resolveLampPreset(color, label) : lamp;
        led.setAttribute('fill', on ? nextLamp.jewelLit : nextLamp.jewelOff);
      },
      setLocked,
      destroy() {
        listeners.forEach((fn) => fn());
      },
    };
  }

  // Default: Switchcraft illuminated mechanical pushbutton
  const defBool = Number(spec?.def) >= 0.5;
  const fullSpec = { ...(spec || {}), kind: 2, min: 0, max: 1, def: defBool ? 1 : 0 };
  let active = Number(value) >= 0.5 || value === true;
  let lamp = resolveLampPreset(opts.color, label);
  if (!opts.color && opts.accent && !/punish|chop|clip|hot|freeze|hold|solo|sync|orbit|link|mono/i.test(label)) {
    lamp = resolveLampPreset(opts.accent, label);
  }

  const el = document.createElement('div');
  el.className = `hw-switch hw-switch-pushbutton${compact ? ' is-compact' : ''}`;
  const bezel = document.createElement('div');
  bezel.className = 'hw-pb-bezel';

  const btn = document.createElement('button');
  btn.type = 'button';
  btn.className = `hw-sw-btn${compact ? ' is-compact' : ''}`;
  btn.textContent = label || 'ON';

  const lockBadge = createLockBadge();
  bezel.appendChild(lockBadge);

  const setLocked = (flag) => {
    el.classList.toggle('is-locked', Boolean(flag));
  };
  setLocked(readLocked());

  const applyPalette = () => {
    btn.style.setProperty('--hw-cap-hi', lamp.offHi);
    btn.style.setProperty('--hw-cap-lo', lamp.offLo);
    btn.style.setProperty('--hw-lit-core', lamp.core);
    btn.style.setProperty('--hw-lit-mid', lamp.mid);
    btn.style.setProperty('--hw-lit-edge', lamp.edge);
    btn.setAttribute('aria-pressed', active ? 'true' : 'false');
  };

  const setBool = (nextVal, notify = true) => {
    const next = Boolean(nextVal);
    const changed = next !== active;
    active = next;
    btn.setAttribute('aria-pressed', active ? 'true' : 'false');
    if (notify && changed && typeof opts.onChange === 'function') opts.onChange(active ? 1 : 0);
    if (notify && changed && typeof opts.onCommit === 'function') opts.onCommit(active ? 1 : 0);
  };

  track(btn, 'click', (e) => {
    if (e.altKey || e.ctrlKey || e.metaKey) {
      e.preventDefault();
      setBool(defBool, true);
      return;
    }
    setBool(!active, true);
  });
  track(el, 'wheel', (e) => {
    const dy = normalizeWheelDelta(e);
    if (Math.abs(dy) < 0.01) return;
    e.preventDefault();
    e.stopPropagation();
    setBool(dy < 0, true);
  }, { passive: false });
  track(el, 'mousedown', (e) => {
    if (e.button === 1) e.preventDefault();
  });
  track(el, 'auxclick', (e) => {
    if (e.button === 1) {
      e.preventDefault();
      setBool(defBool, true);
    }
  });
  track(el, 'contextmenu', (e) => {
    e.preventDefault();
    e.stopPropagation();
    openParamContextMenu(btn, e.clientX, e.clientY, fullSpec, active ? 1 : 0, {
      bpm: getBpm(),
      onSelect: (v) => setBool(Number(v) >= 0.5, true),
      isLocked: opts.isLocked,
      onToggleLock: typeof opts.onToggleLock === 'function'
        ? () => {
          opts.onToggleLock();
          if (typeof opts.isLocked === 'function') setLocked(Boolean(opts.isLocked()));
        }
        : undefined,
      onUnlockAll: opts.onUnlockAll,
    });
  });
  track(el, 'pointerenter', () => {
    if (typeof opts.onHover === 'function') opts.onHover(fullSpec, active ? 1 : 0);
  });
  track(el, 'focus', () => {
    if (typeof opts.onFocus === 'function') opts.onFocus(fullSpec, active ? 1 : 0);
    else if (typeof opts.onHover === 'function') opts.onHover(fullSpec, active ? 1 : 0);
  });

  bezel.appendChild(btn);
  el.appendChild(bezel);
  applyPalette();

  return {
    el,
    setValue(v) {
      active = Number(v) >= 0.5 || v === true;
      btn.setAttribute('aria-pressed', active ? 'true' : 'false');
    },
    setLit(on, color) {
      if (color) lamp = resolveLampPreset(color, label);
      active = Boolean(on);
      applyPalette();
    },
    setLocked,
    destroy() {
      listeners.forEach((fn) => fn());
    },
  };
}
