# TOYS Unlisted Beta Onboarding, GUI Installers, Crash/Feedback Telemetry & Web Studio Audio Fix — Design Spec

**Date:** 2026-12-29  
**Branch:** `feat/beta-onboarding`  
**Repo:** `simon-lowes/Toys` (public, AGPL-3.0)  
**Live site:** `https://toys.simonlowes.cloud`  
**Unlisted beta URL:** `https://toys.simonlowes.cloud/b/t9k4m/` (`noindex, nofollow`)  
**Status:** Final Draft — awaiting Simon's approval after Builder Check  
**Reference templates:** Keel beta (`https://simonlowes.cloud/b/p64ky/`, `simon-lowes/keel/packaging/*`, Simon's Keel beta email) and Drenched report relay (`simon-lowes/Drenched/server/reports/*`, `CrashReports.*`, `ReportSender.*`)

---

## 1. Intent & Context

Simon wants **TOYS** (22 individual C++20 creative audio processors + the 8-slot modular **ToyBox Rack**, 23 plugins total) to give invited beta testers the same frictionless experience as **Keel** (`https://simonlowes.cloud/b/p64ky/`) and **Drenched** (`report-relay`), while keeping the `simon-lowes/Toys` repository **public** (AGPL-3.0) and fixing the broken WebAssembly Studio audio engine:

1. **Unlisted private beta** on `https://toys.simonlowes.cloud/b/t9k4m/` (`noindex, nofollow`), hosting GUI installers (`.dmg`/`.pkg` on macOS, Inno Setup `Setup.exe` on Windows, `.tar.gz` on Linux) and narrated walkthrough videos on a persistent Dokploy volume—with no beta `.zip`s published to public GitHub Releases and no link to `/b/t9k4m/` from the public Web Studio or `README.md`.
2. **Linux stays on `ubuntu-24.04`** in CI and is labeled **Ubuntu 24.04 or newer** everywhere.
3. **One-click `Report / Feedback` button** inside every native plugin window, the WebAssembly Studio, and the beta page—automatically capturing session state, active presets, DAW/host, OS, CPU/RAM, sample rate/block size, and recent breadcrumbs and emailing Simon's Gmail via a `report-relay` service (reusing Drenched's existing Resend configuration on Dokploy).
4. **Silent automatic crash reporting to Simon's Gmail** even if the user never clicks report—both via an immediate detached out-of-process upload inside the crash handler and an offline next-load retry on plugin startup (plus automatic `error`/`unhandledrejection`/AudioWorklet Wasm error reporting in the web app).
5. **P0 fix for the live WebAssembly Studio (`https://toys.simonlowes.cloud/`):** Currently starting audio produces dry/silent pass-through with zero DSP effect and VU meters stuck at `0`.

---

## 2. P0 Root Cause & Fix — WebAssembly Studio Audio, Meters & UX

### Verified Root Causes
1. **Emscripten `-sSTRICT` strips `Module.wasmBinary` & `Module.instantiateWasm`:**
   - `scripts/build-wasm.sh` compiles with `-sSTRICT` under Emscripten `4.0.23`.
   - On the main thread, `fetch("./src/wasm/toys_dsp.wasm")` masks this, so the catalog JSON and GUI load cleanly.
   - Inside `AudioWorkletGlobalScope`, `fetch`, `XMLHttpRequest`, `window`, and `WorkerGlobalScope` are all `undefined`. When `web/src/worklet-processor.js` calls `initToysWasm({ wasmBinary: wasmBytes })`, Emscripten ignores `wasmBinary` and throws `WebAssembly.RuntimeError("Aborted(both async and sync fetching of the wasm failed)")`.
   - `ToysWorkletProcessor.ready` remains `false` forever, so `process()` (`web/src/worklet-processor.js:147-155`) copies raw dry input to output (`outL.set(inL)`) without executing any C++ DSP or posting `{ type: 'meters' }`—leaving every VU meter, LED ladder, and scope flat at `0`.
2. **Error status toast immediately overwritten:** `audio-engine.js:256` unconditionally sets `Playing <stem> stem @ <bpm> BPM (AudioWorklet)` right after starting, hiding any `Wasm error:` message sent asynchronously from the worklet.
3. **Pre-start UI state never synced into the AudioWorklet:** Any mode switch (`Single Toy Pedestal`), plugin/preset selection, rack slot edit, BPM change, or knob tweak performed before pressing **Start Audio** mutates only `mainWasm` while `this.worklet` is `null` and is lost when the `AudioWorkletNode` initializes.

### Required Fix
1. **`scripts/build-wasm.sh`:** Replace `-sSTRICT` with:
   `-sINCOMING_MODULE_JS_API=wasmBinary,instantiateWasm,locateFile`
   (keeping `-sEXPORT_ES6`, `-sENVIRONMENT=web,worker`, `-sALLOW_MEMORY_GROWTH`, `-sSTACK_SIZE=1MB`, and all exported functions/runtime methods).
2. **`web/src/worklet-processor.js` & `web/src/audio-engine.js`:**
   - Pass an explicit `instantiateWasm(imports, successCallback)` hook calling `WebAssembly.instantiate(wasmBytes, imports).then(({ instance }) => successCallback(instance))` alongside `wasmBinary: wasmBytes`.
   - Validate the returned module exports `_toys_init` and `_toys_rack_process` before marking `ready = true`.
3. **`web/src/audio-engine.js` & `web/src/main.js`:**
   - `ensureStarted()` awaits the worklet's `{ type: 'ready' }` handshake (2.5 s timeout). If `{ type: 'error' }` arrives or the timeout expires, disconnect the failed worklet node and cleanly fall back to `setupScriptProcessorFallback()`.
   - Introduce `this.onEngineReady` invoked whenever the worklet becomes ready (or ScriptProcessor fallback activates). `main.js` pushes the complete live UI state into the active engine (`bpm`, `rackSetState` with full `rackState`, `singleSelect`, all `singleParams`, and `mode`) **before** unmuting playback.
   - Guard `onStatus` so an active error toast is never overwritten by the `"Playing ..."` status line.
   - **UX polish:** Clear visual active state on **Start Audio** / **Stop Audio** (pressed/running indicator), surface engine tier & sample rate accurately from `ctx.sampleRate`, and auto-unlock/start audio gracefully when the user switches stems after unlocking once.
4. **Automated verification (`scripts/verify-web-audio.mjs`):**
   - Headless Chromium / Playwright check run against the built Docker container (`http://127.0.0.1:8788` in CI and manually before deploy):
     - Opens `/`, clicks **Start Audio**, verifies `AudioWorklet` (or explicit non-error tier) initializes with zero `console.error` / `Wasm error`.
     - Confirms live telemetry moves above `0` (`inPeak > 0.05`, `outPeak > 0.05`, VU needle angles / LED lit count > `0`).
     - Switches to **Single Toy Pedestal**, selects **Guillotine** (`drive = 9.0`, `punish = ON`), and asserts output meters / waveform differ measurably from bypassed/clean signal and status remains healthy.

---

## 3. One-Click Feedback/Bug Reports & Automatic Silent Crash Reporting

### 3.1 Report Relay Service (`server/reports/`)
Adapted directly from `simon-lowes/Drenched` (`server/reports/relay.mjs`, `server/src/reports.js`, `server/reports/Dockerfile`):

- **Files:** `server/reports/relay.mjs`, `server/reports/reports.mjs`, `server/reports/Dockerfile` (Node 22 Alpine, port `8080`, zero npm dependencies).
- **Endpoints:**
  - `GET /health` → `200 {"ok":true}`
  - `OPTIONS /v1/report` → CORS preflight (`Access-Control-Allow-Origin: https://toys.simonlowes.cloud`, `Access-Control-Allow-Methods: POST, OPTIONS`, `Access-Control-Allow-Headers: Content-Type`)
  - `POST /v1/report` → validates JSON body (max `96 KiB`), `kind` in `{"bug", "crash"}`, `details.startsWith("TOYS ")`, rate-limits per Cloudflare-aware client IP (`/64` for IPv6) at `6 / 10 min` per address with **separate daily budgets** (`200 / day` for native plugin reports and `50 / day` for Web Studio reports so noisy browser errors cannot starve native beta crash emails), formats a plain-text email (`TOYS bug: ...` or `TOYS crash: ...` with build, host/browser, OS, session notes, breadcrumbs, and crash stack), and sends via Resend API (`https://api.resend.com/emails`).
  - Note: Treat all incoming report fields as untrusted text (strip control characters, validate `replyTo` strictly against single-address regex, never interpolate secrets into responses).
- **Dokploy Deployment:**
  - Deploy inside existing Dokploy project `Toys` (`V_NcmppKyImA1nZnsVDWO`, environment `production`) as app `report-relay` routed at `https://toys.simonlowes.cloud/v1/report` (port `8080`, `stripPath: false`).
  - Copy `REPORT_TO`, `RESEND_API_KEY`, and `REPORT_FROM` (updating only the display name to `"TOYS reports <same verified address>"`) server-to-server from Drenched's existing `report-relay` (`70_o4GA9GqineZalEXk8Z`) via Dokploy's API so Simon's Gmail address and Resend API key are **never** committed to Git or embedded in plugin binaries.

### 3.2 Native JUCE Plugins (`plugins/shared/`)
- **Files:**
  - `plugins/shared/ToysCrashReports.h` / `ToysCrashReports.cpp` (adapted from Drenched's `CrashReports.{h,cpp}`)
  - `plugins/shared/ToysReportSender.h` / `ToysReportSender.cpp` (adapted from Drenched's `ReportSender.{h,cpp}`)
  - `plugins/shared/ToysReportOverlay.h` (lightweight JUCE modal component styled in TOYS gunmetal/brass/ivory palette)
- **Build metadata & relay URL defines** (in `plugins/cmake/ToysJucePrecompiled.cmake`):
  - Change `JUCE_USE_CURL=0` → **`JUCE_USE_CURL=1`** so `juce::WebInputStream` works on Linux (keep `JUCE_WEB_BROWSER=0`).
  - `TOYS_VERSION_STR` (defaults to `${PROJECT_VERSION}`, CI beta builds pass `"1.0.0-beta"` so beta builds are distinct from future GA `1.0.0`).
  - `TOYS_BUILD_NUMBER` (CI passes `${GITHUB_RUN_NUMBER}`, defaults to `"local"`).
  - `TOYS_GIT_HASH` (CI passes 7-char `git rev-parse --short=7 HEAD`, defaults to `"dev"`).
  - `TOYS_REPORT_SERVER` (beta CI passes `"https://toys.simonlowes.cloud"`; empty `""` by default for public source forks so forks don't phone home unless opted in).
  - `TOYS_AUTO_CRASH_REPORT` (beta CI passes `1`; `0` by default in plain source builds).
  - Update `COMPANY_WEBSITE "https://toys.simonlowes.cloud"` and `COMPANY_EMAIL ""` (removing placeholder `toys@example.com`).
- **Build-line stamp:** Render `v1.0.0-beta  build <N> (<sha>)` right-aligned in muted monospace (`#8A8376`, 9.5–10 px) inside `hintBarRect_` in both `plugins/shared/ToysPluginEditor.cpp:404-413` and `plugins/shared/ToyBoxRackEditor.cpp:907-914`, trimming the left hover-help region (`withTrimmedRight(180)`) so they never collide.
- **`Report / Feedback` Header Button:** Add a compact `Report` button (sized cleanly for 720 px / 820 px minimum editor widths) in the header bar of both `ToysPluginEditor` (all 22 plugins) and `ToyBoxRackEditor`. Clicking opens `ToysReportOverlay` containing:
  - Short description textarea (*"What were you doing, what did you expect, what happened?"*)
  - Optional `Reply-To` email field
  - Clear privacy note stating that build, DAW, OS, hardware, audio settings, preset/rack state, and recent actions are attached automatically (home-directory prefix scrubbed as `~/` in host paths; inspectable via **Copy Diagnostics**)
  - **Send** button (async `POST` to `TOYS_REPORT_SERVER "/v1/report"` via `ToysReportSender` on its background thread pool, showing clear sending/sent/failed feedback) and **Copy** fallback button.
- **Auto-collected diagnostic snapshot (`details` & `steps`):**
  - First line: `TOYS v1.0.0-beta  build <N> (<sha>)`
  - Plugin name, slug, 4-char code, wrapper format (`VST3` / `AU` / `CLAP`)
  - Host / DAW name & executable basename/scrubbed path (`juce::PluginHostType().getHostDescription()`)
  - OS name/version, CPU model/vendor, arch (`arm64` / `x86_64`), logical cores, RAM (MB)
  - Audio config: sample rate, block size, input/output channels, sidechain bus enabled state, host bypass state, reported PDC latency
  - Session state: active preset name + serialized parameter values (single plugin) or full `ToyBoxRack` JSON state
  - Recent 16 timestamped breadcrumbs (`ToysCrashReports::step(...)`, recorded on prepare, preset load, slot add/remove/reorder, editor open/close, parameter changes — never on the audio thread).
- **Silent Automatic Crash Delivery (Enabled when `TOYS_AUTO_CRASH_REPORT=1`):**
  1. **Module-scoped, zero-allocation crash handler:**
     - macOS/Linux: `SIGSEGV`, `SIGBUS`, `SIGILL`, `SIGFPE`, `SIGABRT` via `sigaction` with `SA_SIGINFO | SA_ONSTACK`, `dlopen(..., RTLD_NOLOAD | RTLD_NODELETE)` to keep handler code loaded, and pre-captured `moduleRanges` (`dl_iterate_phdr` / `_dyld_get_image_header`) so `isOurs(address)` never calls `dladdr` in signal context.
     - Windows: Vectored Exception Handler + `SIGABRT` handler scoped to `moduleStart..moduleEnd`.
  2. **Pre-formatted static crash payload:** `aboutText`, `steps` ring buffer, and a lock-free double-buffered `stateSnapshotText` (updated on message thread whenever parameters/preset/rack/audio config change) are stored in pre-allocated static arrays. On crash, the handler writes both `crash-<epoch>.txt` (human-readable stack trace + offsets) and pre-JSON-escaped `crash-<epoch>.json` (ready to POST verbatim) to:
     - macOS: `~/Library/Application Support/Toys/CrashReports/`
     - Windows: `%APPDATA%\Toys\CrashReports\`
     - Linux: `~/.local/share/Toys/CrashReports/`
  3. **Immediate detached out-of-process upload:** Before chaining back to the host's crash handler / re-raising the signal:
     - macOS/Linux: Double-`fork()` (so the daemonized child is reparented and never becomes a zombie) + `execv("/bin/sh", ...)` running `/usr/bin/curl -fsS --max-time 8 -H 'Content-Type: application/json' --data-binary @<json> <TOYS_REPORT_SERVER>/v1/report` and deleting both `.json` and `.txt` only when HTTP `200` is returned.
     - Windows: `CreateProcessW` with `CREATE_NO_WINDOW | DETACHED_PROCESS` invoking `C:\Windows\System32\cmd.exe /c curl.exe -fsS --max-time 8 -H "Content-Type: application/json" --data-binary "@<json>" <TOYS_REPORT_SERVER>/v1/report && del /q "<json>" "<txt>"`.
     - If the network is offline, `curl` fails cleanly and leaves the `.json`/`.txt` files on disk.
  4. **Offline next-load silent retry (cross-binary safe):** On `ToysPluginProcessor` construction, schedule a one-shot async message-thread check that atomically claims each pending `crash-*.json` by renaming it to `crash-<epoch>.sending` before posting via `ToysReportSender` (so multiple plugin binaries loaded simultaneously in one DAW never double-send the same file); delete on HTTP `200`, or rename back on transient network failure.

### 3.3 WebAssembly Studio & Beta Page (`web/src/telemetry.js`)
- Shared browser helper posting to `/v1/report` (same origin on `https://toys.simonlowes.cloud`):
  - Adds a **`Report / Feedback`** button in the Web Studio header (`web/index.html`) and a feedback link/button on `/b/t9k4m/`.
  - Opens a native `<dialog closedby="any">` (matching existing dialogs) with description textarea, optional reply-to email, privacy note, and auto-collected `details` (`TOYS Web Studio v1.0.0 ...`, User-Agent, OS, screen, `AudioContext.sampleRate`, `engineTier`, active stem, BPM, `modeSingle`, full Rack JSON or Single Toy preset JSON, last 16 UI steps).
  - Attaches `window.addEventListener('error', ...)`, `window.addEventListener('unhandledrejection', ...)`, and AudioWorklet Wasm error hook to silently POST `kind: "crash"` with `source: "web"` (using the separate `50 / day` Web Studio cap, max 2 auto-reports per page session, deduped by error signature).

---

## 4. Unlisted Private Beta Page, GUI Installers & Walkthrough Videos

### 4.1 Unlisted Route & Storage (Public Repo Kept Clean)
- **Public repo (`simon-lowes/Toys`):** Remains `PUBLIC` under AGPL-3.0.
  - **No** beta `.zip`s are published to public GitHub Releases.
  - **No** link to `/b/t9k4m/` appears in `web/index.html`, `#dialog-install`, `README.md`, or any public file. (`#dialog-install` in `web/index.html` stays generic open-source build/install instructions.)
- **Unlisted beta route:** Served **exclusively** at `https://toys.simonlowes.cloud/b/t9k4m/` (`web/beta/index.html`, `web/beta/beta.css`, `web/beta/videos/install-{macos,windows,linux}.mp4`, `web/beta/release-manifest.json`), with:
  - `<meta name="robots" content="noindex, nofollow">`
  - nginx `X-Robots-Tag "noindex, nofollow"` on `/b/t9k4m/`
  - `/b/t9k4m` → `301 /b/t9k4m/`
  - Copy: *"Private beta · build \<N\> — Please don't share this link."*
- **Binary `.zip` hosting:** Persistent Dokploy Docker volume **`toys-beta-files`** mounted into the `Toys` nginx container at `/usr/share/nginx/html/b/t9k4m/files` (mirroring `unfurl-beta-files` in `Unfurl`).
  - Downloads served directly from `https://toys.simonlowes.cloud/b/t9k4m/files/Toys-1.0.0-beta-build-<N>-{macOS,Windows,Linux}.zip`.
  - Retain the **latest 2 builds** on `toys-beta-files` (so previously emailed links continue working during a beta update without filling VPS disk), pruning older builds automatically on deploy.
  - Because `simon-lowes/Toys` is a public GitHub repo, note explicitly that GitHub Actions artifacts are downloadable by signed-in GitHub users and `deploy/nginx.conf` / `web/beta/release-manifest.json` live in the repo; "unlisted" here means unlinked from `/` and `README.md`, blocked from search indexing (`noindex, nofollow`), `autoindex off`, and **not** published as public GitHub Releases. (Update `README.md:102` so it doesn't steer visitors toward raw beta installer zips.)

### 4.2 GUI Installers & Outer `.zip` Bundles
- **macOS Universal (`arm64` + `x86_64`, macOS 11+):**
  - `packaging/macos/build-pkg.sh`, `distribution.xml`, `welcome.txt`, `conclusion.txt`
  - Installs **23 AU** → `/Library/Audio/Plug-Ins/Components/`, **23 VST3** → `/Library/Audio/Plug-Ins/VST3/Toys/`, **23 CLAP** → `/Library/Audio/Plug-Ins/CLAP/Toys/`, and `User guide.html` + `Third-party licences.txt` → `/Library/Application Support/Toys/`.
  - `preinstall` removes prior bundles/folders cleanly; `postinstall` runs `xattr -cr`, applies ad-hoc `codesign --force --deep --sign -` **only when a bundle is not already Developer ID signed** (guarding future `APPLE_INSTALLER_IDENTITY` notarised builds), and runs `killall -9 AudioComponentRegistrar 2>/dev/null || true` so testers bypass Gatekeeper only **once** on the `.pkg`.
  - Wrapped in `Toys-<ver>-build-<N>-macOS.dmg` (`hdiutil create -fs HFS+ -format UDZO`).
  - Outer zip: `Toys-<ver>-build-<N>-macOS.zip` (`*.dmg` + `Install TOYS - read first.txt` + `Install TOYS - video walkthrough.mp4`).
- **Windows x64 (Windows 10/11, 64-bit):**
  - `packaging/windows/Toys.iss` (Inno Setup 6, `Compression=lzma2/max`, `SolidCompression=yes`, `WizardStyle=modern`, `PrivilegesRequired=admin`, `MinVersion=10.0`, `ArchitecturesAllowed=x64compatible`, `ArchitecturesInstallIn64BitMode=x64compatible`, unique `AppId` GUID).
  - Installs **23 x64 VST3** → `{commoncf64}\VST3\Toys\`, **23 x64 CLAP** → `{commoncf64}\CLAP\Toys\`, and `User guide.html` + `Third-party licences.txt` → `{autopf}\Toys\` with Start Menu shortcuts (`TOYS user guide`, `Third-party licences`, `Uninstall TOYS`).
  - `[InstallDelete]` clears previous `{commoncf64}\VST3\Toys` and `{commoncf64}\CLAP\Toys` directories cleanly on reinstall.
  - Outer zip: `Toys-<ver>-build-<N>-Windows.zip` (`Setup.exe` + `Install TOYS - read first.txt` + `Install TOYS - video walkthrough.mp4`).
- **Linux x64 (Ubuntu 24.04 or newer):**
  - `Toys-<ver>-build-<N>-Linux-x64.tar.gz` containing 23 `.vst3` bundles, 23 `.clap` files, `install-linux.sh`, `User guide.html`, and `Third-party licences.txt`.
  - Outer zip: `Toys-<ver>-build-<N>-Linux.zip` (`.tar.gz` + `User guide.html` + `Third-party licences.txt` + `Install TOYS - read first.txt` + `Install TOYS - video walkthrough.mp4`).
- **CI stripping, debug symbols & verification (`.github/workflows/build-plugins.yml`):**
  - Keep Linux on **`ubuntu-24.04`** and pin `mymindstorm/setup-emsdk@v14` to **`version: "4.0.23"`** (matching `Dockerfile:4`).
  - Pass `-DTOYS_VERSION_STR="1.0.0-beta"`, `-DTOYS_BUILD_NUMBER="$GITHUB_RUN_NUMBER"`, `-DTOYS_GIT_HASH="$(git rev-parse --short=7 HEAD)"`, `-DTOYS_REPORT_SERVER="https://toys.simonlowes.cloud"`, and `-DTOYS_AUTO_CRASH_REPORT=1` on beta builds (leaving `TOYS_REPORT_SERVER=""` and `TOYS_AUTO_CRASH_REPORT=0` by default in plain CMake source builds).
  - Guard `publish-release` with `if: startsWith(github.ref, 'refs/tags/v') && !contains(github.ref, '-beta')` so beta tags/runs never publish beta `.zip`s to public GitHub Releases. Run heavy `.dmg`/`.exe` installer packaging on `main` pushes and `workflow_dispatch` (skipping installer upload on PRs to keep PR checks fast).
  - **Debug symbols before stripping (for crash stack symbolication):**
    - macOS: run `dsymutil` into `symbols/*.dSYM` before `strip -x` (verifying `arm64 x86_64` via `lipo -archs` and re-signing ad-hoc).
    - Linux: run `objcopy --only-keep-debug` into `symbols/*.debug` before `strip --strip-unneeded`.
    - Windows: pass `/Zi` + `/DEBUG` in Release CMake flags and collect `*.pdb` into `symbols/`.
    - Upload `Toys-Symbols-<os>-build-<N>` separately (90-day retention, never inside tester `.zip`s).
  - Keep macOS `sudo installer -pkg ... -target /` smoke check (assert 23 AU + 23 VST3 + 23 CLAP + docs + `codesign --verify --strict`), Windows silent install/reinstall-with-stray-file/uninstall check, and Linux `toys_validate_plugins` + `clap-validator` gates.
  - CI `build-wasm-studio` job also runs `node scripts/verify-web-audio.mjs` against the Docker container (in addition to `scripts/check-container.sh`).

### 4.3 Narrated Walkthrough Videos (`scripts/build-walkthrough-videos.py`)
- Outputs `web/beta/videos/install-macos.mp4`, `install-windows.mp4`, and `install-linux.mp4` (`1920x1080`, H.264 `yuv420p`, `-movflags +faststart`, AAC stereo, ~60–110 s, ~2–4 MB each).
- Matches TOYS hardware palette (`#121315`, `#212327`, `#ece6d8`, `#d48c38`, `#d95d39`), clear British English TTS narration, animated cursor highlights:
  - **macOS:** Download zip → `.dmg` → `.pkg` → macOS 15+ Sequoia (*Done → System Settings → Privacy & Security → Open Anyway* → password) & macOS 11–14 (*Right-click → Open → Open*) → *Customise* (AU / VST3 / CLAP / User guide) → Logic Pro (`Audio Units > Toys`, plus `Reset & Rescan Selection` for updates) → outro showing **Report** button & bottom-right build line.
  - **Windows:** *Extract All* → `Setup.exe` → SmartScreen (*More info → Run anyway*) → UAC (*Yes*) → choose VST3/CLAP → *Install* → *Finish* & DAW rescan (+ Smart App Control note) → outro showing **Report** button & bottom-right build line.
  - **Linux:** Unzip in `~/Downloads` → unpack `Linux-x64.tar.gz` (**Ubuntu 24.04 or newer**) → run `./install-linux.sh` (or copy to `~/.vst3/Toys/` and `~/.clap/Toys/`) → rescan DAW → outro showing `User guide.html`, **Report**, & build line.
- Generated videos committed to `web/beta/videos/` so both Docker and CI packagers ship identical files without running TTS on every PR.

### 4.4 Beta Page Content & Offline Docs
- `web/beta/index.html` + `web/beta/beta.css` (OS auto-detect promotes visitor's card + install guide + inline `<video controls preload="metadata" playsinline>` to top):
  - Hero: `Private beta · build <N>`, **TOYS**, 22 processors + 8-slot **ToyBox Rack**, *"Please don't share this link."*
  - Browser preview card linking to `/` (*"Try right now in your browser (zero install)"*)
  - 3 download cards (`Mac · macOS 11+`, `Windows · 64-bit Win 10/11`, `Linux · 64-bit Ubuntu 24.04+`) with real zip sizes from `release-manifest.json`
  - Unsigned-software reassurance callout
  - Inline video + numbered bypass/install steps for `#mac`, `#win`, `#linux`
  - TOYS-specific `#try` checklist (**ToyBox Rack** + Recycle loop + XY Dub Pad; **Guillotine** 5 circuits + 4x OS + Model Morph; **AlterKid** pitch/formant + Scale Lock + MIDI harmony; external **Sidechain** on Gremlin Deluxe / EchoKid / UltraPlate / FreakFilter 1 & 2; **UltraPlate** / **NebulaBlender** / **Klang-Q**; session save/recall, host bypass, PDC, `.toyspreset`, and Web Studio **Patch JSON**)
  - `#bugs` explaining the one-click **`Report`** button inside every plugin window (and noting automatic crash reporting + reply-to-email option + `User guide.html` path + session backups reminder).
- `packaging/user-guide.html` + `packaging/third-party-licences.txt` (combined `LICENSE` + `THIRD_PARTY_NOTICES.txt`) + `packaging/read-first.txt` + `docs/beta-email-template.txt` (TOYS adaptation of Simon's Keel email template pointing to `https://toys.simonlowes.cloud/b/t9k4m/`).

---

## 5. Explicit Builder Calls

1. **Public repo + unlisted volume (`toys-beta-files`):** `simon-lowes/Toys` stays public under AGPL-3.0; beta `.zip`s are hosted on a non-enumerable Dokploy volume at `/b/t9k4m/files/` (`autoindex off`, `noindex, nofollow`, latest 2 builds kept), not published to public GitHub Releases and not linked from `web/index.html` or `README.md`.
2. **Linux stays `ubuntu-24.04`:** All copy, docs, and video narration state **Ubuntu 24.04 or newer** (no glibc downgrade).
3. **Reuse Drenched's Resend setup on Dokploy:** Deploy `report-relay` inside the `Toys` Dokploy project on `https://toys.simonlowes.cloud/v1/report` (copying `REPORT_TO`, `REPORT_FROM` domain, and `RESEND_API_KEY` server-to-server from Drenched's `report-relay`—no secrets in Git or plugin binaries), with separate daily caps (`200/day` native, `50/day` web).
4. **Opt-in default for forks, enabled in beta CI:** `TOYS_REPORT_SERVER` defaults to `""` and `TOYS_AUTO_CRASH_REPORT` defaults to `0` in plain source builds (so open-source forks don't phone home), and beta CI builds pass `TOYS_REPORT_SERVER="https://toys.simonlowes.cloud"` and `TOYS_AUTO_CRASH_REPORT=1` with `~/ ` path scrubbing and a clear privacy note in the `Report` overlay.
5. **Two-stage unattended crash delivery + cross-binary safe claim:** Immediate detached `curl` upload from the crash handler **plus** silent next-load retry using atomic `.sending` rename so simultaneous plugin loads never double-send.
6. **Debug symbols saved separately before stripping:** Archive `.dSYM` (macOS), `.debug` (Linux), and `.pdb` (Windows) as separate `Toys-Symbols-*` CI artifacts (90-day retention) so crash traces can be symbolicated accurately.
7. **Remove `toys@example.com` placeholder:** Update `COMPANY_EMAIL ""` and `COMPANY_WEBSITE "https://toys.simonlowes.cloud"` in `plugins/cmake/ToysJucePrecompiled.cmake`.
8. **Beta versioning (`1.0.0-beta`):** Beta builds stamp `v1.0.0-beta  build <N> (<sha>)` to stay distinct from future GA `1.0.0`, and `publish-release` excludes `-beta` tags.
9. **No native standalone `.app`/`.exe` binaries:** Browser WebAssembly Studio at `https://toys.simonlowes.cloud/` fills the standalone role without cluttering `/Applications` or the Start Menu with 23 icons.
10. **Future email sender:** Connected Gmail in Antigravity is `simoncodingapi@gmail.com`; confirm whether to send tester invites from that account (or produce ready-to-send drafts) once Simon shares the recipient list.
11. **Traefik `Permissions-Policy`:** Leaving the existing Traefik override untouched in this spec (only affects **Live Mic Input** stem; all built-in stems, file upload, Wasm DSP, VU meters, and `/v1/report` work normally).

---

## 6. Left to the Builder

- Exact TTS engine/voice (British English) and Pillow/HTML frame rendering details in `scripts/build-walkthrough-videos.py` (installing `ffmpeg` and TTS/Playwright packages as needed during execution).
- Exact `AppId` UUID for `packaging/windows/Toys.iss`.
- Exact upload mechanism to copy the 3 CI `.zip` artifacts into the Dokploy `toys-beta-files` volume (e.g., via temporary helper container or Dokploy drop/SSH once available — note: VPS SSH key is not currently usable from this VM, so the plan should account for either a small authenticated upload endpoint / one-time token or giving Simon a single copy/paste command if SSH isn't updated).
- Exact visual styling/spacing inside `web/beta/beta.css`, `ToysReportOverlay.h`, and `packaging/user-guide.html` (strictly following `web/styles/tokens.css` hardware palette).
