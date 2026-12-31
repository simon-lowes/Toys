#!/usr/bin/env bash
# Checks how a running copy of the TOYS Web Studio container answers.
# Usage: check-container.sh http://127.0.0.1:8788
set -euo pipefail
base=${1:?address of the running site}
failed=0

# expect <status> <content type starts with> <path> [text the body must hold]
expect() {
  local body status type
  body=$(mktemp)
  read -r status type < <(curl -s -o "$body" -w '%{http_code} %{content_type}\n' "$base$3")
  if [[ $status != "$1" || $type != "$2"* ]] || { [[ -n ${4-} ]] && ! grep -qF "$4" "$body"; }; then
    echo "FAIL $3: got $status $type, wanted $1 $2 ${4-}"
    failed=1
  else
    echo "ok   $3: $status $type"
  fi
  rm -f "$body"
}

expect_header() {
  local headers status
  headers=$(mktemp)
  status=$(curl -s -o /dev/null -D "$headers" -w '%{http_code}' "$base$2")
  if [[ $status != "$1" ]] || ! grep -iqE "^${3}:[[:space:]]*.*${4}" "$headers"; then
    echo "FAIL $2: got $status without header '$3: *$4*'"
    failed=1
  else
    echo "ok   $2: $status ($3 matches $4)"
  fi
  rm -f "$headers"
}

expect_status_any() {
  local path=$1
  shift
  local status matched=0 wanted
  status=$(curl -s -o /dev/null -w '%{http_code}' "$base$path")
  for wanted in "$@"; do
    if [[ $status == "$wanted" ]]; then
      matched=1
      break
    fi
  done
  if [[ $matched -eq 0 ]]; then
    echo "FAIL $path: got $status, wanted one of: $*"
    failed=1
  else
    echo "ok   $path: $status"
  fi
}

for _ in $(seq 30); do
  curl -sf -o /dev/null "$base/" && break
  sleep 1
done

expect 200 text/html / 'TOYS'
expect 200 text/css /styles/tokens.css
expect 200 text/css /styles/faceplates.css
expect 200 text/css /styles/studio.css
expect 200 application/javascript /src/main.js
expect 200 application/javascript /src/audio-engine.js
expect 200 application/javascript /src/hardware-controls.js
expect 200 application/javascript /src/telemetry.js
expect 200 application/javascript /src/visualizer.js
expect 200 application/javascript /src/worklet-processor.js
expect 200 application/javascript /src/wasm/toys_dsp.js
expect 200 application/wasm /src/wasm/toys_dsp.wasm
expect 200 text/plain /LICENSE 'GNU AFFERO GENERAL PUBLIC LICENSE'
expect 200 text/plain /THIRD_PARTY_NOTICES.txt 'VST'
expect 404 text/html /serve.mjs
expect 404 text/html /no-such-page
expect 404 text/html /beta/

expect_header 301 /b/t9k4m 'Location' '/b/t9k4m/'
expect 200 text/html /b/t9k4m/ 'Private beta'
expect_header 200 /b/t9k4m/ 'X-Robots-Tag' 'noindex,[[:space:]]*nofollow'
expect 200 image/webp /assets/textures/walnut.webp
expect 200 image/webp /assets/textures/wrinkle.webp
expect 200 image/webp /assets/textures/brushed.webp
expect 200 image/webp /assets/textures/brushed-silver.webp
expect 200 image/webp /assets/textures/hammered-olive.webp
expect 200 image/webp /assets/textures/hammertone-slate.webp
expect 200 image/webp /assets/textures/putty-bronze.webp
expect 200 image/webp /assets/hardware/knob-bakelite.webp
expect 200 image/webp /assets/hardware/switch-toggle.webp
expect 200 image/webp /assets/hardware/vu-frame.webp
expect 200 font/woff2 /assets/fonts/space-grotesk-normal.woff2
expect 200 audio/mpeg /assets/loops/drums.mp3
expect 200 audio/mpeg /assets/loops/solo_snare.mp3
expect 200 audio/mpeg /assets/loops/solo_vocal.mp3
expect 200 audio/mpeg /assets/loops/solo_clean_eguitar.mp3
expect 200 audio/mpeg /assets/loops/solo_marimba.mp3
expect 200 application/json /assets/loops/manifest.json
expect_header 200 /src/main.js 'Cache-Control' 'no-cache|must-revalidate'
expect_header 200 /src/wasm/toys_dsp.js 'Cache-Control' 'no-cache|must-revalidate'
expect_header 200 /b/t9k4m/beta.js 'Cache-Control' 'no-cache|must-revalidate'
expect 200 text/css /b/t9k4m/beta.css
expect 200 application/javascript /b/t9k4m/beta.js
expect 200 application/json /b/t9k4m/release-manifest.json
expect 200 video/mp4 /b/t9k4m/videos/install-macos.mp4
expect 200 video/mp4 /b/t9k4m/videos/install-windows.mp4
expect 200 video/mp4 /b/t9k4m/videos/install-linux.mp4
expect_status_any /b/t9k4m/files/ 403 404
expect_header 404 /b/t9k4m/files/ 'X-Robots-Tag' 'noindex,[[:space:]]*nofollow'

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
if [[ -f "$repo_root/web/index.html" && -d "$repo_root/web/src" && -f "$repo_root/README.md" ]]; then
  if grep -rn '/b/t9k4m' "$repo_root/web/index.html" "$repo_root/web/src" "$repo_root/README.md"; then
    echo "FAIL repo-grep: found forbidden /b/t9k4m reference in public files"
    failed=1
  else
    echo "ok   repo-grep: no /b/t9k4m references in web/index.html, web/src, or README.md"
  fi
fi

exit $failed
