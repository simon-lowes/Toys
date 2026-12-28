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
expect 200 application/javascript /src/visualizer.js
expect 200 application/javascript /src/worklet-processor.js
expect 200 application/javascript /src/wasm/toys_dsp.js
expect 200 application/wasm /src/wasm/toys_dsp.wasm
expect 200 text/plain /LICENSE 'GNU AFFERO GENERAL PUBLIC LICENSE'
expect 200 text/plain /THIRD_PARTY_NOTICES.txt 'VST'
expect 404 text/html /serve.mjs
expect 404 text/html /no-such-page

exit $failed
