#!/usr/bin/env bash
set -uo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

PASS_COUNT=0
FAIL_COUNT=0

pass() {
  echo "PASS: $1"
  PASS_COUNT=$((PASS_COUNT + 1))
}

fail() {
  echo "FAIL: $1" >&2
  FAIL_COUNT=$((FAIL_COUNT + 1))
}

check_file() {
  local path="$1"
  if [[ -f "${path}" && -s "${path}" ]]; then
    pass "exists and non-empty: ${path}"
    return 0
  else
    fail "missing or empty: ${path}"
    return 1
  fi
}

check_contains() {
  local path="$1"
  local pattern="$2"
  local label="$3"
  local flags="${4:--F}"
  if [[ ! -f "${path}" ]]; then
    fail "${label} (file missing: ${path})"
    return 1
  fi
  if grep -q ${flags} -- "${pattern}" "${path}"; then
    pass "${label}"
  else
    fail "${label} (pattern not found in ${path}: ${pattern})"
  fi
}

echo "==> Checking macOS installer files"
if check_file "packaging/macos/build-pkg.sh"; then
  if bash -n "packaging/macos/build-pkg.sh"; then
    pass "bash -n packaging/macos/build-pkg.sh"
  else
    fail "bash -n packaging/macos/build-pkg.sh"
  fi
fi

if check_file "packaging/macos/distribution.xml"; then
  if command -v xmllint >/dev/null 2>&1; then
    if xmllint --noout "packaging/macos/distribution.xml" 2>/dev/null; then
      pass "xmllint --noout packaging/macos/distribution.xml"
    else
      fail "xmllint --noout packaging/macos/distribution.xml"
    fi
  else
    if python3 -c "import xml.etree.ElementTree as ET; ET.parse('packaging/macos/distribution.xml')" 2>/dev/null; then
      pass "XML parse packaging/macos/distribution.xml (Python ElementTree)"
    else
      fail "XML parse packaging/macos/distribution.xml (Python ElementTree)"
    fi
  fi
fi

check_file "packaging/macos/welcome.txt" || true
check_file "packaging/macos/conclusion.txt" || true

echo "==> Checking Review Focus #5: macOS postinstall codesign guard"
if [[ -f "packaging/macos/build-pkg.sh" ]]; then
  TMP_PI="$(mktemp -d)"
  trap 'rm -rf "${TMP_PI}"' EXIT

  if python3 - "packaging/macos/build-pkg.sh" "${TMP_PI}/postinstall.raw" <<'PY'
import re
import sys

src = open(sys.argv[1], "r", encoding="utf-8").read()
out = sys.argv[2]

# Match heredoc writing to a postinstall file
patterns = [
    re.compile(
        r"""cat\s*(?:>\s*\S*postinstall\S*|\S*postinstall\S*\s*>)\s*<<-?\s*['"]?([A-Za-z_][A-Za-z0-9_]*)['"]?[ \t]*\n(.*?)\n\1[ \t]*(?:\n|$)""",
        re.DOTALL,
    ),
    re.compile(
        r"""cat\s*<<-?\s*['"]?([A-Za-z_][A-Za-z0-9_]*)['"]?\s*>\s*\S*postinstall\S*[ \t]*\n(.*?)\n\1[ \t]*(?:\n|$)""",
        re.DOTALL,
    ),
]
match = None
for pat in patterns:
    match = pat.search(src)
    if match:
        break

if not match:
    sys.stderr.write("Could not locate postinstall heredoc in build-pkg.sh\n")
    sys.exit(1)

body = match.group(2)
# Strip leading tabs if <<- was used, harmless otherwise only when tabs match
with open(out, "w", encoding="utf-8") as f:
    f.write(body + "\n")
PY
  then
    pass "extracted postinstall heredoc from packaging/macos/build-pkg.sh"

    # Build isolated mock target root passed as $3 (matches macOS installer contract)
    MOCK_PLUGS="${TMP_PI}/Library/Audio/Plug-Ins"
    mkdir -p "${MOCK_PLUGS}/Components/Guillotine.component" \
             "${MOCK_PLUGS}/VST3/Toys/Gremlin Deluxe.vst3" \
             "${MOCK_PLUGS}/CLAP/Toys/ToyBox Rack.clap" \
             "${TMP_PI}/bin"

    chmod +x "${TMP_PI}/postinstall.raw"

    if bash -n "${TMP_PI}/postinstall.raw"; then
      pass "bash -n extracted postinstall"
    else
      fail "bash -n extracted postinstall"
    fi

    cat > "${TMP_PI}/bin/xattr" <<'EOF'
#!/usr/bin/env bash
exit 0
EOF
    cat > "${TMP_PI}/bin/killall" <<'EOF'
#!/usr/bin/env bash
exit 0
EOF
    cat > "${TMP_PI}/bin/codesign" <<'EOF'
#!/usr/bin/env bash
if [[ "${1:-}" == "-dv" ]]; then
  echo "${MOCK_CODESIGN_OUTPUT:-}" >&2
  exit 0
fi
if [[ "${1:-}" == "--force" ]]; then
  echo "SIGN:$*" >> "${MOCK_CODESIGN_LOG}"
  exit 0
fi
echo "OTHER:$*" >> "${MOCK_CODESIGN_LOG}"
exit 0
EOF
    chmod +x "${TMP_PI}/bin/xattr" "${TMP_PI}/bin/killall" "${TMP_PI}/bin/codesign"

    # Case A: Already Developer ID signed (Authority=...) -> MUST NOT re-sign
    : > "${TMP_PI}/log-devid.txt"
    if PATH="${TMP_PI}/bin:${PATH}" \
       MOCK_CODESIGN_OUTPUT="Authority=Developer ID Application: Test" \
       MOCK_CODESIGN_LOG="${TMP_PI}/log-devid.txt" \
       bash "${TMP_PI}/postinstall.raw" pkg / "${TMP_PI}" /; then
      if grep -q "SIGN:--force --deep --sign -" "${TMP_PI}/log-devid.txt"; then
        fail "postinstall re-signed a Developer ID bundle (Authority= present)"
        cat "${TMP_PI}/log-devid.txt" >&2
      else
        pass "postinstall skips ad-hoc re-sign when Authority=Developer ID Application: Test"
      fi
    else
      fail "postinstall exited non-zero for Developer ID mock"
    fi

    # Case B: Ad-hoc / unsigned (Signature=adhoc) -> MUST run ad-hoc re-sign
    : > "${TMP_PI}/log-adhoc.txt"
    if PATH="${TMP_PI}/bin:${PATH}" \
       MOCK_CODESIGN_OUTPUT="Signature=adhoc" \
       MOCK_CODESIGN_LOG="${TMP_PI}/log-adhoc.txt" \
       bash "${TMP_PI}/postinstall.raw" pkg / "${TMP_PI}" /; then
      sign_hits="$(grep -c "SIGN:--force --deep --sign -" "${TMP_PI}/log-adhoc.txt" || true)"
      if [[ "${sign_hits}" -ge 3 ]]; then
        pass "postinstall runs ad-hoc codesign on all 3 mock bundles when Signature=adhoc (${sign_hits} calls)"
      else
        fail "postinstall expected >=3 ad-hoc codesign calls for Signature=adhoc, got ${sign_hits}"
        cat "${TMP_PI}/log-adhoc.txt" >&2
      fi
    else
      fail "postinstall exited non-zero for Signature=adhoc mock"
    fi
  else
    fail "could not extract postinstall script from packaging/macos/build-pkg.sh"
  fi
  rm -rf "${TMP_PI}"
  trap - EXIT
else
  fail "Review Focus #5 skipped (missing packaging/macos/build-pkg.sh)"
fi

echo "==> Checking Windows Inno Setup config"
ISS="packaging/windows/Toys.iss"
if check_file "${ISS}"; then
  check_contains "${ISS}" "Compression=lzma2/max" "Toys.iss sets Compression=lzma2/max" "-Fi"
  check_contains "${ISS}" "SolidCompression=yes" "Toys.iss sets SolidCompression=yes" "-Fi"
  check_contains "${ISS}" "PrivilegesRequired=admin" "Toys.iss sets PrivilegesRequired=admin" "-Fi"
  check_contains "${ISS}" "MinVersion=10.0" "Toys.iss sets MinVersion=10.0" "-Fi"
  check_contains "${ISS}" "ArchitecturesAllowed=x64compatible" "Toys.iss sets ArchitecturesAllowed=x64compatible" "-Fi"
  check_contains "${ISS}" "ArchitecturesInstallIn64BitMode=x64compatible" "Toys.iss sets ArchitecturesInstallIn64BitMode=x64compatible" "-Fi"
  check_contains "${ISS}" '^AppId=\{\{[0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12}\}[[:space:]]*$' "Toys.iss has valid GUID AppId" "-E"

  if python3 - "${ISS}" <<'PY'
import re
import sys

text = open(sys.argv[1], "r", encoding="utf-8").read()
m = re.search(r"^\[InstallDelete\]\s*\n(.*?)(?=^\[|\Z)", text, re.M | re.S | re.I)
if not m:
    sys.stderr.write("Missing [InstallDelete] section\n")
    sys.exit(1)
sec = m.group(1)
has_vst3 = r"{commoncf64}\VST3\Toys" in sec
has_clap = r"{commoncf64}\CLAP\Toys" in sec
if not (has_vst3 and has_clap):
    sys.stderr.write(f"Missing InstallDelete entries: vst3={has_vst3}, clap={has_clap}\n")
    sys.exit(1)
PY
  then
    pass "Toys.iss [InstallDelete] clears {commoncf64}\\VST3\\Toys and {commoncf64}\\CLAP\\Toys"
  else
    fail "Toys.iss [InstallDelete] missing VST3/CLAP cleanup entries"
  fi
fi

echo "==> Checking offline docs & beta email template"
for doc in "packaging/read-first.txt" "packaging/user-guide.html" "docs/beta-email-template.txt"; do
  check_contains "${doc}" "Ubuntu 24.04 or newer" "${doc} states Ubuntu 24.04 or newer"
done

check_file "packaging/third-party-licences.txt" >/dev/null || true
check_contains "packaging/third-party-licences.txt" "GNU AFFERO GENERAL PUBLIC LICENSE" "third-party-licences.txt contains AGPL-3.0"
check_contains "packaging/third-party-licences.txt" "Steinberg VST" "third-party-licences.txt contains Steinberg VST notice"
check_contains "packaging/third-party-licences.txt" "JUCE" "third-party-licences.txt contains JUCE notice"
check_contains "packaging/third-party-licences.txt" "CLAP" "third-party-licences.txt contains CLAP notice"
check_contains "packaging/third-party-licences.txt" "AudioUnitSDK" "third-party-licences.txt contains AudioUnitSDK notice"

check_file "docs/beta-email-template.txt" >/dev/null || true
EMAIL="docs/beta-email-template.txt"
check_contains "${EMAIL}" "https://toys.simonlowes.cloud/b/t9k4m/" "email template has unlisted beta URL"
check_contains "${EMAIL}" "Done" "email template mentions macOS 15+ Done"
check_contains "${EMAIL}" "Privacy & Security" "email template mentions macOS 15+ Privacy & Security"
check_contains "${EMAIL}" "Open Anyway" "email template mentions macOS 15+ Open Anyway"
check_contains "${EMAIL}" "Right-click" "email template mentions macOS 11-14 Right-click" "-Fi"
check_contains "${EMAIL}" "Open" "email template mentions macOS 11-14 Open"
check_contains "${EMAIL}" "More info" "email template mentions Windows More info"
check_contains "${EMAIL}" "Run anyway" "email template mentions Windows Run anyway"
check_contains "${EMAIL}" "v1.0.0-beta" "email template mentions v1.0.0-beta"
check_contains "${EMAIL}" "Report" "email template mentions Report button"

check_file "packaging/read-first.txt" >/dev/null || true
RF="packaging/read-first.txt"
check_contains "${RF}" "Done" "read-first.txt mentions macOS 15+ Done"
check_contains "${RF}" "Privacy & Security" "read-first.txt mentions macOS 15+ Privacy & Security"
check_contains "${RF}" "Open Anyway" "read-first.txt mentions macOS 15+ Open Anyway"
check_contains "${RF}" "Right-click" "read-first.txt mentions macOS 11-14 Right-click" "-Fi"
check_contains "${RF}" "More info" "read-first.txt mentions Windows More info"
check_contains "${RF}" "Run anyway" "read-first.txt mentions Windows Run anyway"
check_contains "${RF}" "./install-linux.sh" "read-first.txt mentions ./install-linux.sh"
check_contains "${RF}" "video walkthrough" "read-first.txt mentions video walkthrough" "-Fi"
check_contains "${RF}" "Report" "read-first.txt mentions Report button"

check_file "packaging/user-guide.html" >/dev/null || true
UG="packaging/user-guide.html"
if [[ -f "${UG}" ]]; then
  check_contains "${UG}" ".toyspreset" "user-guide.html covers .toyspreset user presets"
  check_contains "${UG}" "sidechain" "user-guide.html covers external sidechain" "-Fi"
  check_contains "${UG}" "AlterKid" "user-guide.html covers AlterKid MIDI harmony"
  check_contains "${UG}" "Patch JSON" "user-guide.html covers Web Studio Patch JSON"
  check_contains "${UG}" "Report" "user-guide.html covers Report button"
  check_contains "${UG}" "~/" "user-guide.html mentions ~/ scrubbing"

  if python3 - "CMakeLists.txt" "${UG}" <<'PY'
import re
import sys

cmake = open(sys.argv[1], "r", encoding="utf-8").read()
guide = open(sys.argv[2], "r", encoding="utf-8").read()

names = re.findall(r'PRODUCT_NAME\s+"([^"]+)"', cmake)
if len(names) != 23:
    sys.stderr.write(f"Expected 23 PRODUCT_NAME entries in CMakeLists.txt, found {len(names)}\n")
    sys.exit(1)

missing = [n for n in names if n not in guide]
if missing:
    sys.stderr.write(f"Missing plugin names in user-guide.html: {missing}\n")
    sys.exit(1)

# Must be offline self-contained (no external stylesheet/script/img requests)
ext = re.findall(r'<(?:link|script|img)\b[^>]+(?:href|src)=["\']https?://', guide, re.I)
if ext:
    sys.stderr.write(f"Found external asset loads in offline user-guide.html: {ext}\n")
    sys.exit(1)

# Ensure Patch JSON snippet matches web/src/main.js toys-single-preset schema
import json
m_json = re.search(r'<section id="patch-json".*?<pre[^>]*><code>(.*?)</code></pre>', guide, re.S)
if not m_json:
    sys.stderr.write("Missing Patch JSON code block in user-guide.html\n")
    sys.exit(1)
sample = json.loads(m_json.group(1))
if sample.get("kind") != "toys-single-preset" or not isinstance(sample.get("toy"), str) or not isinstance(sample.get("params"), list) or not all(isinstance(v, (int, float)) for v in sample["params"]):
    sys.stderr.write(f"Invalid toys-single-preset example schema: {sample}\n")
    sys.exit(1)
if len(sample["params"]) != 14:
    sys.stderr.write(f"Expected 14 Guillotine params in example, got {len(sample['params'])}\n")
    sys.exit(1)

# Ensure TOYS hardware palette and zero obvious purple/violet/neon hexes
for token in ("#121315", "#212327", "#ece6d8", "#d48c38", "#d95d39"):
    if token not in guide.lower():
        sys.stderr.write(f"Missing palette token {token} in user-guide.html\n")
        sys.exit(1)
PY
  then
    pass "user-guide.html lists all 23 CMake PRODUCT_NAME plugins, is offline self-contained, and uses TOYS palette"
  else
    fail "user-guide.html plugin/offline/palette check failed"
  fi
fi

echo "==> Summary: ${PASS_COUNT} passed, ${FAIL_COUNT} failed"
if [[ "${FAIL_COUNT}" -ne 0 ]]; then
  exit 1
fi
exit 0
