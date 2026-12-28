#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC_DIR="${1:-${SCRIPT_DIR}}"

AU_DST="${HOME}/Library/Audio/Plug-Ins/Components"
VST3_DST="${HOME}/Library/Audio/Plug-Ins/VST3/Toys"
CLAP_DST="${HOME}/Library/Audio/Plug-Ins/CLAP/Toys"

mkdir -p "${AU_DST}" "${VST3_DST}" "${CLAP_DST}"

echo "==> Installing TOYS plugins for macOS..."
shopt -s nullglob

au_count=0
for item in "${SRC_DIR}"/AU/*.component "${SRC_DIR}"/*.component; do
  [ -d "${item}" ] || continue
  base="$(basename "${item}")"
  rm -rf "${AU_DST}/${base}"
  cp -R "${item}" "${AU_DST}/${base}"
  xattr -cr "${AU_DST}/${base}" || true
  codesign --force --deep --sign - "${AU_DST}/${base}" || true
  au_count=$((au_count + 1))
done

vst3_count=0
for item in "${SRC_DIR}"/VST3/*.vst3 "${SRC_DIR}"/*.vst3; do
  [ -d "${item}" ] || continue
  base="$(basename "${item}")"
  rm -rf "${VST3_DST}/${base}"
  cp -R "${item}" "${VST3_DST}/${base}"
  xattr -cr "${VST3_DST}/${base}" || true
  codesign --force --deep --sign - "${VST3_DST}/${base}" || true
  vst3_count=$((vst3_count + 1))
done

clap_count=0
for item in "${SRC_DIR}"/CLAP/*.clap "${SRC_DIR}"/*.clap; do
  [ -d "${item}" ] || [ -f "${item}" ] || continue
  base="$(basename "${item}")"
  rm -rf "${CLAP_DST}/${base}"
  cp -R "${item}" "${CLAP_DST}/${base}"
  xattr -cr "${CLAP_DST}/${base}" || true
  codesign --force --deep --sign - "${CLAP_DST}/${base}" || true
  clap_count=$((clap_count + 1))
done

echo "==> Refreshing macOS AudioComponentRegistrar..."
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo "==> Done! Installed ${au_count} AU, ${vst3_count} VST3, and ${clap_count} CLAP plugins."
echo "    Restart Logic Pro / Ableton Live / Reaper / Bitwig to rescan."
