#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${1:-${ROOT_DIR}/build}"
TOOLS_DIR="${BUILD_DIR}/tools"

CLAP_VALIDATOR=""
if command -v clap-validator >/dev/null 2>&1; then
  CLAP_VALIDATOR="$(command -v clap-validator)"
elif [ -x "${TOOLS_DIR}/bin/clap-validator" ]; then
  CLAP_VALIDATOR="${TOOLS_DIR}/bin/clap-validator"
elif [ -x "${TOOLS_DIR}/clap-validator" ]; then
  CLAP_VALIDATOR="${TOOLS_DIR}/clap-validator"
fi

PLUGINVAL=""
if command -v pluginval >/dev/null 2>&1; then
  PLUGINVAL="$(command -v pluginval)"
elif [ -x "${TOOLS_DIR}/pluginval" ]; then
  PLUGINVAL="${TOOLS_DIR}/pluginval"
fi

echo "==> [1/3] Running C++20 DSP tests & benchmarks..."
ctest --test-dir "${BUILD_DIR}" -C Release --output-on-failure

echo "==> [2/3] Running out-of-process binary smoke validator..."
if [ -x "${BUILD_DIR}/toys_validate_plugins" ]; then
  "${BUILD_DIR}/toys_validate_plugins" "${BUILD_DIR}"
fi

if [ -n "${CLAP_VALIDATOR}" ]; then
  echo "==> [3a/3] Running clap-validator across all CLAP plugins..."
  mapfile -t CLAPS < <(find "${BUILD_DIR}" -path "*_artefacts*CLAP/*.clap" | sort)
  [ "${#CLAPS[@]}" -eq 23 ] || { echo "Expected 23 .clap files, found ${#CLAPS[@]}" >&2; exit 1; }
  clap_fail=0
  for c in "${CLAPS[@]}"; do
    echo "  -> Validating $(basename "${c}")"
    if ! "${CLAP_VALIDATOR}" validate --only-failed "${c}"; then
      clap_fail=$((clap_fail + 1))
    fi
  done
  [ "${clap_fail}" -eq 0 ] || { echo "clap-validator failed on ${clap_fail} plugin(s)!" >&2; exit 1; }
  echo "==> clap-validator: 23/23 CLAP plugins PASSED!"
else
  echo "==> [SKIP] clap-validator not installed."
fi

if [ -n "${PLUGINVAL}" ]; then
  echo "==> [3b/3] Running Tracktion pluginval (strictness 5) across all VST3 bundles..."
  mapfile -t VST3S < <(find "${BUILD_DIR}" -maxdepth 4 -path "*_artefacts*VST3/*.vst3" -type d | sort)
  [ "${#VST3S[@]}" -eq 23 ] || { echo "Expected 23 .vst3 bundles, found ${#VST3S[@]}" >&2; exit 1; }
  pv_fail=0
  for v in "${VST3S[@]}"; do
    echo "  -> Validating $(basename "${v}")"
    if command -v xvfb-run >/dev/null 2>&1; then
      if ! xvfb-run -a "${PLUGINVAL}" --strictness-level 5 --validate-in-process "${v}"; then
        pv_fail=$((pv_fail + 1))
      fi
    else
      if ! "${PLUGINVAL}" --strictness-level 5 --validate-in-process "${v}"; then
        pv_fail=$((pv_fail + 1))
      fi
    fi
  done
  [ "${pv_fail}" -eq 0 ] || { echo "pluginval failed on ${pv_fail} plugin(s)!" >&2; exit 1; }
  echo "==> pluginval: 23/23 VST3 plugins PASSED strictness level 5!"
else
  echo "==> [SKIP] pluginval not installed."
fi
