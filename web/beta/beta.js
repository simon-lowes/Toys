import { createWebTelemetry } from '/src/telemetry.js?v=1.0.0-b19';

const OS_KEYS = ['mac', 'win', 'linux'];

function detectOs() {
  const ua = navigator.userAgent || '';
  const platform =
    (navigator.userAgentData && navigator.userAgentData.platform) ||
    navigator.platform ||
    '';
  const combined = `${platform} ${ua}`;
  if (/Mac|iPhone|iPad/i.test(combined)) return 'mac';
  if (/Win/i.test(combined)) return 'win';
  if (/Linux|X11/i.test(combined) && !/Android/i.test(ua)) return 'linux';
  return '';
}

function formatMegabytes(bytes) {
  if (!Number.isFinite(bytes) || bytes <= 0) return '';
  const mb = bytes / (1024 * 1024);
  return mb >= 10 ? `${Math.round(mb)} MB` : `${mb.toFixed(1)} MB`;
}

function promoteOs(detectedOs) {
  if (!OS_KEYS.includes(detectedOs)) return;

  const cardsWrap = document.getElementById('download-cards');
  const card = document.querySelector(`.card[data-os="${detectedOs}"]`);
  if (cardsWrap && card) {
    card.classList.add('mine');
    cardsWrap.insertBefore(card, cardsWrap.firstElementChild);
  }

  const sectionsWrap = document.getElementById('os-sections');
  const section = document.querySelector(`section.os[data-os-section="${detectedOs}"]`);
  if (sectionsWrap && section) {
    sectionsWrap.insertBefore(section, sectionsWrap.firstElementChild);
  }

  // Promote the visitor's walkthrough video to eager loading; lazily load the other two.
  for (const key of OS_KEYS) {
    const video = document.querySelector(`video[data-os-video="${key}"]`);
    if (!video) continue;
    if (key === detectedOs) {
      video.removeAttribute('loading');
    } else {
      video.setAttribute('loading', 'lazy');
    }
  }
}

function setupLazyVideoFallback() {
  const supportsLazyMedia = Object.hasOwn(HTMLMediaElement.prototype, 'loading');
  if (supportsLazyMedia) return;

  const lazyVideos = document.querySelectorAll('video[loading="lazy"]');
  if (!lazyVideos.length || typeof IntersectionObserver !== 'function') return;

  const observer = new IntersectionObserver(
    (entries, obs) => {
      for (const entry of entries) {
        if (!entry.isIntersecting) continue;
        const video = entry.target;
        if (video.dataset.poster) {
          video.poster = video.dataset.poster;
          delete video.dataset.poster;
        }
        if (video.dataset.preload) {
          video.preload = video.dataset.preload;
          delete video.dataset.preload;
        }
        if (video.dataset.src) {
          video.src = video.dataset.src;
          delete video.dataset.src;
        }
        for (const source of video.querySelectorAll('source[data-src]')) {
          source.src = source.dataset.src;
          delete source.dataset.src;
        }
        video.load();
        obs.unobserve(video);
      }
    },
    { rootMargin: '200px 0px' },
  );

  for (const video of lazyVideos) {
    if (video.hasAttribute('poster')) {
      video.dataset.poster = video.getAttribute('poster');
      video.removeAttribute('poster');
    }
    if (video.hasAttribute('preload') && video.getAttribute('preload') !== 'none') {
      video.dataset.preload = video.getAttribute('preload');
    }
    video.preload = 'none';
    for (const source of video.querySelectorAll('source[src]')) {
      source.dataset.src = source.getAttribute('src');
      source.removeAttribute('src');
    }
    observer.observe(video);
  }
}

function setupDialogLightDismissFallback(dialog) {
  if (!dialog || 'closedBy' in HTMLDialogElement.prototype) return;
  dialog.addEventListener('click', (event) => {
    if (event.target !== dialog) return;
    const rect = dialog.getBoundingClientRect();
    const isDialogContent =
      rect.top <= event.clientY &&
      event.clientY <= rect.top + rect.height &&
      rect.left <= event.clientX &&
      event.clientX <= rect.left + rect.width;
    if (!isDialogContent) {
      dialog.close();
    }
  });
}

function applyManifest(manifest) {
  if (!manifest || typeof manifest !== 'object') return;
  const version = typeof manifest.version === 'string' ? manifest.version : '1.0.0-beta';
  const build = manifest.build ?? 0;
  const sha = typeof manifest.sha === 'string' ? manifest.sha : 'pending';

  const kicker = document.getElementById('hero-kicker');
  if (kicker) {
    kicker.textContent = `Private beta · build ${build}`;
  }

  const footer = document.getElementById('footer-build');
  if (footer) {
    footer.textContent = `TOYS private beta ${version}, build ${build} (${sha}). For invited testers only.`;
  }

  const pendingBanner = document.getElementById('pending-banner');
  const files = manifest.files || {};
  for (const key of ['macos', 'windows', 'linux']) {
    const entry = files[key];
    const link = document.querySelector(`[data-download-link="${key}"]`);
    const meta = document.querySelector(`[data-download-meta="${key}"]`);
    if (!entry || !link || !meta) continue;

    if (typeof entry.name === 'string' && entry.name.trim()) {
      link.setAttribute('href', `./files/${entry.name}`);
    }

    const sizeBytes = Number(entry.sizeBytes) || 0;
    if (sizeBytes > 0) {
      link.classList.remove('is-pending');
      link.removeAttribute('aria-disabled');
      link.setAttribute('download', '');
      meta.textContent = `${formatMegabytes(sizeBytes)} zip · includes video walkthrough`;
    } else {
      link.classList.add('is-pending');
      link.setAttribute('aria-disabled', 'true');
      link.removeAttribute('download');
      meta.textContent = 'Pending first beta build';
    }
  }

  if (pendingBanner) {
    pendingBanner.textContent = '';
    pendingBanner.classList.remove('is-visible');
  }
}

function setupPendingLinkGuard() {
  const pendingBanner = document.getElementById('pending-banner');
  for (const link of document.querySelectorAll('[data-download-link]')) {
    link.addEventListener('click', (event) => {
      if (link.getAttribute('aria-disabled') === 'true') {
        event.preventDefault();
        if (pendingBanner) {
          pendingBanner.textContent =
            'This installer is pending the first beta build. You can try the WebAssembly Studio above in the meantime.';
          pendingBanner.classList.add('is-visible');
        }
      }
    });
  }
}

function setupBetaTelemetry(state) {
  const telemetry = createWebTelemetry({
    surface: 'beta',
    version: state.manifest?.version || '1.0.0-beta',
    getContext: () => ({
      detectedOs: state.detectedOs || 'unknown',
      manifestBuild: state.manifest?.build ?? 0,
      manifestSha: state.manifest?.sha || 'pending',
      manifestDate: state.manifest?.date || '',
    }),
  });

  const dialog = document.getElementById('dialog-report');
  const trigger = document.getElementById('btn-beta-report');

  if (dialog && trigger) {
    setupDialogLightDismissFallback(dialog);
    telemetry.wireDialog(dialog, trigger);
  }

  telemetry.installErrorHooks();
  telemetry.step(`Beta page opened (detectedOs=${state.detectedOs || 'unknown'})`);
  return telemetry;
}

async function init() {
  const detectedOs = detectOs();
  promoteOs(detectedOs);
  setupLazyVideoFallback();
  setupPendingLinkGuard();

  const state = {
    detectedOs,
    manifest: {
      version: '1.0.0-beta',
      build: 0,
      sha: 'pending',
      date: '',
    },
  };

  const telemetry = setupBetaTelemetry(state);

  try {
    const res = await fetch('./release-manifest.json', { cache: 'no-store' });
    if (res.ok) {
      const manifest = await res.json();
      state.manifest = manifest;
      applyManifest(manifest);
      telemetry.step(`Loaded manifest build ${manifest.build ?? 0}`);
    } else {
      telemetry.step(`Manifest fetch returned HTTP ${res.status}`);
    }
  } catch (err) {
    telemetry.step(`Manifest fetch failed: ${err instanceof Error ? err.message : String(err)}`);
  }
}

init();
