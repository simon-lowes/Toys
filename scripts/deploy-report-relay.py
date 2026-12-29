#!/usr/bin/env python3
"""Deploy TOYS report-relay to Dokploy without printing or persisting secrets.

Reads DOKPLOY_X_API_KEY_TOYS from the environment in live mode only, fetches
REPORT_TO / RESEND_API_KEY / REPORT_FROM in memory from the Drenched relay app,
rewrites REPORT_FROM's display name to "TOYS reports", configures the TOYS
report-relay drop application and HTTPS route, uploads an in-memory zip of
server/reports/, and polls deployment.all until done.
"""

from __future__ import annotations

import argparse
import email.utils
import io
import json
import os
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid
import zipfile
from pathlib import Path
from typing import Any

DOKPLOY_BASE_URL = "https://panel.simonlowes.cloud/api"
DRENCHED_APP_ID = "70_o4GA9GqineZalEXk8Z"
TOYS_PROJECT_ID = "V_NcmppKyImA1nZnsVDWO"
TOYS_ENV_ID = "EVZRRVz9LAxwbkondgtZz"
RELAY_APP_NAME = "report-relay"
RELAY_HOST = "toys.simonlowes.cloud"
RELAY_PATH = "/v1/report"
RELAY_PORT = 8080
RELAY_ALLOWED_ORIGIN = "https://toys.simonlowes.cloud"
BUNDLE_FILES = ("Dockerfile", "relay.mjs", "reports.mjs")
BUNDLE_FILENAME = "report-relay.zip"
API_KEY_ENV = "DOKPLOY_X_API_KEY_TOYS"
SOURCE_ENV_KEYS = ("REPORT_TO", "RESEND_API_KEY", "REPORT_FROM")
TARGET_ENV_KEYS = ("PORT", "ALLOWED_ORIGIN", "REPORT_TO", "REPORT_FROM", "RESEND_API_KEY")

MAX_DROP_ZIP_BYTES = 1024 * 1024
TERMINAL_FAILURE_STATUSES = frozenset({"error", "failed", "cancelled"})

_EMAIL_RE = re.compile(
    r"^[^\s<>@,;:()\[\]\\\"\x00-\x1f\x7f]+@"
    r"[^\s<>@,;:()\[\]\\\"\x00-\x1f\x7f]+\.[A-Za-z]{2,}$"
)
_SAFE_ID_RE = re.compile(r"^[A-Za-z0-9_-]{1,128}$")
_SAFE_CODE_RE = re.compile(r"^[A-Z0-9_]{1,64}$")
_SAFE_UNQUOTED_VALUE_RE = re.compile(r"^[A-Za-z0-9_.@+:/-]+$")

DOMAIN_CONFIG: dict[str, Any] = {
    "host": RELAY_HOST,
    "path": RELAY_PATH,
    "port": RELAY_PORT,
    "https": True,
    "certificateType": "letsencrypt",
    "stripPath": False,
    "internalPath": "/",
}


class DeployError(RuntimeError):
    """Non-secret operational failure."""


def _reject_control_chars(value: str, label: str) -> None:
    if any(ch in value for ch in ("\r", "\n", "\x00")):
        raise DeployError(f"{label} contains disallowed control characters")


def parse_env_lines(env_text: str) -> dict[str, str]:
    """Parse a multiline KEY=VALUE env string without logging values."""
    if not isinstance(env_text, str):
        raise DeployError("source application env is not a string")

    parsed: dict[str, str] = {}
    for raw_line in env_text.replace("\r\n", "\n").replace("\r", "\n").split("\n"):
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("export "):
            line = line[7:].lstrip()
        if "=" not in line:
            continue
        key, value = line.split("=", 1)
        key = key.strip()
        if not key:
            continue
        value = value.strip()
        if len(value) >= 2 and value[0] == value[-1] and value[0] in ("'", '"'):
            quote = value[0]
            inner = value[1:-1]
            if quote == '"':
                inner = inner.replace('\\"', '"').replace("\\\\", "\\")
            value = inner
        _reject_control_chars(value, f"env key {key}")
        parsed[key] = value
    return parsed


def extract_relay_env(env_text: str) -> dict[str, str]:
    """Extract and validate required relay settings from the source app env."""
    parsed = parse_env_lines(env_text)
    missing = [key for key in SOURCE_ENV_KEYS if not parsed.get(key)]
    if missing:
        raise DeployError(f"missing required env key(s) in source app: {', '.join(missing)}")

    return {
        "PORT": str(RELAY_PORT),
        "ALLOWED_ORIGIN": RELAY_ALLOWED_ORIGIN,
        "REPORT_TO": parsed["REPORT_TO"],
        "REPORT_FROM": rewrite_report_from(parsed["REPORT_FROM"]),
        "RESEND_API_KEY": parsed["RESEND_API_KEY"],
    }


def rewrite_report_from(raw_from: str) -> str:
    """Rewrite REPORT_FROM display name to 'TOYS reports <addr>'."""
    if not isinstance(raw_from, str):
        raise DeployError("REPORT_FROM is not a string")
    candidate = raw_from.strip()
    _reject_control_chars(candidate, "REPORT_FROM")
    if "," in candidate or candidate.count("<") > 1 or candidate.count(">") > 1 or candidate.count("@") != 1:
        raise DeployError("REPORT_FROM must contain exactly one email address")
    _, addr = email.utils.parseaddr(candidate)
    addr = addr.strip()
    if not addr or not _EMAIL_RE.fullmatch(addr):
        raise DeployError("REPORT_FROM does not contain a valid email address")
    return f"TOYS reports <{addr}>"


def _format_dotenv_value(value: str, key: str) -> str:
    _reject_control_chars(value, f"env key {key}")
    if _SAFE_UNQUOTED_VALUE_RE.fullmatch(value):
        return value
    escaped = value.replace("\\", "\\\\").replace('"', '\\"')
    return f'"{escaped}"'


def format_env_block(values: dict[str, str]) -> str:
    """Serialize target env keys as a deterministic dotenv block."""
    missing = [key for key in TARGET_ENV_KEYS if not values.get(key)]
    if missing:
        raise DeployError(f"missing required target env key(s): {', '.join(missing)}")
    return "\n".join(f"{key}={_format_dotenv_value(values[key], key)}" for key in TARGET_ENV_KEYS)


def build_drop_zip(reports_dir: Path) -> bytes:
    """Build an in-memory zip containing Dockerfile, relay.mjs, reports.mjs at root."""
    if not reports_dir.is_dir():
        raise DeployError(f"reports directory not found: {reports_dir}")

    buf = io.BytesIO()
    with zipfile.ZipFile(buf, mode="w", compression=zipfile.ZIP_DEFLATED) as zf:
        for name in BUNDLE_FILES:
            path = reports_dir / name
            if path.is_symlink() or not path.is_file():
                raise DeployError(f"required bundle file missing or not a regular file: {name}")
            data = path.read_bytes()
            if not data:
                raise DeployError(f"required bundle file is empty: {name}")
            info = zipfile.ZipInfo(filename=name, date_time=(2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            zf.writestr(info, data)

    zip_bytes = buf.getvalue()
    if len(zip_bytes) > MAX_DROP_ZIP_BYTES:
        raise DeployError(f"drop zip exceeds 1 MiB safety limit ({len(zip_bytes)} bytes)")

    with zipfile.ZipFile(io.BytesIO(zip_bytes), mode="r") as check:
        names = check.namelist()
        if names != list(BUNDLE_FILES):
            raise DeployError(f"unexpected zip entries: {names}")
        bad_file = check.testzip()
        if bad_file is not None:
            raise DeployError(f"corrupt zip entry detected: {bad_file}")
    return zip_bytes


def build_multipart_form(application_id: str, zip_bytes: bytes) -> tuple[bytes, str]:
    """Encode applicationId + zip as multipart/form-data."""
    if not _SAFE_ID_RE.fullmatch(application_id):
        raise DeployError("invalid applicationId format")
    boundary = f"----toys-relay-{uuid.uuid4().hex}"
    body = bytearray()
    body.extend(f"--{boundary}\r\n".encode("ascii"))
    body.extend(b'Content-Disposition: form-data; name="applicationId"\r\n\r\n')
    body.extend(application_id.encode("ascii"))
    body.extend(b"\r\n")
    body.extend(f"--{boundary}\r\n".encode("ascii"))
    body.extend(
        f'Content-Disposition: form-data; name="zip"; filename="{BUNDLE_FILENAME}"\r\n'.encode("ascii")
    )
    body.extend(b"Content-Type: application/zip\r\n\r\n")
    body.extend(zip_bytes)
    body.extend(f"\r\n--{boundary}--\r\n".encode("ascii"))
    return bytes(body), f"multipart/form-data; boundary={boundary}"


def make_create_payload() -> dict[str, Any]:
    return {
        "name": RELAY_APP_NAME,
        "environmentId": TOYS_ENV_ID,
        "sourceType": "drop",
        "description": "TOYS bug and crash report relay (/v1/report)",
    }


def make_update_payload(application_id: str) -> dict[str, Any]:
    return {
        "applicationId": application_id,
        "sourceType": "drop",
        "buildType": "dockerfile",
        "dockerfile": "Dockerfile",
        "dockerContextPath": ".",
        "dockerBuildStage": "",
    }


def make_save_env_payload(application_id: str, env_block: str) -> dict[str, Any]:
    return {
        "applicationId": application_id,
        "env": env_block,
        "buildArgs": "",
        "buildSecrets": "",
        "createEnvFile": False,
    }


def make_domain_create_payload(application_id: str) -> dict[str, Any]:
    return {**DOMAIN_CONFIG, "applicationId": application_id}


def make_domain_update_payload(domain_id: str) -> dict[str, Any]:
    return {**DOMAIN_CONFIG, "domainId": domain_id}


def _require(condition: bool, message: str) -> None:
    if not condition:
        raise DeployError(f"payload validation failed: {message}")


def validate_payload_shapes(application_id: str, env_block: str, zip_bytes: bytes) -> list[str]:
    """Validate Dokploy API payload shapes offline without exposing secret values."""
    create_p = make_create_payload()
    _require(create_p["name"] == RELAY_APP_NAME, "create.name")
    _require(create_p["environmentId"] == TOYS_ENV_ID, "create.environmentId")
    _require(create_p["sourceType"] == "drop", "create.sourceType")

    update_p = make_update_payload(application_id)
    _require(update_p["applicationId"] == application_id, "update.applicationId")
    _require(update_p["sourceType"] == "drop", "update.sourceType")
    _require(update_p["buildType"] == "dockerfile", "update.buildType")
    _require(update_p["dockerfile"] == "Dockerfile", "update.dockerfile")

    env_p = make_save_env_payload(application_id, env_block)
    _require(
        set(env_p.keys()) == {"applicationId", "env", "buildArgs", "buildSecrets", "createEnvFile"},
        "saveEnvironment.keys",
    )
    _require(env_p["createEnvFile"] is False, "saveEnvironment.createEnvFile")
    parsed = parse_env_lines(env_p["env"])
    _require(tuple(parsed.keys()) == TARGET_ENV_KEYS, "saveEnvironment.env.keys")
    _require(parsed["PORT"] == str(RELAY_PORT), "saveEnvironment.PORT")
    _require(parsed["ALLOWED_ORIGIN"] == RELAY_ALLOWED_ORIGIN, "saveEnvironment.ALLOWED_ORIGIN")
    _require(
        parsed["REPORT_FROM"].startswith("TOYS reports <") and parsed["REPORT_FROM"].endswith(">"),
        "saveEnvironment.REPORT_FROM",
    )

    domain_p = make_domain_create_payload(application_id)
    _require(domain_p["host"] == RELAY_HOST, "domain.host")
    _require(domain_p["path"] == RELAY_PATH, "domain.path")
    _require(domain_p["port"] == RELAY_PORT, "domain.port")
    _require(domain_p["https"] is True, "domain.https")
    _require(domain_p["certificateType"] == "letsencrypt", "domain.certificateType")
    _require(domain_p["stripPath"] is False, "domain.stripPath")
    _require(domain_p["internalPath"] == "/", "domain.internalPath")
    _require(domain_p["applicationId"] == application_id, "domain.applicationId")

    body, content_type = build_multipart_form(application_id, zip_bytes)
    _require(content_type.startswith("multipart/form-data; boundary="), "multipart.content_type")
    _require(b'name="applicationId"' in body, "multipart.applicationId")
    _require(b'name="zip"; filename="report-relay.zip"' in body, "multipart.zip")
    _require(b"Content-Type: application/zip" in body, "multipart.zip_type")
    _require(zip_bytes in body, "multipart.zip_bytes")

    return [
        "POST /api/application.create",
        "POST /api/application.update",
        "POST /api/application.saveEnvironment",
        "GET  /api/domain.byApplicationId",
        "POST /api/domain.create",
        "POST /api/domain.update",
        "POST /api/application.dropDeployment (multipart/form-data)",
        "GET  /api/deployment.all",
    ]


class DokployClient:
    """Minimal stdlib Dokploy HTTPS API client with non-secret error reporting."""

    def __init__(self, api_key: str, base_url: str = DOKPLOY_BASE_URL) -> None:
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
    ) -> Any:
        url = f"{self._base_url}/{endpoint.lstrip('/')}"
        if query:
            url = f"{url}?{urllib.parse.urlencode(query)}"

        headers = {"Accept": "application/json"}
        if content_type:
            headers["Content-Type"] = content_type

        req = urllib.request.Request(url, data=data, headers=headers, method=method)
        req.add_unredirected_header("x-api-key", self._api_key)
        try:
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                raw = resp.read()
        except urllib.error.HTTPError as exc:
            err_code = ""
            try:
                err_raw = exc.read(4096)
                parsed = json.loads(err_raw.decode("utf-8", errors="ignore"))
                if isinstance(parsed, dict):
                    candidate = parsed.get("code")
                    if isinstance(candidate, str) and _SAFE_CODE_RE.fullmatch(candidate):
                        err_code = candidate
            except Exception:
                pass
            suffix = f" (code={err_code})" if err_code else ""
            raise DeployError(f"Dokploy {method} {endpoint} failed with HTTP {exc.code}{suffix}") from None
        except urllib.error.URLError as exc:
            reason_name = type(exc.reason).__name__
            raise DeployError(f"Dokploy {method} {endpoint} network error ({reason_name})") from None
        except OSError as exc:
            raise DeployError(f"Dokploy {method} {endpoint} transport error ({type(exc).__name__})") from None

        if not raw:
            if allow_empty_json:
                return None
            raise DeployError(f"Dokploy {method} {endpoint} returned an empty response")

        try:
            return json.loads(raw.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            if allow_empty_json:
                return None
            raise DeployError(f"Dokploy {method} {endpoint} returned non-JSON response") from None

    def get_json(self, endpoint: str, query: dict[str, str] | None = None) -> Any:
        return self._send("GET", endpoint, query=query)

    def post_json(self, endpoint: str, payload: dict[str, Any], *, allow_empty_json: bool = False) -> Any:
        body = json.dumps(payload).encode("utf-8")
        return self._send(
            "POST",
            endpoint,
            data=body,
            content_type="application/json",
            allow_empty_json=allow_empty_json,
        )

    def post_multipart(self, endpoint: str, body: bytes, content_type: str) -> Any:
        return self._send(
            "POST",
            endpoint,
            data=body,
            content_type=content_type,
            timeout=120.0,
            allow_empty_json=True,
        )


def _find_existing_app_id(project: Any, environment_id: str, app_name: str) -> str | None:
    if not isinstance(project, dict):
        raise DeployError("project.one returned unexpected payload type")

    environments = project.get("environments")
    if not isinstance(environments, list):
        raise DeployError("project.one missing environments list")

    matched_env = None
    for env_obj in environments:
        if isinstance(env_obj, dict) and env_obj.get("environmentId") == environment_id:
            matched_env = env_obj
            break

    if matched_env is None:
        raise DeployError(f"environment {environment_id} not found in project {TOYS_PROJECT_ID}")

    applications = matched_env.get("applications") or []
    if not isinstance(applications, list):
        raise DeployError("environment applications field is not a list")

    for app_obj in applications:
        if isinstance(app_obj, dict) and app_obj.get("name") == app_name:
            app_id = app_obj.get("applicationId")
            if isinstance(app_id, str) and app_id:
                return app_id
    return None


def _ensure_domain(client: DokployClient, app_id: str, app_obj: dict[str, Any]) -> str:
    domains = app_obj.get("domains")
    if not isinstance(domains, list):
        domains = client.get_json("domain.byApplicationId", {"applicationId": app_id})
    if not isinstance(domains, list):
        domains = []

    matching = [
        d
        for d in domains
        if isinstance(d, dict)
        and d.get("host") == RELAY_HOST
        and (d.get("path") or "/") == RELAY_PATH
    ]
    if matching:
        existing = matching[0]
        domain_id = existing.get("domainId")
        if all(existing.get(k) == v for k, v in DOMAIN_CONFIG.items()):
            return f"unchanged (domainId={domain_id or 'unknown'})"
        if isinstance(domain_id, str) and domain_id:
            client.post_json("domain.update", make_domain_update_payload(domain_id), allow_empty_json=True)
            return f"updated (domainId={domain_id})"
        raise DeployError("existing matching domain missing domainId")

    created = client.post_json("domain.create", make_domain_create_payload(app_id))
    domain_id = created.get("domainId") if isinstance(created, dict) else None
    return f"created (domainId={domain_id or 'unknown'})"


def _list_deployments(client: DokployClient, app_id: str) -> list[dict[str, Any]]:
    data = client.get_json("deployment.all", {"applicationId": app_id})
    if not isinstance(data, list):
        raise DeployError("deployment.all returned unexpected payload type")
    return [d for d in data if isinstance(d, dict)]


def _wait_for_deployment(
    client: DokployClient,
    app_id: str,
    known_ids: set[str],
    poll_timeout: float,
    poll_interval: float,
) -> tuple[str, str, float]:
    started = time.monotonic()
    deadline = started + poll_timeout
    seen_fresh = 0
    while True:
        deployments = _list_deployments(client, app_id)
        fresh = [
            d
            for d in deployments
            if isinstance(d.get("deploymentId"), str) and d["deploymentId"] not in known_ids
        ]
        seen_fresh = len(fresh)
        if fresh:
            fresh_sorted = sorted(
                fresh,
                key=lambda d: str(d.get("createdAt") or ""),
                reverse=True,
            )
            latest = fresh_sorted[0]
            dep_id = latest["deploymentId"]
            status = str(latest.get("status") or "").strip().lower()
            elapsed = time.monotonic() - started
            if status == "done":
                return dep_id, status, elapsed
            if status in TERMINAL_FAILURE_STATUSES:
                raise DeployError(f"deployment {dep_id} ended with status={status} after {elapsed:.1f}s")

        if time.monotonic() >= deadline:
            raise DeployError(
                f"timed out after {poll_timeout:.0f}s waiting for deployment "
                f"(known={len(known_ids)}, seen_fresh={seen_fresh})"
            )
        time.sleep(poll_interval)


def run_dry_run(reports_dir: Path) -> int:
    zip_bytes = build_drop_zip(reports_dir)

    # Synthetic fixtures exercise parsing/rewriting without touching env vars or printing literals.
    rewrite_cases = (
        ("Drenched reports <noreply@example.com>", "TOYS reports <noreply@example.com>"),
        ('"Drenched reports" <noreply@example.com>', "TOYS reports <noreply@example.com>"),
        ("noreply@example.com", "TOYS reports <noreply@example.com>"),
        ("<noreply@example.com>", "TOYS reports <noreply@example.com>"),
        ("TOYS reports <noreply@example.com>", "TOYS reports <noreply@example.com>"),
    )
    for raw_val, expected in rewrite_cases:
        actual = rewrite_report_from(raw_val)
        if actual != expected:
            raise DeployError("REPORT_FROM rewrite check failed")

    invalid_cases = (
        "",
        "not-an-email",
        "Bad <a@b.com>\nX=1",
        "Bad <a,b@example.com>",
        "One <a@example.com>, Two <b@example.com>",
    )
    for bad_val in invalid_cases:
        try:
            rewrite_report_from(bad_val)
        except DeployError:
            pass
        else:
            raise DeployError("REPORT_FROM invalid-input check unexpectedly passed")

    synthetic_env = "\n".join(
        [
            "# comment line should be ignored",
            "export REPORT_TO=placeholder@example.invalid",
            "RESEND_API_KEY=placeholder-key",
            'REPORT_FROM="Drenched reports <noreply@example.com>"',
        ]
    )
    extracted = extract_relay_env(synthetic_env)
    env_block = format_env_block(extracted)
    endpoints = validate_payload_shapes("dry_run_app_id", env_block, zip_bytes)

    print("Dry-run OK (no network calls, no env vars read, no secret values printed)")
    print(f"projectId={TOYS_PROJECT_ID} environmentId={TOYS_ENV_ID} app={RELAY_APP_NAME}")
    print(
        f"route=https://{RELAY_HOST}{RELAY_PATH} port={RELAY_PORT} "
        f"https=true certificateType=letsencrypt stripPath=false internalPath=/"
    )
    print(f"bundle={BUNDLE_FILENAME} entries={','.join(BUNDLE_FILES)} bytes={len(zip_bytes)}")
    print(
        f"report_from_rewrite_checks={len(rewrite_cases)} "
        f"invalid_checks={len(invalid_cases)} env_keys={','.join(TARGET_ENV_KEYS)}"
    )
    print(f"validated_endpoints={len(endpoints)}")
    for entry in endpoints:
        print(f"  - {entry}")
    return 0


def run_live(reports_dir: Path, poll_timeout: float, poll_interval: float) -> int:
    if poll_timeout <= 0 or poll_interval <= 0:
        raise DeployError("poll timeout and poll interval must be positive numbers")

    api_key = os.environ.get(API_KEY_ENV, "").strip()
    if not api_key:
        raise DeployError(f"missing required environment variable: {API_KEY_ENV}")

    zip_bytes = build_drop_zip(reports_dir)
    client = DokployClient(api_key)

    drenched_app = client.get_json("application.one", {"applicationId": DRENCHED_APP_ID})
    if not isinstance(drenched_app, dict):
        raise DeployError("Drenched application.one returned unexpected payload type")
    relay_env = extract_relay_env(drenched_app.get("env") or "")
    env_block = format_env_block(relay_env)

    project = client.get_json("project.one", {"projectId": TOYS_PROJECT_ID})
    app_id = _find_existing_app_id(project, TOYS_ENV_ID, RELAY_APP_NAME)
    if app_id is None:
        created = client.post_json("application.create", make_create_payload())
        app_id = created.get("applicationId") if isinstance(created, dict) else None
        if not isinstance(app_id, str) or not app_id:
            raise DeployError("application.create response missing applicationId")
        app_state = "created"
    else:
        app_state = "existing"

    client.post_json("application.update", make_update_payload(app_id), allow_empty_json=True)
    client.post_json(
        "application.saveEnvironment",
        make_save_env_payload(app_id, env_block),
        allow_empty_json=True,
    )

    toys_app = client.get_json("application.one", {"applicationId": app_id})
    if not isinstance(toys_app, dict):
        raise DeployError("TOYS report-relay application.one returned unexpected payload type")
    domain_state = _ensure_domain(client, app_id, toys_app)

    known_ids = {
        d["deploymentId"]
        for d in _list_deployments(client, app_id)
        if isinstance(d.get("deploymentId"), str)
    }
    multipart_body, content_type = build_multipart_form(app_id, zip_bytes)
    client.post_multipart("application.dropDeployment", multipart_body, content_type)
    dep_id, status, elapsed = _wait_for_deployment(client, app_id, known_ids, poll_timeout, poll_interval)

    print(f"applicationId={app_id} ({app_state})")
    print(f"domain=https://{RELAY_HOST}{RELAY_PATH} ({domain_state})")
    print(f"env_keys={','.join(TARGET_ENV_KEYS)} createEnvFile=false")
    print(f"bundle={BUNDLE_FILENAME} entries={','.join(BUNDLE_FILES)} bytes={len(zip_bytes)}")
    print(f"deploymentId={dep_id} status={status} elapsed={elapsed:.1f}s")
    return 0


def parse_args(argv: list[str]) -> argparse.Namespace:
    default_reports = Path(__file__).resolve().parent.parent / "server" / "reports"
    parser = argparse.ArgumentParser(description="Deploy TOYS report-relay to Dokploy.")
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Validate bundle, REPORT_FROM rewrite, and payload shapes without network calls.",
    )
    parser.add_argument(
        "--reports-dir",
        type=Path,
        default=default_reports,
        help="Path to server/reports directory (default: repo server/reports).",
    )
    parser.add_argument(
        "--poll-timeout",
        type=float,
        default=300.0,
        help="Maximum seconds to poll deployment.all in live mode (default: 300).",
    )
    parser.add_argument(
        "--poll-interval",
        type=float,
        default=3.0,
        help="Seconds between deployment.all polls in live mode (default: 3).",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    try:
        if args.dry_run:
            return run_dry_run(args.reports_dir)
        return run_live(args.reports_dir, args.poll_timeout, args.poll_interval)
    except DeployError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    except Exception as exc:
        # Never print raw exception args in case an unexpected error carries sensitive context.
        print(f"ERROR: unexpected {type(exc).__name__}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
