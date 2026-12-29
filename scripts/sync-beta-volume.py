#!/usr/bin/env python3
"""Sync CI beta installer zips into the Dokploy toys-beta-files volume.

Reads DOKPLOY_X_API_KEY_TOYS from the environment in live mode (--run-id) only
and never prints or logs secret values. Ensures the persistent toys-beta-files
volume mount exists on the TOYS web application, downloads the three outer beta
installer zips via gh CLI, verifies SHA-256 and byte sizes, syncs them into
toys-beta-files using a temporary Dokploy drop helper app (beta-sync, deleted
in a finally block), prunes builds older than the latest 2 distinct build
numbers, and writes web/beta/release-manifest.json.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request
import zipfile
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

DOKPLOY_BASE_URL = "https://panel.simonlowes.cloud/api"
TOYS_PROJECT_ID = "V_NcmppKyImA1nZnsVDWO"
TOYS_ENV_ID = "EVZRRVz9LAxwbkondgtZz"
TOYS_WEB_APP_ID = "dFO7uYIkFQX4IUoSuXZCX"
HELPER_APP_NAME = "beta-sync"
VOLUME_NAME = "toys-beta-files"
WEB_MOUNT_PATH = "/usr/share/nginx/html/b/t9k4m/files"
HELPER_MOUNT_PATH = "/data"
API_KEY_ENV = "DOKPLOY_X_API_KEY_TOYS"
PUBLIC_FILES_BASE_URL = "https://toys.simonlowes.cloud/b/t9k4m/files"

DEFAULT_VERSION = "1.0.0-beta"
DEFAULT_MANIFEST_PATH = Path("web/beta/release-manifest.json")
KEEP_BUILD_COUNT = 2
TERMINAL_FAILURE_STATUSES = frozenset({"error", "failed", "cancelled"})

ARTIFACTS: tuple[tuple[str, str, str], ...] = (
    ("macos", "Toys-macOS-Beta-Installer", "macOS"),
    ("windows", "Toys-Windows-Beta-Installer", "Windows"),
    ("linux", "Toys-Linux-Beta-Installer", "Linux"),
)

_BUILD_ZIP_RE = re.compile(r"^Toys-.*-build-([0-9]+)-[^/]+\.zip$")
_SAFE_CODE_RE = re.compile(r"^[A-Z0-9_]{1,64}$")
_SAFE_SHA_RE = re.compile(r"^[0-9a-fA-F]{7,40}$")
_SAFE_DATE_RE = re.compile(r"^[0-9]{4}-[0-9]{2}-[0-9]{2}$")
_SAFE_VERSION_RE = re.compile(r"^[A-Za-z0-9._-]+$")
_SAFE_ID_RE = re.compile(r"^[A-Za-z0-9_-]{1,128}$")

SYNC_SHELL_SCRIPT = """#!/bin/sh
set -eu

DATA_DIR="${DATA_DIR:-/data}"
INCOMING_DIR="${INCOMING_DIR:-/incoming}"
EXPECTED_TSV="${EXPECTED_TSV:-/expected.tsv}"
SYNC_SLEEP_SECONDS="${SYNC_SLEEP_SECONDS:-600}"

mkdir -p "$DATA_DIR"

# 1. Atomically copy each staged beta zip into the mounted volume and verify size + SHA-256.
while IFS="$(printf '\\t')" read -r fname expected_bytes expected_sha; do
  [ -n "$fname" ] || continue
  src="${INCOMING_DIR}/${fname}"
  tmp="${DATA_DIR}/.${fname}.tmp.$$"
  dst="${DATA_DIR}/${fname}"
  cp -f "$src" "$tmp"
  actual_bytes="$(wc -c < "$tmp" | tr -d ' ')"
  if [ "$actual_bytes" != "$expected_bytes" ]; then
    rm -f "$tmp"
    echo "SYNC_FAIL size mismatch for ${fname}: got ${actual_bytes}, expected ${expected_bytes}" >&2
    exit 1
  fi
  actual_sha="$(sha256sum "$tmp" | awk '{print $1}')"
  if [ "$actual_sha" != "$expected_sha" ]; then
    rm -f "$tmp"
    echo "SYNC_FAIL sha256 mismatch for ${fname}" >&2
    exit 1
  fi
  chmod 0644 "$tmp"
  mv -f "$tmp" "$dst"
  echo "SYNC_FILE_OK ${fname} ${actual_bytes}"
done < "$EXPECTED_TSV"

# 2. Prune Toys-*-build-<old>-*.zip older than the latest 2 distinct numeric build numbers.
keep_builds="$(
  find "$DATA_DIR" -maxdepth 1 -type f -name 'Toys-*-build-*-*.zip' -exec basename {} \\; \\
    | sed -nE 's/^Toys-.*-build-([0-9]+)-[^/]+\\.zip$/\\1/p' \\
    | sort -n -r \\
    | uniq \\
    | head -n 2
)"
for f in "$DATA_DIR"/Toys-*-build-*-*.zip; do
  [ -e "$f" ] || continue
  base="$(basename "$f")"
  bnum="$(printf '%s\\n' "$base" | sed -nE 's/^Toys-.*-build-([0-9]+)-[^/]+\\.zip$/\\1/p')"
  [ -n "$bnum" ] || continue
  keep=0
  for kb in $keep_builds; do
    if [ "$bnum" = "$kb" ]; then
      keep=1
      break
    fi
  done
  if [ "$keep" -eq 0 ]; then
    rm -f "$f"
    echo "PRUNED ${base}"
  fi
done

# 3. Remove any leftover temporary upload files and emit completion marker.
rm -f "$DATA_DIR"/.*.tmp.*
echo "SYNC_OK"

if [ "$SYNC_SLEEP_SECONDS" -gt 0 ]; then
  exec sleep "$SYNC_SLEEP_SECONDS"
fi
"""

HELPER_DOCKERFILE = """FROM alpine:3.20
WORKDIR /incoming
COPY incoming/ /incoming/
COPY expected.tsv /expected.tsv
COPY sync.sh /sync.sh
RUN chmod +x /sync.sh
CMD ["/sync.sh"]
"""


class SyncError(RuntimeError):
    """Non-secret operational failure."""


@dataclass(frozen=True)
class ZipRecord:
    platform_key: str
    artifact_name: str
    os_label: str
    filename: str
    path: Path
    size_bytes: int
    sha256: str


def extract_build_number(filename: str) -> int | None:
    match = _BUILD_ZIP_RE.fullmatch(filename)
    if not match:
        return None
    return int(match.group(1))


def plan_pruned_files(filenames: list[str], keep_count: int = KEEP_BUILD_COUNT) -> tuple[list[str], list[str]]:
    """Return (kept, pruned) keeping the latest keep_count distinct numeric build numbers."""
    if keep_count < 1:
        raise SyncError("keep_count must be >= 1")
    build_numbers = sorted(
        {num for name in filenames if (num := extract_build_number(name)) is not None},
        reverse=True,
    )
    keep_set = set(build_numbers[:keep_count])
    kept: list[str] = []
    pruned: list[str] = []
    for name in sorted(filenames):
        bnum = extract_build_number(name)
        if bnum is None or bnum in keep_set:
            kept.append(name)
        else:
            pruned.append(name)
    return kept, pruned


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def build_manifest(
    version: str,
    build: int,
    sha: str,
    date_str: str,
    records: list[ZipRecord],
) -> dict[str, Any]:
    if not _SAFE_VERSION_RE.fullmatch(version):
        raise SyncError(f"invalid version string: {version}")
    if build < 0:
        raise SyncError(f"invalid build number: {build}")
    if not _SAFE_SHA_RE.fullmatch(sha):
        raise SyncError(f"invalid git sha: {sha}")
    if not _SAFE_DATE_RE.fullmatch(date_str):
        raise SyncError(f"invalid ISO date: {date_str}")

    files_map: dict[str, dict[str, Any]] = {}
    for rec in records:
        if rec.platform_key in files_map:
            raise SyncError(f"duplicate platform entry in manifest: {rec.platform_key}")
        files_map[rec.platform_key] = {
            "name": rec.filename,
            "sizeBytes": rec.size_bytes,
        }

    expected_keys = {key for key, _, _ in ARTIFACTS}
    if set(files_map.keys()) != expected_keys:
        raise SyncError(f"manifest files missing required keys: {sorted(expected_keys - set(files_map.keys()))}")

    return {
        "version": version,
        "build": build,
        "sha": sha[:7],
        "date": date_str,
        "files": {
            "macos": files_map["macos"],
            "windows": files_map["windows"],
            "linux": files_map["linux"],
        },
    }


def write_manifest(manifest_path: Path, manifest: dict[str, Any]) -> None:
    manifest_path.parent.mkdir(parents=True, exist_ok=True)
    text = json.dumps(manifest, indent=2) + "\n"
    tmp_path = manifest_path.with_suffix(manifest_path.suffix + ".tmp")
    tmp_path.write_text(text, encoding="utf-8")
    tmp_path.replace(manifest_path)


def make_mount_create_payload(application_id: str, mount_path: str) -> dict[str, Any]:
    if not _SAFE_ID_RE.fullmatch(application_id):
        raise SyncError("invalid applicationId format for mount.create")
    return {
        "type": "volume",
        "volumeName": VOLUME_NAME,
        "mountPath": mount_path,
        "serviceType": "application",
        "applicationId": application_id,
    }


def make_helper_create_payload() -> dict[str, Any]:
    return {
        "name": HELPER_APP_NAME,
        "environmentId": TOYS_ENV_ID,
        "sourceType": "drop",
        "description": "Temporary TOYS beta zip volume sync helper (auto-deleted)",
    }


def make_helper_update_payload(application_id: str) -> dict[str, Any]:
    if not _SAFE_ID_RE.fullmatch(application_id):
        raise SyncError("invalid applicationId format for application.update")
    return {
        "applicationId": application_id,
        "sourceType": "drop",
        "buildType": "dockerfile",
        "dockerfile": "Dockerfile",
        "dockerContextPath": ".",
        "dockerBuildStage": "",
    }


def make_delete_payload(application_id: str) -> dict[str, Any]:
    if not _SAFE_ID_RE.fullmatch(application_id):
        raise SyncError("invalid applicationId format for application.delete")
    return {"applicationId": application_id}


def build_helper_drop_zip(records: list[ZipRecord], out_zip: Path) -> None:
    """Create a ZIP_STORED drop bundle containing Dockerfile, sync.sh, expected.tsv, and incoming zips."""
    expected_lines = [
        f"{rec.filename}\t{rec.size_bytes}\t{rec.sha256}"
        for rec in records
    ]
    expected_tsv = ("\n".join(expected_lines) + "\n").encode("utf-8")

    with zipfile.ZipFile(out_zip, mode="w", compression=zipfile.ZIP_STORED) as zf:
        df_info = zipfile.ZipInfo("Dockerfile", date_time=(2026, 1, 1, 0, 0, 0))
        df_info.external_attr = 0o644 << 16
        zf.writestr(df_info, HELPER_DOCKERFILE.encode("utf-8"))

        sh_info = zipfile.ZipInfo("sync.sh", date_time=(2026, 1, 1, 0, 0, 0))
        sh_info.external_attr = 0o755 << 16
        zf.writestr(sh_info, SYNC_SHELL_SCRIPT.encode("utf-8"))

        tsv_info = zipfile.ZipInfo("expected.tsv", date_time=(2026, 1, 1, 0, 0, 0))
        tsv_info.external_attr = 0o644 << 16
        zf.writestr(tsv_info, expected_tsv)

        for rec in records:
            zf.write(rec.path, arcname=f"incoming/{rec.filename}", compress_type=zipfile.ZIP_STORED)


def _parse_safe_error_code(raw: bytes) -> str:
    try:
        parsed = json.loads(raw.decode("utf-8", errors="ignore"))
        if isinstance(parsed, dict):
            candidate = parsed.get("code")
            if isinstance(candidate, str) and _SAFE_CODE_RE.fullmatch(candidate):
                return candidate
    except Exception:
        pass
    return ""


class DokployClient:
    """Minimal Dokploy HTTPS API client that never leaks credentials or raw error bodies."""

    def __init__(self, api_key: str, base_url: str = DOKPLOY_BASE_URL) -> None:
        if any(ch in api_key for ch in ("\r", "\n", "\x00")):
            raise SyncError(f"{API_KEY_ENV} contains disallowed control characters")
        self._api_key = api_key
        self._base_url = base_url.rstrip("/")

    def _send(
        self,
        method: str,
        endpoint: str,
        *,
        query: dict[str, str] | None = None,
        data: bytes | None = None,
        content_type: str | None = None,
        timeout: float = 30.0,
        allow_empty_json: bool = False,
        allow_text: bool = False,
    ) -> Any:
        url = f"{self._base_url}/{endpoint.lstrip('/')}"
        if query:
            url = f"{url}?{urllib.parse.urlencode(query)}"
        headers = {"Accept": "application/json" if not allow_text else "text/plain, application/json"}
        if content_type:
            headers["Content-Type"] = content_type
        req = urllib.request.Request(url, data=data, headers=headers, method=method)
        req.add_unredirected_header("x-api-key", self._api_key)
        try:
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                raw = resp.read()
        except urllib.error.HTTPError as exc:
            err_code = _parse_safe_error_code(exc.read(4096))
            suffix = f" (code={err_code})" if err_code else ""
            raise SyncError(f"Dokploy {method} {endpoint} failed with HTTP {exc.code}{suffix}") from None
        except urllib.error.URLError as exc:
            raise SyncError(f"Dokploy {method} {endpoint} network error ({type(exc.reason).__name__})") from None
        except OSError as exc:
            raise SyncError(f"Dokploy {method} {endpoint} transport error ({type(exc).__name__})") from None

        if allow_text:
            return raw.decode("utf-8", errors="ignore")
        if not raw:
            if allow_empty_json:
                return None
            raise SyncError(f"Dokploy {method} {endpoint} returned an empty response")
        try:
            return json.loads(raw.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            if allow_empty_json:
                return None
            raise SyncError(f"Dokploy {method} {endpoint} returned non-JSON response") from None

    def get_json(self, endpoint: str, query: dict[str, str] | None = None) -> Any:
        return self._send("GET", endpoint, query=query)

    def get_text(self, endpoint: str, query: dict[str, str] | None = None) -> str:
        return str(self._send("GET", endpoint, query=query, allow_text=True))

    def post_json(self, endpoint: str, payload: dict[str, Any], *, allow_empty_json: bool = False) -> Any:
        body = json.dumps(payload).encode("utf-8")
        return self._send(
            "POST",
            endpoint,
            data=body,
            content_type="application/json",
            allow_empty_json=allow_empty_json,
        )

    def upload_drop_zip(self, application_id: str, zip_path: Path) -> None:
        """Stream a large drop zip via curl with the API key passed on stdin config (never argv)."""
        if not _SAFE_ID_RE.fullmatch(application_id):
            raise SyncError("invalid applicationId format for dropDeployment")
        url = f"{self._base_url}/application.dropDeployment"
        escaped_key = self._api_key.replace("\\", "\\\\").replace('"', '\\"')
        curl_cfg = f'header = "x-api-key: {escaped_key}"\n'

        with tempfile.NamedTemporaryFile(delete=False) as resp_file:
            resp_path = Path(resp_file.name)
        try:
            proc = subprocess.run(
                [
                    "curl",
                    "-sS",
                    "--max-time",
                    "600",
                    "--config",
                    "-",
                    "-o",
                    str(resp_path),
                    "-w",
                    "%{http_code}",
                    "-F",
                    f"applicationId={application_id}",
                    "-F",
                    f"zip=@{zip_path};type=application/zip;filename=beta-sync.zip",
                    url,
                ],
                input=curl_cfg.encode("utf-8"),
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
            )
            http_code = proc.stdout.decode("ascii", errors="ignore").strip()
            if proc.returncode != 0:
                raise SyncError(f"curl dropDeployment failed (exit={proc.returncode}, http={http_code or 'unknown'})")
            if not http_code.startswith("2"):
                err_code = _parse_safe_error_code(resp_path.read_bytes()[:4096])
                suffix = f" (code={err_code})" if err_code else ""
                raise SyncError(f"Dokploy POST application.dropDeployment failed with HTTP {http_code}{suffix}")
        finally:
            resp_path.unlink(missing_ok=True)


def _find_existing_app_id(project: Any, environment_id: str, app_name: str) -> str | None:
    if not isinstance(project, dict):
        raise SyncError("project.one returned unexpected payload type")
    environments = project.get("environments")
    if not isinstance(environments, list):
        raise SyncError("project.one missing environments list")
    for env_obj in environments:
        if not isinstance(env_obj, dict) or env_obj.get("environmentId") != environment_id:
            continue
        for app_obj in env_obj.get("applications") or []:
            if isinstance(app_obj, dict) and app_obj.get("name") == app_name:
                app_id = app_obj.get("applicationId")
                if isinstance(app_id, str) and app_id:
                    return app_id
        return None
    raise SyncError(f"environment {environment_id} not found in project {TOYS_PROJECT_ID}")


def _ensure_volume_mount(client: DokployClient, app_id: str, mount_path: str) -> bool:
    """Ensure named volume mount exists; return True if newly created."""
    app_obj = client.get_json("application.one", {"applicationId": app_id})
    if not isinstance(app_obj, dict):
        raise SyncError(f"application.one returned unexpected payload for {app_id}")
    mounts = app_obj.get("mounts") or []
    for mount in mounts:
        if (
            isinstance(mount, dict)
            and mount.get("type") == "volume"
            and mount.get("volumeName") == VOLUME_NAME
            and mount.get("mountPath") == mount_path
        ):
            return False
    client.post_json("mount.create", make_mount_create_payload(app_id, mount_path), allow_empty_json=True)
    return True


def _extract_deployment_list(raw: Any) -> list[dict[str, Any]]:
    if isinstance(raw, list):
        return [item for item in raw if isinstance(item, dict)]
    if isinstance(raw, dict):
        for key in ("deployments", "data", "items"):
            val = raw.get(key)
            if isinstance(val, list):
                return [item for item in val if isinstance(item, dict)]
    return []


def _wait_for_deployment(
    client: DokployClient,
    app_id: str,
    timeout_s: int = 300,
    exclude_ids: set[str] | None = None,
) -> str:
    deadline = time.monotonic() + timeout_s
    last_status = "pending"
    while time.monotonic() < deadline:
        deps = _extract_deployment_list(client.get_json("deployment.all", {"applicationId": app_id}))
        if exclude_ids:
            deps = [d for d in deps if str(d.get("deploymentId") or "") not in exclude_ids]
        if deps:
            deps.sort(key=lambda d: str(d.get("createdAt") or d.get("deploymentId") or ""), reverse=True)
            latest = deps[0]
            status = str(latest.get("status") or "").lower()
            if status:
                last_status = status
            if status == "done":
                return status
            if status in TERMINAL_FAILURE_STATUSES:
                raise SyncError(f"Dokploy deployment for {HELPER_APP_NAME} finished with status={status}")
        time.sleep(5)
    raise SyncError(f"Timed out waiting for {HELPER_APP_NAME} deployment (last_status={last_status})")


def _wait_for_sync_verification(
    client: DokployClient,
    helper_id: str,
    records: list[ZipRecord],
    timeout_s: int = 120,
) -> str:
    """Wait for SYNC_OK markers in container logs (preferred) or verify via public HEAD."""
    expected_sizes = {rec.filename: rec.size_bytes for rec in records}
    deadline = time.monotonic() + timeout_s
    logs_supported = True

    while time.monotonic() < deadline:
        if logs_supported:
            try:
                log_text = client.get_text("application.readLogs", {"applicationId": helper_id})
            except SyncError as exc:
                if "HTTP 404" in str(exc) or "HTTP 405" in str(exc) or "HTTP 400" in str(exc):
                    logs_supported = False
                else:
                    log_text = ""
            else:
                # Handle plain text, JSON string, or JSON object wrappers cleanly.
                raw_logs = log_text
                try:
                    decoded = json.loads(log_text)
                    if isinstance(decoded, str):
                        raw_logs = decoded
                    elif isinstance(decoded, dict):
                        for key in ("logs", "data", "message"):
                            if isinstance(decoded.get(key), str):
                                raw_logs = decoded[key]
                                break
                except (json.JSONDecodeError, TypeError):
                    pass
                if "SYNC_FAIL" in raw_logs:
                    raise SyncError("beta-sync container reported SYNC_FAIL during copy/verify")
                if "SYNC_OK" in raw_logs:
                    seen: dict[str, int] = {}
                    for line in raw_logs.splitlines():
                        parts = line.strip().split()
                        if len(parts) == 3 and parts[0] == "SYNC_FILE_OK" and parts[2].isdigit():
                            seen[parts[1]] = int(parts[2])
                    for fname, exp_size in expected_sizes.items():
                        if seen.get(fname) != exp_size:
                            raise SyncError(
                                f"beta-sync size verification mismatch for {fname}: "
                                f"got={seen.get(fname)}, expected={exp_size}"
                            )
                    return "logs"
        else:
            # Fallback if Dokploy readLogs endpoint is unavailable: wait briefly for copy + check public HEAD.
            all_ok = True
            for rec in records:
                req = urllib.request.Request(f"{PUBLIC_FILES_BASE_URL}/{rec.filename}", method="HEAD")
                try:
                    with urllib.request.urlopen(req, timeout=10) as resp:
                        cl = resp.headers.get("Content-Length")
                        if resp.status != 200 or not cl or int(cl) != rec.size_bytes:
                            all_ok = False
                except Exception:
                    all_ok = False
            if all_ok:
                return "public-head"
        time.sleep(4)

    if not logs_supported:
        raise SyncError(
            "beta-sync readLogs endpoint unavailable and public HEAD check did not yet match expected sizes; "
            "if toys-beta-files was just mounted on the web app, redeploy the web app first and re-run."
        )
    raise SyncError("Timed out waiting for SYNC_OK from beta-sync container logs")


def fetch_run_metadata(run_id: int) -> tuple[int, str, str]:
    proc = subprocess.run(
        ["gh", "run", "view", str(run_id), "--json", "number,headSha,conclusion,createdAt"],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        check=False,
    )
    if proc.returncode != 0:
        raise SyncError(f"gh run view {run_id} failed (exit={proc.returncode})")
    try:
        meta = json.loads(proc.stdout)
    except json.JSONDecodeError:
        raise SyncError(f"gh run view {run_id} returned invalid JSON") from None

    conclusion = str(meta.get("conclusion") or "").lower()
    if conclusion != "success":
        raise SyncError(f"GitHub Actions run {run_id} conclusion is {conclusion!r} (expected 'success')")
    build_num = int(meta["number"])
    head_sha = str(meta.get("headSha") or "")
    if not _SAFE_SHA_RE.fullmatch(head_sha):
        raise SyncError(f"Unexpected headSha format for run {run_id}")
    created_at = str(meta.get("createdAt") or "")
    date_str = created_at[:10] if len(created_at) >= 10 and _SAFE_DATE_RE.fullmatch(created_at[:10]) else (
        datetime.now(timezone.utc).strftime("%Y-%m-%d")
    )
    return build_num, head_sha[:7], date_str


def download_beta_zips(run_id: int, version: str, build_num: int, dest_dir: Path) -> list[ZipRecord]:
    records: list[ZipRecord] = []
    for platform_key, artifact_name, os_label in ARTIFACTS:
        art_dir = dest_dir / artifact_name
        art_dir.mkdir(parents=True, exist_ok=True)
        proc = subprocess.run(
            ["gh", "run", "download", str(run_id), "--name", artifact_name, "--dir", str(art_dir)],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            check=False,
        )
        if proc.returncode != 0:
            raise SyncError(f"gh run download failed for artifact {artifact_name} (exit={proc.returncode})")
        expected_name = f"Toys-{version}-build-{build_num}-{os_label}.zip"
        zip_path = art_dir / expected_name
        if not zip_path.is_file():
            raise SyncError(f"Expected file {expected_name} not found inside artifact {artifact_name}")
        size_bytes = zip_path.stat().st_size
        if size_bytes <= 0:
            raise SyncError(f"Downloaded zip {expected_name} is empty")
        digest = sha256_file(zip_path)
        records.append(
            ZipRecord(
                platform_key=platform_key,
                artifact_name=artifact_name,
                os_label=os_label,
                filename=expected_name,
                path=zip_path,
                size_bytes=size_bytes,
                sha256=digest,
            )
        )
    return records


def run_dry_run(version: str) -> int:
    print("== DRY RUN (no GitHub or Dokploy network calls) ==")

    # 1. Verify numeric latest-2 pruning helper (incl. 10 > 9).
    sample_files = [
        "Toys-1.0.0-beta-build-7-macOS.zip",
        "Toys-1.0.0-beta-build-8-macOS.zip",
        "Toys-1.0.0-beta-build-8-Windows.zip",
        "Toys-1.0.0-beta-build-9-macOS.zip",
        "Toys-1.0.0-beta-build-9-Windows.zip",
        "Toys-1.0.0-beta-build-9-Linux.zip",
        "Toys-1.0.0-beta-build-10-macOS.zip",
        "Toys-1.0.0-beta-build-10-Windows.zip",
        "Toys-1.0.0-beta-build-10-Linux.zip",
    ]
    kept, pruned = plan_pruned_files(sample_files, keep_count=KEEP_BUILD_COUNT)
    expected_kept_builds = {9, 10}
    if {extract_build_number(n) for n in kept} != expected_kept_builds:
        raise SyncError(f"pruning kept wrong builds: {kept}")
    if {extract_build_number(n) for n in pruned} != {7, 8}:
        raise SyncError(f"pruning dropped wrong builds: {pruned}")
    print(f"ok  plan_pruned_files: kept={len(kept)} (builds 9, 10), pruned={len(pruned)} (builds 7, 8)")

    # 2. Verify payload shapes.
    web_mount = make_mount_create_payload(TOYS_WEB_APP_ID, WEB_MOUNT_PATH)
    helper_mount = make_mount_create_payload("sample_helper_id", HELPER_MOUNT_PATH)
    assert web_mount["volumeName"] == VOLUME_NAME and web_mount["mountPath"] == WEB_MOUNT_PATH
    assert helper_mount["volumeName"] == VOLUME_NAME and helper_mount["mountPath"] == HELPER_MOUNT_PATH
    assert make_helper_create_payload()["name"] == HELPER_APP_NAME
    assert make_helper_update_payload("sample_helper_id")["buildType"] == "dockerfile"
    assert make_delete_payload("sample_helper_id") == {"applicationId": "sample_helper_id"}
    print("ok  Dokploy payload shapes validated")

    # 3. Verify drop zip creation, manifest writer, and sync.sh end-to-end inside a temp dir.
    with tempfile.TemporaryDirectory(prefix="toys-sync-dryrun-") as tmp:
        tmp_path = Path(tmp)
        incoming_dir = tmp_path / "incoming"
        data_dir = tmp_path / "data"
        incoming_dir.mkdir()
        data_dir.mkdir()

        # Seed older builds inside mock volume data_dir.
        for old_name in (
            "Toys-1.0.0-beta-build-8-macOS.zip",
            "Toys-1.0.0-beta-build-9-macOS.zip",
            "Toys-1.0.0-beta-build-10-macOS.zip",
        ):
            (data_dir / old_name).write_bytes(b"old-build")

        records: list[ZipRecord] = []
        for platform_key, artifact_name, os_label in ARTIFACTS:
            fname = f"Toys-{version}-build-11-{os_label}.zip"
            fpath = incoming_dir / fname
            payload = f"dry-run-{platform_key}-payload".encode("utf-8")
            fpath.write_bytes(payload)
            records.append(
                ZipRecord(
                    platform_key=platform_key,
                    artifact_name=artifact_name,
                    os_label=os_label,
                    filename=fname,
                    path=fpath,
                    size_bytes=len(payload),
                    sha256=sha256_file(fpath),
                )
            )

        drop_zip = tmp_path / "beta-sync.zip"
        build_helper_drop_zip(records, drop_zip)
        with zipfile.ZipFile(drop_zip, "r") as zf:
            names = set(zf.namelist())
            assert {"Dockerfile", "sync.sh", "expected.tsv"}.issubset(names)
            for rec in records:
                assert f"incoming/{rec.filename}" in names
        print(f"ok  helper drop zip built ({drop_zip.stat().st_size} bytes, ZIP_STORED)")

        expected_tsv = tmp_path / "expected.tsv"
        expected_tsv.write_text(
            "\n".join(f"{r.filename}\t{r.size_bytes}\t{r.sha256}" for r in records) + "\n",
            encoding="utf-8",
        )
        sync_sh = tmp_path / "sync.sh"
        sync_sh.write_text(SYNC_SHELL_SCRIPT, encoding="utf-8")
        sync_sh.chmod(0o755)
        env = os.environ.copy()
        env.update(
            {
                "DATA_DIR": str(data_dir),
                "INCOMING_DIR": str(incoming_dir),
                "EXPECTED_TSV": str(expected_tsv),
                "SYNC_SLEEP_SECONDS": "0",
            }
        )
        proc = subprocess.run(["sh", str(sync_sh)], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        if proc.returncode != 0:
            raise SyncError(f"sync.sh dry-run execution failed: {proc.stderr.strip()}")
        if "SYNC_OK" not in proc.stdout:
            raise SyncError("sync.sh dry-run output missing SYNC_OK marker")
        remaining = sorted(p.name for p in data_dir.iterdir() if p.is_file())
        expected_remaining = sorted(
            [
                "Toys-1.0.0-beta-build-10-macOS.zip",
                *(r.filename for r in records),
            ]
        )
        if remaining != expected_remaining:
            raise SyncError(f"sync.sh volume state mismatch: got={remaining}, expected={expected_remaining}")
        print(f"ok  sync.sh verified copy/SHA-256/prune (remaining={remaining})")

        manifest_out = tmp_path / "release-manifest.json"
        manifest = build_manifest(version, 11, "abc1234", "2026-12-29", records)
        write_manifest(manifest_out, manifest)
        reloaded = json.loads(manifest_out.read_text(encoding="utf-8"))
        assert reloaded == manifest
        assert set(reloaded.keys()) == {"version", "build", "sha", "date", "files"}
        assert set(reloaded["files"].keys()) == {"macos", "windows", "linux"}
        for key in ("macos", "windows", "linux"):
            assert set(reloaded["files"][key].keys()) == {"name", "sizeBytes"}
            assert reloaded["files"][key]["sizeBytes"] > 0
        print("ok  release-manifest.json writer validated")

    print("DRY RUN PASSED.")
    return 0


def run_live(run_id: int, version: str, manifest_path: Path) -> int:
    api_key = os.environ.get(API_KEY_ENV, "")
    if not api_key:
        raise SyncError(f"{API_KEY_ENV} environment variable is not set")

    client = DokployClient(api_key)
    build_num, short_sha, date_str = fetch_run_metadata(run_id)
    print(f"Run {run_id}: build={build_num}, sha={short_sha}, date={date_str}")

    created_web_mount = _ensure_volume_mount(client, TOYS_WEB_APP_ID, WEB_MOUNT_PATH)
    print(
        f"Web volume mount {VOLUME_NAME} -> {WEB_MOUNT_PATH} on {TOYS_WEB_APP_ID}: "
        f"{'created' if created_web_mount else 'already present'}"
    )

    with tempfile.TemporaryDirectory(prefix="toys-sync-") as tmp:
        tmp_path = Path(tmp)
        records = download_beta_zips(run_id, version, build_num, tmp_path / "artifacts")
        for rec in records:
            print(f"Downloaded {rec.filename}: {rec.size_bytes} bytes, sha256={rec.sha256}")

        drop_zip = tmp_path / "beta-sync.zip"
        build_helper_drop_zip(records, drop_zip)
        print(f"Packaged helper drop zip: {drop_zip.stat().st_size} bytes")

        project = client.get_json("project.one", {"projectId": TOYS_PROJECT_ID})
        helper_id = _find_existing_app_id(project, TOYS_ENV_ID, HELPER_APP_NAME)
        if helper_id:
            print(f"Reusing existing leftover helper app {HELPER_APP_NAME} ({helper_id})")
        else:
            created = client.post_json("application.create", make_helper_create_payload())
            helper_id = str(created.get("applicationId") or "") if isinstance(created, dict) else ""
            if not helper_id:
                raise SyncError("application.create did not return an applicationId for beta-sync")
            print(f"Created temporary helper app {HELPER_APP_NAME} ({helper_id})")

        try:
            prior_deps = _extract_deployment_list(client.get_json("deployment.all", {"applicationId": helper_id}))
            prior_dep_ids = {str(d.get("deploymentId") or "") for d in prior_deps if d.get("deploymentId")}
            client.post_json("application.update", make_helper_update_payload(helper_id), allow_empty_json=True)
            _ensure_volume_mount(client, helper_id, HELPER_MOUNT_PATH)
            client.upload_drop_zip(helper_id, drop_zip)
            dep_status = _wait_for_deployment(client, helper_id, exclude_ids=prior_dep_ids)
            print(f"Helper deployment finished: status={dep_status}")
            verify_mode = _wait_for_sync_verification(client, helper_id, records)
            print(f"Volume sync verified via {verify_mode}")
        finally:
            try:
                client.post_json("application.delete", make_delete_payload(helper_id), allow_empty_json=True)
                print(f"Deleted temporary helper app {HELPER_APP_NAME} ({helper_id})")
            except SyncError as del_exc:
                print(f"WARNING: failed to delete helper app {helper_id}: {del_exc}", file=sys.stderr)

    manifest = build_manifest(version, build_num, short_sha, date_str, records)
    write_manifest(manifest_path, manifest)
    print(f"Updated {manifest_path} (build={build_num}, sha={short_sha})")
    if created_web_mount:
        print(
            f"NOTE: {VOLUME_NAME} mount was newly added to {TOYS_WEB_APP_ID}; "
            "redeploy the web app so nginx picks up the mount."
        )
    return 0


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Sync TOYS CI beta installer zips into the Dokploy toys-beta-files volume."
    )
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument(
        "--dry-run",
        action="store_true",
        help="Validate pruning logic, payload shapes, sync.sh, and manifest writer without network calls.",
    )
    mode.add_argument(
        "--run-id",
        type=int,
        help="GitHub Actions workflow run ID to download beta zip artifacts from and sync live.",
    )
    parser.add_argument(
        "--version",
        default=DEFAULT_VERSION,
        help=f"Beta version string (default: {DEFAULT_VERSION}).",
    )
    parser.add_argument(
        "--manifest",
        type=Path,
        default=DEFAULT_MANIFEST_PATH,
        help=f"Path to release-manifest.json (default: {DEFAULT_MANIFEST_PATH}).",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    try:
        if args.dry_run:
            return run_dry_run(args.version)
        return run_live(args.run_id, args.version, args.manifest)
    except SyncError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
