# TOYS Private Beta Onboarding, GUI Installers & Walkthrough Videos — Design Spec

**Date:** 2026-12-29  
**Branch:** `feat/beta-onboarding`  
**Repo:** `simon-lowes/Toys`  
**Live site:** `https://toys.simonlowes.cloud`  
**Status:** Draft — awaiting 3 decisions from Builder Check  
**Reference template:** Keel beta (`https://simonlowes.cloud/b/p64ky/`, `simon-lowes/keel/packaging/*`, and Simon's Keel beta email)

---

## 1. Intent & Context

Simon's plugin beta testers already have a consistent, low-friction onboarding experience on his other plugins (e.g., **Keel** at `https://simonlowes.cloud/b/p64ky/`):

1. A private beta email using a reusable template (what it is, unlisted link, format summary, unsigned-installer bypass steps, video walkthrough pointer, and how to reply with the bottom-right build line).
2. An OS-aware dark landing page that auto-promotes the visitor's platform download card (`· your computer`) and install instructions to the top, explains why unsigned installers trigger OS warnings, lists concrete "What to try" ideas, and tells testers exactly what build details to quote when reporting bugs.
3. Self-contained platform `.zip` downloads bundling a GUI installer (`.dmg`/`.pkg` on macOS, Inno Setup `Setup.exe` on Windows, tarball on Linux), a plain-text `read first.txt`, and a short narrated MP4 walkthrough showing the Gatekeeper / SmartScreen bypass step by step.

For **TOYS** (22 individual C++20 creative audio processors plus the 8-slot modular **ToyBox Rack**, 23 plugins total, AGPL-3.0), the WebAssembly Studio is already deployed at `https://toys.simonlowes.cloud/`, and GitHub Actions compiles all 23 native plugins on macOS Universal, Windows x64, and Linux x64. However, CI currently uploads raw plugin folders paired with CLI scripts (`install-macos.sh`, `install-windows.ps1`, `install-linux.sh`), has no GUI installers, no narrated walkthrough videos, no build-line stamp inside the plugin UI, no offline HTML user guide, and no beta landing page or public download URLs.

Simon chose **Option 1 (Full Keel-style GUI installers + narrated walkthrough videos)** so non-technical DAW testers never need Terminal or PowerShell on macOS or Windows.

---

## 2. Goals, Non-Goals & Anti-Goals

### Goals

1. **GUI Installers (Zero Terminal/PowerShell on Mac & Windows)**
   - **macOS Universal (`arm64` + `x86_64`, macOS 11+):** Build a customisable `productbuild` `.pkg` wrapped inside a `.dmg` (`packaging/macos/build-pkg.sh`, `distribution.xml`, `welcome.txt`, `conclusion.txt`):
     - Installs all **23 AU** bundles → `/Library/Audio/Plug-Ins/Components/`
     - Installs all **23 VST3** bundles → `/Library/Audio/Plug-Ins/VST3/Toys/`
     - Installs all **23 CLAP** bundles → `/Library/Audio/Plug-Ins/CLAP/Toys/`
     - Installs `User guide.html` and `Third-party licences.txt` → `/Library/Application Support/Toys/`
     - Each format group is a selectable component in the installer's **Customise** dialog (`au`, `vst3`, `clap`, `docs`), all enabled by default.
     - `preinstall` removes any prior copy of each bundle (`rm -rf "${3%%/}<dest>/<bundle>"` or the `Toys/` subfolder) so stale files from older builds cannot linger or break signatures.
     - `postinstall` clears quarantine (`xattr -cr`), applies ad-hoc signatures (`codesign --force --deep --sign -`) to every installed `.component`, `.vst3`, and `.clap` bundle for Apple Silicon DAW compatibility, and refreshes `AudioComponentRegistrar` (`killall -9 AudioComponentRegistrar 2>/dev/null || true`).
     - Optional `APPLE_INSTALLER_IDENTITY` env var support (matching Keel) so Developer ID signing can be switched on later without rewriting `build-pkg.sh`.
     - Wrap the `.pkg` + `User guide.html` + `Third-party licences.txt` into `Toys-<version>-build-<N>-macOS.dmg` via `hdiutil create -fs HFS+ -format UDZO`.
   - **Windows x64 (Windows 10/11, 64-bit):** Build an Inno Setup 6 `Setup.exe` (`packaging/windows/Toys.iss`, `Compression=lzma2/max`, `SolidCompression=yes`, `WizardStyle=modern`, `PrivilegesRequired=admin`, `MinVersion=10.0`, `ArchitecturesAllowed=x64compatible`, `ArchitecturesInstallIn64BitMode=x64compatible`):
     - Installs all **23 x64 VST3** bundles → `{commoncf64}\VST3\Toys\`
     - Installs all **23 x64 CLAP** plugins → `{commoncf64}\CLAP\Toys\`
     - Installs `User guide.html` and `Third-party licences.txt` → `{autopf}\Toys\` with Start Menu shortcuts (`TOYS user guide`, `Third-party licences`, `Uninstall TOYS`).
     - Selectable components (`vst3`, `clap`, `docs`), all ticked by default (`full` and `custom` types).
     - `[InstallDelete]` clears previous `{commoncf64}\VST3\Toys` and `{commoncf64}\CLAP\Toys` directories on reinstall so unchecked components and stale files are removed cleanly.
     - Unique stable `AppId` GUID (distinct from Keel's/Drenched's GUIDs).
   - **Linux x64 (Ubuntu 22.04 / Debian 12 or newer):** Package `Toys-<version>-build-<N>-Linux-x64.tar.gz` containing all 23 `.vst3` bundles, all 23 `.clap` files, `install-linux.sh`, `User guide.html`, and `Third-party licences.txt`.

2. **Outer Beta Platform `.zip` Archives**
   Each platform ships a single `.zip` matching Keel's structure:
   - `Toys-<version>-build-<N>-macOS.zip`:
     - `Toys-<version>-build-<N>-macOS.dmg`
     - `Install TOYS - read first.txt`
     - `Install TOYS - video walkthrough.mp4`
   - `Toys-<version>-build-<N>-Windows.zip`:
     - `Toys-<version>-build-<N>-Windows-Setup.exe`
     - `Install TOYS - read first.txt`
     - `Install TOYS - video walkthrough.mp4`
   - `Toys-<version>-build-<N>-Linux.zip`:
     - `Toys-<version>-build-<N>-Linux-x64.tar.gz`
     - `User guide.html`
     - `Third-party licences.txt`
     - `Install TOYS - read first.txt`
     - `Install TOYS - video walkthrough.mp4`

3. **Native Plugin Build-Line Stamp**
   - Inject three CMake compile definitions into `toys_juce_shared` (`plugins/cmake/ToysJucePrecompiled.cmake`), driven by cache variables / CI flags:
     - `TOYS_VERSION_STR` (defaults to `${PROJECT_VERSION}`, e.g. `"1.0.0"`)
     - `TOYS_BUILD_NUMBER` (CI passes `${GITHUB_RUN_NUMBER}`, defaults to `"local"`)
     - `TOYS_GIT_HASH` (CI passes short 7-char `git rev-parse --short HEAD`, defaults to `"dev"`)
   - Format string: `v1.0.0  build <N> (<sha>)` (e.g., `v1.0.0  build 42 (8877cb2)`).
   - Render right-aligned in subtle muted monospace (`#8A8376`, ~9.5–10 px) inside `hintBarRect_` in both:
     - `plugins/shared/ToysPluginEditor.cpp` (lines 404–413, all 22 single-plugin editors)
     - `plugins/shared/ToyBoxRackEditor.cpp` (lines 907–914, ToyBox Rack editor)
   - Trim the left hover-help text region to `hintBarRect_.withTrimmedRight(180).reduced(10, 1)` so hover help and the build stamp never overlap even at narrow window widths.

4. **Three Narrated 1920×1080 Walkthrough MP4 Videos**
   - Script: `scripts/build-walkthrough-videos.py` producing:
     - `web/beta/videos/install-macos.mp4`
     - `web/beta/videos/install-windows.mp4`
     - `web/beta/videos/install-linux.mp4`
   - Technical format: `1920x1080`, H.264 (`yuv420p`, `libx264`, `-movflags +faststart` for instant progressive web playback), AAC stereo audio, ~60–110 s each, target ~2–4 MB per file.
   - Style: Crisp dark studio slate visual cards (matching TOYS palette from `web/styles/tokens.css`: `#121315`, `#212327`, `#ece6d8` warm ivory, `#d48c38` brass, `#d95d39` signal vermilion — zero purple-on-dark), realistic OS UI mockups rendered via Pillow or headless HTML/Chromium screenshots, highlighted step captions, mouse cursor target indicators, and clear British English TTS narration.
   - Walkthrough contents:
     - **macOS:** Download zip → double-click `.dmg` → double-click `.pkg` → **macOS 15 (Sequoia)+** (*Done* → *System Settings → Privacy & Security → Open Anyway* → password/Touch ID) → **macOS 11–14** (*Right-click → Open → Open*) → *Customise* formats (AU / VST3 / CLAP / User guide) → install → Logic Pro (`Audio Units > Toys`) & DAW rescan (including `Reset & Rescan Selection` for updates) → outro showing hover help & bottom-right build line.
     - **Windows:** Right-click zip → *Extract All* → double-click `Setup.exe` → **SmartScreen** (*More info → Run anyway*) → **UAC** (*Yes*) → select formats (VST3 / CLAP) → *Install* → *Finish* & restart/rescan DAW (+ Start Menu User guide note & Smart App Control note) → outro showing hover help & bottom-right build line.
     - **Linux:** Unzip download in `~/Downloads` → unpack `Toys-*-Linux-x64.tar.gz` → run `./install-linux.sh` (or copy `VST3/*.vst3` to `~/.vst3/Toys/` and `CLAP/*.clap` to `~/.clap/Toys/`) → rescan DAW (Bitwig / Reaper / Ardour) → outro showing `User guide.html` & bottom-right build line.
   - Wait for the generator script to be reproducible on demand; commit the generated MP4s in `web/beta/videos/` (total ~6–12 MB) so **both** the Docker web container (`toys.simonlowes.cloud`) and the GitHub Actions installer packagers bundle the exact same videos without re-running TTS during every PR build.

5. **TOYS Beta Landing Page (`web/beta/index.html` + `web/beta/beta.css`)**
   - Styled cohesively with TOYS hardware design tokens (`web/styles/tokens.css` — gunmetal `#121315`, panel `#212327`, warm ivory `#ece6d8`, amber `#d48c38`, accent `#d95d39`, `Space Grotesk` / `Barlow Condensed` / `JetBrains Mono`) and matching Keel's clear single-column structure (`max-width: 920px`).
   - Served by nginx at **both**:
     - `https://toys.simonlowes.cloud/b/t9k4m/` — unlisted email link (`<meta name="robots" content="noindex, nofollow">`, mirroring Keel's `/b/p64ky/`)
     - `https://toys.simonlowes.cloud/beta/` — linked from the WebAssembly Studio's **DAW Install Guide** modal (`#dialog-install`).
   - **OS auto-detection script:** Inspects `navigator.userAgentData?.platform` / `navigator.platform` / `navigator.userAgent` (ignoring Android for Linux). Adds `.mine` (`· your computer`) to the matching download card, promotes that card first in the grid, AND moves that OS's install + video section to the top above the other platforms.
   - **Dynamic release metadata (`web/beta/release-manifest.json`):** Populates version, build number, short commit SHA, GitHub Pre-Release download URLs, and real formatted `.zip` sizes so updating to a future beta requires only updating the manifest JSON (no hand-editing HTML).
   - **Page sections:**
     1. *Hero:* `Private beta · build <N>` kicker, **TOYS**, concise lede explaining the 22 processors + 8-slot **ToyBox Rack**, native VST3 / AU (Mac) / CLAP formats, and *"Please don't share this link."*
     2. *Try right now in your browser (zero install):* Prominent strip/card linking straight to `/` (48 kHz WebAssembly Studio with built-in stems, live mic, file upload, and WAV bounce).
     3. *Download cards:* Mac (Universal, macOS 11+), Windows (64-bit, Windows 10/11), Linux (64-bit, Ubuntu 22.04+ / Debian 12+), each with `Download for <OS>` button, real zip size, and `· includes video walkthrough`.
     4. *Unsigned-installer callout:* Plain-language note matching Keel's reassurance.
     5. *Per-OS Install Sections (`#mac`, `#win`, `#linux`):* Each starts with an inline `<video controls preload="metadata" playsinline>` playing `/beta/videos/install-<os>.mp4` right on the page (works via `<video>` with range requests served by nginx), followed by the concise numbered install & bypass steps, Logic Pro `Reset & Rescan Selection` update tip, Smart App Control note on Windows, and uninstall paths.
     6. *What to try (`#try`):* Concrete TOYS-specific beta checklist:
        - Mounting and reordering modules inside the 8-slot **ToyBox Rack**, tweaking the filtered/pitch-shifted **Recycle** loop, **DryMid/WetSide** split, and sweeping the **Macro × Recycle XY Dub Pad**.
        - Pushing **Guillotine** across all five saturation circuits with **Model Morph**, **Transient Guard**, **Chop** (+18 dB), and `1x / 2x / 4x` oversampling.
        - Testing **AlterKid** vocal pitch/formant tracking, **Scale Lock**, and **Twin Harmony** with live MIDI input.
        - Routing external **Sidechain** input into **Gremlin Deluxe**, **EchoKid**, **UltraPlate**, **FreakFilter 1**, and **FreakFilter 2**.
        - Trying **UltraPlate** / **NebulaBlender** spatial tails, **EchoKid** rhythm taps & dub hold, and **Klang-Q** air shelf / dynamic silk.
        - Saving/reopening DAW sessions (confirming identical recall), toggling click-free host bypass, checking PDC delay alignment, automating knobs, and saving/loading `.toyspreset` files (or sharing **Patch JSON** between the browser Studio and racks).
     7. *Found a problem? (`#bugs`):* Reply to the invite email with the build line from the bottom-right of any TOYS plugin window (`v1.0.0  build <N> (<sha>)`), DAW + version, OS + version, format (AU/VST3/CLAP), which plugin(s), and what happened. Notes where `User guide.html` is installed and reminds testers to keep session backups.

6. **Web Studio Cross-Link & Offline Docs**
   - Update `#dialog-install` in `web/index.html` to point directly to the beta downloads & video walkthrough page (`/beta/`) alongside the concise platform summary.
   - Add `packaging/user-guide.html` (standalone dark-themed offline HTML guide covering all 23 plugins, DAW routing/sidechain/PDC/bypass, `.toyspreset` paths, install/uninstall, and bug reporting) and `packaging/third-party-licences.txt` (generated from `LICENSE` + `THIRD_PARTY_NOTICES.txt`).
   - Add `docs/beta-email-template.txt` — TOYS adaptation of Simon's Keel email template, ready to send once the email list is supplied, pointing to `https://toys.simonlowes.cloud/b/t9k4m/`.

### Non-Goals
- Apple Developer ID signing / notarisation or Windows Authenticode code signing (hooks kept ready for when certificates are available).
- Avid AAX (Pro Tools), VST2, or 32-bit x86 builds.
- Native standalone `.app` / `.exe` binaries for all 23 plugins.
- Sending any emails in this phase (Simon will provide recipients once the page and downloads are live).

### Anti-Goals
- Asking macOS or Windows beta testers to open Terminal, run `chmod +x`, or run PowerShell scripts.
- Committing 200+ MB plugin binaries into Git or copying installer `.zip`s into the Dokploy nginx container image.
- Purple-on-dark gradients, cluttered dashboards, or broken links on `toys.simonlowes.cloud`.

---

## 3. Constraints & CI / Deployment Architecture

### GitHub Actions Pipeline (`.github/workflows/build-plugins.yml`)
1. **Build metadata injection:** Pass `-DTOYS_VERSION_STR="$VERSION"`, `-DTOYS_BUILD_NUMBER="$GITHUB_RUN_NUMBER"`, and `-DTOYS_GIT_HASH="$(git rev-parse --short=7 HEAD)"` to CMake configure across all 3 native matrix jobs.
2. **Binary stripping before packaging:**
   - **macOS:** Run `strip -x` on the executable inside each `.component/Contents/MacOS/*`, `.vst3/Contents/MacOS/*`, and `.clap/Contents/MacOS/*` before packaging (expected to shrink the raw 582 MB unstripped artifact substantially; verify universal `arm64;x86_64` slices remain intact via `lipo -archs` and re-ad-hoc-sign if needed).
   - **Linux:** Run `strip --strip-unneeded` on each `.vst3/Contents/x86_64-linux/*.so` and `.clap` shared library.
   - **Windows:** MSVC Release builds already omit PDBs from plugin bundles.
3. **Installer construction & CI smoke verification (matching Keel):**
   - **macOS job:**
     - Run `bash packaging/macos/build-pkg.sh dist "$VERSION.$GITHUB_RUN_NUMBER" "Toys-$VERSION-build-$GITHUB_RUN_NUMBER-macOS.pkg"`.
     - Run `sudo installer -pkg Toys-*-macOS.pkg -target /` and assert all **23** `.component`, **23** `.vst3`, **23** `.clap`, `User guide.html`, and `Third-party licences.txt` exist in their system paths and have valid ad-hoc signatures (`codesign --verify --strict`).
     - Wrap `.pkg` + `User guide.html` + `Third-party licences.txt` into `Toys-$VERSION-build-$GITHUB_RUN_NUMBER-macOS.dmg` via `hdiutil create`, verify with `hdiutil verify` + mount check.
     - Zip `.dmg` + `packaging/read-first.txt` (`Install TOYS - read first.txt`) + `web/beta/videos/install-macos.mp4` (`Install TOYS - video walkthrough.mp4`) → `Toys-$VERSION-build-$GITHUB_RUN_NUMBER-macOS.zip`.
   - **Windows job:**
     - Install Inno Setup 6 via Chocolatey if absent, compile `packaging/windows/Toys.iss` with `/DAppVersion`, `/DBuild`, `/DSource`, `/Oinstaller`.
     - Silently install (`Start-Process $setup -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART' -Wait`), verify 23 `.vst3` bundles + 23 `.clap` files + docs exist, plant a stray file in `Toys` VST3 dir, reinstall with `/COMPONENTS=vst3` verifying stray file is removed and CLAP is removed, then run `unins000.exe /VERYSILENT` and verify clean uninstall.
     - Zip `Setup.exe` + `packaging/read-first.txt` (`Install TOYS - read first.txt`) + `web/beta/videos/install-windows.mp4` (`Install TOYS - video walkthrough.mp4`) → `Toys-$VERSION-build-$GITHUB_RUN_NUMBER-Windows.zip`.
   - **Linux job:**
     - Existing `toys_validate_plugins` + `clap-validator` gates stay intact.
     - Build `Toys-$VERSION-build-$GITHUB_RUN_NUMBER-Linux-x64.tar.gz` (23 VST3 + 23 CLAP + `install-linux.sh` + `User guide.html` + `Third-party licences.txt`).
     - Zip `.tar.gz` + `User guide.html` + `Third-party licences.txt` + `packaging/read-first.txt` (`Install TOYS - read first.txt`) + `web/beta/videos/install-linux.mp4` (`Install TOYS - video walkthrough.mp4`) → `Toys-$VERSION-build-$GITHUB_RUN_NUMBER-Linux.zip`.
4. **Publishing Pre-Release (`publish-beta` job):**
   - Triggered on tags matching `v*-beta*` or `workflow_dispatch` (with boolean input `publish_beta`, default `true` on manual dispatch or auto on `v*-beta*` tag).
   - Downloads the 3 outer `.zip` artifacts (`Toys-*-macOS.zip`, `Toys-*-Windows.zip`, `Toys-*-Linux.zip`) plus `Toys-Web-Studio.zip`.
   - Publishes a GitHub Pre-Release tagged `v<version>-beta.<GITHUB_RUN_NUMBER>` (or the pushed tag name) using `softprops/action-gh-release@v2` with `prerelease: true`.
   - Generates and uploads `release-manifest.json` containing the exact version, build number, short SHA, release tag, download URLs, and byte sizes.
   - Note: Keep the existing `publish-release` job unchanged for non-beta `v*` tags (excluding `v*-beta*` with `!contains(github.ref, '-beta')`).
5. **Nginx & Container (`deploy/nginx.conf`, `Dockerfile`, `scripts/check-container.sh`):**
   - `Dockerfile`: `COPY web/beta /usr/share/nginx/html/beta` (includes `index.html`, `beta.css`, `release-manifest.json`, and `videos/*.mp4`).
   - `deploy/nginx.conf`:
     - Serve `/beta/` from `/usr/share/nginx/html/beta/`.
     - Alias `/b/t9k4m/` (with redirect `/b/t9k4m` → `/b/t9k4m/`) to `/usr/share/nginx/html/beta/`, plus add `X-Robots-Tag "noindex, nofollow"` on both `/b/t9k4m/` and `/beta/`.
     - Ensure `video/mp4` MIME type (`types` block or nginx default) and byte-range requests work (nginx supports `Accept-Ranges: bytes` out of the box on static files).
     - Apply `Cache-Control "no-cache"` on `release-manifest.json` and HTML pages so beta version bumps appear immediately; keep default caching on `.mp4` videos.
   - `scripts/check-container.sh`: Extend assertions to check:
     - `200 text/html` `/beta/` and `/b/t9k4m/` containing `TOYS`
     - `200 text/css` `/beta/beta.css`
     - `200 application/json` `/beta/release-manifest.json`
     - `200 video/mp4` `/beta/videos/install-macos.mp4`, `/beta/videos/install-windows.mp4`, `/beta/videos/install-linux.mp4`
     - `200 text/html` `/b/t9k4m` redirecting (`-L` or `301`) to `/b/t9k4m/`.
6. **Manifest Sync & Rollout:**
   - Once the first CI beta run finishes and publishes the GitHub Pre-Release, update `web/beta/release-manifest.json` with the live tag, build number, short SHA, exact download URLs, and real byte sizes (verified via HTTP `HEAD`), merge to `main` (which triggers Dokploy auto-deploy to `https://toys.simonlowes.cloud`), and verify every live endpoint and download link returns `HTTP 200`.

### Known Existing Caveat (Not Blocking Beta Downloads)
- On `toys.simonlowes.cloud`, a Traefik header middleware currently overrides `nginx.conf`'s `Permissions-Policy` to `camera=(), microphone=(), geolocation=()`. That does not affect `/beta/`, video playback, downloads, or the synthesized/file Web Studio stems—only the browser **Live Mic Input** stem. Documented separately; untouched by this spec unless Simon asks to modify Traefik.

---

## 4. Approaches Considered

| Approach | Summary | Trade-offs | Decision |
|---|---|---|---|
| **1. Full Keel-style GUI installers + narrated walkthrough videos (GitHub Pre-Release zips + Dokploy beta page)** | Add `.dmg`/`.pkg` (macOS) and Inno Setup `Setup.exe` (Windows), Linux tarball, build-line stamp in plugin UIs, 3 narrated MP4s, `packaging/user-guide.html`, and dual-route beta page (`/b/t9k4m/` & `/beta/`) on `toys.simonlowes.cloud` pointing at GitHub Pre-Release `.zip` assets. | Takes one ~15–20 min CI run and small video generation step; zero Terminal/PowerShell for Mac/Windows testers, keeps VPS disk & Docker image tiny, matches Keel's exact polish. | **Chosen by Simon** |
| **2. Keep script-based zips (`install-macos.sh` / `install-windows.ps1`)** | Publish existing CI zips as-is with videos explaining Terminal and PowerShell commands. | Faster initially, but higher friction and more support emails from non-technical DAW users. | Rejected |
| **3. Separate Dokploy `drop` service with mounted Docker volume (like Keel's `/b/p64ky/`)** | Upload 300+ MB of zips manually onto the Hostinger VPS under `simonlowes.cloud/b/...` via a new Dokploy `drop` app. | Duplicates Keel's manual file-upload workflow, consumes Hostinger VPS disk/bandwidth, and drifts out of sync with GitHub Actions; GitHub Pre-Releases already provide versioned CDN hosting for the public AGPLv3 repo. | Rejected (builder call) |

---

## 5. Explicit Builder Calls (For Simon's Review)

1. **No native standalone `.app` / `.exe` binaries:** Shipping 23 standalone apps would clutter `/Applications` and the Start Menu with 23 icons. The zero-install 48 kHz **WebAssembly Studio** at `https://toys.simonlowes.cloud/` fills that standalone testing role.
2. **Target architectures:** macOS Universal (`arm64` + `x86_64`, macOS 11+), Windows 10/11 **64-bit (`x64`)**, and Linux **64-bit (`x64`, Ubuntu 22.04+ / Debian 12+)**—matching `Toys`' existing CI matrix (no 32-bit x86 builds).
3. **Dual URLs on `toys.simonlowes.cloud`:** Unlisted **`https://toys.simonlowes.cloud/b/t9k4m/`** (`noindex, nofollow`, matching Keel's `/b/p64ky/` pattern for the invite email) **plus** `/beta/` (linked from the Web Studio's `DAW Install Guide`), keeping `/` as the WebAssembly Studio.
4. **Download hosting:** Outer `.zip` bundles live on **GitHub Pre-Releases** (`simon-lowes/Toys`, public AGPLv3 repo, fast global CDN, no VPS bloat). The three small walkthrough MP4s (~2–4 MB each) are served directly from `toys.simonlowes.cloud` for instant inline playback AND bundled inside each `.zip`.
5. **macOS `postinstall` vs manual `xattr`:** Inside the `.pkg`, `postinstall` automatically runs `xattr -cr`, ad-hoc `codesign --force --deep --sign -`, and `killall -9 AudioComponentRegistrar`, so testers only have to bypass Gatekeeper **once** on the `.pkg` itself (not 69 times across individual plugins).
6. **Binary stripping:** Strip symbols on macOS (`strip -x`) and Linux (`strip --strip-unneeded`) Release bundles before packaging so downloads stay much smaller than the current unstripped 582 MB Mac / 258 MB Linux CI artifacts.
7. **Build-line stamp placement:** Right-aligned inside the existing bottom `hintBarRect_` in both `ToysPluginEditor.cpp` and `ToyBoxRackEditor.cpp` (mirroring Keel's bottom-right `v0.1.0 build 111 (278a7ce)`), trimming the left hint text box by 180 px so they never overlap.
8. **Future email sender:** Note that the Gmail account connected to Antigravity is `simoncodingapi@gmail.com`. No emails will be sent until Simon supplies the recipient addresses and confirms whether to send from that account or provide drafts/copy for his main mailbox.

---

## 6. Left to the Builder

- Exact Pillow / HTML frame-rendering implementation, TTS voice engine choice (British English), and audio normalization in `scripts/build-walkthrough-videos.py`.
- Exact generated `AppId` UUID for `packaging/windows/Toys.iss`.
- Exact CSS spacing, responsive breakpoints, and subtle typography sizing in `web/beta/beta.css` and `packaging/user-guide.html` (staying strictly within TOYS hardware palette tokens).
- Whether `Toys-Web-Studio.zip` is also attached to the GitHub Pre-Release alongside the 3 native platform `.zip`s (optional; harmless to include).

---

## 7. Open Decisions (From Builder Check)

1. **Private/unlisted vs. open beta access:** Since `simon-lowes/Toys` is a public GitHub repo, hosting `.zip` bundles as GitHub Pre-Releases and linking `/beta/` from the Studio modal conflicts with *"Private beta — please don't share this link"* and `noindex` headers. Decide between: (a) open beta (soften copy, keep GitHub Pre-Releases + Studio link), or (b) unlisted/private beta (drop Studio link, keep `noindex` + `/b/t9k4m/`, host `.zip`s on an unlisted VPS/Dokploy volume like Keel).
2. **Linux baseline OS (`ubuntu-22.04` vs. `ubuntu-24.04`):** `.github/workflows/build-plugins.yml` builds Linux on `ubuntu-24.04` (glibc 2.39) with no glibc ceiling check. Decide whether to move the Linux CI runner down to `ubuntu-22.04` (+ glibc check, so Ubuntu 22.04+ / Debian 12+ really work) or keep `ubuntu-24.04` and update the page, user guide, and walkthrough video to state **Ubuntu 24.04+**.
3. **Bug-report contact channel & `COMPANY_EMAIL`:** Clarify where testers without an invite email (or reading `User guide.html` / `read-first.txt`) should report bugs (GitHub Issues, a specific email address, or both), whether `COMPANY_EMAIL "toys@example.com"` in `plugins/cmake/ToysJucePrecompiled.cmake` should be updated, and which sender account to use when Simon supplies the beta email list (`simoncodingapi@gmail.com` is currently connected).

