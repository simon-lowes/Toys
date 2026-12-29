#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
EMSDK_ENV="${EMSDK_ENV:-/home/antigravity/emsdk/emsdk_env.sh}"

if ! command -v em++ >/dev/null 2>&1; then
  if [ -f "${EMSDK_ENV}" ]; then
    # shellcheck disable=SC1090
    source "${EMSDK_ENV}" >/dev/null
  else
    echo "Error: em++ not found and ${EMSDK_ENV} missing." >&2
    exit 1
  fi
fi

OBJ_DIR="${ROOT_DIR}/build/wasm-obj"
OUT_DIR="${ROOT_DIR}/web/src/wasm"
mkdir -p "${OBJ_DIR}" "${OUT_DIR}"

CXX_SRCS=(
  "${ROOT_DIR}/dsp/processors/ToyCatalog.cpp"
  "${ROOT_DIR}/dsp/processors/SaturationToys.cpp"
  "${ROOT_DIR}/dsp/processors/DelayToys.cpp"
  "${ROOT_DIR}/dsp/processors/ReverbToys.cpp"
  "${ROOT_DIR}/dsp/processors/PitchWidthToys.cpp"
  "${ROOT_DIR}/dsp/processors/ModFilterToys.cpp"
  "${ROOT_DIR}/dsp/processors/EqToys.cpp"
  "${ROOT_DIR}/dsp/processors/ToyBoxRack.cpp"
  "${ROOT_DIR}/wasm/toys_wasm_bridge.cpp"
)

OBJS=()
for src in "${CXX_SRCS[@]}"; do
  base="$(basename "${src}" .cpp)"
  obj="${OBJ_DIR}/${base}.o"
  echo "==> [WASM] Compiling ${base}.cpp..."
  em++ -c "${src}" -o "${obj}" \
    -std=c++20 -O3 -flto -Werror -Wall \
    -I"${ROOT_DIR}/dsp/include" \
    -I"${ROOT_DIR}/dsp/processors"
  OBJS+=("${obj}")
done

echo "==> [WASM] Linking ES6 module web/src/wasm/toys_dsp.{js,wasm}..."
em++ "${OBJS[@]}" -o "${OUT_DIR}/toys_dsp.js" \
  -O3 -flto \
  -sINCOMING_MODULE_JS_API=wasmBinary,instantiateWasm,locateFile \
  -sEXPORT_ES6 \
  -sENVIRONMENT=web,worker \
  -sALLOW_MEMORY_GROWTH \
  -sSTACK_SIZE=1MB \
  -sEXPORTED_FUNCTIONS=@"${ROOT_DIR}/wasm/exported_funcs.txt" \
  -sEXPORTED_RUNTIME_METHODS=HEAPF32,HEAPU8,UTF8ToString,stringToUTF8,lengthBytesUTF8

ls -lh "${OUT_DIR}/toys_dsp.js" "${OUT_DIR}/toys_dsp.wasm"
echo "==> [WASM] Build complete!"
