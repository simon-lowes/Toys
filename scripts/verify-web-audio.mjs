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
  let lastDebug = null;

  while (Date.now() - start < durationMs) {
    const snap = await page.evaluate((base) => {
      const dbg = window.__toysDebug || null;
      const statusEl = document.getElementById('audio-status');
      const transforms = [...document.querySelectorAll('#master-vu-pair svg g[transform*="rotate("]')]
        .map((g) => g.getAttribute('transform') || '');
      const litLeds = document.querySelectorAll('#transport-out-leds .hw-led.is-lit').length;
      return {
        dbg,
        statusText: statusEl?.textContent?.trim() || '',
        statusError: Boolean(statusEl?.classList.contains('is-error')),
        transforms,
        litLeds,
      };
    }, baselineTransforms);

    lastDebug = snap.dbg;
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
  const pageErrors = [];

  const fail = (msg) => {
    failures.push(msg);
    console.error(`FAIL: ${msg}`);
  };
  const pass = (msg) => {
    console.log(`PASS: ${msg}`);
  };

  let browser;
  try {
    browser = await chromium.launch({
      headless: true,
      executablePath,
      args: [
        '--no-sandbox',
        '--autoplay-policy=no-user-gesture-required',
        '--use-fake-device-for-media-stream',
      ],
    });

    const context = await browser.newContext();
    const page = await context.newPage();

    page.on('console', (msg) => {
      if (msg.type() === 'error') {
        const text = msg.text();
        consoleErrors.push(text);
        console.error(`CONSOLE.ERROR: ${text}`);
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

    // --- Phase B: Switching #source-select after unlock keeps playing ---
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
      afterSwitchStats.maxOutPeak > 0.05
    ) {
      pass(`Stem switch to 'acid' stayed active without extra Start click (status="${afterSwitchDbg.statusText}", outPeak=${afterSwitchStats.maxOutPeak.toFixed(4)})`);
    } else {
      fail(`Stem switch to 'acid' failed: ariaPressed=${afterSwitchPlay.ariaPressed}, isRunning=${afterSwitchPlay.isRunning}, playing=${afterSwitchDbg?.playing}, status="${afterSwitchDbg?.statusText}", inPeak=${afterSwitchStats.maxInPeak.toFixed(4)}, outPeak=${afterSwitchStats.maxOutPeak.toFixed(4)}`);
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

    const singleStatus = await readStatus(page);
    if (singleStatus.isError && /Wasm error/i.test(singleStatus.text)) {
      fail(`Single mode #audio-status shows Wasm error: "${singleStatus.text}"`);
    }
    if (/@\s*138\s*BPM\b/i.test(singleStatus.text)) {
      pass(`Pre-start BPM synced to AudioWorklet playback status ("${singleStatus.text}")`);
    } else {
      fail(`Expected pre-start BPM @ 138 BPM in status text, got "${singleStatus.text}"`);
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

    if (maxDelta > 0.02) {
      pass(
        `Guillotine hot vs clean delta verified (maxDelta=${maxDelta.toFixed(4)}: ` +
        `peak ${hotStats.maxOutPeak.toFixed(4)} vs ${cleanStats.maxOutPeak.toFixed(4)}, ` +
        `rms ${hotStats.maxOutRms.toFixed(4)} vs ${cleanStats.maxOutRms.toFixed(4)}, ` +
        `grDb ${hotStats.maxGrDb.toFixed(2)} vs ${cleanStats.maxGrDb.toFixed(2)})`
      );
    } else {
      fail(
        `Expected Guillotine hot (drive=9, punish=ON) vs clean (drive=0, punish=OFF) delta > 0.02, ` +
        `got peakDelta=${peakDelta.toFixed(4)}, rmsDelta=${rmsDelta.toFixed(4)}, grDelta=${grDelta.toFixed(4)} ` +
        `(hot peak=${hotStats.maxOutPeak.toFixed(4)}, rms=${hotStats.maxOutRms.toFixed(4)}, grDb=${hotStats.maxGrDb.toFixed(2)}; ` +
        `clean peak=${cleanStats.maxOutPeak.toFixed(4)}, rms=${cleanStats.maxOutRms.toFixed(4)}, grDb=${cleanStats.maxGrDb.toFixed(2)})`
      );
    }

    // Final error check
    const finalStatus = await readStatus(page);
    if (finalStatus.isError && /Wasm error/i.test(finalStatus.text)) {
      fail(`Final #audio-status shows Wasm error: "${finalStatus.text}"`);
    }
    if (consoleErrors.length > 0) {
      fail(`Detected ${consoleErrors.length} console.error message(s)`);
    } else {
      pass('Zero console.error messages');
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
