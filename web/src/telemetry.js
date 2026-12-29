// Shared telemetry, diagnostics, and accessible report dialog wiring for
// TOYS Web Studio and the private beta portal.

const MAX_STEPS = 16;
const MAX_STEP_LEN = 220;
const MAX_AUTO_CRASHES = 2;

const LIMITS = Object.freeze({
  description: 8000,
  details: 16000,
  crash: 48000,
  steps: 4000,
  replyTo: 254,
  stateJson: 10000,
});

// Matches server/reports/reports.mjs cleanAddress() so client validation aligns with the relay.
const EMAIL_PATTERN = /^[^\s\u0000-\u001f\u007f@<>,;:"()[\]\\]+@[^\s\u0000-\u001f\u007f@<>,;:"()[\]\\]+\.[a-z]{2,}$/i;

// Non-fatal browser layout notifications surfaced as window error events (not app crashes).
const BENIGN_ERROR_PATTERNS = [
  /^ResizeObserver loop (?:completed with undelivered notifications\.?|limit exceeded)$/i,
];

const copyTimers = new WeakMap();
let lastCopyAnnouncement = '';
let validationAnnouncer = null;
let announceTimer = null;
let announcedField = null;

function formatTimeStamp() {
  try {
    return `${new Date().toISOString().slice(11, 23)}Z`;
  } catch {
    return '00:00:00.000Z';
  }
}

function getPlatformLabel() {
  if (typeof navigator === 'undefined') return 'unknown';
  return navigator.userAgentData?.platform || navigator.platform || 'unknown';
}

function getScreenLabel() {
  if (typeof screen === 'undefined') return 'unknown';
  const w = screen.width || 0;
  const h = screen.height || 0;
  const dpr = typeof window !== 'undefined' && Number.isFinite(window.devicePixelRatio)
    ? window.devicePixelRatio
    : 1;
  return `${w}x${h}@${dpr}x`;
}

function getViewportLabel() {
  if (typeof window === 'undefined') return 'unknown';
  return `${window.innerWidth || 0}x${window.innerHeight || 0}`;
}

function safeJson(value) {
  if (typeof value === 'string') return value;
  try {
    return JSON.stringify(value);
  } catch {
    return '[unserializable]';
  }
}

function truncateText(text, maxLen) {
  const s = String(text ?? '');
  if (s.length <= maxLen) return s;
  return `${s.slice(0, Math.max(0, maxLen - 16))} ...(truncated)`;
}

function describeError(err) {
  if (!err) return { name: 'Error', message: 'Unknown error', stack: '' };
  if (err instanceof Error) {
    return {
      name: err.name || 'Error',
      message: err.message || String(err),
      stack: typeof err.stack === 'string' ? err.stack : '',
    };
  }
  if (typeof err === 'object') {
    const name = typeof err.name === 'string' && err.name ? err.name : 'Error';
    const message = typeof err.message === 'string' && err.message ? err.message : safeJson(err);
    const stack = typeof err.stack === 'string' ? err.stack : '';
    return { name, message, stack };
  }
  return { name: 'Error', message: String(err), stack: '' };
}

function getValidationAnnouncer() {
  if (validationAnnouncer && document.body.contains(validationAnnouncer)) {
    return validationAnnouncer;
  }
  const el = document.createElement('div');
  el.setAttribute('aria-live', 'polite');
  el.classList.add('visually-hidden');
  document.body.append(el);
  validationAnnouncer = el;
  return el;
}

function spokenText(node) {
  const copy = node.cloneNode(true);
  copy.querySelectorAll('[aria-hidden="true"]').forEach((n) => n.remove());
  copy.querySelectorAll('[role="img"][aria-label]').forEach((n) => {
    n.replaceWith(`${n.getAttribute('aria-label')}: `);
  });
  return (copy.textContent || '').replace(/\s+/g, ' ').trim();
}

function linkError(el, shown) {
  const errorId = el?.dataset?.error;
  if (!errorId) return;
  const ids = (el.getAttribute('aria-describedby') || '')
    .split(/\s+/)
    .filter((id) => id && id !== errorId);
  if (shown) ids.push(errorId);
  if (ids.length > 0) el.setAttribute('aria-describedby', ids.join(' '));
  else el.removeAttribute('aria-describedby');
}

function announceError(el) {
  const errorId = el?.dataset?.error;
  if (!errorId) return;
  const errorEl = document.getElementById(errorId);
  if (!errorEl) return;
  const announcer = getValidationAnnouncer();
  const label = el.labels?.[0] ? `${spokenText(el.labels[0])}: ` : '';
  clearTimeout(announceTimer);
  announcer.textContent = '';
  announcedField = el;
  announceTimer = setTimeout(() => {
    announcer.textContent = label + spokenText(errorEl);
  }, 500);
}

function legacyCopy(text) {
  const previousFocus = document.activeElement;
  const field = Object.assign(document.createElement('textarea'), { value: text });
  field.setAttribute('readonly', '');
  field.style.cssText = 'position:fixed;inset-block-start:0;opacity:0';
  document.body.append(field);
  field.select();
  try {
    return document.execCommand('copy');
  } catch {
    return false;
  } finally {
    field.remove();
    if (previousFocus && typeof previousFocus.focus === 'function') {
      previousFocus.focus({ preventScroll: true });
    }
  }
}

function reportCopyResult(button, statusEl, ok) {
  clearTimeout(copyTimers.get(button));
  button.removeAttribute('data-copied');
  button.removeAttribute('data-failed');
  let message = ok ? 'Copied diagnostics' : 'Copy failed';
  // VoiceOver skips identical consecutive live-region messages; append NBSP on repeats.
  if (message === lastCopyAnnouncement) message += '\u00A0';
  lastCopyAnnouncement = message;
  if (statusEl) {
    statusEl.textContent = '';
    statusEl.classList.toggle('is-error', !ok);
  }
  void button.offsetWidth;
  button.setAttribute(ok ? 'data-copied' : 'data-failed', '');
  requestAnimationFrame(() => {
    if (statusEl) statusEl.textContent = message;
  });
  copyTimers.set(button, setTimeout(() => {
    button.removeAttribute('data-copied');
    button.removeAttribute('data-failed');
    if (statusEl) {
      statusEl.textContent = '';
      statusEl.classList.remove('is-error');
    }
  }, 2500));
}

function statusErrorMessage(status) {
  if (status === 429) return 'Too many reports sent recently. Please wait a few minutes or copy diagnostics.';
  if (status === 503) return 'Report relay is temporarily unavailable. You can copy diagnostics above.';
  if (status === 413) return 'Report was too large to send. Shorten the description or copy diagnostics.';
  if (status === 400) return 'Report was rejected. Check your description and reply-to email.';
  return 'Could not send report. Copy diagnostics above to share it directly.';
}

export function createWebTelemetry({
  surface = 'studio',
  version = '1.0.0-beta',
  getContext = () => ({}),
  endpoint = '/v1/report',
} = {}) {
  const steps = [];
  const seenCrashSignatures = new Set();
  let autoCrashCount = 0;
  let hooksInstalled = false;

  function step(what) {
    const label = String(what ?? '').replace(/\s+/g, ' ').trim();
    if (!label) return;
    const entry = `[${formatTimeStamp()}] ${label.slice(0, MAX_STEP_LEN)}`;
    steps.push(entry);
    if (steps.length > MAX_STEPS) {
      steps.splice(0, steps.length - MAX_STEPS);
    }
  }

  function formatSteps() {
    return steps.join('\n').slice(0, LIMITS.steps);
  }

  function buildDetails() {
    const header = surface === 'beta'
      ? `TOYS Beta Page v${version}`
      : `TOYS Web Studio v${version}`;

    const lines = [header];

    if (typeof location !== 'undefined') {
      if (location.host) lines.push(`Host: ${location.host}`);
      if (location.origin && location.pathname) {
        lines.push(`Page: ${location.origin}${location.pathname}`);
      }
    }

    const platform = getPlatformLabel();
    const screenLabel = getScreenLabel();
    const viewport = getViewportLabel();
    lines.push(`System: ${platform}, ${screenLabel}`);
    lines.push(`Screen: ${screenLabel} (viewport ${viewport})`);
    if (typeof navigator !== 'undefined') {
      if (navigator.userAgent) lines.push(`User-Agent: ${navigator.userAgent}`);
      if (navigator.language) lines.push(`Language: ${navigator.language}`);
    }

    let ctx = {};
    try {
      const next = getContext?.();
      if (next && typeof next === 'object') ctx = next;
    } catch {
      ctx = {};
    }

    const handledKeys = new Set([
      'sampleRate',
      'engineTier',
      'stem',
      'bpm',
      'modeSingle',
      'playing',
      'selectedToy',
      'selectedToyName',
      'stateJson',
      'rackState',
      'singlePreset',
    ]);

    if (ctx.sampleRate !== undefined) {
      lines.push(`Sample rate: ${ctx.sampleRate === null ? 'not started' : `${ctx.sampleRate} Hz`}`);
    }
    if (ctx.engineTier !== undefined) lines.push(`Engine tier: ${ctx.engineTier}`);
    if (ctx.stem !== undefined) lines.push(`Stem: ${ctx.stem}`);
    if (ctx.bpm !== undefined) lines.push(`BPM: ${ctx.bpm}`);
    if (ctx.modeSingle !== undefined) lines.push(`Mode: ${ctx.modeSingle ? 'Single Toy Pedestal' : 'ToyBox Rack'} (modeSingle=${Boolean(ctx.modeSingle)})`);
    if (ctx.playing !== undefined) lines.push(`Playing: ${Boolean(ctx.playing)}`);
    if (ctx.selectedToyName || ctx.selectedToy) {
      lines.push(`Selected toy: ${ctx.selectedToyName || ctx.selectedToy}${ctx.selectedToy && ctx.selectedToyName ? ` (${ctx.selectedToy})` : ''}`);
    }

    for (const [key, val] of Object.entries(ctx)) {
      if (handledKeys.has(key) || val === undefined || val === null) continue;
      if (typeof val === 'string' || typeof val === 'number' || typeof val === 'boolean') {
        lines.push(`${key}: ${val}`);
      }
    }

    if (ctx.stateJson !== undefined && ctx.stateJson !== null && ctx.stateJson !== '') {
      const label = ctx.modeSingle ? 'Single Toy Preset JSON' : 'Rack State JSON';
      lines.push(`${label}: ${truncateText(safeJson(ctx.stateJson), LIMITS.stateJson)}`);
    } else if (ctx.modeSingle && ctx.singlePreset !== undefined) {
      lines.push(`Single Toy Preset JSON: ${truncateText(safeJson(ctx.singlePreset), LIMITS.stateJson)}`);
    } else if (!ctx.modeSingle && ctx.rackState !== undefined) {
      lines.push(`Rack State JSON: ${truncateText(safeJson(ctx.rackState), LIMITS.stateJson)}`);
    }

    if (steps.length > 0) {
      lines.push('', 'Recent steps:', ...steps);
    }

    return lines.join('\n').slice(0, LIMITS.details);
  }

  async function postReport(payload, { keepalive = false } = {}) {
    try {
      const body = JSON.stringify(payload);
      const useKeepalive = keepalive && body.length <= 60000;
      const resp = await fetch(endpoint, {
        method: 'POST',
        headers: { 'content-type': 'application/json' },
        body,
        ...(useKeepalive ? { keepalive: true } : {}),
      });
      return { ok: resp.ok, status: resp.status };
    } catch {
      return { ok: false, status: 0 };
    }
  }

  async function sendBug({ description, replyTo = '' } = {}) {
    const cleanDesc = String(description ?? '').trim().slice(0, LIMITS.description);
    const cleanReply = String(replyTo ?? '').trim().slice(0, LIMITS.replyTo);
    const payload = {
      kind: 'bug',
      source: 'web',
      description: cleanDesc,
      replyTo: cleanReply,
      details: buildDetails(),
      steps: formatSteps(),
      crash: '',
    };
    const result = await postReport(payload);
    if (result.ok) step('Submitted bug report');
    return result;
  }

  async function sendAutoCrash(kindLabel, err) {
    if (autoCrashCount >= MAX_AUTO_CRASHES) return;
    const label = String(kindLabel || 'Unhandled error').trim() || 'Unhandled error';
    const info = describeError(err);
    const firstStackLine = info.stack.split('\n').map((l) => l.trim()).find((l) => l && !l.startsWith(info.name)) || '';
    const signature = `${label}|${info.name}|${info.message}|${firstStackLine}`;
    if (seenCrashSignatures.has(signature)) return;
    seenCrashSignatures.add(signature);
    autoCrashCount += 1;

    const crashLines = [`[${label}] ${info.name}: ${info.message}`];
    if (info.stack) crashLines.push(info.stack);
    const payload = {
      kind: 'crash',
      source: 'web',
      description: label.slice(0, LIMITS.description),
      replyTo: '',
      details: buildDetails(),
      steps: formatSteps(),
      crash: crashLines.join('\n').slice(0, LIMITS.crash),
    };
    await postReport(payload, { keepalive: true });
  }

  function installErrorHooks() {
    if (hooksInstalled || typeof window === 'undefined') return;
    hooksInstalled = true;

    window.addEventListener('error', (event) => {
      if (!event?.error && !event?.message) return;
      const rawMessage = String(event.message || event.error?.message || '').trim();
      if (BENIGN_ERROR_PATTERNS.some((re) => re.test(rawMessage))) return;
      const errObj = event.error || new Error(event.message);
      if (!event.error && event.filename) {
        errObj.stack = `${errObj.name}: ${errObj.message}\n    at ${event.filename}:${event.lineno || 0}:${event.colno || 0}`;
      }
      step(`Uncaught error: ${errObj.message || event.message}`);
      void sendAutoCrash('Uncaught error', errObj);
    });

    window.addEventListener('unhandledrejection', (event) => {
      const reason = event?.reason;
      const info = describeError(reason);
      step(`Unhandled rejection: ${info.message}`);
      void sendAutoCrash('Unhandled promise rejection', reason);
    });
  }

  function wireDialog(dialogEl, triggerEl) {
    if (!dialogEl) return;

    const form = dialogEl.querySelector('form');
    const descInput = dialogEl.querySelector('textarea[name="description"]');
    const replyInput = dialogEl.querySelector('input[name="replyTo"]');
    const copyBtn = dialogEl.querySelector('[data-report-copy]');
    const copyStatusEl = dialogEl.querySelector('[data-report-copy-status]');
    const statusEl = dialogEl.querySelector('[data-report-status]');
    const submitBtn = dialogEl.querySelector('button[type="submit"]');
    const closeBtn = dialogEl.querySelector('[data-report-close]');

    const fields = [descInput, replyInput].filter(Boolean);
    const dirtyState = new WeakMap();
    const flagged = new WeakSet();
    const announced = new WeakSet();

    const applyFieldValidity = (el) => {
      if (!el) return;
      if (el === descInput) {
        if (el.required && el.value.trim() === '') {
          el.setCustomValidity('Please describe what happened.');
        } else {
          el.setCustomValidity('');
        }
      } else if (el === replyInput) {
        const val = el.value.trim();
        if (val !== '' && !EMAIL_PATTERN.test(val)) {
          el.setCustomValidity('Enter an email address in the format you@example.com.');
        } else {
          el.setCustomValidity('');
        }
      }
    };

    const setFieldVisual = (el, showInvalid, announce = false) => {
      if (!el) return;
      if (showInvalid) {
        el.classList.add('user-invalid-fallback');
        el.classList.remove('user-valid-fallback');
        el.setAttribute('aria-invalid', 'true');
        linkError(el, true);
        flagged.add(el);
        if (announce && !announced.has(el)) {
          announceError(el);
          announced.add(el);
        }
      } else {
        el.classList.remove('user-invalid-fallback');
        if (el.value.trim() !== '' && el.required) {
          el.classList.add('user-valid-fallback');
        } else {
          el.classList.remove('user-valid-fallback');
        }
        el.setAttribute('aria-invalid', 'false');
        linkError(el, false);
        flagged.delete(el);
        announced.delete(el);
        if (announcedField === el) {
          clearTimeout(announceTimer);
          if (validationAnnouncer) validationAnnouncer.textContent = '';
        }
      }
    };

    const resetValidationState = () => {
      for (const el of fields) {
        dirtyState.delete(el);
        el.setCustomValidity('');
        el.classList.remove('user-invalid-fallback', 'user-valid-fallback');
        el.setAttribute('aria-invalid', 'false');
        linkError(el, false);
        flagged.delete(el);
        announced.delete(el);
      }
      if (announcedField && fields.includes(announcedField)) {
        clearTimeout(announceTimer);
        if (validationAnnouncer) validationAnnouncer.textContent = '';
      }
    };

    for (const el of fields) {
      el.setAttribute('aria-invalid', 'false');

      el.addEventListener('input', () => {
        const st = dirtyState.get(el) || { hasInteracted: false, hasBlurred: false };
        st.hasInteracted = true;
        dirtyState.set(el, st);
        applyFieldValidity(el);
        if (el.validity.valid) {
          setFieldVisual(el, false, false);
        } else if (st.hasBlurred || flagged.has(el)) {
          setFieldVisual(el, true, false);
        }
      });

      el.addEventListener('blur', () => {
        const st = dirtyState.get(el) || { hasInteracted: false, hasBlurred: false };
        st.hasBlurred = true;
        dirtyState.set(el, st);
        if (!st.hasInteracted && !flagged.has(el)) return;
        applyFieldValidity(el);
        const invalid = !el.validity.valid || el.matches(':user-invalid');
        setFieldVisual(el, invalid, invalid);
      });
    }

    if (copyBtn) {
      copyBtn.addEventListener('click', async () => {
        const text = buildDetails();
        let ok = false;
        try {
          if (navigator.clipboard && typeof navigator.clipboard.writeText === 'function') {
            await navigator.clipboard.writeText(text);
            ok = true;
          } else {
            ok = legacyCopy(text);
          }
        } catch {
          ok = legacyCopy(text);
        }
        reportCopyResult(copyBtn, copyStatusEl, ok);
        if (ok) step('Copied diagnostics');
      });
    }

    if (closeBtn) {
      closeBtn.addEventListener('click', () => {
        dialogEl.close();
      });
    }

    dialogEl.addEventListener('close', () => {
      dialogEl.returnValue = '';
    });

    if (triggerEl) {
      triggerEl.addEventListener('click', () => {
        if (statusEl) {
          statusEl.textContent = '';
          statusEl.classList.remove('is-error');
        }
        if (copyStatusEl) {
          copyStatusEl.textContent = '';
          copyStatusEl.classList.remove('is-error');
        }
        step('Opened report dialog');
        dialogEl.showModal();
      });
    }

    if (form) {
      form.addEventListener('reset', () => {
        setTimeout(resetValidationState, 0);
      });

      form.addEventListener('submit', async (event) => {
        event.preventDefault();

        let firstInvalid = null;
        for (const el of fields) {
          dirtyState.set(el, { hasInteracted: true, hasBlurred: true });
          applyFieldValidity(el);
          const invalid = !el.validity.valid;
          if (invalid) {
            announced.add(el); // Focus moving to the first invalid field announces its error.
            setFieldVisual(el, true, false);
            if (!firstInvalid) firstInvalid = el;
          } else {
            setFieldVisual(el, false, false);
          }
        }

        if (firstInvalid) {
          if (statusEl) {
            statusEl.textContent = '';
            statusEl.classList.remove('is-error');
          }
          firstInvalid.focus();
          return;
        }

        if (submitBtn) submitBtn.disabled = true;
        if (statusEl) {
          statusEl.textContent = 'Sending report…';
          statusEl.classList.remove('is-error');
        }

        const result = await sendBug({
          description: descInput ? descInput.value : '',
          replyTo: replyInput ? replyInput.value : '',
        });

        if (submitBtn) submitBtn.disabled = false;

        if (result.ok) {
          form.reset();
          if (statusEl) {
            statusEl.textContent = 'Report sent — thank you.';
            statusEl.classList.remove('is-error');
          }
        } else if (statusEl) {
          statusEl.textContent = statusErrorMessage(result.status);
          statusEl.classList.add('is-error');
        }
      });
    }
  }

  return {
    step,
    buildDetails,
    sendBug,
    sendAutoCrash,
    wireDialog,
    installErrorHooks,
  };
}
