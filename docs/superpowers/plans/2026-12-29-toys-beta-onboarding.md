# TOYS Unlisted Beta Onboarding, Telemetry & Web Studio Audio Fix Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fix live WebAssembly Studio real-time DSP and VU metering (`https://toys.simonlowes.cloud/`), add one-click bug/feedback reporting plus silent automatic crash delivery to Simon's Gmail via `report-relay`, and launch the unlisted Keel-style TOYS private beta (`https://toys.simonlowes.cloud/b/t9k4m/`) with GUI installers and narrated walkthrough videos.

**Architecture:** Three sequential, independently verifiable phases: Phase 1 fixes Emscripten `AudioWorklet` Wasm instantiation, pre-start UI state sync, and headless Chromium audio/meter verification and deploys immediately to `https://toys.simonlowes.cloud`; Phase 2 deploys a zero-dependency Node 22 `report-relay` service on Dokploy (`/v1/report`) and wires C++20/JUCE (`ToysBuildInfo`, `ToysCrashReports`, `ToysReportSender`, `ToysReportOverlay`, bottom-right build line) plus browser (`web/src/telemetry.js`) feedback and unattended crash reporting; Phase 3 builds macOS `.dmg`/`.pkg`, Windows Inno Setup `Setup.exe`, and Linux `.tar.gz` installers, three narrated 1080p MP4 walkthroughs, offline docs, the unlisted `/b/t9k4m/` page, and persistent `toys-beta-files` Dokploy volume hosting.

**Tech Stack:** C++20, JUCE 9.0.6 (`toys_juce_shared`), `clap-juce-extensions`, Emscripten `4.0.23`, Vanilla ES Modules + Web Audio `AudioWorklet`, Node.js 22 (`node:test`, Resend HTTP API), Playwright/Chromium, Python 3.12 + `ffmpeg` + `edge-tts` (`espeak-ng` fallback) + Pillow, macOS `pkgbuild`/`productbuild`/`hdiutil`, Windows Inno Setup 6 (`ISCC.exe`), `nginx:1.31-alpine`, Docker, GitHub Actions, Dokploy HTTPS API.

**Spec:** `docs/superpowers/specs/2026-12-29-toys-beta-onboarding-design.md`

## Global Constraints

- `simon-lowes/Toys` remains **PUBLIC** (`AGPL-3.0`); `publish-release` runs only when `startsWith(github.ref, 'refs/tags/v') && !contains(github.ref, '-beta')` so beta `.zip`s never appear on public GitHub Releases.
- Unlisted beta route is **only** `https://toys.simonlowes.cloud/b/t9k4m/` (`<meta name="robots" content="noindex, nofollow">`, nginx `X-Robots-Tag "noindex, nofollow"`, `/b/t9k4m` → `301 /b/t9k4m/`, `autoindex off` on `/b/t9k4m/files/`, `/beta/` → `404`), with zero `/b/t9k4m` references in `web/index.html`, `#dialog-install`, `web/src/*`, or `README.md`.
- Beta `.zip` downloads live on persistent Dokploy Docker volume `toys-beta-files` mounted at `/usr/share/nginx/html/b/t9k4m/files` on Dokploy app `dFO7uYIkFQX4IUoSuXZCX`, keeping the **latest 2 builds** and pruning older builds automatically on sync.
- Linux CI stays on `ubuntu-24.04` and is labeled **`Ubuntu 24.04 or newer`** across all web copy, `user-guide.html`, `read-first.txt`, `beta-email-template.txt`, and Linux walkthrough video narration.
- Emscripten is pinned to **`4.0.23`** in `Dockerfile` and `.github/workflows/build-plugins.yml`; `scripts/build-wasm.sh` replaces `-sSTRICT` with `-sINCOMING_MODULE_JS_API=wasmBinary,instantiateWasm,locateFile`.
- Build-line stamp format is `v1.0.0-beta  build <N> (<sha>)` (first diagnostic line: `TOYS v1.0.0-beta  build <N> (<sha>)`); plain source builds default to `TOYS_VERSION_STR="${PROJECT_VERSION}"`, `TOYS_BUILD_NUMBER="local"`, `TOYS_GIT_HASH="dev"`, `TOYS_REPORT_SERVER=""`, `TOYS_AUTO_CRASH_REPORT=0`, while beta CI passes `TOYS_VERSION_STR="1.0.0-beta"`, `TOYS_BUILD_NUMBER="$GITHUB_RUN_NUMBER"`, `TOYS_GIT_HASH="<7-char sha>"`, `TOYS_REPORT_SERVER="https://toys.simonlowes.cloud"`, `TOYS_AUTO_CRASH_REPORT=1`.
- Secret hygiene: **never** print, echo, log, commit, or embed in binaries `$DOKPLOY_X_API_KEY_TOYS`, `$CLOUDFLARE_API_TOKEN_TOYS`, `RESEND_API_KEY`, `REPORT_TO`, or any `$DOKPLOY_*`/`$VPS_*`/`$HOSTINGER_*` values; copy `REPORT_TO`, `RESEND_API_KEY`, and `REPORT_FROM` (`"TOYS reports <verified-addr>"`) in memory server-to-server from Drenched's `report-relay` (`70_o4GA9GqineZalEXk8Z`) via Dokploy API.
- Hardware aesthetic (`web/styles/tokens.css`: `#121315`, `#212327`, `#ece6d8`, `#d48c38`, `#d95d39`): strictly zero purple-on-dark, zero neon borders, calm British-English copy matching Simon's Keel page and email template.
- Modern Web Guidance compliance: `<dialog closedby="any">` opened with `showModal()` plus `!('closedBy' in HTMLDialogElement.prototype)` backdrop-click fallback; visible `<label for>` above form inputs with `:user-invalid` validation (validate on `blur`/`submit`, clear on `input`, `autocomplete="email" autocorrect="off" autocapitalize="none" spellcheck="false"` on reply-to input); explicit `width="1920" height="1080" controls preload="metadata" playsinline` on `<video>` (eager on the visitor's promoted OS video, `loading="lazy"` on the two below-the-fold OS videos).

## Review Focus

1. **Pre-start UI edits lost on first `Start Audio`:** Modifying Single Toy knobs/presets or Rack slots/BPM before clicking `#btn-play` only mutates `mainWasm` while `this.worklet` is `null`; once the worklet posts `{ type: 'ready' }`, playback must render those pre-start edits rather than factory defaults (pinned in **Task 1** `scripts/verify-web-audio.mjs`).
2. **`Reply-To` header injection or noisy browser errors starving native DAW crash reports:** `replyTo` containing CRLF, angle brackets, or multiple addresses (`"a@b.co\r\nBcc:x@y.co"`, `"a@b.co, c@d.co"`) must be scrubbed to `""` without dropping the report, and exhausting the `50 / day` `source: "web"` cap must return `503 {"error":"busy"}` to web clients while still allowing `source: "native"` reports under their separate `200 / day` cap (pinned in **Task 2** `server/reports/reports.test.mjs`).
3. **OS home-directory username leak in `details` or simultaneous multi-plugin double-send of offline crash files:** `scrubHomePath()` must replace Unix/macOS/Windows home prefixes with `~/`, and concurrent `claimPending()` calls across multiple TOYS plugins loaded in the same DAW session must atomically rename `crash-<epoch>.json` → `crash-<epoch>.sending` so only one instance posts it, restoring `.json` on non-`200` HTTP status (pinned in **Task 4** `tests/test_telemetry.cpp`).
4. **Unescaped quotes/backslashes/control bytes in preset names or host paths corrupting static `crash-<epoch>.json`:** The zero-allocation `formatCrashJson()` used inside the signal/VEH crash handler must produce valid RFC 8259 JSON accepted by `juce::JSON::parse` and `details.startsWith("TOYS ")` even when inputs contain `"`, `\`, `\r`, `\n`, `\t`, and `0x01..0x1f` bytes (pinned in **Task 4** `tests/test_telemetry.cpp`).
5. **macOS `postinstall` overwriting Developer ID signatures or public files leaking `/b/t9k4m/`:** `packaging/macos/build-pkg.sh` `postinstall` must skip ad-hoc `codesign --force --deep --sign -` when `codesign -dv` shows an `Authority=` line, and container/repo verification must fail if `web/index.html`, `web/src/*`, or `README.md` mentions `/b/t9k4m` or if `/b/t9k4m/files/` exposes a directory listing (pinned in **Task 7** `scripts/test-packaging-configs.sh` & **Task 8** `scripts/check-container.sh`).

## File Structure

- **Phase 1 — Web Studio Audio, Meters & UX Fix:**
  - Modify: `scripts/build-wasm.sh`, `web/src/worklet-processor.js`, `web/src/audio-engine.js`, `web/src/main.js`, `web/styles/studio.css`, `README.md`
  - Create: `scripts/verify-web-audio.mjs`
- **Phase 2 — Report Relay, JUCE Build Line, One-Click `Report` & Silent Crash Delivery:**
  - Create: `server/reports/reports.mjs`, `server/reports/relay.mjs`, `server/reports/Dockerfile`, `server/reports/reports.test.mjs`, `scripts/deploy-report-relay.py`
  - Modify: `plugins/cmake/ToysJucePrecompiled.cmake`, `CMakeLists.txt`, `plugins/shared/ToysPluginProcessor.{h,cpp}`, `plugins/shared/ToysPluginEditor.{h,cpp}`, `plugins/shared/ToyBoxRackEditor.{h,cpp}`
  - Create: `plugins/shared/ToysBuildInfo.h`, `plugins/shared/ToysCrashReports.{h,cpp}`, `plugins/shared/ToysReportSender.{h,cpp}`, `plugins/shared/ToysReportOverlay.h`, `tests/test_telemetry.cpp`
  - Create: `web/src/telemetry.js`; Modify: `web/index.html`, `web/src/main.js`, `web/styles/studio.css`, `scripts/check-container.sh`, `scripts/verify-web-audio.mjs`
- **Phase 3 — GUI Installers, Narrated Walkthrough MP4s, Unlisted `/b/t9k4m/` & Dokploy Volume:**
  - Create: `packaging/user-guide.html`, `packaging/third-party-licences.txt`, `packaging/read-first.txt`, `packaging/macos/{build-pkg.sh,distribution.xml,welcome.txt,conclusion.txt}`, `packaging/windows/Toys.iss`, `docs/beta-email-template.txt`, `scripts/test-packaging-configs.sh`
  - Create: `scripts/build-walkthrough-videos.py`, `web/beta/videos/install-{macos,windows,linux}.mp4`, `web/beta/{index.html,beta.css,beta.js,release-manifest.json}`
  - Modify: `Dockerfile`, `deploy/nginx.conf`, `README.md`, `scripts/check-container.sh`, `.github/workflows/build-plugins.yml`
  - Create: `scripts/sync-beta-volume.py`

---

### Task 1: Fix Emscripten `AudioWorklet` Wasm Instantiation, Pre-Start UI State Sync & Deploy Live Web Studio

**Files:**
- Modify: `scripts/build-wasm.sh:45-56`
- Modify: `web/src/worklet-processor.js:19-44`
- Modify: `web/src/audio-engine.js:25-68,117-167,225-275`
- Modify: `web/src/main.js:248-252,1679-1718,1904-1926`
- Modify: `web/styles/studio.css`
- Modify: `README.md:144`
- Create/Test: `scripts/verify-web-audio.mjs`

**Interfaces:**
- Consumes: `web/src/wasm/toys_dsp.{js,wasm}` exported symbols (`_toys_init`, `_toys_rack_process`, `_toys_single_process`, `_toys_get_meters`, `_toys_rack_set_state_json`, `_toys_single_select`, `_toys_single_set_param`).
- Produces:
  - `ToysAudioEngine.onEngineReady: (() => void) | null` (invoked synchronously before playback unmutes whenever `AudioWorklet`, Blob `AudioWorklet`, or `ScriptProcessorNode` fallback becomes ready).
  - `ToysAudioEngine.ensureStarted(): Promise<void>` (awaits `{ type: 'ready' }` with `2500 ms` timeout before falling back to `setupScriptProcessorFallback()`).
  - `ToysAudioEngine.hasFatalError: boolean` (blocks `"Playing ..."` status line from overwriting an active Wasm error toast; cleared on explicit `stop()` or next successful `ensureStarted()`).
  - Read-only `window.__toysDebug` getter returning `{ engineTier, sampleRate, playing, modeSingle, selectedToyId, lastMeters, hasFatalError, statusText }` for automated verification.

- [ ] **Step 1: Write `scripts/verify-web-audio.mjs` (Playwright/Chromium verification)**
  - Resolve `playwright-core` (or `playwright`) via `createRequire` supporting `NODE_PATH=/tmp/pw/node_modules` (keeping `package.json` out of the repo). Launch `process.env.CHROME_PATH || '/usr/bin/google-chrome'` (when present) with `--headless`, `--no-sandbox`, `--autoplay-policy=no-user-gesture-required`, and `--use-fake-device-for-media-stream`.
  - Accepts target URL via `process.argv[2] || 'http://127.0.0.1:8788'`.
  - Fails on any `console.error`, `pageerror`, or `#audio-status.is-error` text containing `Wasm error`.
  - Asserts `#btn-play` click starts audio, `window.__toysDebug.engineTier` is `'AudioWorklet'` or `'Blob AudioWorklet'` (not `'none'`), `lastMeters` has `inPeak > 0.05` and `outPeak > 0.05`, and `#master-vu-pair` / `#transport-out-leds` DOM shows non-zero needle transform delta and lit LED count `> 0`.
  - **Review Focus #1 check:** Reloads fresh page *without* starting audio, switches to **Single Toy Pedestal**, selects **Guillotine**, sets `drive = 9.0` and `punish = ON` before clicking `#btn-play`, starts audio, verifies `window.__toysDebug.modeSingle === true`, `selectedToyId` matches Guillotine, and output peak/RMS or `grDb` differs measurably (`> 0.02` delta) from clicking bypass/default (`drive = 0`, `punish = OFF`).
  - Asserts switching `#source-select` after initial audio unlock keeps audio playing seamlessly without needing another Start click, and `#btn-play` exposes `aria-pressed="true"` + `.is-running` while active.

- [ ] **Step 2: Run `scripts/verify-web-audio.mjs` against current container to confirm failure**
  - Run: `docker build -t toys-web:before . && docker run -d --rm -p 127.0.0.1:8788:80 --name toys-web-before toys-web:before && node scripts/verify-web-audio.mjs http://127.0.0.1:8788; docker stop toys-web-before`
  - Expected: FAIL (`Wasm error` / `inPeak === 0` / `outPeak === 0`, confirming current `-sSTRICT` bug).

- [ ] **Step 3: Fix Emscripten link flags in `scripts/build-wasm.sh`**
  - Replace `-sSTRICT` on line 48 with `-sINCOMING_MODULE_JS_API=wasmBinary,instantiateWasm,locateFile`, keeping `-sEXPORT_ES6`, `-sENVIRONMENT=web,worker`, `-sALLOW_MEMORY_GROWTH`, `-sSTACK_SIZE=1MB`, `EXPORTED_FUNCTIONS`, and `EXPORTED_RUNTIME_METHODS`.
  - Update `README.md:144` text from `(-sSTRICT, -sEXPORT_ES6)` to `(-sINCOMING_MODULE_JS_API, -sEXPORT_ES6)`.

- [ ] **Step 4: Fix `web/src/worklet-processor.js` explicit `instantiateWasm` & export check**
  - Validate `wasmBytes instanceof ArrayBuffer && wasmBytes.byteLength > 0` before calling `initToysWasm`.
  - Pass both `wasmBinary: wasmBytes` and `instantiateWasm: (imports, successCallback) => { WebAssembly.instantiate(wasmBytes, imports).then(({ instance }) => successCallback(instance)).catch((err) => this.port.postMessage({ type: 'error', error: String(err) })); return {}; }`.
  - Validate `typeof mod._toys_init === 'function' && typeof mod._toys_rack_process === 'function' && typeof mod._toys_single_process === 'function'` before allocating pointers and setting `this.ready = true`.

- [ ] **Step 5: Update `web/src/audio-engine.js` handshake, fallback, error guard & sample rate**
  - Add `this.onEngineReady = null`, `this.hasFatalError = false`, `this.audioUnlocked = false`.
  - `wireWorkletNode()` returns a `Promise` resolving on `{ type: 'ready' }` or rejecting on `{ type: 'error' }` or `2500 ms` timeout; on rejection, disconnect and null `this.worklet` so `ensureStarted()` drops cleanly to `setupScriptProcessorFallback()`.
  - Report actual `this.ctx.sampleRate` (formatted e.g. `48 kHz` or `44.1 kHz`) in the ready status message instead of hardcoded `48 kHz`.
  - Invoke `this.onEngineReady?.()` right after worklet ready or `setupScriptProcessorFallback()` completes, before `start()` creates/starts the source node.
  - Set `this.hasFatalError = true` whenever `onStatus(msg, true)` is triggered for a Wasm/engine failure, and skip the `"Playing ..."` status overwrite when `this.hasFatalError` is true.

- [ ] **Step 6: Sync full pre-start UI state & polish transport UX in `web/src/main.js` and `web/styles/studio.css`**
  - Register `engine.onEngineReady = () => { engine.send({ type: 'bpm', bpm: getCurrentBpm() }); engine.send({ type: 'rackSetState', json: JSON.stringify(rackState) }); engine.send({ type: 'singleSelect', toyId: selectedToyId }); singleParams.forEach((v, i) => engine.send({ type: 'singleParam', paramIdx: i, val: v })); engine.send({ type: 'mode', single: modeSingle }); };`
  - Guard `setStatus()` from overwriting an active fatal error with non-error playback text until cleared by `stop()` or next ready engine.
  - Toggle `.is-running` on `#btn-play` matching `aria-pressed="true"` with warm brass/vermilion indicator style in `web/styles/studio.css`.
  - In `sourceSelect` `change` listener: if `engine.audioUnlocked || engine.playing`, call `engine.start(sourceSelect.value)` and update `#btn-play` to running state.
  - Track `lastMeters` inside `engine.onMeters` and expose read-only `Object.defineProperty(window, '__toysDebug', { get: () => ({ ... }) })`.

- [ ] **Step 7: Build Docker image and verify locally with `check-container.sh` + `verify-web-audio.mjs`**
  - Run: `docker build -t toys-web:fix . && docker run -d --rm -p 127.0.0.1:8788:80 --name toys-web-fix toys-web:fix && bash scripts/check-container.sh http://127.0.0.1:8788 && node scripts/verify-web-audio.mjs http://127.0.0.1:8788; docker stop toys-web-fix`
  - Expected: All 15 `check-container.sh` checks `ok` and `verify-web-audio.mjs` exits `0` with `inPeak > 0.05`, `outPeak > 0.05`, moving meters, and pre-start Guillotine delta verified.

- [ ] **Step 8: Commit Phase 1 locally**
  - Commit: `git add scripts/build-wasm.sh web/src/worklet-processor.js web/src/audio-engine.js web/src/main.js web/styles/studio.css README.md scripts/verify-web-audio.mjs && git commit -m "fix(web): restore Emscripten AudioWorklet Wasm DSP, pre-start sync & VU metering"`

- [ ] **Step 9: [Controller Post-Review Gate] Push/merge Phase 1 to `main`, deploy live & verify**
  - Executed by the controller only after Task 1's independent review comes back clean.
  - Push `feat/beta-onboarding`, open and merge Phase 1 PR to `main`, trigger Dokploy `POST /api/application.deploy` for `dFO7uYIkFQX4IUoSuXZCX` using `$DOKPLOY_X_API_KEY_TOYS`, and wait for deployment status `done`.
  - Run: `bash scripts/check-container.sh https://toys.simonlowes.cloud && NODE_PATH=/tmp/pw/node_modules node scripts/verify-web-audio.mjs https://toys.simonlowes.cloud`
  - Expected: Live site passes both checks cleanly.

---

### Task 2: Build Zero-Dependency `report-relay` Service (`server/reports/`)

**Files:**
- Create: `server/reports/reports.mjs`
- Create: `server/reports/relay.mjs`
- Create: `server/reports/Dockerfile`
- Test: `server/reports/reports.test.mjs`

**Interfaces:**
- Consumes: Environment variables `REPORT_TO`, `REPORT_FROM`, `RESEND_API_KEY`, `PORT` (default `8080`), `ALLOWED_ORIGIN` (default `https://toys.simonlowes.cloud`).
- Produces:
  - `LIMITS`: `{ body: 98304, description: 8000, details: 16000, crash: 48000, steps: 4000, replyTo: 254 }`.
  - `readReport(body: unknown): { kind: 'bug'|'crash', source: 'native'|'web', description: string, details: string, crash: string, steps: string, replyTo: string } | null`.
  - `reportEmail(report, { received?: Date }): { subject: string, text: string }`.
  - `reportLimiter({ perAddress = 6, perAddressWindowMs = 600000, perDayNative = 200, perDayWeb = 50, now = () => Date.now() })` returning `allow(address, source)` with `.reason` in `{ '', 'address', 'day' }`.
  - `resendReportMailer({ apiKey, from, to, fetch })`.
  - `reportHandler({ send, allow, log })` returning `async (request, address) => Response`.
  - HTTP server routes in `relay.mjs`: `GET /health` (`200 {"ok":true}`), `OPTIONS /v1/report` (`204` with CORS headers for `ALLOWED_ORIGIN`), `POST /v1/report` (`200 {"ok":true}` or `400`/`405`/`413`/`429`/`502`/`503`, attaching `Access-Control-Allow-Origin: ALLOWED_ORIGIN` on all `/v1/report` responses).

- [ ] **Step 1: Write failing tests in `server/reports/reports.test.mjs`**
  - Use `node:test` + `node:assert/strict`.
  - Test valid `bug` and `crash` payloads starting with `TOYS ` return parsed report; non-`TOYS ` prefix, empty bug description, or empty crash payload return `null` (`400`).
  - Test control chars (`\u0000`, `\u001b`, `\r\n`) are stripped/normalized and `subject` starts with `TOYS bug:` or `TOYS crash:`.
  - **Review Focus #2 checks:**
    - `replyTo` values `"a@b.co\r\nBcc:x@y.co"`, `"a@b.co, c@d.co"`, `"<a@b.co>"` are scrubbed to `""` while the report is still accepted (`200`).
    - Sending `50` accepted `source: "web"` reports from distinct IPs causes the `51st` web report to return `503 {"error":"busy"}`, while a `source: "native"` report immediately after still returns `200 {"ok":true}` (up to `200` native/day).
  - Test per-address cap: `7th` report from the same IP/IPv6 `/64` within `10 min` returns `429 {"error":"too-many"}`.
  - Test payload `> 96 KiB` returns `413 {"error":"too-large"}`; `GET /v1/report` returns `405`.
  - Test `resendReportMailer` posts JSON `{ from, to: [to], subject, text, reply_to }` with `Authorization: Bearer <key>` using a stubbed `fetch`.

- [ ] **Step 2: Run tests to verify failure**
  - Run: `node --test server/reports/reports.test.mjs`
  - Expected: FAIL (`ERR_MODULE_NOT_FOUND` for `./reports.mjs`).

- [ ] **Step 3: Implement `server/reports/reports.mjs`, `server/reports/relay.mjs` & `server/reports/Dockerfile`**
  - `reports.mjs`: adapt Drenched's `/tmp/drenched_ref/reports.js` with `details.startsWith('TOYS ')`, `source` validation (`'web'` when `body.source === 'web'`, else `'native'`), separate `perDayNative = 200` and `perDayWeb = 50` day counters, plain-text `TOYS` email framing + untrusted-report footer note.
  - `relay.mjs`: Node `http.createServer` listening on `Number(process.env.PORT) || 8080`, normalizing `cf-connecting-ip` / `x-forwarded-for` (masking IPv6 to `/64`), handling `GET /health`, `OPTIONS /v1/report` (CORS headers for `ALLOWED_ORIGIN`, `POST, OPTIONS`, `Content-Type`), and `POST /v1/report` (exact path or `/`).
  - `Dockerfile`: `FROM node:22-alpine`, copy `reports.mjs` and `relay.mjs` to `/app`, run as non-root `USER node`, `EXPOSE 8080`, `CMD ["node", "relay.mjs"]`.

- [ ] **Step 4: Run tests and Docker smoke check**
  - Run: `node --test server/reports/reports.test.mjs`
  - Expected: All tests PASS.
  - Run: `docker build -t toys-relay:test server/reports && docker run -d --rm -p 127.0.0.1:8789:8080 --name toys-relay-test toys-relay:test && curl -sf http://127.0.0.1:8789/health && test "$(curl -s -o /dev/null -w '%{http_code}' http://127.0.0.1:8789/v1/report)" = "405"; docker stop toys-relay-test`
  - Expected: `{"ok":true}` and `405`.

- [ ] **Step 5: Commit**
  - Commit: `git add server/reports && git commit -m "feat(relay): add TOYS report-relay service with separate native/web budgets"`

---

### Task 3: Deploy & Verify `report-relay` on Dokploy (`https://toys.simonlowes.cloud/v1/report`)

**Files:**
- Create: `scripts/deploy-report-relay.py`

**Interfaces:**
- Consumes: `$DOKPLOY_X_API_KEY_TOYS`, existing Drenched relay `70_o4GA9GqineZalEXk8Z`, TOYS project `V_NcmppKyImA1nZnsVDWO` / env `EVZRRVz9LAxwbkondgtZz`, `server/reports/`.
- Produces: Live `report-relay` Dokploy application routed at `https://toys.simonlowes.cloud/v1/report` (port `8080`, `https: true`, `certificateType: "letsencrypt"`, `stripPath: false`).

- [ ] **Step 1: Write `scripts/deploy-report-relay.py` (strictly zero secret output, supports `--dry-run`)**
  - Reads `$DOKPLOY_X_API_KEY_TOYS` from env (fails loudly if unset; never prints env values).
  - Supports `--dry-run` (validates tarball packaging of `server/reports/`, `REPORT_FROM` display-name rewriting helper, and request shapes without calling Dokploy or printing secrets).
  - Fetches Drenched `application.one?applicationId=70_o4GA9GqineZalEXk8Z` in memory, parses `env` lines for `REPORT_TO`, `RESEND_API_KEY`, and `REPORT_FROM` (extracts bare `<addr>` from `REPORT_FROM` and rewrites display name to `TOYS reports <addr>`).
  - Checks if `report-relay` already exists in project `V_NcmppKyImA1nZnsVDWO` / env `EVZRRVz9LAxwbkondgtZz`; if absent, calls `application.create` (`name: "report-relay"`).
  - Sets `sourceType: "drop"` + `buildType: "dockerfile"`, calls `application.saveEnvironment` with `PORT=8080`, `ALLOWED_ORIGIN=https://toys.simonlowes.cloud`, `REPORT_TO`, `REPORT_FROM`, and `RESEND_API_KEY`, ensures domain `{ host: "toys.simonlowes.cloud", path: "/v1/report", port: 8080, https: true, certificateType: "letsencrypt", stripPath: false, internalPath: "/" }`, uploads tarball via `application.dropDeployment` (or triggers `application.deploy`), and polls `deployment.all` until `done`.
  - Prints only non-secret status metadata (`applicationId`, `domain`, deployment status).

- [ ] **Step 2: Validate `--dry-run` & commit locally**
  - Run: `python3 -m py_compile scripts/deploy-report-relay.py && python3 scripts/deploy-report-relay.py --dry-run`
  - Expected: Exit `0`, zero secret values in output.
  - Commit: `git add scripts/deploy-report-relay.py && git commit -m "chore(deploy): add zero-leak Dokploy report-relay deploy script"`

- [ ] **Step 3: [Controller Post-Review Gate] Run `scripts/deploy-report-relay.py` and verify live endpoint without sending spam email**
  - Executed by the controller only after Task 3's independent review verifies secret hygiene.
  - Run: `python3 scripts/deploy-report-relay.py`
  - Verify:
    - `curl -s -o /dev/null -w '%{http_code}\n' -X OPTIONS -H 'Origin: https://toys.simonlowes.cloud' -H 'Access-Control-Request-Method: POST' https://toys.simonlowes.cloud/v1/report` → `204`
    - `curl -s -o /dev/null -w '%{http_code}\n' https://toys.simonlowes.cloud/v1/report` → `405`
    - `curl -s -o /dev/null -w '%{http_code}\n' -X POST -H 'Content-Type: application/json' -d '{}' https://toys.simonlowes.cloud/v1/report` → `400`

---

### Task 4: Native JUCE Build Metadata, `ToysCrashReports` & `ToysReportSender`

**Files:**
- Modify: `plugins/cmake/ToysJucePrecompiled.cmake:48-92,119-136`
- Modify: `CMakeLists.txt:56-65,121-131`
- Create: `plugins/shared/ToysBuildInfo.h`
- Create: `plugins/shared/ToysCrashReports.h`
- Create: `plugins/shared/ToysCrashReports.cpp`
- Create: `plugins/shared/ToysReportSender.h`
- Create: `plugins/shared/ToysReportSender.cpp`
- Create/Test: `tests/test_telemetry.cpp`

**Interfaces:**
- Consumes: CMake options/cache vars `TOYS_VERSION_STR` (default `${PROJECT_VERSION}`), `TOYS_BUILD_NUMBER` (default `"local"`), `TOYS_GIT_HASH` (default `"dev"`), `TOYS_REPORT_SERVER` (default `""`), `TOYS_AUTO_CRASH_REPORT` (default `0`).
- Produces:
  - `toys::buildInfo::version()`, `buildNumber()`, `gitHash()`, `reportServer()`, `autoCrashReportEnabled()`, `buildLine()` (`"v1.0.0-beta  build 112 (abc1234)"` or `"v1.0.0  local (dev)"`), `diagnosticHeader()` (`"TOYS " + buildLine()`).
  - `toys::crashReports`:
    - `juce::File defaultFolder();` (macOS `~/Library/Application Support/Toys/CrashReports`, Windows `%APPDATA%\Toys\CrashReports`, Linux `~/.local/share/Toys/CrashReports`).
    - `juce::String scrubHomePath(const juce::String& path);`
    - `size_t formatCrashJson(char* out, size_t cap, const char* details, const char* steps, const char* crashText);` (zero heap allocation, strict RFC 8259 escaping).
    - `void install(const juce::File& folder, const juce::String& about);`
    - `void updateStateSnapshot(const juce::String& snapshot);` (lock-free double-buffered static slot).
    - `void step(const juce::String& what);` (16-entry ring buffer, timestamped, never called on audio thread).
    - `juce::String recentSteps();`
    - `std::optional<PendingCrash> claimPending(const juce::File& folder);` (atomic rename `crash-*.json` → `crash-*.sending`, returns `{ sendingFile, txtFile, jsonText }`).
    - `void completeClaim(const PendingCrash& claim, bool delivered);` (deletes `.sending` + `.txt` on `true`, renames `.sending` back to `.json` on `false`).
    - `bool isInstalled();`
  - `toys::ReportSender` (`juce::ChangeBroadcaster`, plus `using ToysReportSender = ReportSender;` alias in `namespace toys` and `namespace toys::plugin`):
    - `using Post = std::function<int(const juce::String& json)>;`
    - `static Post system();` (`juce::WebInputStream` POST to `TOYS_REPORT_SERVER "/v1/report"`, `8 s` timeout, returns HTTP status or `0`).
    - `static juce::String server();`
    - `void send(const juce::var& report, std::function<void(int httpStatus)> onFinished = {});`
    - `void sendRawJson(const juce::String& json, std::function<void(int httpStatus)> onFinished = {});`
    - `void reset();` / `juce::String state() const;` / `juce::String message() const;` / `static juce::String messageFor(int httpStatus);`

- [ ] **Step 1: Write failing unit tests in `tests/test_telemetry.cpp`**
  - Register `toys_test_telemetry` CTest executable in `CMakeLists.txt` (linking `toys_juce_shared` or compiling `ToysCrashReports.cpp` + `ToysReportSender.cpp` + `juce_core`/`juce_events`, enabled when `TOYS_BUILD_TESTS` and `TOYS_BUILD_PLUGINS` are ON).
  - Test `toys::buildInfo::buildLine()` and `diagnosticHeader().startsWith("TOYS ")`.
  - **Review Focus #3 checks:**
    - `scrubHomePath("/Users/alice/Music/Project.als")` → `"~/Music/Project.als"`, `"/home/bob/proj"` → `"~/proj"`, `"C:\\Users\\eve\\song.rpp"` → `"~/song.rpp"` (replacing current user home plus generic `/Users/<name>/`, `/home/<name>/`, `C:\Users\<name>\` prefixes).
    - `claimPending(tempDir)` renames `crash-100.json` to `crash-100.sending`; a second immediate `claimPending(tempDir)` returns `std::nullopt` (no double-send across simultaneous plugin instances); `completeClaim(claim, false)` restores `crash-100.json`; `completeClaim(claim, true)` deletes both `.sending` and matching `.txt`.
  - **Review Focus #4 check:**
    - `formatCrashJson()` with quotes `"`, backslashes `\`, `\r`, `\n`, `\t`, and control bytes `\x01`..`\x1f` inside `details`, `steps`, and `crashText` produces valid JSON parsed cleanly by `juce::JSON::parse`, with `kind == "crash"`, `source == "native"`, and `details` starting with `"TOYS "`.
  - Test `ReportSender::send()` with stubbed `Post` transitions `idle → sending → sent` on `200` and `idle → sending → failed` on `503`/`0` (returning friendly retry/copy message from `messageFor()`).

- [ ] **Step 2: Configure CMake & run `ctest -R Telemetry` to verify failure**
  - Run: `bash scripts/fetch-deps.sh && cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build --target toys_test_telemetry -j4 && ctest --test-dir build -R Telemetry --output-on-failure` (if `third_party/JUCE` is already present, omit `fetch-deps.sh`).
  - Expected: FAIL (`ToysBuildInfo.h` / `ToysCrashReports.h` missing).

- [ ] **Step 3: Update `plugins/cmake/ToysJucePrecompiled.cmake` & `CMakeLists.txt`**
  - Change `JUCE_USE_CURL=0` → `JUCE_USE_CURL=1` (keep `JUCE_WEB_BROWSER=0`).
  - Set `COMPANY_WEBSITE "https://toys.simonlowes.cloud"` and `COMPANY_EMAIL ""` (remove `toys@example.com`).
  - Define cache vars `TOYS_VERSION_STR`, `TOYS_BUILD_NUMBER`, `TOYS_GIT_HASH`, `TOYS_REPORT_SERVER`, `TOYS_AUTO_CRASH_REPORT` with safe public-source defaults (`TOYS_REPORT_SERVER=""`, `TOYS_AUTO_CRASH_REPORT=0`) and add them as `target_compile_definitions(toys_juce_shared PUBLIC ...)`.
  - Add `ToysCrashReports.cpp` and `ToysReportSender.cpp` to `toys_juce_shared` sources.

- [ ] **Step 4: Implement `ToysBuildInfo.h`, `ToysCrashReports.{h,cpp}`, and `ToysReportSender.{h,cpp}`**
  - Adapt Drenched's `/tmp/drenched_ref/CrashReports.{h,cpp}` and `ReportSender.{h,cpp}` into namespace `toys`:
    - POSIX signal handler (`SIGSEGV`, `SIGBUS`, `SIGILL`, `SIGFPE`, `SIGABRT`, `SA_SIGINFO | SA_ONSTACK`, `dlopen(..., RTLD_NOLOAD | RTLD_NODELETE)`, pre-captured `moduleRanges` via `dl_iterate_phdr` / `_dyld_get_image_header`) writes `crash-<epoch>.txt` + `crash-<epoch>.json` via `formatCrashJson()` and, when `TOYS_AUTO_CRASH_REPORT == 1` and `TOYS_REPORT_SERVER[0] != '\0'`, runs double-`fork()` + `execv("/bin/sh", ...)` calling `/usr/bin/curl -fsS --max-time 8 -H 'Content-Type: application/json' --data-binary @<json> <server>/v1/report && rm -f <json> <txt>` (chaining back to previous handler afterwards).
    - Windows VEH + `SIGABRT` handler uses `CreateProcessW` with `CREATE_NO_WINDOW | DETACHED_PROCESS` running `cmd.exe /c curl.exe ... && del /q ...`.
    - `updateStateSnapshot()` uses a lock-free double-buffer (`std::atomic<int>` active index) of fixed `char[12288]` (`12 KiB`) arrays, and the crash handler formats JSON into a fixed `char[65536]` (`64 KiB`) static buffer so full 8-slot `ToyBoxRack` JSON never truncates and no locks or heap allocations occur.

- [ ] **Step 5: Run `ctest` to verify `tests/test_telemetry.cpp` passes**
  - Run: `cmake --build build --target toys_test_telemetry -j4 && ctest --test-dir build -R Telemetry --output-on-failure`
  - Expected: PASS.

- [ ] **Step 6: Commit**
  - Commit: `git add CMakeLists.txt plugins/cmake/ToysJucePrecompiled.cmake plugins/shared/ToysBuildInfo.h plugins/shared/ToysCrashReports.h plugins/shared/ToysCrashReports.cpp plugins/shared/ToysReportSender.h plugins/shared/ToysReportSender.cpp tests/test_telemetry.cpp && git commit -m "feat(plugins): add build metadata, crash handler & report sender"`

---

### Task 5: Native `ToysReportOverlay`, Header `Report` Button, Build-Line Stamp & Startup Offline Crash Drain

**Files:**
- Create: `plugins/shared/ToysReportOverlay.h`
- Modify: `plugins/shared/ToysPluginProcessor.h`
- Modify: `plugins/shared/ToysPluginProcessor.cpp`
- Modify: `plugins/shared/ToysPluginEditor.h`
- Modify: `plugins/shared/ToysPluginEditor.cpp:370-414,458-478`
- Modify: `plugins/shared/ToyBoxRackEditor.h`
- Modify: `plugins/shared/ToyBoxRackEditor.cpp:870-945`
- Modify: `tests/test_telemetry.cpp`

**Interfaces:**
- Consumes: `toys::buildInfo`, `toys::crashReports`, `toys::ReportSender` (Task 4).
- Produces:
  - `ToysPluginProcessor::buildDiagnosticDetails() const -> juce::String` (includes `TOYS` header line, plugin name/slug/code, wrapper format, host/DAW description with scrubbed path, OS/CPU/arch/cores/RAM, sample rate/block size/bus/sidechain/bypass/PDC latency, active preset + serialized param or `ToyBoxRack` JSON state).
  - `ToysPluginProcessor::recordStep(const juce::String& what)` and `drainPendingCrashReports()` (one-shot async message-thread drain when `autoCrashReportEnabled()` and `ReportSender::server()` is non-empty).
  - `ToysReportOverlay` modal component styled in `#121315`/`#212327`/`#ece6d8`/`#d48c38`/`#d95d39` with description `TextEditor`, optional `Reply-To` `TextEditor`, privacy disclosure noting `~/` scrubbing and automatic diagnostics, **Send**, **Copy Diagnostics**, and **Close**.

- [ ] **Step 1: Extend `tests/test_telemetry.cpp` with `buildDiagnosticDetails()` assertions**
  - Instantiate a `ToysPluginProcessor(ToyId::Guillotine)` and assert `buildDiagnosticDetails()` starts with `"TOYS "`, contains `"Guillotine"`, `"TyGu"`, `"Sample rate:"`, `"Block size:"`, `"Preset:"`, and contains no raw un-scrubbed `/home/` or `/Users/` path.

- [ ] **Step 2: Run `toys_test_telemetry` to verify failure**
  - Expected: FAIL (`buildDiagnosticDetails` not defined).

- [ ] **Step 3: Implement `buildDiagnosticDetails()`, breadcrumb hooks, `updateStateSnapshot()`, and async crash drain in `ToysPluginProcessor.{h,cpp}`**
  - Install `crashReports::install(defaultFolder(), headerAbout)` once in constructor when `autoCrashReportEnabled()` is true, record steps on construct, `prepareToPlay`, `loadPresetByIndex`, `setStateInformation`, `saveUserPreset`, `loadUserPreset` (never inside `processInternal`).
  - Update `crashReports::updateStateSnapshot(buildDiagnosticDetails())` whenever state/audio config changes on message thread.
  - Schedule `juce::MessageManager::callAsync` in constructor (guarded by `juce::Component::SafePointer` / `std::shared_ptr<std::atomic<bool>>` alive flag) to loop `claimPending(defaultFolder())` and POST via `ToysReportSender::sendRawJson`, calling `completeClaim(claim, status == 200)`.

- [ ] **Step 4: Create `plugins/shared/ToysReportOverlay.h` and wire `Report` button + bottom-right build line in `ToysPluginEditor.{h,cpp}` and `ToyBoxRackEditor.{h,cpp}`**
  - Add compact `juce::TextButton reportBtn_{"Report"}` (`52 px` wide) in the header bar of both editors (ensuring zero overlap at `720 px` and `820 px` minimum widths).
  - In `paint()` of both editors inside `hintBarRect_`, trim left hover-help text with `.withTrimmedRight(180)` and draw `toys::buildInfo::buildLine()` right-aligned in muted monospace `#8A8376` (`9.5 px`).
  - Record editor open/close and slot add/remove/reorder breadcrumbs via `processor_.recordStep(...)`.
  - When `ReportSender::server()` is empty (plain source builds), disable network POST cleanly with a note in `ToysReportOverlay` and keep **Copy Diagnostics** working.

- [ ] **Step 5: Build all 23 plugins + run `ctest` and `toys_validate_plugins`**
  - Run: `cmake --build build --config Release --parallel 4 && ctest --test-dir build -C Release --output-on-failure && ./build/toys_validate_plugins build`
  - Expected: All DSP + telemetry tests PASS and `46/46` binaries OK.

- [ ] **Step 6: Commit**
  - Commit: `git add plugins/shared/ToysReportOverlay.h plugins/shared/ToysPluginProcessor.h plugins/shared/ToysPluginProcessor.cpp plugins/shared/ToysPluginEditor.h plugins/shared/ToysPluginEditor.cpp plugins/shared/ToyBoxRackEditor.h plugins/shared/ToyBoxRackEditor.cpp tests/test_telemetry.cpp && git commit -m "feat(plugins): add Report overlay, build-line stamp & offline crash drain"`

---

### Task 6: Web Studio `Report / Feedback` Dialog & Browser Auto-Crash Telemetry (`web/src/telemetry.js`)

**Files:**
- Create: `web/src/telemetry.js`
- Modify: `web/index.html:30-35,235-244`
- Modify: `web/src/main.js`
- Modify: `web/styles/studio.css`
- Modify: `scripts/check-container.sh`
- Modify: `scripts/verify-web-audio.mjs`

**Interfaces:**
- Consumes: `POST /v1/report` (same origin on `https://toys.simonlowes.cloud`).
- Produces: `createWebTelemetry({ surface: 'studio' | 'beta', version: string, getContext: () => object, endpoint?: string })` returning `{ step(what: string): void, buildDetails(): string, sendBug({ description, replyTo }): Promise<{ ok: boolean, status: number }>, sendAutoCrash(kindLabel: string, err: unknown): Promise<void>, wireDialog(dialogEl, triggerEl): void, installErrorHooks(): void }`.

- [ ] **Step 1: Extend `scripts/verify-web-audio.mjs` and `scripts/check-container.sh`**
  - `check-container.sh`: add `expect 200 application/javascript /src/telemetry.js`.
  - `verify-web-audio.mjs`: intercept `**/v1/report` with Playwright `page.route()` (returning `200 {"ok":true}` without hitting Resend); click `#btn-report-modal`, verify `#dialog-report` opens, test invalid `replyTo` blur/submit feedback, fill valid description + submit, assert captured POST body has `kind: "bug"`, `source: "web"`, `details` starting with `"TOYS Web Studio "`, active stem/BPM/Rack or Single Toy JSON.

- [ ] **Step 2: Run `scripts/verify-web-audio.mjs` to verify failure**
  - Expected: FAIL (`#btn-report-modal` missing).

- [ ] **Step 3: Implement `web/src/telemetry.js` & wire `<dialog id="dialog-report" closedby="any">` in `web/index.html`, `web/src/main.js`, and `web/styles/studio.css`**
  - Follow Modern Web Guidance:
    - `<form id="report-form" method="POST" action="/v1/report" novalidate>` inside `<dialog id="dialog-report" closedby="any" aria-labelledby="dialog-report-title">`.
    - Visible stacked `<label for="report-desc">` above `<textarea id="report-desc" name="description" required>` and `<label for="report-reply">` above `<input id="report-reply" name="replyTo" type="email" autocomplete="email" autocorrect="off" autocapitalize="none" spellcheck="false">`, `:user-invalid` styling, validate on `blur`/`submit`, clear on `input`, move focus to first invalid field on failed submit.
    - **Copy Diagnostics** button updating a sibling `<span class="copy-status" role="status"></span>` (with `\u00A0` repeat-announcement fix and `document.execCommand('copy')` fallback).
    - Light-dismiss backdrop fallback already present in `web/src/main.js` — ensure `#dialog-report` is included in the `close` reset loop.
  - `installErrorHooks()` registers `window.addEventListener('error', ...)` and `window.addEventListener('unhandledrejection', ...)`, deduped by error signature, capped at `2` auto-reports per page session, sending `kind: "crash"`, `source: "web"`. Also hook `audio-engine.js` Wasm error callback into `telemetry.sendAutoCrash('AudioWorklet Wasm error', err)`.
  - Zero mention of `/b/t9k4m/` anywhere in `web/index.html` or `web/src/*`.

- [ ] **Step 4: Build container and verify `check-container.sh` + `verify-web-audio.mjs`**
  - Run: `docker build -t toys-web:tel . && docker run -d --rm -p 127.0.0.1:8788:80 --name toys-web-tel toys-web:tel && bash scripts/check-container.sh http://127.0.0.1:8788 && node scripts/verify-web-audio.mjs http://127.0.0.1:8788; docker stop toys-web-tel`
  - Expected: All checks PASS.

- [ ] **Step 5: Commit**
  - Commit: `git add web/src/telemetry.js web/index.html web/src/main.js web/styles/studio.css scripts/check-container.sh scripts/verify-web-audio.mjs && git commit -m "feat(web): add Report dialog and auto-crash telemetry hooks"`

---

### Task 7: Cross-Platform GUI Installers, Offline Docs & Beta Email Template

**Files:**
- Create: `packaging/user-guide.html`
- Create: `packaging/third-party-licences.txt`
- Create: `packaging/read-first.txt`
- Create: `packaging/macos/build-pkg.sh`
- Create: `packaging/macos/distribution.xml`
- Create: `packaging/macos/welcome.txt`
- Create: `packaging/macos/conclusion.txt`
- Create: `packaging/windows/Toys.iss`
- Create: `docs/beta-email-template.txt`
- Create/Test: `scripts/test-packaging-configs.sh`

**Interfaces:**
- Consumes: `LICENSE`, `THIRD_PARTY_NOTICES.txt`, built 23 AU / 23 VST3 / 23 CLAP artifacts passed in by `.github/workflows/build-plugins.yml`.
- Produces:
  - `packaging/macos/build-pkg.sh <version> <build_number> <stage_dir> <out_dmg>`: builds `component` pkgs (AU, VST3, CLAP, Docs) + `productbuild --distribution packaging/macos/distribution.xml` + `hdiutil create -fs HFS+ -format UDZO`.
  - `packaging/windows/Toys.iss`: Inno Setup 6 script consuming `/DAppVersion=<ver> /DBuildNumber=<N> /DStageDir=<dir> /DOutDir=<dir>` and emitting `Setup.exe`.
  - Offline docs (`user-guide.html`, `third-party-licences.txt`, `read-first.txt`) and `docs/beta-email-template.txt`.

- [ ] **Step 1: Write failing config validation test `scripts/test-packaging-configs.sh`**
  - Validates `bash -n packaging/macos/build-pkg.sh` and `xmllint --noout packaging/macos/distribution.xml` (or Python `xml.etree.ElementTree`).
  - **Review Focus #5 check:** Extracts `postinstall` script from `packaging/macos/build-pkg.sh`, runs it against a mock `PATH` containing a stub `codesign` returning `Authority=Developer ID Application: Test`, and asserts it does **NOT** invoke `codesign --force --deep --sign -`; then runs with stub returning `Signature=adhoc` and asserts it **DOES** invoke ad-hoc signing.
  - Asserts `packaging/windows/Toys.iss` specifies `Compression=lzma2/max`, `SolidCompression=yes`, `PrivilegesRequired=admin`, `MinVersion=10.0`, `ArchitecturesAllowed=x64compatible`, `[InstallDelete]` entries for `{commoncf64}\VST3\Toys` and `{commoncf64}\CLAP\Toys`, and a valid GUID `AppId`.
  - Asserts `Ubuntu 24.04 or newer` appears in `packaging/read-first.txt`, `packaging/user-guide.html`, and `docs/beta-email-template.txt`.
  - Asserts `packaging/third-party-licences.txt` contains both `GNU AFFERO GENERAL PUBLIC LICENSE` and `Steinberg VST` notices, and `docs/beta-email-template.txt` contains `https://toys.simonlowes.cloud/b/t9k4m/`, macOS 15+ *Done → Privacy & Security → Open Anyway* + macOS 11–14 *Right-click → Open*, Windows *More info → Run anyway*, and `v1.0.0-beta`.

- [ ] **Step 2: Run `scripts/test-packaging-configs.sh` to verify failure**
  - Run: `bash scripts/test-packaging-configs.sh`
  - Expected: FAIL (files missing).

- [ ] **Step 3: Author `packaging/macos/*`, `packaging/windows/Toys.iss`, offline docs & `docs/beta-email-template.txt`**
  - `packaging/macos/build-pkg.sh`: `preinstall` removes old `/Library/Audio/Plug-Ins/VST3/Toys`, `/Library/Audio/Plug-Ins/CLAP/Toys`, and prior 23 `.component` bundles by name; `postinstall` runs `xattr -cr`, checks `codesign -dv --verbose=2 "$bundle" 2>&1 | grep -q '^Authority='` before falling back to `codesign --force --deep --sign -`, and runs `killall -9 AudioComponentRegistrar 2>/dev/null || true`; supports optional `APPLE_INSTALLER_IDENTITY` for future notarisation.
  - `packaging/windows/Toys.iss`: unique generated `AppId` UUID, `WizardStyle=modern`, installs 23 VST3 → `{commoncf64}\VST3\Toys\`, 23 CLAP → `{commoncf64}\CLAP\Toys\`, docs → `{autopf}\Toys\`, Start Menu shortcuts (`TOYS user guide`, `Third-party licences`, `Uninstall TOYS`).
  - `packaging/user-guide.html`: offline self-contained hardware-styled guide covering all 22 plugins + ToyBox Rack, presets (`.toyspreset`), sidechain, MIDI harmony (`AlterKid`), Web Studio Patch JSON, and the **Report** button / build line.
  - `packaging/third-party-licences.txt`: generated from `LICENSE` + `THIRD_PARTY_NOTICES.txt`.
  - `packaging/read-first.txt` & `docs/beta-email-template.txt`: calm British-English copy adapted from Keel's email/read-first template.

- [ ] **Step 4: Run `scripts/test-packaging-configs.sh` to verify pass**
  - Run: `bash scripts/test-packaging-configs.sh`
  - Expected: All checks PASS.

- [ ] **Step 5: Commit**
  - Commit: `git add packaging docs/beta-email-template.txt scripts/test-packaging-configs.sh && git commit -m "feat(packaging): add macOS pkg/dmg, Windows Inno Setup, offline docs & email template"`

---

### Task 8: Generate 3 Narrated 1080p Walkthrough MP4s & Build Unlisted `/b/t9k4m/` Beta Page + nginx Isolation

**Files:**
- Create: `scripts/build-walkthrough-videos.py`
- Create: `web/beta/videos/install-macos.mp4`
- Create: `web/beta/videos/install-windows.mp4`
- Create: `web/beta/videos/install-linux.mp4`
- Create: `web/beta/index.html`
- Create: `web/beta/beta.css`
- Create: `web/beta/beta.js`
- Create: `web/beta/release-manifest.json`
- Modify: `Dockerfile`
- Modify: `deploy/nginx.conf`
- Modify: `README.md:100-120`
- Modify: `scripts/check-container.sh`

**Interfaces:**
- Consumes: `web/styles/tokens.css` palette, `web/src/telemetry.js` (`createWebTelemetry`), `release-manifest.json` schema `{ version: "1.0.0-beta", build: number, sha: string, date: string, files: { macos: { name, sizeBytes }, windows: { name, sizeBytes }, linux: { name, sizeBytes } } }`.
- Produces: Three `1920x1080` H.264 `yuv420p` `+faststart` AAC stereo walkthrough MP4s (`60–110 s`, `< 5 MB` each) and unlisted beta portal at `/b/t9k4m/`.

- [ ] **Step 1: Install media tools in VM & write `scripts/build-walkthrough-videos.py`**
  - Run: `sudo apt-get update && sudo apt-get install -y ffmpeg` and install `pillow` + `edge-tts` (with `espeak-ng` fallback if offline) in a scratch venv.
  - Script renders hardware-styled (`#121315`, `#212327`, `#ece6d8`, `#d48c38`, `#d95d39`) 1080p slides with animated cursor highlights and British-English voiceover (`en-GB-RyanNeural` or `en-GB-ThomasNeural`):
    - `install-macos.mp4`: zip → `.dmg` → `.pkg` → macOS 15+ Sequoia (*Done → System Settings → Privacy & Security → Open Anyway*) & macOS 11–14 (*Right-click → Open → Open*) → *Customise* (AU / VST3 / CLAP / User guide) → Logic Pro (`Audio Units > Toys`, `Reset & Rescan Selection`) → outro showing **Report** button & build line.
    - `install-windows.mp4`: *Extract All* → `Setup.exe` → SmartScreen (*More info → Run anyway*) → UAC (*Yes*) → VST3/CLAP → *Install* → *Finish* & DAW rescan (+ Smart App Control note) → outro showing **Report** & build line.
    - `install-linux.mp4`: unzip in `~/Downloads` → unpack `Linux-x64.tar.gz` (**Ubuntu 24.04 or newer**) → `./install-linux.sh` (or copy to `~/.vst3/Toys/` and `~/.clap/Toys/`) → rescan DAW → outro showing `User guide.html`, **Report**, & build line.
  - Encodes with `-c:v libx264 -pix_fmt yuv420p -crf 26 -preset medium -movflags +faststart -c:a aac -b:a 96k -ar 44100`.

- [ ] **Step 2: Generate all 3 MP4s and verify with `ffprobe` + frame inspection**
  - Run: `python3 scripts/build-walkthrough-videos.py`
  - Verify each file with `ffprobe -v error -show_entries format=duration,size:stream=codec_name,pix_fmt,width,height -of json web/beta/videos/install-*.mp4`: `1920x1080`, `h264`, `yuv420p`, `aac`, `duration` in `55..120 s`, `size < 6 MB`. Extract 1 sample PNG per video and inspect visually with `view_file` to confirm crisp typography and hardware palette.

- [ ] **Step 3: Build `web/beta/{index.html,beta.css,beta.js,release-manifest.json}`**
  - Hero: `Private beta · build <N>`, **TOYS**, 22 processors + 8-slot **ToyBox Rack**, *"Please don't share this link."*
  - `<meta name="robots" content="noindex, nofollow">`
  - Browser preview card linking to `/` (*"Try right now in your browser (zero install)"*)
  - 3 download cards (`Mac · macOS 11+`, `Windows · 64-bit Win 10/11`, `Linux · 64-bit Ubuntu 24.04+`) populated from `release-manifest.json` (`sizeBytes` formatted in MB).
  - Unsigned-software reassurance callout, OS auto-detection promoting the visitor's card + `#mac`/`#win`/`#linux` numbered steps + `<video width="1920" height="1080" controls preload="metadata" playsinline>` (`loading="lazy"` on the two non-promoted videos per Modern Web Guidance).
  - TOYS-specific `#try` checklist and `#bugs` section wiring a **Send Feedback / Bug Report** button to `createWebTelemetry` (`surface: 'beta'`).

- [ ] **Step 4: Update `Dockerfile`, `deploy/nginx.conf`, `README.md:100-120`, and `scripts/check-container.sh`**
  - `Dockerfile`: `COPY web/beta /usr/share/nginx/html/b/t9k4m` and `mkdir -p /usr/share/nginx/html/b/t9k4m/files`.
  - `deploy/nginx.conf`:
    - `location = /b/t9k4m { return 301 /b/t9k4m/; }`
    - `location /b/t9k4m/ { add_header X-Robots-Tag "noindex, nofollow" always; add_header X-Content-Type-Options "nosniff" always; add_header Referrer-Policy "strict-origin-when-cross-origin" always; try_files $uri $uri/ =404; }`
    - `location /b/t9k4m/files/ { autoindex off; add_header X-Robots-Tag "noindex, nofollow" always; add_header X-Content-Type-Options "nosniff" always; try_files $uri =404; }`
  - `README.md:100-120`: describe building from source or tagged public GA releases without linking `/b/t9k4m/` or steering users toward beta zips.
  - **Review Focus #5 check in `scripts/check-container.sh`:** Assert `200 text/html /b/t9k4m/ 'Private beta'`, `X-Robots-Tag` contains `noindex, nofollow`, `301 /b/t9k4m`, `404` on `/beta/`, `404` or `403` (never `200` directory listing) on `/b/t9k4m/files/`, `200 video/mp4` on all 3 walkthrough MP4s, `200 application/json /b/t9k4m/release-manifest.json`, and `! grep -rn '/b/t9k4m' web/index.html web/src README.md`.

- [ ] **Step 5: Build Docker image and verify with `check-container.sh` + Playwright check of `/b/t9k4m/`**
  - Run: `docker build -t toys-web:beta . && docker run -d --rm -p 127.0.0.1:8788:80 --name toys-web-beta toys-web:beta && bash scripts/check-container.sh http://127.0.0.1:8788 && node scripts/verify-web-audio.mjs http://127.0.0.1:8788; docker stop toys-web-beta`
  - Expected: All checks PASS.

- [ ] **Step 6: Commit**
  - Commit: `git add scripts/build-walkthrough-videos.py web/beta Dockerfile deploy/nginx.conf README.md scripts/check-container.sh && git commit -m "feat(beta): add narrated walkthrough MP4s and unlisted /b/t9k4m/ portal"`

---

### Task 9: CI Installer Matrix, Separate Debug Symbols, `toys-beta-files` Dokploy Volume Sync & Live Verification

**Files:**
- Modify: `.github/workflows/build-plugins.yml`
- Create: `scripts/sync-beta-volume.py`

**Interfaces:**
- Consumes: `packaging/macos/build-pkg.sh`, `packaging/windows/Toys.iss`, `packaging/read-first.txt`, `packaging/user-guide.html`, `packaging/third-party-licences.txt`, `web/beta/videos/install-*.mp4`, `scripts/verify-web-audio.mjs`, `$DOKPLOY_X_API_KEY_TOYS`, `gh` CLI.
- Produces:
  - CI artifacts `Toys-1.0.0-beta-build-<N>-{macOS,Windows,Linux}.zip` + separate `Toys-Symbols-{macOS,Windows,Linux}-build-<N>` (90-day retention).
  - Persistent Dokploy volume `toys-beta-files` mounted at `/usr/share/nginx/html/b/t9k4m/files` on `dFO7uYIkFQX4IUoSuXZCX` holding latest 2 builds.
  - Updated `web/beta/release-manifest.json` deployed live.

- [ ] **Step 1: Update `.github/workflows/build-plugins.yml`**
  - Pin `mymindstorm/setup-emsdk@v14` to `version: "4.0.23"`.
  - Pass beta CMake defines on configure: `-DTOYS_VERSION_STR="1.0.0-beta" -DTOYS_BUILD_NUMBER="${{ github.run_number }}" -DTOYS_GIT_HASH="$(git rev-parse --short=7 HEAD)" -DTOYS_REPORT_SERVER="https://toys.simonlowes.cloud" -DTOYS_AUTO_CRASH_REPORT=1`, plus Windows `-DCMAKE_CXX_FLAGS_RELEASE="/MD /O2 /Ob2 /Zi /DNDEBUG" -DCMAKE_SHARED_LINKER_FLAGS_RELEASE="/DEBUG /OPT:REF /OPT:ICF"`.
  - Archive debug symbols **before stripping** into `symbols/` (`dsymutil` + `strip -x` + `lipo -archs` check + ad-hoc re-sign on macOS; `objcopy --only-keep-debug` + `strip --strip-unneeded` on Linux; collect `*.pdb` on Windows) and upload `Toys-Symbols-<os>-build-${{ github.run_number }}` with `retention-days: 90`.
  - Gate heavy installer packaging (`.dmg`/`.pkg` + `sudo installer -pkg ... -target /` smoke test asserting 23 AU + 23 VST3 + 23 CLAP + docs + `codesign --verify --strict`; Windows `ISCC.exe` + `/VERYSILENT` install/reinstall-with-stray-file/uninstall test; Linux `.tar.gz` + `install-linux.sh`) on `github.event_name != 'pull_request'` so PRs remain fast, bundling `Install TOYS - read first.txt` and `Install TOYS - video walkthrough.mp4` into the outer `.zip`s.
  - Add Playwright step in `build-wasm-studio` running `node scripts/verify-web-audio.mjs http://127.0.0.1:8788` against the built container.
  - Guard `publish-release` with `if: startsWith(github.ref, 'refs/tags/v') && !contains(github.ref, '-beta')`.

- [ ] **Step 2: Write `scripts/sync-beta-volume.py` & validate workflow YAML + script locally**
  - Uses `$DOKPLOY_X_API_KEY_TOYS` via Dokploy HTTPS API (no VPS SSH required):
    - Supports `--help` and `--dry-run` (validates pruning helper keeping latest 2 distinct build numbers and manifest JSON writer without calling Dokploy).
    - Ensures Dokploy volume mount `{ type: "volume", volumeName: "toys-beta-files", mountPath: "/usr/share/nginx/html/b/t9k4m/files", serviceType: "application", applicationId: "dFO7uYIkFQX4IUoSuXZCX" }` exists (creating via `mount.create` if absent).
    - Downloads the 3 CI outer `.zip` artifacts from the specified `gh run` ID into a temp dir, checks SHA-256 + byte sizes, uploads them into `toys-beta-files` via a short-lived Dokploy `drop` helper application (`beta-sync`, removed after sync) that copies the 3 `.zip`s into `/data`, prunes any `Toys-*-build-<old>-*.zip` beyond the **latest 2 distinct build numbers**, verifies exact filenames/sizes inside `/data`, and updates `web/beta/release-manifest.json` locally with `{ version, build, sha, date, files }`.
  - Validate locally: `python3 -c "import yaml; yaml.safe_load(open('.github/workflows/build-plugins.yml'))"` and `python3 -m py_compile scripts/sync-beta-volume.py && python3 scripts/sync-beta-volume.py --dry-run`.
  - Commit: `git add .github/workflows/build-plugins.yml scripts/sync-beta-volume.py && git commit -m "ci: add GUI installer builds, debug symbols & beta volume sync"`

- [ ] **Step 3: [Controller Post-Final-Review Gate] Open PR, merge to `main`, and wait for all 4 CI jobs to succeed**
  - Push `feat/beta-onboarding`, create PR with `gh pr create`, wait for PR checks (`gh pr checks --watch`), merge to `main`, and watch the `main` push run (`gh run watch`) until `macOS Universal`, `Windows x64`, `Linux x64`, and `WebAssembly Browser Studio` all show `success`.

- [ ] **Step 4: [Controller Post-Final-Review Gate] Sync CI `.zip`s into `toys-beta-files`, update `release-manifest.json`, deploy & verify live**
  - Run: `python3 scripts/sync-beta-volume.py --run-id <main_run_id>`
  - Commit updated `web/beta/release-manifest.json` on `main` (or PR), redeploy Dokploy app `dFO7uYIkFQX4IUoSuXZCX`, and wait for deployment `done`.
  - Verify live:
    - `bash scripts/check-container.sh https://toys.simonlowes.cloud`
    - `NODE_PATH=/tmp/pw/node_modules node scripts/verify-web-audio.mjs https://toys.simonlowes.cloud`
    - `HEAD` (`200`, matching `Content-Length`) on all 3 `https://toys.simonlowes.cloud/b/t9k4m/files/Toys-1.0.0-beta-build-<N>-{macOS,Windows,Linux}.zip` URLs.
    - Clean up temporary reference files: `rm -rf /tmp/keel_ref /tmp/drenched_ref /tmp/ref_beta.html /tmp/live_toys_dsp.js /tmp/mwg-guide-*.md`.

- [ ] **Step 5: [Controller Post-Final-Review Gate] Hand off to Simon for beta tester email list**
  - Report live URLs, exact build number/SHA, verified installer sizes, and confirm whether to send [docs/beta-email-template.txt](file:///home/antigravity/simon-lowes/Toys/docs/beta-email-template.txt) from connected Gmail `simoncodingapi@gmail.com` or create drafts once Simon provides the recipient addresses.
