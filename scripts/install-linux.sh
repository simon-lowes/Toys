#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC_DIR="${1:-${SCRIPT_DIR}}"

VST3_DST="${HOME}/.vst3/Toys"
CLAP_DST="${HOME}/.clap/Toys"

mkdir -p "${VST3_DST}" "${CLAP_DST}"

shopt -s nullglob
vst3_count=0
for item in "${SRC_DIR}"/VST3/*.vst3 "${SRC_DIR}"/*.vst3; do
  [ -d "${item}" ] || continue
  base="$(basename "${item}")"
  rm -rf "${VST3_DST}/${base}"
  cp -R "${item}" "${VST3_DST}/${base}"
  vst3_count=$((vst3_count + 1))
done

clap_count=0
for item in "${SRC_DIR}"/CLAP/*.clap "${SRC_DIR}"/*.clap; do
  [ -f "${item}" ] || [ -d "${item}" ] || continue
  base="$(basename "${item}")"
  rm -rf "${CLAP_DST}/${base}"
  cp -R "${item}" "${CLAP_DST}/${base}"
  clap_count=$((clap_count + 1))
done

echo "==> Installed ${vst3_count} VST3 -> ${VST3_DST}"
echo "==> Installed ${clap_count} CLAP -> ${CLAP_DST}"
echo "    Restart Bitwig / Reaper / Ardour to rescan."
