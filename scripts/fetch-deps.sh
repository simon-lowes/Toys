#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEPS_DIR="${ROOT_DIR}/third_party"
JUCE_VERSION="${JUCE_VERSION:-9.0.6}"

mkdir -p "${DEPS_DIR}"

if [ ! -d "${DEPS_DIR}/JUCE/.git" ]; then
  echo "==> Cloning JUCE ${JUCE_VERSION}..."
  git clone --depth 1 --branch "${JUCE_VERSION}" https://github.com/juce-framework/JUCE.git "${DEPS_DIR}/JUCE"
else
  echo "==> JUCE already present at ${DEPS_DIR}/JUCE"
fi

if [ ! -d "${DEPS_DIR}/clap-juce-extensions/.git" ]; then
  echo "==> Cloning clap-juce-extensions (with submodules)..."
  git clone --depth 1 --recurse-submodules https://github.com/free-audio/clap-juce-extensions.git "${DEPS_DIR}/clap-juce-extensions"
else
  echo "==> clap-juce-extensions already present at ${DEPS_DIR}/clap-juce-extensions"
  git -C "${DEPS_DIR}/clap-juce-extensions" submodule update --init --recursive --depth 1 || true
fi

echo "==> Dependencies ready in ${DEPS_DIR}"
