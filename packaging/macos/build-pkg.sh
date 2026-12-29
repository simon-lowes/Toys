#!/usr/bin/env bash
set -euo pipefail

# Build customisable macOS installer (.pkg) wrapped in a UDZO .dmg for TOYS.
#
# Usage:
#   bash packaging/macos/build-pkg.sh <version> <build_number> <stage_dir> <out_dmg>
#
# Expected <stage_dir> layout:
#   AU/    23 .component bundles
#   VST3/  23 .vst3 bundles
#   CLAP/  23 .clap bundles
#   docs/  "User guide.html" and "Third-party licences.txt"
#
# Optional environment variable:
#   APPLE_INSTALLER_IDENTITY  "Developer ID Installer: ..." identity to sign the
#                             distribution .pkg with --timestamp.

if [[ $# -ne 4 ]]; then
  echo "Usage: $0 <version> <build_number> <stage_dir> <out_dmg>" >&2
  exit 1
fi

VERSION="$1"
BUILD_NUMBER="$2"
STAGE_DIR_ARG="$3"
OUT_DMG_ARG="$4"

if [[ "${OUT_DMG_ARG}" != *.dmg ]]; then
  echo "Error: <out_dmg> must end with .dmg (got: ${OUT_DMG_ARG})" >&2
  exit 1
fi

if [[ ! -d "${STAGE_DIR_ARG}" ]]; then
  echo "Error: stage directory does not exist: ${STAGE_DIR_ARG}" >&2
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
STAGE_DIR="$(cd "${STAGE_DIR_ARG}" && pwd)"

OUT_DMG_PARENT="$(dirname "${OUT_DMG_ARG}")"
mkdir -p "${OUT_DMG_PARENT}"
OUT_DMG="$(cd "${OUT_DMG_PARENT}" && pwd)/$(basename "${OUT_DMG_ARG}")"
OUT_PKG="${OUT_DMG%.dmg}.pkg"

# Exact 23 TOYS product names from CMakeLists.txt
TOYS_PLUGIN_NAMES=(
  "Guillotine"
  "GlowTube"
  "PocketGlow"
  "Gremlin Deluxe"
  "Gremlin"
  "EchoKid"
  "EchoKid Jr"
  "TimeWarp 93"
  "PocketTap"
  "PrismGrain"
  "UltraPlate"
  "PocketPlate"
  "NebulaBlender"
  "AlterKid"
  "WideShift"
  "PocketShift"
  "FreakFilter 1"
  "FreakFilter 2"
  "PhaseQueen"
  "PanBox"
  "TremoloBox"
  "Klang-Q"
  "ToyBox Rack"
)

for sub in AU VST3 CLAP docs; do
  if [[ ! -d "${STAGE_DIR}/${sub}" ]]; then
    echo "Error: missing required staging subdirectory: ${STAGE_DIR}/${sub}" >&2
    exit 1
  fi
done

for name in "${TOYS_PLUGIN_NAMES[@]}"; do
  if [[ ! -d "${STAGE_DIR}/AU/${name}.component" ]]; then
    echo "Error: missing AU bundle: ${STAGE_DIR}/AU/${name}.component" >&2
    exit 1
  fi
  if [[ ! -d "${STAGE_DIR}/VST3/${name}.vst3" ]]; then
    echo "Error: missing VST3 bundle: ${STAGE_DIR}/VST3/${name}.vst3" >&2
    exit 1
  fi
  if [[ ! -e "${STAGE_DIR}/CLAP/${name}.clap" ]]; then
    echo "Error: missing CLAP bundle: ${STAGE_DIR}/CLAP/${name}.clap" >&2
    exit 1
  fi
done

au_count="$(find "${STAGE_DIR}/AU" -mindepth 1 -maxdepth 1 -name '*.component' | wc -l | tr -d ' ')"
vst3_count="$(find "${STAGE_DIR}/VST3" -mindepth 1 -maxdepth 1 -name '*.vst3' | wc -l | tr -d ' ')"
clap_count="$(find "${STAGE_DIR}/CLAP" -mindepth 1 -maxdepth 1 -name '*.clap' | wc -l | tr -d ' ')"
if [[ "${au_count}" -ne 23 || "${vst3_count}" -ne 23 || "${clap_count}" -ne 23 ]]; then
  echo "Error: expected exactly 23 AU, 23 VST3, and 23 CLAP plug-ins (found AU=${au_count}, VST3=${vst3_count}, CLAP=${clap_count})" >&2
  exit 1
fi

for doc in "User guide.html" "Third-party licences.txt"; do
  if [[ ! -f "${STAGE_DIR}/docs/${doc}" ]]; then
    echo "Error: missing doc file: ${STAGE_DIR}/docs/${doc}" >&2
    exit 1
  fi
done

WORK="$(mktemp -d "${TMPDIR:-/tmp}/toys-macos-pkg.XXXXXX")"
trap 'rm -rf "${WORK}"' EXIT

mkdir -p \
  "${WORK}/root-au" \
  "${WORK}/root-vst3" \
  "${WORK}/root-clap" \
  "${WORK}/root-docs" \
  "${WORK}/scripts-au" \
  "${WORK}/scripts-vst3" \
  "${WORK}/scripts-clap" \
  "${WORK}/pkgs" \
  "${WORK}/resources" \
  "${WORK}/dmg"

echo "==> Staging TOYS ${VERSION} (build ${BUILD_NUMBER}) payloads..."
for name in "${TOYS_PLUGIN_NAMES[@]}"; do
  ditto "${STAGE_DIR}/AU/${name}.component" "${WORK}/root-au/${name}.component"
  ditto "${STAGE_DIR}/VST3/${name}.vst3" "${WORK}/root-vst3/${name}.vst3"
  ditto "${STAGE_DIR}/CLAP/${name}.clap" "${WORK}/root-clap/${name}.clap"
done
ditto "${STAGE_DIR}/docs/User guide.html" "${WORK}/root-docs/User guide.html"
ditto "${STAGE_DIR}/docs/Third-party licences.txt" "${WORK}/root-docs/Third-party licences.txt"

# Prevent macOS Installer from relocating bundles onto build outputs.
disable_bundle_relocation() {
  local root_dir="$1"
  local plist_path="$2"
  pkgbuild --analyze --root "${root_dir}" "${plist_path}"
  python3 - "${plist_path}" <<'PY'
import plistlib
import sys

path = sys.argv[1]
with open(path, "rb") as fh:
    entries = plistlib.load(fh)
for entry in entries:
    entry["BundleIsRelocatable"] = False
with open(path, "wb") as fh:
    plistlib.dump(entries, fh)
PY
}

# Format-scoped preinstall scripts so customising formats never wipes a newly
# installed sibling format, while cleanly removing prior versions of each format.
cat <<'EOF' > "${WORK}/scripts-au/preinstall"
#!/usr/bin/env bash
set -euo pipefail

TARGET_ROOT="${3:-}"
TARGET_ROOT="${TARGET_ROOT%/}"
AU_DIR="${TARGET_ROOT}/Library/Audio/Plug-Ins/Components"

TOYS_PLUGIN_NAMES=(
  "Guillotine"
  "GlowTube"
  "PocketGlow"
  "Gremlin Deluxe"
  "Gremlin"
  "EchoKid"
  "EchoKid Jr"
  "TimeWarp 93"
  "PocketTap"
  "PrismGrain"
  "UltraPlate"
  "PocketPlate"
  "NebulaBlender"
  "AlterKid"
  "WideShift"
  "PocketShift"
  "FreakFilter 1"
  "FreakFilter 2"
  "PhaseQueen"
  "PanBox"
  "TremoloBox"
  "Klang-Q"
  "ToyBox Rack"
)

for name in "${TOYS_PLUGIN_NAMES[@]}"; do
  rm -rf "${AU_DIR}/${name}.component"
done
EOF

cat <<'EOF' > "${WORK}/scripts-vst3/preinstall"
#!/usr/bin/env bash
set -euo pipefail

TARGET_ROOT="${3:-}"
TARGET_ROOT="${TARGET_ROOT%/}"
rm -rf "${TARGET_ROOT}/Library/Audio/Plug-Ins/VST3/Toys"
EOF

cat <<'EOF' > "${WORK}/scripts-clap/preinstall"
#!/usr/bin/env bash
set -euo pipefail

TARGET_ROOT="${3:-}"
TARGET_ROOT="${TARGET_ROOT%/}"
rm -rf "${TARGET_ROOT}/Library/Audio/Plug-Ins/CLAP/Toys"
EOF

# Shared postinstall script: strip quarantine/xattrs, apply ad-hoc codesign ONLY
# when a bundle is not already Developer ID signed, and refresh AU registration.
cat <<'EOF' > "${WORK}/postinstall"
#!/usr/bin/env bash
set -euo pipefail

TARGET_ROOT="${3:-}"
TARGET_ROOT="${TARGET_ROOT%/}"

AU_DIR="${TARGET_ROOT}/Library/Audio/Plug-Ins/Components"
VST3_DIR="${TARGET_ROOT}/Library/Audio/Plug-Ins/VST3/Toys"
CLAP_DIR="${TARGET_ROOT}/Library/Audio/Plug-Ins/CLAP/Toys"

TOYS_PLUGIN_NAMES=(
  "Guillotine"
  "GlowTube"
  "PocketGlow"
  "Gremlin Deluxe"
  "Gremlin"
  "EchoKid"
  "EchoKid Jr"
  "TimeWarp 93"
  "PocketTap"
  "PrismGrain"
  "UltraPlate"
  "PocketPlate"
  "NebulaBlender"
  "AlterKid"
  "WideShift"
  "PocketShift"
  "FreakFilter 1"
  "FreakFilter 2"
  "PhaseQueen"
  "PanBox"
  "TremoloBox"
  "Klang-Q"
  "ToyBox Rack"
)

fix_bundle() {
  local bundle="$1"
  [ -e "${bundle}" ] || return 0
  xattr -cr "${bundle}" 2>/dev/null || true
  # Disable pipefail around the grep -q pipe so early exit on Authority= never
  # causes SIGPIPE from codesign to trigger an unwanted ad-hoc re-sign.
  set +o pipefail
  if ! codesign -dv --verbose=2 "$bundle" 2>&1 | grep -q '^Authority='; then
    set -o pipefail
    codesign --force --deep --sign - "$bundle"
  else
    set -o pipefail
  fi
}

for name in "${TOYS_PLUGIN_NAMES[@]}"; do
  fix_bundle "${AU_DIR}/${name}.component"
done

shopt -s nullglob
for bundle in "${VST3_DIR}"/*.vst3; do
  fix_bundle "${bundle}"
done
for bundle in "${CLAP_DIR}"/*.clap; do
  fix_bundle "${bundle}"
done
shopt -u nullglob

killall -9 AudioComponentRegistrar 2>/dev/null || true
EOF

cp "${WORK}/postinstall" "${WORK}/scripts-au/postinstall"
cp "${WORK}/postinstall" "${WORK}/scripts-vst3/postinstall"
cp "${WORK}/postinstall" "${WORK}/scripts-clap/postinstall"
chmod 755 \
  "${WORK}/scripts-au/preinstall" "${WORK}/scripts-au/postinstall" \
  "${WORK}/scripts-vst3/preinstall" "${WORK}/scripts-vst3/postinstall" \
  "${WORK}/scripts-clap/preinstall" "${WORK}/scripts-clap/postinstall"

echo "==> Disabling bundle relocation in component plists..."
disable_bundle_relocation "${WORK}/root-au" "${WORK}/au.plist"
disable_bundle_relocation "${WORK}/root-vst3" "${WORK}/vst3.plist"
disable_bundle_relocation "${WORK}/root-clap" "${WORK}/clap.plist"

echo "==> Building component packages..."
pkgbuild \
  --root "${WORK}/root-au" \
  --component-plist "${WORK}/au.plist" \
  --scripts "${WORK}/scripts-au" \
  --identifier "com.toysaudio.pkg.au" \
  --version "${VERSION}" \
  --install-location "/Library/Audio/Plug-Ins/Components" \
  --ownership recommended \
  "${WORK}/pkgs/Toys-AU.pkg"

pkgbuild \
  --root "${WORK}/root-vst3" \
  --component-plist "${WORK}/vst3.plist" \
  --scripts "${WORK}/scripts-vst3" \
  --identifier "com.toysaudio.pkg.vst3" \
  --version "${VERSION}" \
  --install-location "/Library/Audio/Plug-Ins/VST3/Toys" \
  --ownership recommended \
  "${WORK}/pkgs/Toys-VST3.pkg"

pkgbuild \
  --root "${WORK}/root-clap" \
  --component-plist "${WORK}/clap.plist" \
  --scripts "${WORK}/scripts-clap" \
  --identifier "com.toysaudio.pkg.clap" \
  --version "${VERSION}" \
  --install-location "/Library/Audio/Plug-Ins/CLAP/Toys" \
  --ownership recommended \
  "${WORK}/pkgs/Toys-CLAP.pkg"

pkgbuild \
  --root "${WORK}/root-docs" \
  --identifier "com.toysaudio.pkg.docs" \
  --version "${VERSION}" \
  --install-location "/Library/Application Support/Toys" \
  --ownership recommended \
  "${WORK}/pkgs/Toys-Docs.pkg"

echo "==> Preparing distribution XML and resources..."
ditto "${SCRIPT_DIR}/welcome.txt" "${WORK}/resources/welcome.txt"
ditto "${SCRIPT_DIR}/conclusion.txt" "${WORK}/resources/conclusion.txt"

python3 - "${SCRIPT_DIR}/distribution.xml" "${WORK}/distribution.xml" "${VERSION}" "${BUILD_NUMBER}" <<'PY'
import sys
import xml.etree.ElementTree as ET

src, dst, version, build_number = sys.argv[1:5]
tree = ET.parse(src)
root = tree.getroot()

title = root.find("title")
if title is not None:
    title.text = f"TOYS {version} (build {build_number})"

for pkg_ref in root.findall("pkg-ref"):
    if pkg_ref.text and pkg_ref.text.strip():
        pkg_ref.set("version", version)

tree.write(dst, encoding="utf-8", xml_declaration=True)
PY

PRODUCTBUILD_ARGS=(
  --distribution "${WORK}/distribution.xml"
  --package-path "${WORK}/pkgs"
  --resources "${WORK}/resources"
)
if [[ -n "${APPLE_INSTALLER_IDENTITY:-}" ]]; then
  echo "==> Signing distribution package with Developer ID Installer identity..."
  PRODUCTBUILD_ARGS+=(--sign "${APPLE_INSTALLER_IDENTITY}" --timestamp)
fi

rm -f "${OUT_PKG}"
echo "==> Building distribution package: ${OUT_PKG}"
productbuild "${PRODUCTBUILD_ARGS[@]}" "${OUT_PKG}"

ditto "${OUT_PKG}" "${WORK}/dmg/$(basename "${OUT_PKG}")"
rm -f "${OUT_DMG}"
echo "==> Wrapping installer in DMG: ${OUT_DMG}"
hdiutil create \
  -volname "TOYS ${VERSION}" \
  -srcfolder "${WORK}/dmg" \
  -ov \
  -fs HFS+ \
  -format UDZO \
  "${OUT_DMG}"

echo "==> Done: ${OUT_PKG} and ${OUT_DMG}"
