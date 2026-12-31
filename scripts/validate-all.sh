#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${1:-${ROOT_DIR}/build}"
TOOLS_DIR="${BUILD_DIR}/tools"

CLAP_VALIDATOR=""
if command -v clap-validator >/dev/null 2>&1; then
  CLAP_VALIDATOR="$(command -v clap-validator)"
elif [ -f "${TOOLS_DIR}/bin/clap-validator" ] && [ -x "${TOOLS_DIR}/bin/clap-validator" ]; then
  CLAP_VALIDATOR="${TOOLS_DIR}/bin/clap-validator"
elif [ -f "${TOOLS_DIR}/clap-validator" ] && [ -x "${TOOLS_DIR}/clap-validator" ]; then
  CLAP_VALIDATOR="${TOOLS_DIR}/clap-validator"
fi

PLUGINVAL=""
if command -v pluginval >/dev/null 2>&1; then
  PLUGINVAL="$(command -v pluginval)"
elif [ -f "${TOOLS_DIR}/pluginval" ] && [ -x "${TOOLS_DIR}/pluginval" ]; then
  PLUGINVAL="${TOOLS_DIR}/pluginval"
elif [ -d "${TOOLS_DIR}/pluginval" ]; then
  PLUGINVAL="$(find "${TOOLS_DIR}/pluginval" -type f -name 'pluginval' -perm -111 2>/dev/null | head -n 1 || true)"
fi

echo "==> [1/4] Running C++20 DSP, real-time safety & telemetry tests..."
ctest --test-dir "${BUILD_DIR}" -C Release --output-on-failure

echo "==> [2/4] Running out-of-process binary smoke validator..."
if [ -f "${BUILD_DIR}/toys_validate_plugins" ] && [ -x "${BUILD_DIR}/toys_validate_plugins" ]; then
  "${BUILD_DIR}/toys_validate_plugins" "${BUILD_DIR}"
fi

if [ "$(uname -s)" = "Darwin" ] && command -v auval >/dev/null 2>&1; then
  echo "==> [3/4] Running Apple auval -v across all 23 Audio Units..."
  AU_LIST="$(find "${BUILD_DIR}" -maxdepth 4 -path "*_artefacts*AU/*.component" -type d | sort)"
  au_count=0
  if [ -n "${AU_LIST}" ]; then
    au_count="$(printf '%s\n' "${AU_LIST}" | wc -l | tr -d ' ')"
  fi
  [ "${au_count}" -eq 23 ] || { echo "Expected 23 .component bundles, found ${au_count}" >&2; exit 1; }

  USER_COMP_DIR="${HOME}/Library/Audio/Plug-Ins/Components"
  mkdir -p "${USER_COMP_DIR}"
  AU_BACKUP_DIR="$(mktemp -d)"
  STAGED_NAMES_FILE="${AU_BACKUP_DIR}/staged.txt"
  BACKED_UP_NAMES_FILE="${AU_BACKUP_DIR}/backed_up.txt"
  : > "${STAGED_NAMES_FILE}"
  : > "${BACKED_UP_NAMES_FILE}"

  cleanup_auval() {
    if [ -f "${STAGED_NAMES_FILE}" ]; then
      while IFS= read -r name; do
        [ -n "${name}" ] || continue
        rm -rf "${USER_COMP_DIR:?}/${name}"
      done < "${STAGED_NAMES_FILE}"
    fi
    if [ -f "${BACKED_UP_NAMES_FILE}" ]; then
      while IFS= read -r name; do
        [ -n "${name}" ] || continue
        if [ -d "${AU_BACKUP_DIR}/${name}" ]; then
          mv "${AU_BACKUP_DIR}/${name}" "${USER_COMP_DIR}/${name}"
        fi
      done < "${BACKED_UP_NAMES_FILE}"
    fi
    rm -rf "${AU_BACKUP_DIR}"
    killall -9 AudioComponentRegistrar 2>/dev/null || true
  }
  trap cleanup_auval EXIT

  while IFS= read -r src; do
    [ -n "${src}" ] || continue
    name="$(basename "${src}")"
    dest="${USER_COMP_DIR}/${name}"
    if [ -e "${dest}" ]; then
      mv "${dest}" "${AU_BACKUP_DIR}/${name}"
      printf '%s\n' "${name}" >> "${BACKED_UP_NAMES_FILE}"
    fi
    cp -R "${src}" "${dest}"
    printf '%s\n' "${name}" >> "${STAGED_NAMES_FILE}"
    codesign --force --deep --sign - "${dest}" >/dev/null
  done <<EOF
${AU_LIST}
EOF

  killall -9 AudioComponentRegistrar 2>/dev/null || true
  sleep 2

  au_ok=0
  au_fail=0
  while IFS= read -r name; do
    [ -n "${name}" ] || continue
    comp="${USER_COMP_DIR}/${name}"
    plist="${comp}/Contents/Info.plist"
    au_type="$(/usr/libexec/PlistBuddy -c "Print :AudioComponents:0:type" "${plist}")"
    au_sub="$(/usr/libexec/PlistBuddy -c "Print :AudioComponents:0:subtype" "${plist}")"
    au_mfg="$(/usr/libexec/PlistBuddy -c "Print :AudioComponents:0:manufacturer" "${plist}")"
    echo "  -> auval -v ${au_type} ${au_sub} ${au_mfg} (${name})"
    if ! out="$(auval -v "${au_type}" "${au_sub}" "${au_mfg}" 2>&1)"; then
      printf '%s\n' "${out}" | tail -n 40 >&2
      echo "ERROR: auval failed for ${name}" >&2
      au_fail=$((au_fail + 1))
    elif ! printf '%s\n' "${out}" | grep -q "AU VALIDATION SUCCEEDED"; then
      printf '%s\n' "${out}" | tail -n 40 >&2
      echo "ERROR: auval did not report AU VALIDATION SUCCEEDED for ${name}" >&2
      au_fail=$((au_fail + 1))
    else
      au_ok=$((au_ok + 1))
    fi
  done < "${STAGED_NAMES_FILE}"

  cleanup_auval
  trap - EXIT
  [ "${au_fail}" -eq 0 ] || { echo "auval failed on ${au_fail} Audio Unit(s)!" >&2; exit 1; }
  echo "==> auval: ${au_ok}/23 Audio Units PASSED!"
else
  echo "==> [SKIP] Apple auval (not running on macOS)."
fi

if [ -n "${CLAP_VALIDATOR}" ]; then
  echo "==> [4a/4] Running clap-validator across all CLAP plugins..."
  CLAP_LIST="$(find "${BUILD_DIR}" -maxdepth 4 -path "*_artefacts*CLAP/*.clap" | sort)"
  clap_count=0
  if [ -n "${CLAP_LIST}" ]; then
    clap_count="$(printf '%s\n' "${CLAP_LIST}" | wc -l | tr -d ' ')"
  fi
  [ "${clap_count}" -eq 23 ] || { echo "Expected 23 .clap files, found ${clap_count}" >&2; exit 1; }
  clap_fail=0
  while IFS= read -r c; do
    [ -n "${c}" ] || continue
    echo "  -> Validating $(basename "${c}")"
    if ! "${CLAP_VALIDATOR}" validate --only-failed "${c}"; then
      clap_fail=$((clap_fail + 1))
    fi
  done <<EOF
${CLAP_LIST}
EOF
  [ "${clap_fail}" -eq 0 ] || { echo "clap-validator failed on ${clap_fail} plugin(s)!" >&2; exit 1; }
  echo "==> clap-validator: 23/23 CLAP plugins PASSED!"
else
  echo "==> [SKIP] clap-validator not installed."
fi

if [ -n "${PLUGINVAL}" ]; then
  echo "==> [4b/4] Running Tracktion pluginval (strictness 8) across all VST3 bundles..."
  VST3_LIST="$(find "${BUILD_DIR}" -maxdepth 4 -path "*_artefacts*VST3/*.vst3" -type d | sort)"
  vst3_count=0
  if [ -n "${VST3_LIST}" ]; then
    vst3_count="$(printf '%s\n' "${VST3_LIST}" | wc -l | tr -d ' ')"
  fi
  [ "${vst3_count}" -eq 23 ] || { echo "Expected 23 .vst3 bundles, found ${vst3_count}" >&2; exit 1; }
  pv_fail=0
  while IFS= read -r v; do
    [ -n "${v}" ] || continue
    echo "  -> Validating $(basename "${v}")"
    if command -v xvfb-run >/dev/null 2>&1; then
      if ! xvfb-run -a "${PLUGINVAL}" --strictness-level 8 --skip-gui-tests --validate-in-process --timeout-ms 60000 --validate "${v}"; then
        pv_fail=$((pv_fail + 1))
      fi
    else
      if ! "${PLUGINVAL}" --strictness-level 8 --skip-gui-tests --validate-in-process --timeout-ms 60000 --validate "${v}"; then
        pv_fail=$((pv_fail + 1))
      fi
    fi
  done <<EOF
${VST3_LIST}
EOF
  [ "${pv_fail}" -eq 0 ] || { echo "pluginval failed on ${pv_fail} plugin(s)!" >&2; exit 1; }
  echo "==> pluginval: 23/23 VST3 plugins PASSED strictness level 8!"
else
  echo "==> [SKIP] pluginval not installed."
fi
