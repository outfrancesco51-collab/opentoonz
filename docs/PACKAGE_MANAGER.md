# Package Manager — Python / FX / palette packages

Krita-style packages for OpenToonz Next: a folder (or `.zip`) with a
`manifest.json`, installed into a local registry, enabled/disabled
explicitly. Standard library only; no network access is needed or used.

```
python3 tools/package_manager.py validate plugins/python/hello_fx
python3 tools/package_manager.py install  plugins/python/hello_fx --enable
python3 tools/package_manager.py list
python3 tools/package_manager.py info     hello_fx
python3 tools/package_manager.py run      hello_fx
python3 tools/package_manager.py disable  hello_fx
python3 tools/package_manager.py remove   hello_fx
```

Global flags: `--home DIR` (registry location; default
`$OPENTOONZ_NEXT_HOME` or `~/.local/share/opentoonz-next`) and `--json`
for machine-readable output on every command.

## Registry layout

```
<home>/registry.json                    index: version, enabled, checksums, manifest
<home>/packages/<name>/<version>/...    installed files, exactly as packaged
```

One installed version per package: installing a newer version replaces the
old one and keeps the enabled state; reinstalling the same version is
refused (remove first) so an install is never a silent overwrite.

## Manifest

`manifest.json` at the package root. The authoritative schema is
`MANIFEST_SCHEMA` in `tools/package_manager.py` (JSON Schema draft 2020-12,
usable in editors/CI); the built-in validator enforces the same rules with
no third-party dependency.

| Field | Required | Meaning |
|---|---|---|
| `name` | yes | `^[a-z0-9][a-z0-9_-]*$`, unique in the registry |
| `version` | yes | `X.Y.Z` (optional `-pre`/`+build` suffix) |
| `type` | yes | `python`, `fx`, `palette` or `mixed` |
| `api_version` | yes | `X.Y`; major must match the host API (`tools/plugin_api.py: API_VERSION`) |
| `entry` | python/mixed | package-relative `.py` entry point |
| `description`, `author`, `license`, `homepage` | no | display metadata |
| `permissions` | no | subset of `filesystem-read`, `filesystem-write`, `network`, `subprocess` — declared intent, shown by `info` |
| `dependencies` | no | names of other packages (recorded, not auto-installed) |
| `sandbox` | no | `{"timeout_seconds": 10, "network": false}` — see below |
| `checksums` | no | package-relative path → SHA-256 hex; verified at install |

Unknown fields are rejected, `entry`/checksum paths may not escape the
package, and `.zip` extraction is zip-slip guarded. A single wrapping
folder inside the zip is allowed.

### Checksums

If the manifest declares `checksums`, every listed file is verified before
install; a mismatch aborts the install. Whether declared or not, the
registry records SHA-256 for **all** installed files, and `info`
re-verifies them (`integrity: OK/FAILED`), so tampering with installed
files is detected. Checksums prove integrity against the manifest, not
authorship — there is no signing yet (see Limits).

## Plugin API (`tools/plugin_api.py`)

An enabled Python package exposes `register(ctx)` in its entry module and
declares contributions through the context:

```python
def register(ctx):
    @ctx.register_action("mypkg.do_thing", label="Do thing")
    def do_thing():
        ...

    ctx.register_fx("mypkg.my_fx", shader="shaders/my_fx.frag",
                    uniforms={"u_strength": 0.5})
    ctx.register_palette("mypkg.colors", colors=["#1a1a2e", "#e8e3d3"])
```

Ids are namespaced (`mypkg.…`), duplicates across plugins are refused,
FX shader paths must stay inside the package and exist, palette colors
must be `#RRGGBB[AA]`. `Registry` holds everything registered;
`unregister_plugin(name)` drops one plugin's contributions (disable
without restart). Full working example: `plugins/python/hello_fx/`.

## Sandbox and trust model — read this

Two execution paths, with different trust:

1. **Host loading** (`register(ctx)` via `plugin_api`) runs plugin code
   **in the host process**, like Krita/Blender Python plugins. Only
   enable packages you trust.
2. **`package_manager.py run <name>`** executes the entry point in a
   subprocess under the manifest's *declared* sandbox:
   - `timeout_seconds` (default 30, max 600) is **enforced**: the process
     is killed when it expires.
   - The environment is scrubbed (no inherited variables/secrets),
     bytecode writing is off, cwd is the package directory.
   - `network: false` (the default) is enforced with `unshare --net`
     **when the OS permits unprivileged namespaces**; the manager probes
     first and, if isolation is unavailable, prints an explicit warning
     that network isolation is *not* enforced instead of claiming it.
   - `sandbox.network: true` additionally requires declaring the
     `network` permission, so intent is visible in `info`.

This is a declared, best-effort sandbox — **not a security boundary**
against hostile code (no filesystem confinement, no seccomp, no resource
limits beyond the timeout). Never run or enable a package you do not
trust; use `validate`/`info` to inspect first.

## Limits / not yet

- No remote repository, download, update check or signature verification.
- `dependencies` are recorded, not resolved or auto-installed.
- Permissions are declared and displayed, not OS-enforced (beyond the
  `run` sandbox above).
- Host integration (loading enabled packages at OpenToonz startup, wiring
  actions/FX/palettes into the UI) is not part of this wave: the registry,
  API and example are ready for it, the C++ side does not call them yet.
- Windows/macOS: `unshare` is Linux-only, so `network: false` there is a
  declaration plus warning, as documented above.

Tests: `python3 -m unittest discover -s tests -v`
(`tests/test_package_manager.py`).
