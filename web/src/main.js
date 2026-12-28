import { ToysAudioEngine } from './audio-engine.js';
import { StudioVisualizer } from './visualizer.js';

if (!('switch' in HTMLInputElement.prototype)) {
  document.documentElement.classList.add('no-native-switch');
}

const engine = new ToysAudioEngine();
const scopeCanvas = document.getElementById('studio-scope');
const scopeReadout = document.getElementById('scope-readout');
const scopeLabel = document.getElementById('scope-label');
const statusEl = document.getElementById('audio-status');
const visualizer = new StudioVisualizer(scopeCanvas, scopeReadout);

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
const addToySelect = document.getElementById('add-toy-select');
const btnAddSlot = document.getElementById('btn-add-slot');
const btnClearRack = document.getElementById('btn-clear-rack');
const rackSlotsEl = document.getElementById('rack-slots');
const rackGlobalEl = document.getElementById('rack-global-controls');
const slotCountLabel = document.getElementById('slot-count-label');

const catalogSidebar = document.getElementById('catalog-sidebar');
const pedestalFaceplate = document.getElementById('pedestal-faceplate');

const dialogPatch = document.getElementById('dialog-patch');
const dialogInstall = document.getElementById('dialog-install');
const patchArea = document.getElementById('patch-json-area');
const patchMsg = document.getElementById('patch-msg');

let catalog = [];
let catalogBySlug = new Map();
let rackMeta = null;
let rackPresets = [];
let rackState = { globals: [], slots: [] };
let expandedSlot = 0;

let modeSingle = false;
let selectedToyId = 0;
let singleParams = [];
let slotMeterEls = [];

function setStatus(text, isError = false) {
  statusEl.textContent = text;
  statusEl.style.color = isError ? '#e06659' : 'var(--led-ok)';
}

// Modern Web Guidance: sync range slider custom properties for cross-browser filled tracks
function syncSliderValue(slider) {
  slider.style.setProperty('--attr-min', slider.min || 0);
  slider.style.setProperty('--attr-max', slider.max || 100);
  slider.style.setProperty('--control-value', slider.value);
}

function formatParamValue(spec, val) {
  if (spec.kind === 1) return spec.choices[Math.round(val)] ?? String(val);
  if (spec.kind === 2) return val >= 0.5 ? 'ON' : 'OFF';
  const num = Number(val);
  const abs = Math.abs(num);
  const formatted = abs >= 100 ? num.toFixed(0) : abs >= 10 ? num.toFixed(1) : num.toFixed(2);
  return spec.unit ? `${formatted} ${spec.unit}` : formatted;
}

function createParamControl(spec, value, idPrefix, accent, onChange) {
  const wrap = document.createElement('div');
  wrap.className = 'param-item';
  wrap.style.setProperty('--control-accent', accent);
  const uid = `${idPrefix}-${spec.id}`;

  if (spec.kind === 2) {
    // Modern Web Guidance: native <input type="checkbox" switch>
    const lbl = document.createElement('label');
    lbl.className = 'switch-row';
    lbl.setAttribute('for', uid);
    lbl.textContent = spec.name;

    const inp = document.createElement('input');
    inp.id = uid;
    inp.type = 'checkbox';
    inp.setAttribute('switch', '');
    inp.checked = value >= 0.5;
    inp.addEventListener('change', () => onChange(inp.checked ? 1.0 : 0.0));
    lbl.appendChild(inp);
    wrap.appendChild(lbl);
    return wrap;
  }

  const labelRow = document.createElement('div');
  labelRow.className = 'param-label-row';
  const lbl = document.createElement('label');
  lbl.setAttribute('for', uid);
  lbl.textContent = spec.name;
  const valSpan = document.createElement('span');
  valSpan.className = 'param-val';
  valSpan.textContent = formatParamValue(spec, value);
  labelRow.append(lbl, valSpan);
  wrap.appendChild(labelRow);

  if (spec.kind === 1) {
    const sel = document.createElement('select');
    sel.id = uid;
    spec.choices.forEach((choiceText, idx) => {
      const opt = document.createElement('option');
      opt.value = String(idx);
      opt.textContent = choiceText;
      if (Math.round(value) === idx) opt.selected = true;
      sel.appendChild(opt);
    });
    sel.addEventListener('change', () => {
      const v = Number(sel.value);
      valSpan.textContent = formatParamValue(spec, v);
      onChange(v);
    });
    wrap.appendChild(sel);
    return wrap;
  }

  const range = document.createElement('input');
  range.id = uid;
  range.type = 'range';
  range.min = String(spec.min);
  range.max = String(spec.max);
  range.step = spec.step > 0 ? String(spec.step) : String((spec.max - spec.min) / 250);
  range.value = String(value);
  syncSliderValue(range);

  range.addEventListener('input', () => {
    syncSliderValue(range);
    const v = Number(range.value);
    valSpan.textContent = formatParamValue(spec, v);
    range.setAttribute('aria-valuetext', formatParamValue(spec, v));
    onChange(v);
  });
  wrap.appendChild(range);
  return wrap;
}

function renderRackGlobals() {
  rackGlobalEl.innerHTML = '';
  if (!rackMeta) return;
  rackMeta.params.forEach((spec, idx) => {
    const val = rackState.globals[idx] ?? spec.def;
    const ctrl = createParamControl(spec, val, 'rack-global', rackMeta.accent, (newVal) => {
      rackState.globals[idx] = newVal;
      engine.send({ type: 'rackGlobal', idx, val: newVal });
      if (idx === 3) {
        bpmInput.value = String(Math.round(newVal));
        engine.setBpm(newVal);
      }
    });
    rackGlobalEl.appendChild(ctrl);
  });
}

function renderRackSlots() {
  rackSlotsEl.innerHTML = '';
  slotMeterEls = [];
  const slots = rackState.slots || [];
  slotCountLabel.textContent = `${slots.length} / 8 Slots`;

  if (slots.length === 0) {
    const empty = document.createElement('p');
    empty.style.cssText = 'margin:12px 4px;color:var(--ink-muted);font-family:var(--font-mono);font-size:12px;';
    empty.textContent = 'Rack is empty — choose a module above and click "+ Add Toy".';
    rackSlotsEl.appendChild(empty);
    return;
  }

  slots.forEach((slot, idx) => {
    const meta = catalogBySlug.get(slot.toy);
    if (!meta) return;
    const card = document.createElement('article');
    card.className = `slot-card brushed${slot.bypass ? ' is-bypassed' : ''}`;
    card.style.setProperty('--slot-accent', meta.accent);
    card.style.background = `linear-gradient(180deg, ${meta.panelAlt} 0%, ${meta.panel} 100%)`;

    const head = document.createElement('div');
    head.className = 'slot-head';

    const titleWrap = document.createElement('div');
    titleWrap.className = 'slot-title-wrap';
    const badge = document.createElement('span');
    badge.className = 'slot-badge';
    badge.textContent = String(idx + 1);
    const names = document.createElement('div');
    names.innerHTML = `<p class="slot-name">${meta.name}</p><p class="slot-lineage">${meta.lineage}</p>`;
    titleWrap.append(badge, names);

    const meter = document.createElement('div');
    meter.className = 'slot-meter';
    const meterFill = document.createElement('div');
    meterFill.className = 'slot-meter-fill';
    meter.appendChild(meterFill);
    slotMeterEls.push(meterFill);

    const mixWrap = document.createElement('div');
    mixWrap.className = 'slot-mix';
    const mixLbl = document.createElement('span');
    mixLbl.className = 'param-val';
    mixLbl.textContent = `MIX ${Math.round(slot.mix * 100)}%`;
    const mixSlider = document.createElement('input');
    mixSlider.id = `slot-${idx}-mix`;
    mixSlider.type = 'range';
    mixSlider.min = '0';
    mixSlider.max = '1';
    mixSlider.step = '0.01';
    mixSlider.value = String(slot.mix);
    mixSlider.setAttribute('aria-label', `${meta.name} mix`);
    mixSlider.style.setProperty('--control-accent', meta.accent);
    syncSliderValue(mixSlider);
    mixSlider.addEventListener('input', () => {
      syncSliderValue(mixSlider);
      const mv = Number(mixSlider.value);
      slot.mix = mv;
      mixLbl.textContent = `MIX ${Math.round(mv * 100)}%`;
      engine.send({ type: 'rackSlotMix', slotIdx: idx, mix: mv });
    });
    mixWrap.append(mixLbl, mixSlider);

    const actions = document.createElement('div');
    actions.className = 'slot-actions';

    const bypBtn = document.createElement('button');
    bypBtn.type = 'button';
    bypBtn.className = 'btn btn-sm';
    bypBtn.setAttribute('aria-pressed', String(!slot.bypass));
    bypBtn.textContent = slot.bypass ? 'OFF' : 'ON';
    bypBtn.addEventListener('click', () => {
      slot.bypass = !slot.bypass;
      bypBtn.setAttribute('aria-pressed', String(!slot.bypass));
      bypBtn.textContent = slot.bypass ? 'OFF' : 'ON';
      card.classList.toggle('is-bypassed', slot.bypass);
      engine.send({ type: 'rackSlotBypass', slotIdx: idx, bypassed: slot.bypass });
    });

    const soloBtn = document.createElement('button');
    soloBtn.type = 'button';
    soloBtn.className = 'btn btn-sm';
    soloBtn.setAttribute('aria-pressed', String(Boolean(slot.solo)));
    soloBtn.textContent = 'S';
    soloBtn.title = 'Solo slot';
    soloBtn.addEventListener('click', () => {
      slot.solo = !slot.solo;
      soloBtn.setAttribute('aria-pressed', String(slot.solo));
      engine.send({ type: 'rackSlotSolo', slotIdx: idx, solo: slot.solo });
    });

    const upBtn = document.createElement('button');
    upBtn.type = 'button';
    upBtn.className = 'btn btn-sm';
    upBtn.textContent = '▲';
    upBtn.title = 'Move up';
    upBtn.disabled = idx === 0;
    upBtn.addEventListener('click', () => {
      expandedSlot = idx - 1;
      engine.send({ type: 'rackMoveSlot', fromIdx: idx, toIdx: idx - 1 });
    });

    const dnBtn = document.createElement('button');
    dnBtn.type = 'button';
    dnBtn.className = 'btn btn-sm';
    dnBtn.textContent = '▼';
    dnBtn.title = 'Move down';
    dnBtn.disabled = idx === slots.length - 1;
    dnBtn.addEventListener('click', () => {
      expandedSlot = idx + 1;
      engine.send({ type: 'rackMoveSlot', fromIdx: idx, toIdx: idx + 1 });
    });

    const editBtn = document.createElement('button');
    editBtn.type = 'button';
    editBtn.className = 'btn btn-sm';
    editBtn.textContent = expandedSlot === idx ? 'Hide' : 'Edit';
    editBtn.addEventListener('click', () => {
      expandedSlot = expandedSlot === idx ? -1 : idx;
      renderRackSlots();
    });

    const rmBtn = document.createElement('button');
    rmBtn.type = 'button';
    rmBtn.className = 'btn btn-sm';
    rmBtn.textContent = '×';
    rmBtn.title = 'Remove slot';
    rmBtn.addEventListener('click', () => {
      if (expandedSlot === idx) expandedSlot = 0;
      engine.send({ type: 'rackRemoveSlot', slotIdx: idx });
    });

    actions.append(bypBtn, soloBtn, upBtn, dnBtn, editBtn, rmBtn);
    head.append(titleWrap, meter, mixWrap, actions);
    card.appendChild(head);

    if (expandedSlot === idx) {
      const grid = document.createElement('div');
      grid.className = 'slot-params';
      meta.params.forEach((p, pi) => {
        const val = slot.params[pi] ?? p.def;
        grid.appendChild(createParamControl(p, val, `slot-${idx}`, meta.accent, (nv) => {
          slot.params[pi] = nv;
          engine.send({ type: 'rackSlotParam', slotIdx: idx, paramIdx: pi, val: nv });
        }));
      });
      card.appendChild(grid);
    }
    rackSlotsEl.appendChild(card);
  });
}

function renderCatalogSidebar() {
  catalogSidebar.innerHTML = '';
  const groups = new Map();
  for (const m of catalog) {
    if (m.slug === 'toyboxrack') continue;
    if (!groups.has(m.category)) groups.set(m.category, []);
    groups.get(m.category).push(m);
  }
  for (const [catName, toys] of groups.entries()) {
    const h = document.createElement('h2');
    h.className = 'cat-group-title';
    h.textContent = catName;
    catalogSidebar.appendChild(h);

    for (const m of toys) {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.id = `pick-toy-${m.slug}`;
      btn.className = 'toy-pick-btn';
      btn.setAttribute('aria-pressed', String(m.id === selectedToyId));
      btn.style.setProperty('--pick-accent', m.accent);
      btn.innerHTML = `<span><span class="toy-pick-name">${m.name}</span><span class="toy-pick-sub">${m.lineage}</span></span><span class="toy-dot"></span>`;
      btn.addEventListener('click', () => selectSingleToy(m.id));
      catalogSidebar.appendChild(btn);
    }
  }
}

function selectSingleToy(toyId, presetIdx = -1) {
  selectedToyId = toyId;
  const meta = catalog.find((m) => m.id === toyId);
  if (!meta) return;
  singleParams = meta.params.map((p) => p.def);
  engine.send({ type: 'singleSelect', toyId });
  if (presetIdx >= 0 && meta.presets[presetIdx]) {
    singleParams = [...meta.presets[presetIdx].values];
    engine.send({ type: 'singleLoadPreset', presetIdx });
  }
  visualizer.setAccent(meta.accent);
  scopeLabel.textContent = `TELEMETRY // ${meta.name.toUpperCase()} (${meta.code})`;
  renderCatalogSidebar();
  renderPedestalFaceplate(meta, presetIdx);
}

function renderPedestalFaceplate(meta, activePreset = -1) {
  pedestalFaceplate.style.setProperty('--fp-accent', meta.accent);
  pedestalFaceplate.style.background = `linear-gradient(180deg, ${meta.panelAlt} 0%, ${meta.panel} 100%)`;
  pedestalFaceplate.innerHTML = '';

  const head = document.createElement('div');
  head.className = 'faceplate-head';
  const left = document.createElement('div');
  left.innerHTML = `<h2 class="faceplate-title">${meta.name}</h2><p class="faceplate-lineage">${meta.lineage} // ${meta.code}</p><p class="faceplate-tagline">${meta.tagline}</p>`;

  const presetSel = document.createElement('select');
  presetSel.id = 'single-preset-select';
  presetSel.setAttribute('aria-label', `${meta.name} presets`);
  const defOpt = document.createElement('option');
  defOpt.value = '-1';
  defOpt.textContent = 'Default Init';
  presetSel.appendChild(defOpt);
  meta.presets.forEach((pr, pi) => {
    const opt = document.createElement('option');
    opt.value = String(pi);
    opt.textContent = `${pr.name} (${pr.category})`;
    if (pi === activePreset) opt.selected = true;
    presetSel.appendChild(opt);
  });
  presetSel.addEventListener('change', () => {
    const idx = Number(presetSel.value);
    if (idx >= 0) {
      singleParams = [...meta.presets[idx].values];
      engine.send({ type: 'singleLoadPreset', presetIdx: idx });
    } else {
      singleParams = meta.params.map((p) => p.def);
      singleParams.forEach((v, i) => engine.send({ type: 'singleParam', paramIdx: i, val: v }));
    }
    renderPedestalFaceplate(meta, idx);
  });
  head.append(left, presetSel);
  pedestalFaceplate.appendChild(head);

  const coreSec = document.createElement('div');
  coreSec.className = 'param-section';
  coreSec.innerHTML = '<h3 class="section-heading">Core Analog Circuit</h3>';
  const coreGrid = document.createElement('div');
  coreGrid.className = 'param-grid';

  const xmodSec = document.createElement('div');
  xmodSec.className = 'param-section xmod-section';
  xmodSec.innerHTML = `<h3 class="section-heading">X-MOD Upgrades // ${meta.upgrade}</h3>`;
  const xmodGrid = document.createElement('div');
  xmodGrid.className = 'param-grid';

  let hasXmod = false;
  meta.params.forEach((p, idx) => {
    const ctrl = createParamControl(p, singleParams[idx] ?? p.def, `fp-${meta.slug}`, meta.accent, (nv) => {
      singleParams[idx] = nv;
      engine.send({ type: 'singleParam', paramIdx: idx, val: nv });
    });
    if (p.xmod) {
      hasXmod = true;
      xmodGrid.appendChild(ctrl);
    } else {
      coreGrid.appendChild(ctrl);
    }
  });

  coreSec.appendChild(coreGrid);
  pedestalFaceplate.appendChild(coreSec);
  if (hasXmod) {
    xmodSec.appendChild(xmodGrid);
    pedestalFaceplate.appendChild(xmodSec);
  }
}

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
    visualizer.setAccent(rackMeta?.accent || '#d48c38');
    scopeLabel.textContent = 'TELEMETRY // TOYBOX RACK';
  }
}

// Wire native <dialog> close listeners to reset returnValue cleanly (Modern Web Guidance)
for (const dlg of [dialogPatch, dialogInstall]) {
  dlg.addEventListener('close', () => {
    dlg.returnValue = '';
  });
}

modeRackBtn.addEventListener('click', () => setMode(false));
modeSingleBtn.addEventListener('click', () => setMode(true));

btnPlay.addEventListener('click', async () => {
  try {
    if (engine.playing) {
      engine.stop();
      btnPlay.textContent = 'Start Audio';
      btnPlay.setAttribute('aria-pressed', 'false');
    } else {
      await engine.start(sourceSelect.value);
      btnPlay.textContent = 'Stop Audio';
      btnPlay.setAttribute('aria-pressed', 'true');
    }
  } catch (err) {
    setStatus(`Audio start failed: ${err.message}`, true);
    console.error(err);
  }
});

sourceSelect.addEventListener('change', async () => {
  if (engine.playing) await engine.start(sourceSelect.value);
  else engine.currentStem = sourceSelect.value;
});

bpmInput.addEventListener('change', () => engine.setBpm(Number(bpmInput.value)));

fileUpload.addEventListener('change', async (e) => {
  const file = e.target.files?.[0];
  if (!file) return;
  await engine.loadAudioFile(file);
  sourceSelect.value = 'file';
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
});

rackPresetSelect.addEventListener('change', () => {
  const idx = Number(rackPresetSelect.value);
  expandedSlot = 0;
  engine.send({ type: 'rackLoadPreset', presetIdx: idx });
  if (!engine.worklet && engine.mainWasm) {
    engine.mainWasm._toys_rack_load_preset(idx);
    rackState = JSON.parse(engine.mainWasm.UTF8ToString(engine.mainWasm._toys_rack_get_state_json()));
    renderRackGlobals();
    renderRackSlots();
  }
  setStatus(`Loaded rack preset: ${rackPresets[idx]?.name || idx}`);
});

btnAddSlot.addEventListener('click', () => {
  const id = Number(addToySelect.value);
  expandedSlot = (rackState.slots?.length || 0);
  engine.send({ type: 'rackAddSlot', toyId: id });
  if (!engine.worklet && engine.mainWasm) {
    engine.mainWasm._toys_rack_add_slot(id);
    rackState = JSON.parse(engine.mainWasm.UTF8ToString(engine.mainWasm._toys_rack_get_state_json()));
    renderRackSlots();
  }
});

btnClearRack.addEventListener('click', () => {
  engine.send({ type: 'rackClear' });
  if (!engine.worklet && engine.mainWasm) {
    engine.mainWasm._toys_rack_clear_slots();
    rackState = JSON.parse(engine.mainWasm.UTF8ToString(engine.mainWasm._toys_rack_get_state_json()));
    renderRackSlots();
  }
});

document.getElementById('btn-patch-modal').addEventListener('click', () => {
  patchArea.value = JSON.stringify(rackState, null, 2);
  patchMsg.textContent = '';
  dialogPatch.showModal();
});

document.getElementById('btn-copy-patch').addEventListener('click', async () => {
  try {
    await navigator.clipboard.writeText(patchArea.value);
    patchMsg.textContent = 'Copied patch JSON to clipboard!';
  } catch {
    patchMsg.textContent = 'Select and copy the JSON manually.';
  }
});

document.getElementById('btn-load-patch').addEventListener('click', () => {
  try {
    const parsed = JSON.parse(patchArea.value);
    const json = JSON.stringify(parsed);
    if (engine.worklet) {
      engine.send({ type: 'rackSetState', json });
    } else if (engine.mainWasm) {
      const len = engine.mainWasm.lengthBytesUTF8(json) + 1;
      const ptr = engine.mainWasm._malloc(len);
      engine.mainWasm.stringToUTF8(json, ptr, len);
      engine.mainWasm._toys_rack_set_state_json(ptr);
      engine.mainWasm._free(ptr);
      rackState = JSON.parse(engine.mainWasm.UTF8ToString(engine.mainWasm._toys_rack_get_state_json()));
      renderRackGlobals();
      renderRackSlots();
    }
    patchMsg.textContent = 'Patch imported!';
  } catch (err) {
    patchMsg.textContent = `Invalid JSON: ${err.message}`;
  }
});

document.getElementById('btn-install-modal').addEventListener('click', () => {
  dialogInstall.showModal();
});

visualizer.onSlotLevels = (levels) => {
  slotMeterEls.forEach((el, i) => {
    const lv = Math.max(0, Math.min(1, levels[i] || 0));
    el.style.width = `${(lv * 100).toFixed(0)}%`;
  });
};

engine.onMeters = (data) => visualizer.updateMeters(data);
engine.onStatus = (text, isErr) => setStatus(text, isErr);
engine.onRackState = (st) => {
  rackState = st;
  renderRackGlobals();
  renderRackSlots();
};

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

    renderRackGlobals();
    renderRackSlots();
    renderCatalogSidebar();
    setStatus(`Loaded ${catalog.length} Wasm processors + ${rackPresets.length} rack chains`);
  } catch (err) {
    setStatus(`Failed to load WebAssembly DSP: ${err.message}`, true);
    console.error(err);
  }
}

boot();
