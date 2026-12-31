#!/usr/bin/env node
import fs from 'node:fs';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);

function loadPlaywright() {
  for (const name of ['playwright-core', 'playwright']) {
    try {
      return require(name);
    } catch {
      // Try next package name
    }
  }
  console.error('Could not resolve playwright-core or playwright. Try NODE_PATH=/tmp/pw/node_modules.');
  process.exit(1);
}

const { chromium } = loadPlaywright();
const targetUrl = process.argv[2] || 'http://127.0.0.1:8788';
const defaultChrome = '/usr/bin/google-chrome';
const executablePath = process.env.CHROME_PATH || (fs.existsSync(defaultChrome) ? defaultChrome : undefined);

function parseRotateDeg(transform) {
  if (!transform) return null;
  const m = /rotate\(\s*(-?\d+(?:\.\d+)?)/.exec(transform);
  return m ? Number(m[1]) : null;
}

async function readVuAngles(page, containerSelector) {
  return page.evaluate((sel) => {
    const groups = [...document.querySelectorAll(`${sel} svg g[transform*="rotate("]`)];
    return groups.map((g) => g.getAttribute('transform') || '');
  }, containerSelector);
}

async function readLitLedCount(page, containerSelector) {
  return page.evaluate((sel) => {
    return document.querySelectorAll(`${sel} .hw-led.is-lit`).length;
  }, containerSelector);
}

async function readStatus(page) {
  return page.evaluate(() => {
    const el = document.getElementById('audio-status');
    return {
      text: el?.textContent?.trim() || '',
      isError: Boolean(el?.classList.contains('is-error')),
    };
  });
}

async function readDebug(page) {
  return page.evaluate(() => window.__toysDebug || null);
}

async function readPlayButton(page) {
  return page.evaluate(() => {
    const btn = document.getElementById('btn-play');
    return {
      text: btn?.textContent?.trim() || '',
      ariaPressed: btn?.getAttribute('aria-pressed') || null,
      isRunning: Boolean(btn?.classList.contains('is-running')),
    };
  });
}

async function sampleTelemetry(page, durationMs, intervalMs = 100, baselineTransforms = []) {
  const start = Date.now();
  let maxInPeak = 0;
  let maxOutPeak = 0;
  let maxOutRms = 0;
  let maxGrDb = 0;
  let sumOutPeak = 0;
  let sumOutRms = 0;
  let sumGrDb = 0;
  let meterSamples = 0;
  let maxNeedleDelta = 0;
  let maxLitLeds = 0;
  let maxDestPeak = 0;
  let maxDestRms = 0;
  let lastCtxState = 'no-tap';
  let lastDebug = null;

  while (Date.now() - start < durationMs) {
    const snap = await page.evaluate((base) => {
      const dbg = window.__toysDebug || null;
      const destAudio = window.__readDestinationAudio ? window.__readDestinationAudio() : { ctxState: 'no-tap', destPeak: 0, destRms: 0 };
      const statusEl = document.getElementById('audio-status');
      const transforms = [...document.querySelectorAll('#master-vu-pair svg g[transform*="rotate("]')]
        .map((g) => g.getAttribute('transform') || '');
      const litLeds = document.querySelectorAll('#transport-out-leds .hw-led.is-lit').length;
      return {
        dbg,
        destAudio,
        statusText: statusEl?.textContent?.trim() || '',
        statusError: Boolean(statusEl?.classList.contains('is-error')),
        transforms,
        litLeds,
      };
    }, baselineTransforms);

    lastDebug = snap.dbg;
    if (snap.destAudio) {
      lastCtxState = snap.destAudio.ctxState;
      maxDestPeak = Math.max(maxDestPeak, Number(snap.destAudio.destPeak ?? 0));
      maxDestRms = Math.max(maxDestRms, Number(snap.destAudio.destRms ?? 0));
    }
    const m = snap.dbg?.lastMeters;
    if (m) {
      const inPeak = Number(m.inPeak ?? 0);
      const outPeak = Number(m.outPeak ?? 0);
      const outRms = Number(m.outRms ?? 0);
      const grDb = Number(m.grDb ?? 0);
      maxInPeak = Math.max(maxInPeak, inPeak);
      maxOutPeak = Math.max(maxOutPeak, outPeak);
      maxOutRms = Math.max(maxOutRms, outRms);
      maxGrDb = Math.max(maxGrDb, grDb);
      sumOutPeak += outPeak;
      sumOutRms += outRms;
      sumGrDb += grDb;
      meterSamples += 1;
    }

    maxLitLeds = Math.max(maxLitLeds, snap.litLeds);
    for (let i = 0; i < Math.min(baselineTransforms.length, snap.transforms.length); i += 1) {
      const a0 = parseRotateDeg(baselineTransforms[i]);
      const a1 = parseRotateDeg(snap.transforms[i]);
      if (a0 !== null && a1 !== null) {
        maxNeedleDelta = Math.max(maxNeedleDelta, Math.abs(a1 - a0));
      }
    }

    await page.waitForTimeout(intervalMs);
  }

  return {
    lastDebug,
    meterSamples,
    maxInPeak,
    maxOutPeak,
    maxOutRms,
    maxGrDb,
    avgOutPeak: meterSamples > 0 ? sumOutPeak / meterSamples : 0,
    avgOutRms: meterSamples > 0 ? sumOutRms / meterSamples : 0,
    avgGrDb: meterSamples > 0 ? sumGrDb / meterSamples : 0,
    maxNeedleDelta,
    maxLitLeds,
    maxDestPeak,
    maxDestRms,
    lastCtxState,
  };
}

async function setKnobValue(page, paramId, valueText) {
  const readout = page.locator(`#pedestal-faceplate .hw-knob[data-param="${paramId}"] .hw-knob-readout`).first();
  await readout.waitFor({ state: 'visible', timeout: 5000 });
  await readout.click();
  const input = page.locator(`#pedestal-faceplate .hw-knob[data-param="${paramId}"] .hw-knob-input`).first();
  await input.waitFor({ state: 'visible', timeout: 5000 });
  await input.fill(valueText);
  await input.press('Enter');
}

async function setPushbuttonState(page, labelRegex, desiredPressed) {
  const btn = page.locator('#pedestal-faceplate .hw-sw-btn', { hasText: labelRegex }).first();
  await btn.waitFor({ state: 'visible', timeout: 5000 });
  const current = (await btn.getAttribute('aria-pressed')) === 'true';
  if (current !== desiredPressed) {
    await btn.click();
  }
  const after = (await btn.getAttribute('aria-pressed')) === 'true';
  if (after !== desiredPressed) {
    throw new Error(`Expected pushbutton ${labelRegex} aria-pressed=${desiredPressed}, got ${after}`);
  }
}

async function waitForAppBoot(page) {
  await page.waitForSelector('#rack-preset-select option', { state: 'attached', timeout: 15000 });
  await page.waitForSelector('#btn-play', { state: 'visible', timeout: 10000 });
}

async function waitForPlayOrError(page, timeoutMs = 12000) {
  await page.waitForFunction(() => {
    const btn = document.getElementById('btn-play');
    const st = document.getElementById('audio-status');
    return (
      btn?.getAttribute('aria-pressed') === 'true' ||
      Boolean(st?.classList.contains('is-error'))
    );
  }, { timeout: timeoutMs }).catch(() => {});
  await page.waitForTimeout(300);
}

async function run() {
  const failures = [];
  const consoleErrors = [];
  const filteredFontErrors = [];
  const pageErrors = [];
  const capturedReports = [];

  const fail = (msg) => {
    failures.push(msg);
    console.error(`FAIL: ${msg}`);
  };
  const pass = (msg) => {
    console.log(`PASS: ${msg}`);
  };

  const isExternalFontError = (text) => {
    const mentionsGoogleFonts = /fonts\.googleapis\.com|fonts\.gstatic\.com/i.test(text);
    const isPnaOrNetNoise = /private network|local.*address space|blocked by CORS policy|ERR_NETWORK_ACCESS_DENIED|ERR_NAME_NOT_RESOLVED|ERR_INTERNET_DISCONNECTED|Failed to load resource/i.test(text);
    return mentionsGoogleFonts && isPnaOrNetNoise;
  };

  let browser;
  try {
    browser = await chromium.launch({
      headless: true,
      executablePath,
      args: [
        '--no-sandbox',
        '--use-fake-device-for-media-stream',
      ],
    });

    const context = await browser.newContext({ viewport: { width: 1440, height: 960 } });
    const page = await context.newPage();

    await page.addInitScript(() => {
      const origConnect = AudioNode.prototype.connect;
      const taps = [];
      AudioNode.prototype.connect = function patchedConnect(dest, ...rest) {
        if (dest && this.context && dest === this.context.destination && !this.__toysTapped) {
          const analyser = this.context.createAnalyser();
          analyser.fftSize = 2048;
          this.__toysTapped = true;
          origConnect.call(this, analyser);
          origConnect.call(analyser, dest);
          taps.push({ ctx: this.context, analyser });
          return dest;
        }
        return origConnect.call(this, dest, ...rest);
      };
      window.__readDestinationAudio = () => {
        if (taps.length === 0) return { ctxState: 'no-tap', destPeak: 0, destRms: 0 };
        const latest = taps[taps.length - 1];
        const buf = new Float32Array(latest.analyser.fftSize);
        latest.analyser.getFloatTimeDomainData(buf);
        let peak = 0;
        let sumSq = 0;
        for (let i = 0; i < buf.length; i += 1) {
          const v = buf[i];
          const a = Math.abs(v);
          if (a > peak) peak = a;
          sumSq += v * v;
        }
        return {
          ctxState: latest.ctx.state,
          destPeak: peak,
          destRms: Math.sqrt(sumSq / buf.length),
        };
      };
    });

    await page.route('**/v1/report', async (route) => {
      const req = route.request();
      let json = null;
      try {
        json = req.postDataJSON();
      } catch {
        json = null;
      }
      capturedReports.push({
        method: req.method(),
        url: req.url(),
        contentType: req.headers()['content-type'] || '',
        raw: req.postData() || '',
        json,
      });
      await route.fulfill({
        status: 200,
        contentType: 'application/json',
        body: JSON.stringify({ ok: true }),
      });
    });

    page.on('console', (msg) => {
      if (msg.type() === 'error') {
        const text = msg.text();
        if (isExternalFontError(text)) {
          filteredFontErrors.push(text);
          console.log(`INFO: [filtered external Google Fonts error] ${text}`);
        } else {
          consoleErrors.push(text);
          console.error(`CONSOLE.ERROR: ${text}`);
        }
      }
    });
    page.on('pageerror', (err) => {
      const text = err?.stack || err?.message || String(err);
      pageErrors.push(text);
      console.error(`PAGEERROR: ${text}`);
    });

    // --- Phase A: Rack Mode Boot, Play, Meters & VU DOM ---
    console.log(`Checking ${targetUrl} ...`);
    await page.goto(targetUrl, { waitUntil: 'domcontentloaded', timeout: 20000 });
    await waitForAppBoot(page);

    const baselineTransforms = await readVuAngles(page, '#master-vu-pair');
    await page.click('#btn-play');
    await waitForPlayOrError(page);

    const statusAfterStart = await readStatus(page);
    if (statusAfterStart.isError && /Wasm error/i.test(statusAfterStart.text)) {
      fail(`#audio-status shows Wasm error: "${statusAfterStart.text}"`);
    } else {
      pass(`#audio-status after start: "${statusAfterStart.text}" (isError=${statusAfterStart.isError})`);
    }

    const playBtnState = await readPlayButton(page);
    if (playBtnState.ariaPressed !== 'true' || !playBtnState.isRunning) {
      fail(`#btn-play expected aria-pressed="true" and .is-running, got ariaPressed=${playBtnState.ariaPressed}, isRunning=${playBtnState.isRunning}`);
    } else {
      pass(`#btn-play active state ok (aria-pressed="true", .is-running)`);
    }

    const rackStats = await sampleTelemetry(page, 1800, 100, baselineTransforms);
    const dbg = rackStats.lastDebug;
    if (!dbg) {
      fail('window.__toysDebug is missing');
    } else {
      if (dbg.engineTier !== 'AudioWorklet' && dbg.engineTier !== 'Blob AudioWorklet') {
        fail(`Expected engineTier 'AudioWorklet' or 'Blob AudioWorklet', got '${dbg.engineTier}'`);
      } else {
        pass(`engineTier='${dbg.engineTier}', sampleRate=${dbg.sampleRate}`);
      }
      if (!dbg.playing) {
        fail(`Expected window.__toysDebug.playing === true, got ${dbg.playing}`);
      }
      if (dbg.hasFatalError) {
        fail(`window.__toysDebug.hasFatalError is true (status="${dbg.statusText}")`);
      }
    }

    const inPeak = rackStats.maxInPeak;
    const outPeak = rackStats.maxOutPeak;
    if (inPeak > 0.05 && outPeak > 0.05) {
      pass(`Rack meters active (samples=${rackStats.meterSamples}, maxInPeak=${inPeak.toFixed(4)}, maxOutPeak=${outPeak.toFixed(4)}, maxGrDb=${rackStats.maxGrDb.toFixed(2)})`);
    } else {
      fail(`Expected inPeak > 0.05 and outPeak > 0.05, got inPeak=${inPeak.toFixed(4)}, outPeak=${outPeak.toFixed(4)} (samples=${rackStats.meterSamples})`);
    }

    if (rackStats.maxNeedleDelta > 0.1) {
      pass(`#master-vu-pair needle transform delta=${rackStats.maxNeedleDelta.toFixed(2)} deg`);
    } else {
      fail(`Expected non-zero #master-vu-pair needle transform delta, got ${rackStats.maxNeedleDelta.toFixed(2)} deg`);
    }

    if (rackStats.maxLitLeds > 0) {
      pass(`#transport-out-leds max lit LEDs=${rackStats.maxLitLeds}`);
    } else {
      fail(`Expected #transport-out-leds lit LED count > 0, got ${rackStats.maxLitLeds}`);
    }

    if (rackStats.lastCtxState === 'running' && rackStats.maxDestPeak > 0.05 && rackStats.maxDestRms > 0.01) {
      pass(`Real destination PCM active in Rack mode (ctxState=${rackStats.lastCtxState}, destPeak=${rackStats.maxDestPeak.toFixed(4)}, destRms=${rackStats.maxDestRms.toFixed(4)})`);
    } else {
      fail(`Expected real destination PCM in Rack mode (running, peak>0.05, rms>0.01), got ctxState=${rackStats.lastCtxState}, destPeak=${rackStats.maxDestPeak.toFixed(4)}, destRms=${rackStats.maxDestRms.toFixed(4)}`);
    }

    // --- 3D Hardware Sprites, Seamless Textures, Mini-Scopes, Title Truncation & Live GPU Audio ---
    const hwCheck = await page.evaluate(async () => {
      await new Promise((r) => setTimeout(r, 250));
      const names = [...document.querySelectorAll('.rack-unit-name')];
      const truncated = names
        .filter((el) => el.scrollWidth > el.clientWidth + 1)
        .map((el) => `${el.textContent?.trim()}(${el.scrollWidth}>${el.clientWidth})`);
      const scopes = [...document.querySelectorAll('.rack-mini-scope')];
      const visibleScopes = scopes.filter((el) => el.getBoundingClientRect().width >= 140).length;
      const ds = document.documentElement.dataset;
      const sampleSprites = [...document.querySelectorAll('.hw-knob-sprite')].slice(0, 6);
      const visibleSprites = sampleSprites.filter((el) => getComputedStyle(el).opacity === '1').length;
      const dbgNow = window.__toysDebug || {};
      return {
        nameCount: names.length,
        truncated,
        scopeCount: scopes.length,
        visibleScopes,
        hw3dBakelite: ds.hw3dBakelite || '0',
        hw3dCollet: ds.hw3dCollet || '0',
        hw3dVu: ds.hw3dVu || '0',
        hw3dToggle: ds.hw3dToggle || '0',
        visibleSprites,
        sampleSpriteCount: sampleSprites.length,
        gpuCrtActive: Boolean(dbgNow.gpuCrtActive),
        liveAudioFrames: Number(dbgNow.gpuStats?.liveAudioFrames ?? 0),
      };
    });
    if (hwCheck.nameCount > 0 && hwCheck.truncated.length === 0) {
      pass(`Zero truncated .rack-unit-name titles at 1440px (${hwCheck.nameCount} checked)`);
    } else {
      fail(`Truncated .rack-unit-name titles: ${hwCheck.truncated.join(', ') || 'none found'}`);
    }
    if (hwCheck.visibleScopes >= Math.min(1, hwCheck.nameCount) && hwCheck.visibleScopes === hwCheck.scopeCount) {
      pass(`Live .rack-mini-scope canvases visible (${hwCheck.visibleScopes}/${hwCheck.scopeCount})`);
    } else {
      fail(`Expected visible .rack-mini-scope canvases, got ${hwCheck.visibleScopes}/${hwCheck.scopeCount}`);
    }
    if (hwCheck.hw3dBakelite === '1' && hwCheck.hw3dCollet === '1' && hwCheck.hw3dVu === '1' && hwCheck.visibleSprites > 0) {
      pass(`3D raytraced hardware sprites loaded (bakelite=${hwCheck.hw3dBakelite}, collet=${hwCheck.hw3dCollet}, vu=${hwCheck.hw3dVu}, toggle=${hwCheck.hw3dToggle}, visibleSprites=${hwCheck.visibleSprites}/${hwCheck.sampleSpriteCount})`);
    } else {
      fail(`3D sprites check failed: ${JSON.stringify(hwCheck)}`);
    }
    if (hwCheck.gpuCrtActive && hwCheck.liveAudioFrames > 0) {
      pass(`WebGL2 GPU CRT live audio active (liveAudioFrames=${hwCheck.liveAudioFrames})`);
    } else {
      fail(`Expected gpuCrtActive && liveAudioFrames>0, got gpuCrtActive=${hwCheck.gpuCrtActive}, liveAudioFrames=${hwCheck.liveAudioFrames}`);
    }

    // --- Phase B: Switching #rack-preset-select and #source-select after unlock keeps playing real PCM ---
    const presetSwitchCheck = await page.evaluate(() => {
      const sel = document.getElementById('rack-preset-select');
      const beforeSlots = document.getElementById('slot-count-label')?.textContent?.trim() || '';
      const beforeText = document.getElementById('rack-slots')?.textContent?.trim() || '';
      const nextVal = sel && sel.options.length > 1 ? sel.options[1].value : null;
      return { beforeSlots, beforeText, nextVal, prevVal: sel?.value ?? null };
    });
    if (presetSwitchCheck.nextVal !== null && presetSwitchCheck.nextVal !== presetSwitchCheck.prevVal) {
      await page.selectOption('#rack-preset-select', presetSwitchCheck.nextVal);
      await page.waitForTimeout(300);
      const afterPresetStats = await sampleTelemetry(page, 900, 100, baselineTransforms);
      const afterPresetDom = await page.evaluate(() => ({
        afterSlots: document.getElementById('slot-count-label')?.textContent?.trim() || '',
        afterText: document.getElementById('rack-slots')?.textContent?.trim() || '',
      }));
      const changedDom =
        afterPresetDom.afterSlots !== presetSwitchCheck.beforeSlots ||
        afterPresetDom.afterText !== presetSwitchCheck.beforeText;
      if (changedDom && afterPresetStats.maxDestPeak > 0.05) {
        pass(`Rack preset switch updated chain (${presetSwitchCheck.beforeSlots} -> ${afterPresetDom.afterSlots}, destPeak=${afterPresetStats.maxDestPeak.toFixed(4)})`);
      } else {
        fail(`Rack preset switch failed: changedDom=${changedDom}, slots=${presetSwitchCheck.beforeSlots}->${afterPresetDom.afterSlots}, destPeak=${afterPresetStats.maxDestPeak.toFixed(4)}`);
      }
    }

    await page.selectOption('#source-select', 'acid');
    await page.waitForTimeout(400);
    const afterSwitchPlay = await readPlayButton(page);
    const afterSwitchStats = await sampleTelemetry(page, 1200, 100, baselineTransforms);
    const afterSwitchDbg = afterSwitchStats.lastDebug;
    if (
      afterSwitchPlay.ariaPressed === 'true' &&
      afterSwitchPlay.isRunning &&
      afterSwitchDbg?.playing === true &&
      /acid/i.test(afterSwitchDbg?.statusText || '') &&
      afterSwitchStats.maxInPeak > 0.05 &&
      afterSwitchStats.maxOutPeak > 0.05 &&
      afterSwitchStats.maxDestPeak > 0.05
    ) {
      pass(`Stem switch to 'acid' stayed active without extra Start click (status="${afterSwitchDbg.statusText}", outPeak=${afterSwitchStats.maxOutPeak.toFixed(4)}, destPeak=${afterSwitchStats.maxDestPeak.toFixed(4)})`);
    } else {
      fail(`Stem switch to 'acid' failed: ariaPressed=${afterSwitchPlay.ariaPressed}, isRunning=${afterSwitchPlay.isRunning}, playing=${afterSwitchDbg?.playing}, status="${afterSwitchDbg?.statusText}", inPeak=${afterSwitchStats.maxInPeak.toFixed(4)}, outPeak=${afterSwitchStats.maxOutPeak.toFixed(4)}, destPeak=${afterSwitchStats.maxDestPeak.toFixed(4)}`);
    }

    // --- Phase C: Review Focus #1 — Pre-Start Single Toy Pedestal (Guillotine) State Sync ---
    await page.goto(targetUrl, { waitUntil: 'domcontentloaded', timeout: 20000 });
    await waitForAppBoot(page);

    await page.click('#mode-single-btn');
    await page.waitForSelector('#pick-toy-guillotine', { state: 'visible', timeout: 10000 });
    await page.click('#pick-toy-guillotine');
    await page.waitForSelector('#pedestal-faceplate .hw-knob[data-param="drive"] .hw-knob-readout', { state: 'visible', timeout: 10000 });

    // Set #bpm-input directly without firing change (reproduces boot/preset sync path where engine.bpm stayed 120).
    await page.evaluate(() => {
      document.getElementById('bpm-input').value = '138';
    });

    await setKnobValue(page, 'drive', '9.0');
    const driveSetVal = await page.locator('#pedestal-faceplate .hw-knob[data-param="drive"] [role="slider"]').first().getAttribute('aria-valuenow');
    await setPushbuttonState(page, /chop/i, true);

    const beforePlaySingleStatus = await readDebug(page);
    if (beforePlaySingleStatus?.playing) {
      fail('Fresh reload started playing unexpectedly before #btn-play click');
    }

    await page.click('#btn-play');
    await waitForPlayOrError(page);

    const hotStats = await sampleTelemetry(page, 1600, 100, []);
    const hotDbg = hotStats.lastDebug;
    if (hotDbg) {
      if (hotDbg.modeSingle !== true) {
        fail(`Expected modeSingle === true after pre-start switch, got ${hotDbg.modeSingle}`);
      } else if (hotDbg.selectedToyId !== 0) {
        fail(`Expected selectedToyId === 0 (Guillotine), got ${hotDbg.selectedToyId}`);
      } else {
        pass(`Pre-start Single Toy Pedestal state synced (modeSingle=true, selectedToyId=0, drive=${driveSetVal}, chop=ON)`);
      }
    } else {
      fail('window.__toysDebug missing during Guillotine pre-start check');
    }

    if (hotStats.lastCtxState === 'running' && hotStats.maxDestPeak > 0.05) {
      pass(`Real destination PCM active in Single Toy mode (ctxState=${hotStats.lastCtxState}, destPeak=${hotStats.maxDestPeak.toFixed(4)}, destRms=${hotStats.maxDestRms.toFixed(4)})`);
    } else {
      fail(`Expected real destination PCM in Single Toy mode (running, peak>0.05), got ctxState=${hotStats.lastCtxState}, destPeak=${hotStats.maxDestPeak.toFixed(4)}`);
    }

    const singleStatus = await readStatus(page);
    if (singleStatus.isError && /Wasm error/i.test(singleStatus.text)) {
      fail(`Single mode #audio-status shows Wasm error: "${singleStatus.text}"`);
    }
    if (/@\s*138\s*BPM\b/i.test(singleStatus.text)) {
      pass(`Pre-start BPM synced to AudioWorklet playback status ("${singleStatus.text}")`);
    } else {
      fail(`Expected pre-start BPM @ 138 BPM in status text, got "${singleStatus.text}"`);
    }

    // Build 26: Single-plugin hardware BYPASS button visibility, 0 px header shift, dry pass-through, and B key toggle
    const bypassBtn = page.locator('#btn-single-bypass');
    await bypassBtn.waitFor({ state: 'visible', timeout: 5000 });
    const headerBefore = await page.evaluate(() => {
      const bar = document.querySelector('#pedestal-faceplate .fp-utility-bar');
      return bar ? [...bar.children].map((c) => Math.round(c.getBoundingClientRect().x)) : [];
    });
    await bypassBtn.click();
    await page.waitForTimeout(350);
    const headerAfter = await page.evaluate(() => {
      const bar = document.querySelector('#pedestal-faceplate .fp-utility-bar');
      const fp = document.getElementById('pedestal-faceplate');
      const btn = document.getElementById('btn-single-bypass');
      return {
        xs: bar ? [...bar.children].map((c) => Math.round(c.getBoundingClientRect().x)) : [],
        pressed: btn?.getAttribute('aria-pressed'),
        text: btn?.textContent?.trim(),
        hasCls: Boolean(fp?.classList.contains('is-bypassed')),
        dbgBypassed: Boolean(window.__toysDebug?.singleBypassed),
      };
    });
    const maxHeaderShift = headerBefore.reduce((m, x, i) => Math.max(m, Math.abs(x - (headerAfter.xs[i] ?? x))), 0);
    const bypassedStats = await sampleTelemetry(page, 900, 100, []);
    await page.keyboard.press('b');
    await page.waitForTimeout(350);
    const reengagedStats = await sampleTelemetry(page, 900, 100, []);
    const reengagedDbg = await readDebug(page);
    if (
      headerAfter.pressed === 'true' &&
      /BYPASSED/i.test(headerAfter.text || '') &&
      headerAfter.hasCls &&
      headerAfter.dbgBypassed &&
      maxHeaderShift <= 0 &&
      bypassedStats.maxGrDb < 0.25 &&
      !reengagedDbg?.singleBypassed &&
      reengagedStats.maxGrDb > 2.0
    ) {
      pass(
        `Single-plugin BYPASS verified (0px header shift, hot GR ${hotStats.maxGrDb.toFixed(2)} dB -> ` +
        `bypassed ${bypassedStats.maxGrDb.toFixed(2)} dB -> key 'b' re-engaged ${reengagedStats.maxGrDb.toFixed(2)} dB)`
      );
    } else {
      fail(
        `Single-plugin BYPASS check failed: headerAfter=${JSON.stringify(headerAfter)}, maxHeaderShift=${maxHeaderShift}px, ` +
        `bypassedGr=${bypassedStats.maxGrDb.toFixed(2)}, reengagedGr=${reengagedStats.maxGrDb.toFixed(2)}, ` +
        `reengagedBypassed=${reengagedDbg?.singleBypassed}`
      );
    }

    // Compare against bypass/clean setting (drive = 0, punish = OFF)
    await setKnobValue(page, 'drive', '0');
    await setPushbuttonState(page, /chop/i, false);
    await page.waitForTimeout(800);
    const cleanStats = await sampleTelemetry(page, 1600, 100, []);

    const peakDelta = Math.abs(hotStats.maxOutPeak - cleanStats.maxOutPeak);
    const rmsDelta = Math.abs(hotStats.maxOutRms - cleanStats.maxOutRms);
    const grDelta = Math.abs(hotStats.maxGrDb - cleanStats.maxGrDb);
    const maxDelta = Math.max(peakDelta, rmsDelta, grDelta);

    if (maxDelta > 0.05) {
      pass(
        `Guillotine hot vs clean delta verified (maxDelta=${maxDelta.toFixed(4)}: ` +
        `peak ${hotStats.maxOutPeak.toFixed(4)} vs ${cleanStats.maxOutPeak.toFixed(4)}, ` +
        `rms ${hotStats.maxOutRms.toFixed(4)} vs ${cleanStats.maxOutRms.toFixed(4)}, ` +
        `grDb ${hotStats.maxGrDb.toFixed(2)} vs ${cleanStats.maxGrDb.toFixed(2)})`
      );
    } else {
      fail(
        `Expected Guillotine hot (drive=9, punish=ON) vs clean (drive=0, punish=OFF) delta > 0.05, ` +
        `got peakDelta=${peakDelta.toFixed(4)}, rmsDelta=${rmsDelta.toFixed(4)}, grDelta=${grDelta.toFixed(4)} ` +
        `(hot peak=${hotStats.maxOutPeak.toFixed(4)}, rms=${hotStats.maxOutRms.toFixed(4)}, grDb=${hotStats.maxGrDb.toFixed(2)}; ` +
        `clean peak=${cleanStats.maxOutPeak.toFixed(4)}, rms=${cleanStats.maxOutRms.toFixed(4)}, grDb=${cleanStats.maxGrDb.toFixed(2)})`
      );
    }

    // --- Phase D: Report / Feedback Dialog, Validation, Copy & Intercepted POST /v1/report ---
    const reportBtn = page.locator('#btn-report-modal');
    await reportBtn.waitFor({ state: 'visible', timeout: 5000 });
    await reportBtn.click();

    const dialogOpen = await page.evaluate(() => {
      const dlg = document.getElementById('dialog-report');
      return Boolean(dlg && dlg.open);
    });
    if (!dialogOpen) {
      fail('#btn-report-modal did not open #dialog-report');
    } else {
      pass('#btn-report-modal opens #dialog-report');
    }

    const reportForm = page.locator('#dialog-report form');
    const descField = reportForm.locator('textarea[name="description"]');
    const replyField = reportForm.locator('input[name="replyTo"]');
    const copyBtn = reportForm.locator('[data-report-copy]');
    const copyStatus = reportForm.locator('[data-report-copy-status]');
    const submitBtn = reportForm.locator('button[type="submit"]');
    const reportStatus = reportForm.locator('[data-report-status]');

    // Copy Diagnostics updates sibling role="status"
    await copyBtn.click();
    await page.waitForFunction(() => {
      const el = document.querySelector('#dialog-report [data-report-copy-status]');
      return Boolean(el && (el.textContent || '').trim().length > 0);
    }, { timeout: 2500 }).catch(() => {});
    const copyStatusText = (await copyStatus.textContent())?.trim() || '';
    if (copyStatusText.length > 0) {
      pass(`Copy Diagnostics updated [data-report-copy-status]: "${copyStatusText}"`);
    } else {
      fail('Expected [data-report-copy-status] to announce copy result after clicking Copy Diagnostics');
    }

    // Invalid replyTo blur triggers validation feedback
    await replyField.fill('not-an-email');
    await replyField.blur();
    await page.waitForTimeout(100);
    const invalidReplyState = await page.evaluate(() => {
      const input = document.querySelector('#dialog-report input[name="replyTo"]');
      const errId = input?.dataset?.error;
      const errEl = errId ? document.getElementById(errId) : null;
      return {
        ariaInvalid: input?.getAttribute('aria-invalid') || null,
        matchesUserInvalid: Boolean(input?.matches(':user-invalid') || input?.classList.contains('user-invalid-fallback')),
        errorVisible: errEl ? getComputedStyle(errEl).display !== 'none' : false,
        errorText: errEl?.textContent?.trim() || '',
      };
    });
    if (
      invalidReplyState.ariaInvalid === 'true' &&
      invalidReplyState.matchesUserInvalid &&
      invalidReplyState.errorVisible
    ) {
      pass(`Invalid replyTo blur shows validation feedback ("${invalidReplyState.errorText}")`);
    } else {
      fail(`Invalid replyTo blur feedback failed: ${JSON.stringify(invalidReplyState)}`);
    }

    // Empty description submit blocks POST and focuses first invalid field (#report-desc)
    await submitBtn.click();
    await page.waitForTimeout(100);
    const emptySubmitCheck = await page.evaluate(() => {
      const active = document.activeElement;
      const desc = document.querySelector('#dialog-report textarea[name="description"]');
      return {
        focusedIsDesc: active === desc,
        descAriaInvalid: desc?.getAttribute('aria-invalid') || null,
      };
    });
    if (emptySubmitCheck.focusedIsDesc && emptySubmitCheck.descAriaInvalid === 'true' && capturedReports.length === 0) {
      pass('Empty description submit blocked POST and focused textarea[name="description"]');
    } else {
      fail(`Empty description submit guard failed: ${JSON.stringify(emptySubmitCheck)}, reports=${capturedReports.length}`);
    }

    // Valid description + valid replyTo submits intercepted POST /v1/report
    const testDesc = 'Smoke test from verify-web-audio.mjs in Guillotine Single mode.';
    const testReply = 'tester@example.com';
    await descField.fill(testDesc);
    await replyField.fill(testReply);
    await submitBtn.click();

    await page.waitForFunction(() => {
      const el = document.querySelector('#dialog-report [data-report-status]');
      return Boolean(el && /sent/i.test(el.textContent || ''));
    }, { timeout: 5000 }).catch(() => {});

    const statusAfterReport = (await reportStatus.textContent())?.trim() || '';
    if (capturedReports.length !== 1) {
      fail(`Expected exactly 1 intercepted POST /v1/report request, got ${capturedReports.length}`);
    } else {
      const cap = capturedReports[0];
      const payload = cap.json || {};
      const details = String(payload.details || '');
      const hasStem = /Stem:\s*\w+/i.test(details) && /drums/i.test(details);
      const hasBpm = /BPM:\s*138\b/i.test(details);
      const hasSingleJson = details.includes('toys-single-preset') && details.includes('"guillotine"');
      const hasSteps = typeof payload.steps === 'string' && payload.steps.trim().length > 0;
      if (
        cap.method === 'POST' &&
        payload.kind === 'bug' &&
        payload.source === 'web' &&
        payload.description === testDesc &&
        payload.replyTo === testReply &&
        details.startsWith('TOYS Web Studio ') &&
        hasStem &&
        hasBpm &&
        hasSingleJson &&
        hasSteps &&
        /sent/i.test(statusAfterReport)
      ) {
        pass(`POST /v1/report payload verified (kind=bug, source=web, stem=drums, bpm=138, Guillotine JSON, steps ok, status="${statusAfterReport}")`);
      } else {
        fail(
          `POST /v1/report payload check failed: method=${cap.method}, kind=${payload.kind}, source=${payload.source}, ` +
          `startsWithStudio=${details.startsWith('TOYS Web Studio ')}, hasStem=${hasStem}, hasBpm=${hasBpm}, ` +
          `hasSingleJson=${hasSingleJson}, hasSteps=${hasSteps}, status="${statusAfterReport}"`
        );
      }
    }

    // Close dialog cleanly via Close button
    const closeReportBtn = page.locator('#dialog-report [data-report-close]');
    if (await closeReportBtn.count() > 0) {
      await closeReportBtn.click();
    } else {
      await page.keyboard.press('Escape');
    }
    const stillOpen = await page.evaluate(() => Boolean(document.getElementById('dialog-report')?.open));
    if (stillOpen) {
      fail('#dialog-report stayed open after clicking Close');
    } else {
      pass('#dialog-report closed cleanly');
    }

    // GPU CRT & Pro-Audio Mouse Suite + UltraPlate Tempo-Synced Pre-Delay
    const gpuStatus = await page.evaluate(() => Boolean(window.__toysDebug?.gpuCrtActive));
    pass(`WebGL2 GPU CRT overlay status checked (gpuCrtActive=${gpuStatus})`);

    await page.locator('#pick-toy-ultraplate').click();
    await page.waitForSelector('#pedestal-faceplate .hw-knob[data-param="decay"]', { state: 'visible', timeout: 5000 });
    const pdSyncBtn = page.locator('#fp-ultraplate-pdsync, #pedestal-faceplate .hw-sw-btn:has-text("PD SYNC")').first();
    const pdDivCtrl = page.locator('#fp-ultraplate-pddiv').first();
    if ((await pdSyncBtn.count()) > 0 && (await pdDivCtrl.count()) > 0) {
      await pdSyncBtn.click();
      await page.waitForTimeout(100);
      const pdSyncPressed = (await pdSyncBtn.getAttribute('aria-pressed')) === 'true';
      const pdDivBefore = await pdDivCtrl.inputValue().catch(() => '');
      const pdDivBox = await pdDivCtrl.boundingBox();
      if (pdDivBox) {
        await page.mouse.move(pdDivBox.x + pdDivBox.width / 2, pdDivBox.y + pdDivBox.height / 2);
        await page.mouse.wheel(0, 120);
        await page.waitForTimeout(80);
      }
      const pdDivAfter = await pdDivCtrl.inputValue().catch(() => '');
      if (pdSyncPressed && pdDivAfter !== pdDivBefore) {
        pass(`UltraPlate Tempo-Synced Pre-Delay active (PD SYNC on, wheel stepped PD DIV ${pdDivBefore} -> ${pdDivAfter})`);
      } else {
        fail(`UltraPlate Tempo-Synced Pre-Delay check failed: pressed=${pdSyncPressed}, div=${pdDivBefore}->${pdDivAfter}`);
      }
    } else {
      fail('UltraPlate missing PD SYNC button or PD DIV selector');
    }

    const decayKnob = page.locator('#pedestal-faceplate .hw-knob[data-param="decay"]').first();
    const decayReadout = decayKnob.locator('.hw-knob-readout');
    const decayDial = decayKnob.locator('.hw-knob-dial');
    const readVal = async () => Number(await decayDial.getAttribute('aria-valuenow'));
    const kbBox = await decayKnob.boundingBox();
    if (kbBox) {
      const cx = kbBox.x + kbBox.width / 2;
      const cy = kbBox.y + kbBox.height / 2;
      await page.mouse.move(cx, cy);
      const v0 = await readVal();
      await page.mouse.wheel(0, -120);
      await page.waitForTimeout(80);
      const vWheel = await readVal();
      await page.keyboard.down('Shift');
      await page.mouse.wheel(-120, 0); // Simulate OS Shift+Wheel -> deltaX swap
      await page.keyboard.up('Shift');
      await page.waitForTimeout(80);
      const vShiftWheel = await readVal();
      const dCoarse = Math.abs(vWheel - v0);
      const dFine = Math.abs(vShiftWheel - vWheel);
      if (vWheel > v0 && dFine > 0 && dFine < dCoarse) {
        pass(`Knob mouse wheel & Shift+wheel deltaX fine-tune verified (${v0.toFixed(2)} -> ${vWheel.toFixed(2)} -> ${vShiftWheel.toFixed(2)})`);
      } else {
        fail(`Knob wheel/Shift+wheel failed: v0=${v0}, vWheel=${vWheel}, vShiftWheel=${vShiftWheel}`);
      }

      // Middle-click reset to default (2.8 s)
      await page.mouse.click(cx, cy, { button: 'middle' });
      await page.waitForTimeout(80);
      const vMidReset = await readVal();
      if (Math.abs(vMidReset - 2.8) < 0.05) {
        pass(`Knob middle-click reset verified (${vMidReset.toFixed(2)} s)`);
      } else {
        fail(`Knob middle-click reset failed: expected ~2.8, got ${vMidReset}`);
      }

      // Right-click Parameter Context Menu + Lock across preset switch
      await page.mouse.wheel(0, -240);
      await page.waitForTimeout(80);
      const vLocked = await readVal();
      await page.mouse.click(cx, cy, { button: 'right' });
      await page.waitForSelector('#hw-param-ctx-menu', { state: 'visible', timeout: 3000 });
      const lockItem = page.locator('#hw-param-ctx-menu [role="menuitemcheckbox"]', { hasText: /Lock Parameter/i }).first();
      await lockItem.click();
      await page.waitForTimeout(80);
      await page.keyboard.press(']'); // Switch to next preset
      await page.waitForTimeout(120);
      const vAfterPreset = await readVal();
      if (Math.abs(vAfterPreset - vLocked) < 0.05 && (await decayReadout.textContent())) {
        pass(`Right-click context menu & Lock Parameter verified across preset switch (${vLocked.toFixed(2)} -> ${vAfterPreset.toFixed(2)})`);
      } else {
        fail(`Right-click Lock Parameter failed: locked=${vLocked}, afterPreset=${vAfterPreset}`);
      }
      // Cleanly unlock all via context menu
      await page.mouse.click(cx, cy, { button: 'right' });
      await page.waitForSelector('#hw-param-ctx-menu', { state: 'visible', timeout: 3000 });
      await page.locator('#hw-param-ctx-menu [role="menuitem"]', { hasText: /Unlock All/i }).first().click();
    }

    // Build 25: 22-pedal unclipped sidebar visibility + zero jitter + real-world loop playback
    await page.setViewportSize({ width: 1440, height: 900 });
    await page.waitForTimeout(100);
    const sbCheck = await page.evaluate(() => {
      const side = document.getElementById('catalog-sidebar');
      if (!side) return { total: 0, inSide: 0, inVp: 0, overflowY: 0 };
      const sr = side.getBoundingClientRect();
      const btns = [...side.querySelectorAll('.toy-pick-btn')];
      let inSide = 0;
      let inVp = 0;
      for (const b of btns) {
        const r = b.getBoundingClientRect();
        if (r.top >= sr.top - 1 && r.bottom <= sr.bottom + 1) inSide += 1;
        if (r.top >= 0 && r.bottom <= window.innerHeight + 1) inVp += 1;
      }
      return { total: btns.length, inSide, inVp, scrollDiff: side.scrollHeight - side.clientHeight };
    });
    if (sbCheck.total === 22 && sbCheck.inSide === 22 && sbCheck.scrollDiff <= 2) {
      pass(`All 22 standalone Toy pedals visible simultaneously in #catalog-sidebar (${sbCheck.inSide}/22, scrollDiff=${sbCheck.scrollDiff}px)`);
    } else {
      fail(`Sidebar clipping detected: ${JSON.stringify(sbCheck)}`);
    }

    // Zero-jitter check on EchoKid Jr. (previous row-wrap culprit) & AlterKid (previous #scope-readout jump culprit)
    for (const checkSlug of ['echokidjr', 'alterkid']) {
      await page.evaluate((s) => document.getElementById(`pick-toy-${s}`)?.click(), checkSlug);
      await page.waitForTimeout(80);
      const jit = await page.evaluate(async () => {
        const fp = document.getElementById('pedestal-faceplate');
        const sr = document.getElementById('scope-readout');
        const tb = document.querySelector('.transport-bar');
        const rb = fp?.querySelector('.readout-bar');
        const knobs = [...(fp?.querySelectorAll('.hw-knob') || [])];
        const init = knobs.map((k) => {
          const r = k.getBoundingClientRect();
          return { x: r.x, y: r.y, w: r.width };
        });
        const srWidths = new Set();
        const tbHeights = new Set();
        const rbHeights = new Set();
        const fpHeights = new Set();
        let maxKnobShift = 0;
        const sample = () => {
          if (sr) srWidths.add(Math.round(sr.getBoundingClientRect().width));
          if (tb) tbHeights.add(Math.round(tb.getBoundingClientRect().height));
          if (rb) rbHeights.add(Math.round(rb.getBoundingClientRect().height));
          if (fp) fpHeights.add(Math.round(fp.getBoundingClientRect().height));
          knobs.forEach((k, i) => {
            const r = k.getBoundingClientRect();
            maxKnobShift = Math.max(
              maxKnobShift,
              Math.abs(r.x - init[i].x),
              Math.abs(r.y - init[i].y),
              Math.abs(r.width - init[i].w)
            );
          });
        };
        sample();
        for (const k of knobs) {
          const d = k.querySelector('.hw-knob-dial');
          if (!d) continue;
          d.dispatchEvent(new PointerEvent('pointerenter', { bubbles: true }));
          d.dispatchEvent(new KeyboardEvent('keydown', { key: 'Home', bubbles: true }));
          sample();
          d.dispatchEvent(new KeyboardEvent('keydown', { key: 'End', bubbles: true }));
          sample();
        }
        await new Promise((r) => setTimeout(r, 120));
        sample();
        return {
          srW: [...srWidths],
          tbH: [...tbHeights],
          rbH: [...rbHeights],
          fpH: [...fpHeights],
          maxKnobShift: Number(maxKnobShift.toFixed(2)),
        };
      });
      if (jit.srW.length === 1 && jit.tbH.length === 1 && jit.rbH.length === 1 && jit.fpH.length === 1 && jit.maxKnobShift <= 0.5) {
        pass(`Zero layout/knob/readout jitter verified on ${checkSlug} (${JSON.stringify(jit)})`);
      } else {
        fail(`Jitter regression on ${checkSlug}: ${JSON.stringify(jit)}`);
      }
    }

    // Verify 37 studio audio sources (16 isolated singular + 21 ensemble loops) + mic/file = 39 options
    const optStats = await page.evaluate(() => {
      const sel = document.getElementById('source-select');
      const opts = sel ? [...sel.querySelectorAll('option')].map((o) => o.value) : [];
      const solo = opts.filter((v) => v.startsWith('solo_')).length;
      const ensemble = opts.filter((v) => !v.startsWith('solo_') && v !== 'mic' && v !== 'file').length;
      return { total: opts.length, solo, ensemble, selected: sel?.value || '' };
    });
    if (optStats.total === 39 && optStats.solo === 16 && optStats.ensemble === 21) {
      pass(`#source-select exposes all 37 studio audio sources (${optStats.solo} isolated singular + ${optStats.ensemble} ensemble loops + mic/file)`);
    } else {
      fail(`Unexpected #source-select counts: ${JSON.stringify(optStats)}`);
    }

    // Verify Isolated Singular + Ensemble Western / World / Tuned Percussion Lyria loops load & output live audio
    for (const loopId of ['solo_snare', 'solo_clean_eguitar', 'solo_vocal', 'solo_marimba', 'drums', 'djembe', 'marimba', 'kalimba']) {
      await page.selectOption('#source-select', loopId);
      await page.waitForTimeout(550);
      const loopStats = await sampleTelemetry(page, 800, 100, baselineTransforms);
      const st = loopStats.lastDebug?.statusText || '';
      if (
        st.includes(loopId) &&
        loopStats.maxInPeak > 0.03 &&
        loopStats.maxOutPeak > 0.03 &&
        loopStats.maxDestPeak > 0.03
      ) {
        pass(`Studio loop '${loopId}' active (outPeak=${loopStats.maxOutPeak.toFixed(4)}, destPeak=${loopStats.maxDestPeak.toFixed(4)})`);
      } else {
        fail(`Studio loop '${loopId}' failed: status="${st}", inPeak=${loopStats.maxInPeak.toFixed(4)}, outPeak=${loopStats.maxOutPeak.toFixed(4)}, destPeak=${loopStats.maxDestPeak.toFixed(4)}`);
      }
    }

    // Final error check
    const finalStatus = await readStatus(page);
    if (finalStatus.isError && /Wasm error/i.test(finalStatus.text)) {
      fail(`Final #audio-status shows Wasm error: "${finalStatus.text}"`);
    }
    if (consoleErrors.length > 0 || filteredFontErrors.length > 0) {
      fail(`Detected ${consoleErrors.length} console.error message(s) and ${filteredFontErrors.length} external font error(s)`);
    } else {
      pass('Zero console.error messages and zero external font errors (fonts self-hosted)');
    }
    if (pageErrors.length > 0) {
      fail(`Detected ${pageErrors.length} pageerror event(s)`);
    } else {
      pass('Zero pageerror events');
    }
  } catch (err) {
    fail(`Unhandled verifier error: ${err?.stack || err?.message || String(err)}`);
  } finally {
    await browser?.close();
  }

  if (failures.length > 0) {
    console.error(`\nVerification FAILED with ${failures.length} failure(s).`);
    process.exit(1);
  }
  console.log('\nVerification PASSED.');
}

run();
