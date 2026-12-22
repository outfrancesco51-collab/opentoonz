#!/usr/bin/env python3
"""OpenToonz Next -- package manager for Python / FX / palette packages.

Krita-style, deliberately small and standard-library only:

    package_manager.py [--home DIR] [--json] <command> ...

    install <dir-or-.zip> [--enable]   validate + copy into the local registry
    list                               installed packages and their state
    info <name>                        manifest, checksums, sandbox declaration
    enable <name> / disable <name>     toggle loading at host startup
    remove <name>                      delete from the registry
    validate <dir-or-.zip>             check a package without installing it
    run <name> [-- args...]            run the entry point in the sandbox

Registry layout (default home: $OPENTOONZ_NEXT_HOME or
~/.local/share/opentoonz-next)::

    <home>/registry.json
    <home>/packages/<name>/<version>/...   (the package files, as installed)

Manifest (``manifest.json`` at the package root) -- see MANIFEST_SCHEMA below
and docs/PACKAGE_MANAGER.md.  Optional ``checksums`` maps package-relative
paths to SHA-256 hex digests; when present they are verified at install and
recorded in the registry, and ``info`` re-verifies the installed files.

Sandbox: the manifest *declares* it, e.g.
``"sandbox": {"timeout_seconds": 10, "network": false}``.  ``run`` enforces
the timeout (hard kill), scrubs the environment, runs with the package dir
as cwd and bytecode writing disabled.  ``network: false`` is enforced with
``unshare --net`` *when the OS permits it*; otherwise the run proceeds with
an explicit warning that network isolation is NOT in effect.  This is a
declared, best-effort sandbox -- not a security boundary against hostile
code.  Never ``run`` (or enable) a package you do not trust.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from dataclasses import dataclass
from pathlib import Path
from typing import Any

try:  # when run as tools/package_manager.py from the repo root
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from plugin_api import API_VERSION
except Exception:  # pragma: no cover - plugin_api ships beside this file
    API_VERSION = "1.0"

MANIFEST_NAME = "manifest.json"
REGISTRY_NAME = "registry.json"
PACKAGE_TYPES = ("python", "fx", "palette", "mixed")
PERMISSIONS = ("filesystem-read", "filesystem-write", "network", "subprocess")

_NAME_RE = re.compile(r"^[a-z0-9][a-z0-9_-]*$")
_VERSION_RE = re.compile(r"^\d+\.\d+\.\d+([-.+][0-9A-Za-z.-]+)?$")
_SHA256_RE = re.compile(r"^[0-9a-f]{64}$")

# JSON Schema (draft 2020-12 subset) for manifest.json.  The validator below
# implements exactly what this schema states, with no third-party dependency;
# editors/CI can use the schema itself for completion and linting.
MANIFEST_SCHEMA: dict[str, Any] = {
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "opentoonz-next/package-manifest/1",
    "title": "OpenToonz Next package manifest",
    "type": "object",
    "required": ["name", "version", "type", "api_version"],
    "additionalProperties": False,
    "properties": {
        "name": {"type": "string", "pattern": r"^[a-z0-9][a-z0-9_-]*$"},
        "version": {"type": "string",
                    "pattern": r"^\d+\.\d+\.\d+([-.+][0-9A-Za-z.-]+)?$"},
        "type": {"enum": list(PACKAGE_TYPES)},
        "api_version": {"type": "string", "pattern": r"^\d+\.\d+$"},
        "description": {"type": "string"},
        "author": {"type": "string"},
        "license": {"type": "string"},
        "homepage": {"type": "string"},
        "entry": {"type": "string",
                  "description": "Package-relative .py entry point (python/mixed)."},
        "permissions": {"type": "array", "items": {"enum": list(PERMISSIONS)},
                        "uniqueItems": True},
        "dependencies": {"type": "array", "items": {"type": "string"}},
        "sandbox": {
            "type": "object",
            "additionalProperties": False,
            "properties": {
                "timeout_seconds": {"type": "number", "exclusiveMinimum": 0,
                                    "maximum": 600},
                "network": {"type": "boolean"},
            },
        },
        "checksums": {
            "type": "object",
            "additionalProperties": {"type": "string", "pattern": "^[0-9a-f]{64}$"},
            "description": "Package-relative path -> SHA-256 hex digest.",
        },
    },
}


class PackageError(Exception):
    """Any user-facing package manager failure."""


# --------------------------------------------------------------------------
# Manifest validation
# --------------------------------------------------------------------------

def validate_manifest(manifest: Any) -> dict[str, Any]:
    """Validate a parsed manifest against MANIFEST_SCHEMA. Returns it."""
    if not isinstance(manifest, dict):
        raise PackageError("manifest.json must contain a JSON object")
    allowed = set(MANIFEST_SCHEMA["properties"])
    unknown = sorted(set(manifest) - allowed)
    if unknown:
        raise PackageError(f"manifest: unknown field(s): {', '.join(unknown)}")
    for field_name in MANIFEST_SCHEMA["required"]:
        if field_name not in manifest:
            raise PackageError(f"manifest: missing required field {field_name!r}")

    name = manifest["name"]
    if not isinstance(name, str) or not _NAME_RE.match(name):
        raise PackageError(f"manifest: invalid name {name!r} "
                           "(lowercase letters, digits, '_' and '-')")
    version = manifest["version"]
    if not isinstance(version, str) or not _VERSION_RE.match(version):
        raise PackageError(f"manifest: invalid version {version!r} (want X.Y.Z)")
    if manifest["type"] not in PACKAGE_TYPES:
        raise PackageError(f"manifest: type must be one of {PACKAGE_TYPES}")
    api = manifest["api_version"]
    if not isinstance(api, str) or not re.match(r"^\d+\.\d+$", api):
        raise PackageError(f"manifest: invalid api_version {api!r} (want X.Y)")
    if api.split(".")[0] != API_VERSION.split(".")[0]:
        raise PackageError(
            f"manifest: api_version {api} is incompatible with host "
            f"API {API_VERSION} (major version must match)")

    for text_field in ("description", "author", "license", "homepage", "entry"):
        if text_field in manifest and not isinstance(manifest[text_field], str):
            raise PackageError(f"manifest: {text_field} must be a string")

    entry = manifest.get("entry")
    if manifest["type"] in ("python", "mixed"):
        if not entry:
            raise PackageError("manifest: python/mixed packages need an 'entry'")
        if Path(entry).is_absolute() or ".." in Path(entry).parts:
            raise PackageError("manifest: entry must be a package-relative path")
        if not entry.endswith(".py"):
            raise PackageError("manifest: entry must be a .py file")

    permissions = manifest.get("permissions", [])
    if not isinstance(permissions, list) or \
            any(p not in PERMISSIONS for p in permissions):
        raise PackageError(f"manifest: permissions must be a subset of {PERMISSIONS}")
    if len(set(permissions)) != len(permissions):
        raise PackageError("manifest: duplicate permissions")

    deps = manifest.get("dependencies", [])
    if not isinstance(deps, list) or any(not isinstance(d, str) for d in deps):
        raise PackageError("manifest: dependencies must be a list of strings")

    sandbox = manifest.get("sandbox", {})
    if not isinstance(sandbox, dict) or set(sandbox) - {"timeout_seconds", "network"}:
        raise PackageError("manifest: sandbox may only declare "
                           "'timeout_seconds' and 'network'")
    timeout = sandbox.get("timeout_seconds", 30)
    if not isinstance(timeout, (int, float)) or isinstance(timeout, bool) \
            or not (0 < timeout <= 600):
        raise PackageError("manifest: sandbox.timeout_seconds must be in (0, 600]")
    if "network" in sandbox and not isinstance(sandbox["network"], bool):
        raise PackageError("manifest: sandbox.network must be a boolean")
    if sandbox.get("network") is True and "network" not in permissions:
        raise PackageError("manifest: sandbox.network=true requires the "
                           "'network' permission to be declared too")

    checksums = manifest.get("checksums", {})
    if not isinstance(checksums, dict):
        raise PackageError("manifest: checksums must be an object")
    for rel, digest in checksums.items():
        if Path(rel).is_absolute() or ".." in Path(rel).parts:
            raise PackageError(f"manifest: checksum path {rel!r} escapes the package")
        if not isinstance(digest, str) or not _SHA256_RE.match(digest):
            raise PackageError(f"manifest: checksum for {rel!r} is not SHA-256 hex")
    return manifest


def sandbox_declaration(manifest: dict[str, Any]) -> dict[str, Any]:
    """Effective sandbox settings, with safe defaults filled in."""
    declared = manifest.get("sandbox", {})
    return {
        "timeout_seconds": float(declared.get("timeout_seconds", 30)),
        "network": bool(declared.get("network", False)),
    }


# --------------------------------------------------------------------------
# Checksums
# --------------------------------------------------------------------------

def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def compute_checksums(root: Path) -> dict[str, str]:
    """SHA-256 of every file in the package except manifest.json itself."""
    result: dict[str, str] = {}
    for path in sorted(root.rglob("*")):
        if path.is_file() and "__pycache__" not in path.parts:
            rel = path.relative_to(root).as_posix()
            if rel != MANIFEST_NAME:
                result[rel] = sha256_file(path)
    return result


def verify_checksums(root: Path, expected: dict[str, str]) -> list[str]:
    """Return a list of problems (empty == everything matches)."""
    problems: list[str] = []
    for rel, digest in sorted(expected.items()):
        target = root / rel
        if not target.is_file():
            problems.append(f"missing file: {rel}")
        elif sha256_file(target) != digest:
            problems.append(f"checksum mismatch: {rel}")
    return problems


# --------------------------------------------------------------------------
# Package sources (directory or .zip)
# --------------------------------------------------------------------------

@dataclass
class PackageSource:
    root: Path          # directory containing manifest.json
    manifest: dict[str, Any]
    _tmp: tempfile.TemporaryDirectory | None = None

    def cleanup(self) -> None:
        if self._tmp is not None:
            self._tmp.cleanup()
            self._tmp = None


def _load_manifest(root: Path) -> dict[str, Any]:
    manifest_path = root / MANIFEST_NAME
    if not manifest_path.is_file():
        raise PackageError(f"no {MANIFEST_NAME} at package root: {root}")
    try:
        parsed = json.loads(manifest_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        raise PackageError(f"manifest.json is not valid JSON: {exc}") from exc
    manifest = validate_manifest(parsed)
    entry = manifest.get("entry")
    if entry and not (root / entry).is_file():
        raise PackageError(f"entry point not found in package: {entry}")
    declared = manifest.get("checksums", {})
    if declared:
        problems = verify_checksums(root, declared)
        if problems:
            raise PackageError("checksum verification failed: "
                               + "; ".join(problems))
    return manifest


def open_package(source: str | Path) -> PackageSource:
    """Open a package directory or .zip, validating manifest + checksums."""
    path = Path(source).expanduser()
    if path.is_dir():
        return PackageSource(root=path.resolve(), manifest=_load_manifest(path))
    if path.is_file() and path.suffix.lower() == ".zip":
        tmp = tempfile.TemporaryDirectory(prefix="opentoonz-pkg-")
        try:
            with zipfile.ZipFile(path) as archive:
                for member in archive.namelist():
                    # Zip-slip guard: nothing may extract outside the tmp dir.
                    dest = (Path(tmp.name) / member).resolve()
                    if not str(dest).startswith(str(Path(tmp.name).resolve())):
                        raise PackageError(f"unsafe path in zip: {member!r}")
                archive.extractall(tmp.name)
            root = Path(tmp.name)
            # Allow a single wrapping folder inside the zip.
            if not (root / MANIFEST_NAME).is_file():
                children = [c for c in root.iterdir() if c.is_dir()]
                if len(children) == 1 and (children[0] / MANIFEST_NAME).is_file():
                    root = children[0]
            return PackageSource(root=root, manifest=_load_manifest(root), _tmp=tmp)
        except Exception:
            tmp.cleanup()
            raise
    raise PackageError(f"package source not found (dir or .zip expected): {path}")


# --------------------------------------------------------------------------
# Local registry
# --------------------------------------------------------------------------

def default_home() -> Path:
    env = os.environ.get("OPENTOONZ_NEXT_HOME")
    if env:
        return Path(env).expanduser()
    return Path.home() / ".local" / "share" / "opentoonz-next"


class Registry:
    """registry.json + packages/<name>/<version>/ under one home directory."""

    def __init__(self, home: str | Path | None = None) -> None:
        self.home = Path(home).expanduser() if home else default_home()
        self.packages_dir = self.home / "packages"
        self.registry_path = self.home / REGISTRY_NAME

    # -- persistence -----------------------------------------------------
    def _load(self) -> dict[str, Any]:
        if not self.registry_path.is_file():
            return {"format": 1, "packages": {}}
        try:
            data = json.loads(self.registry_path.read_text(encoding="utf-8"))
        except json.JSONDecodeError as exc:
            raise PackageError(f"corrupt registry {self.registry_path}: {exc}") from exc
        if not isinstance(data, dict) or not isinstance(data.get("packages"), dict):
            raise PackageError(f"corrupt registry {self.registry_path}: bad shape")
        return data

    def _save(self, data: dict[str, Any]) -> None:
        self.home.mkdir(parents=True, exist_ok=True)
        tmp = self.registry_path.with_suffix(".json.tmp")
        tmp.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n",
                       encoding="utf-8")
        tmp.replace(self.registry_path)  # atomic on POSIX and Windows

    # -- queries -----------------------------------------------------------
    def list(self) -> list[dict[str, Any]]:
        packages = self._load()["packages"]
        return [dict(packages[name], name=name) for name in sorted(packages)]

    def get(self, name: str) -> dict[str, Any]:
        packages = self._load()["packages"]
        if name not in packages:
            raise PackageError(f"package not installed: {name}")
        return dict(packages[name], name=name)

    def package_root(self, name: str) -> Path:
        record = self.get(name)
        return self.packages_dir / name / record["version"]

    # -- mutations ---------------------------------------------------------
    def install(self, source: str | Path, enable: bool = False) -> dict[str, Any]:
        pkg = open_package(source)
        try:
            manifest = pkg.manifest
            name, version = manifest["name"], manifest["version"]
            data = self._load()
            existing = data["packages"].get(name)
            if existing and existing["version"] == version:
                raise PackageError(
                    f"{name} {version} is already installed "
                    "(remove it first to reinstall)")
            dest = self.packages_dir / name / version
            if dest.exists():
                shutil.rmtree(dest)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copytree(pkg.root, dest,
                            ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
            checksums = compute_checksums(dest)
            record = {
                "version": version,
                "type": manifest["type"],
                "description": manifest.get("description", ""),
                "author": manifest.get("author", ""),
                "entry": manifest.get("entry"),
                "enabled": bool(enable or (existing or {}).get("enabled", False)),
                "permissions": manifest.get("permissions", []),
                "sandbox": sandbox_declaration(manifest),
                "checksums": checksums,
                "manifest": manifest,
            }
            if existing and existing["version"] != version:
                old = self.packages_dir / name / existing["version"]
                if old.exists():
                    shutil.rmtree(old)  # one installed version per package
            data["packages"][name] = record
            self._save(data)
            return dict(record, name=name)
        finally:
            pkg.cleanup()

    def set_enabled(self, name: str, enabled: bool) -> dict[str, Any]:
        data = self._load()
        if name not in data["packages"]:
            raise PackageError(f"package not installed: {name}")
        data["packages"][name]["enabled"] = enabled
        self._save(data)
        return dict(data["packages"][name], name=name)

    def remove(self, name: str) -> None:
        data = self._load()
        if name not in data["packages"]:
            raise PackageError(f"package not installed: {name}")
        del data["packages"][name]
        self._save(data)
        package_dir = self.packages_dir / name
        if package_dir.exists():
            shutil.rmtree(package_dir)

    def info(self, name: str) -> dict[str, Any]:
        record = self.get(name)
        root = self.package_root(name)
        problems = verify_checksums(root, record.get("checksums", {})) \
            if root.is_dir() else [f"installed files missing: {root}"]
        return dict(record, path=str(root), integrity_ok=not problems,
                    integrity_problems=problems)

    # -- sandboxed run -------------------------------------------------------
    def run(self, name: str, args: list[str] | None = None) -> dict[str, Any]:
        """Run the entry point under its declared sandbox. See module docstring."""
        record = self.get(name)
        if not record.get("entry"):
            raise PackageError(f"{name} has no entry point to run")
        root = self.package_root(name)
        sandbox = record.get("sandbox") or sandbox_declaration(record["manifest"])
        timeout = float(sandbox["timeout_seconds"])
        network = bool(sandbox["network"])

        # Scrubbed environment: no inherited secrets, no bytecode writes,
        # plugin_api importable via PYTHONPATH (tools/ beside this file).
        env = {
            "PATH": os.environ.get("PATH", ""),
            "HOME": str(root),
            "PYTHONDONTWRITEBYTECODE": "1",
            "PYTHONPATH": str(Path(__file__).resolve().parent),
            "OPENTOONZ_NEXT_PACKAGE": name,
            "OPENTOONZ_NEXT_SANDBOX_NETWORK": "1" if network else "0",
        }
        command = [sys.executable, str(root / record["entry"]), *(args or [])]
        warnings: list[str] = []
        if not network:
            unshare = shutil.which("unshare")
            if unshare and sys.platform.startswith("linux"):
                # Probe first: unprivileged user+net namespaces are often
                # disabled; only claim isolation if the probe succeeds.
                probe = subprocess.run(
                    [unshare, "--user", "--map-root-user", "--net", "true"],
                    capture_output=True, timeout=10)
                if probe.returncode == 0:
                    command = [unshare, "--user", "--map-root-user",
                               "--net", *command]
                else:
                    warnings.append(
                        "network=false declared but unshare --net is not "
                        "permitted here: network isolation NOT enforced")
            else:
                warnings.append(
                    "network=false declared but no unshare available: "
                    "network isolation NOT enforced")
        try:
            proc = subprocess.run(command, cwd=root, env=env, timeout=timeout,
                                  capture_output=True, text=True)
        except subprocess.TimeoutExpired as exc:
            raise PackageError(
                f"{name} exceeded its declared sandbox timeout "
                f"({timeout:g}s) and was killed") from exc
        return {"name": name, "returncode": proc.returncode,
                "stdout": proc.stdout, "stderr": proc.stderr,
                "sandbox": sandbox, "warnings": warnings}


# --------------------------------------------------------------------------
# CLI
# --------------------------------------------------------------------------

def _print(payload: Any, as_json: bool, human: str) -> None:
    print(json.dumps(payload, indent=2, sort_keys=True) if as_json else human)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="package_manager.py",
        description="OpenToonz Next package manager (Python/FX/palette packages)")
    parser.add_argument("--home", help="registry home "
                        "(default: $OPENTOONZ_NEXT_HOME or ~/.local/share/opentoonz-next)")
    parser.add_argument("--json", action="store_true", help="machine-readable output")
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("install", help="install a package dir or .zip")
    p.add_argument("source")
    p.add_argument("--enable", action="store_true", help="enable after install")

    sub.add_parser("list", help="list installed packages")

    for verb, helptext in (("info", "show package details"),
                           ("enable", "enable a package"),
                           ("disable", "disable a package"),
                           ("remove", "remove a package")):
        p = sub.add_parser(verb, help=helptext)
        p.add_argument("name")

    p = sub.add_parser("validate", help="validate a package without installing")
    p.add_argument("source")

    p = sub.add_parser("run", help="run entry point under its declared sandbox")
    p.add_argument("name")
    p.add_argument("args", nargs=argparse.REMAINDER,
                   help="arguments after -- are passed to the plugin")
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    registry = Registry(args.home)
    try:
        if args.command == "install":
            record = registry.install(args.source, enable=args.enable)
            _print(record, args.json,
                   f"installed {record['name']} {record['version']} "
                   f"({'enabled' if record['enabled'] else 'disabled'})")
        elif args.command == "list":
            records = registry.list()
            human = "\n".join(
                f"{r['name']:<24} {r['version']:<10} {r['type']:<8} "
                f"{'enabled' if r['enabled'] else 'disabled'}"
                for r in records) or "(no packages installed)"
            _print(records, args.json, human)
        elif args.command == "info":
            info = registry.info(args.name)
            human = (
                f"{info['name']} {info['version']} ({info['type']})\n"
                f"  description: {info['description'] or '-'}\n"
                f"  author:      {info['author'] or '-'}\n"
                f"  entry:       {info['entry'] or '-'}\n"
                f"  enabled:     {info['enabled']}\n"
                f"  permissions: {', '.join(info['permissions']) or '(none)'}\n"
                f"  sandbox:     timeout={info['sandbox']['timeout_seconds']:g}s "
                f"network={info['sandbox']['network']}\n"
                f"  path:        {info['path']}\n"
                f"  integrity:   {'OK' if info['integrity_ok'] else 'FAILED: ' + '; '.join(info['integrity_problems'])}"
            )
            _print(info, args.json, human)
        elif args.command in ("enable", "disable"):
            record = registry.set_enabled(args.name, args.command == "enable")
            _print(record, args.json,
                   f"{record['name']} {'enabled' if record['enabled'] else 'disabled'}")
        elif args.command == "remove":
            registry.remove(args.name)
            _print({"removed": args.name}, args.json, f"removed {args.name}")
        elif args.command == "validate":
            pkg = open_package(args.source)
            try:
                manifest = pkg.manifest
                _print({"valid": True, "manifest": manifest}, args.json,
                       f"valid: {manifest['name']} {manifest['version']} "
                       f"({manifest['type']}, api {manifest['api_version']})")
            finally:
                pkg.cleanup()
        elif args.command == "run":
            extra = args.args[1:] if args.args[:1] == ["--"] else args.args
            result = registry.run(args.name, extra)
            for warning in result["warnings"]:
                print(f"warning: {warning}", file=sys.stderr)
            if args.json:
                print(json.dumps(result, indent=2, sort_keys=True))
            else:
                sys.stdout.write(result["stdout"])
                sys.stderr.write(result["stderr"])
            return int(result["returncode"])
    except PackageError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
