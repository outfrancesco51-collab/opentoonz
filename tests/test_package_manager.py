"""Tests for tools/package_manager.py + tools/plugin_api.py.

Run from the repo root:  python3 -m unittest discover -s tests -v
Standard library only; every test uses a throwaway registry home.
"""

import json
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import package_manager as pm  # noqa: E402
import plugin_api  # noqa: E402

HELLO_FX = ROOT / "plugins" / "python" / "hello_fx"


def make_package(base: Path, name="demo_pkg", version="1.0.0",
                 entry_body="print('demo ran')\n", **manifest_overrides) -> Path:
    pkg = base / name
    pkg.mkdir(parents=True)
    manifest = {"name": name, "version": version, "type": "python",
                "api_version": plugin_api.API_VERSION, "entry": "plugin.py",
                "description": "test package", "author": "tests",
                "sandbox": {"timeout_seconds": 5, "network": False}}
    manifest.update(manifest_overrides)
    (pkg / "manifest.json").write_text(json.dumps(manifest), encoding="utf-8")
    (pkg / "plugin.py").write_text(entry_body, encoding="utf-8")
    return pkg


class ManifestValidationTests(unittest.TestCase):
    def base(self):
        return {"name": "demo", "version": "1.0.0", "type": "python",
                "api_version": plugin_api.API_VERSION, "entry": "plugin.py"}

    def test_valid_manifest(self):
        self.assertEqual(pm.validate_manifest(self.base())["name"], "demo")

    def test_schema_is_well_formed(self):
        schema = pm.MANIFEST_SCHEMA
        self.assertEqual(set(schema["required"]),
                         {"name", "version", "type", "api_version"})
        self.assertFalse(schema["additionalProperties"])

    def test_rejects_bad_name_version_type(self):
        for field_name, value in (("name", "Bad Name!"),
                                  ("version", "1.0"),
                                  ("type", "executable")):
            manifest = self.base()
            manifest[field_name] = value
            with self.assertRaises(pm.PackageError, msg=field_name):
                pm.validate_manifest(manifest)

    def test_rejects_unknown_field_and_missing_required(self):
        manifest = self.base()
        manifest["surprise"] = True
        with self.assertRaises(pm.PackageError):
            pm.validate_manifest(manifest)
        del manifest["surprise"], manifest["version"]
        with self.assertRaises(pm.PackageError):
            pm.validate_manifest(manifest)

    def test_rejects_incompatible_api_major(self):
        manifest = self.base()
        manifest["api_version"] = "99.0"
        with self.assertRaises(pm.PackageError):
            pm.validate_manifest(manifest)

    def test_entry_must_stay_inside_package(self):
        for entry in ("../evil.py", "/abs/evil.py", "plugin.txt"):
            manifest = self.base()
            manifest["entry"] = entry
            with self.assertRaises(pm.PackageError, msg=entry):
                pm.validate_manifest(manifest)

    def test_sandbox_declaration_rules(self):
        manifest = self.base()
        manifest["sandbox"] = {"timeout_seconds": 0}
        with self.assertRaises(pm.PackageError):
            pm.validate_manifest(manifest)
        manifest["sandbox"] = {"network": True}  # needs permission declared
        with self.assertRaises(pm.PackageError):
            pm.validate_manifest(manifest)
        manifest["permissions"] = ["network"]
        pm.validate_manifest(manifest)  # now consistent
        self.assertEqual(pm.sandbox_declaration(manifest),
                         {"timeout_seconds": 30.0, "network": True})
        self.assertEqual(pm.sandbox_declaration(self.base()),
                         {"timeout_seconds": 30.0, "network": False})

    def test_checksum_format_validated(self):
        manifest = self.base()
        manifest["checksums"] = {"plugin.py": "not-a-digest"}
        with self.assertRaises(pm.PackageError):
            pm.validate_manifest(manifest)


class RegistryTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = Path(self.tmp.name)
        self.registry = pm.Registry(self.base / "home")

    def test_install_list_enable_disable_info_remove(self):
        pkg = make_package(self.base / "src")
        record = self.registry.install(pkg)
        self.assertFalse(record["enabled"])
        self.assertEqual([r["name"] for r in self.registry.list()],
                         ["demo_pkg"])
        self.assertTrue(self.registry.set_enabled("demo_pkg", True)["enabled"])
        info = self.registry.info("demo_pkg")
        self.assertTrue(info["integrity_ok"], info["integrity_problems"])
        self.assertEqual(info["sandbox"],
                         {"timeout_seconds": 5.0, "network": False})
        self.assertIn("plugin.py", info["checksums"])
        self.assertFalse(
            self.registry.set_enabled("demo_pkg", False)["enabled"])
        self.registry.remove("demo_pkg")
        self.assertEqual(self.registry.list(), [])
        with self.assertRaises(pm.PackageError):
            self.registry.info("demo_pkg")

    def test_reinstall_same_version_refused_upgrade_replaces(self):
        self.registry.install(make_package(self.base / "a"), enable=True)
        with self.assertRaises(pm.PackageError):
            self.registry.install(make_package(self.base / "b"))
        record = self.registry.install(
            make_package(self.base / "c", version="1.1.0"))
        self.assertEqual(record["version"], "1.1.0")
        self.assertTrue(record["enabled"])  # enabled state survives upgrade
        self.assertFalse(
            (self.registry.packages_dir / "demo_pkg" / "1.0.0").exists())

    def test_tampered_installed_file_breaks_integrity(self):
        self.registry.install(make_package(self.base / "src"))
        target = self.registry.package_root("demo_pkg") / "plugin.py"
        target.write_text("print('tampered')\n", encoding="utf-8")
        info = self.registry.info("demo_pkg")
        self.assertFalse(info["integrity_ok"])
        self.assertIn("checksum mismatch: plugin.py",
                      info["integrity_problems"])

    def test_declared_checksums_verified_at_install(self):
        pkg = make_package(self.base / "src")
        manifest = json.loads((pkg / "manifest.json").read_text())
        manifest["checksums"] = {"plugin.py": "0" * 64}
        (pkg / "manifest.json").write_text(json.dumps(manifest))
        with self.assertRaises(pm.PackageError):
            self.registry.install(pkg)

    def test_install_from_zip_and_zip_slip_refused(self):
        pkg = make_package(self.base / "src")
        archive = self.base / "demo_pkg.zip"
        with zipfile.ZipFile(archive, "w") as zf:
            zf.write(pkg / "manifest.json", "demo_pkg/manifest.json")
            zf.write(pkg / "plugin.py", "demo_pkg/plugin.py")
        self.assertEqual(self.registry.install(archive)["name"], "demo_pkg")

        evil = self.base / "evil.zip"
        with zipfile.ZipFile(evil, "w") as zf:
            zf.writestr("../escape.txt", "boom")
            zf.writestr("manifest.json", "{}")
        with self.assertRaises(pm.PackageError):
            pm.open_package(evil)
        self.assertFalse((self.base / "escape.txt").exists())

    def test_missing_manifest_and_missing_entry(self):
        empty = self.base / "empty"
        empty.mkdir()
        with self.assertRaises(pm.PackageError):
            pm.open_package(empty)
        pkg = make_package(self.base / "src", entry="nope.py")
        with self.assertRaises(pm.PackageError):
            pm.open_package(pkg)


class SandboxRunTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = Path(self.tmp.name)
        self.registry = pm.Registry(self.base / "home")

    def test_run_executes_entry_and_reports_sandbox(self):
        self.registry.install(make_package(self.base / "src"))
        result = self.registry.run("demo_pkg")
        self.assertEqual(result["returncode"], 0)
        self.assertIn("demo ran", result["stdout"])
        self.assertEqual(result["sandbox"]["network"], False)
        # network=false: either unshare enforced it (no warning) or the
        # limitation is stated explicitly -- never silently claimed.
        if result["warnings"]:
            self.assertIn("NOT enforced", result["warnings"][0])

    def test_run_timeout_is_enforced(self):
        pkg = make_package(self.base / "src",
                           entry_body="import time; time.sleep(30)\n",
                           sandbox={"timeout_seconds": 0.5, "network": False})
        self.registry.install(pkg)
        with self.assertRaises(pm.PackageError) as ctx:
            self.registry.run("demo_pkg")
        self.assertIn("timeout", str(ctx.exception))

    def test_environment_is_scrubbed(self):
        body = ("import os; print(os.environ.get('OPENTOONZ_NEXT_PACKAGE'));"
                " print(os.environ.get('OPENTOONZ_NEXT_SANDBOX_NETWORK'));"
                " print('SECRET_SHOULD_NOT_LEAK' in os.environ)\n")
        self.registry.install(make_package(self.base / "src", entry_body=body))
        import os
        os.environ["SECRET_SHOULD_NOT_LEAK"] = "x"
        try:
            result = self.registry.run("demo_pkg")
        finally:
            del os.environ["SECRET_SHOULD_NOT_LEAK"]
        self.assertIn("demo_pkg\n0\nFalse", result["stdout"])


class PluginApiTests(unittest.TestCase):
    def test_register_action_fx_palette_and_invoke(self):
        registry = plugin_api.Registry()
        ctx = plugin_api.PluginContext(registry, "demo",
                                       package_root=HELLO_FX)

        @ctx.register_action("demo.hi", label="Hi")
        def hi(name="x"):
            return f"hi {name}"

        fx = ctx.register_fx("demo.shadow", shader="shaders/cel_shadow.frag",
                             uniforms={"u_shadow_strength": 0.3})
        palette = ctx.register_palette("demo.pal", colors=["#FF0000", "#00ff00"])
        self.assertEqual(registry.invoke_action("demo.hi", "francy"),
                         "hi francy")
        self.assertEqual(fx.uniforms["u_shadow_strength"], 0.3)
        self.assertEqual(palette.colors, ("#ff0000", "#00ff00"))
        self.assertEqual(registry.unregister_plugin("demo"), 3)
        self.assertEqual(registry.summary(),
                         {"actions": [], "fx": [], "palettes": []})

    def test_duplicates_and_bad_registrations_refused(self):
        registry = plugin_api.Registry()
        ctx = plugin_api.PluginContext(registry, "demo",
                                       package_root=HELLO_FX)
        ctx.register_palette("demo.pal", colors=["#000000"])
        with self.assertRaises(plugin_api.PluginError):
            ctx.register_palette("demo.pal", colors=["#ffffff"])
        with self.assertRaises(plugin_api.PluginError):
            ctx.register_palette("demo.bad", colors=["red"])
        with self.assertRaises(plugin_api.PluginError):
            ctx.register_fx("demo.esc", shader="../outside.frag")
        with self.assertRaises(plugin_api.PluginError):
            ctx.register_fx("demo.missing", shader="shaders/nope.frag")
        with self.assertRaises(plugin_api.PluginError):
            ctx.register_action("Bad Id!")


class HelloFxExampleTests(unittest.TestCase):
    def test_example_package_validates_installs_and_runs(self):
        pkg = pm.open_package(HELLO_FX)  # also verifies declared checksums
        self.assertEqual(pkg.manifest["name"], "hello_fx")
        with tempfile.TemporaryDirectory() as tmp:
            registry = pm.Registry(Path(tmp) / "home")
            registry.install(HELLO_FX, enable=True)
            result = registry.run("hello_fx")
            self.assertEqual(result["returncode"], 0, result["stderr"])
            self.assertIn("hello_fx.cel_shadow", result["stdout"])
            self.assertTrue(registry.info("hello_fx")["integrity_ok"])

    def test_example_registers_through_plugin_api(self):
        sys.path.insert(0, str(HELLO_FX))
        try:
            import plugin as hello_plugin
        finally:
            sys.path.remove(str(HELLO_FX))
        registry = plugin_api.Registry()
        hello_plugin.register(plugin_api.PluginContext(
            registry, "hello_fx", package_root=HELLO_FX))
        self.assertEqual(registry.summary(), {
            "actions": ["hello_fx.say_hello"],
            "fx": ["hello_fx.cel_shadow"],
            "palettes": ["hello_fx.cel_1990"],
        })


class CliTests(unittest.TestCase):
    def test_cli_round_trip(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = str(Path(tmp) / "home")
            self.assertEqual(pm.main(["--home", home, "validate",
                                      str(HELLO_FX)]), 0)
            self.assertEqual(pm.main(["--home", home, "install",
                                      str(HELLO_FX), "--enable"]), 0)
            self.assertEqual(pm.main(["--home", home, "--json", "list"]), 0)
            self.assertEqual(pm.main(["--home", home, "info", "hello_fx"]), 0)
            self.assertEqual(pm.main(["--home", home, "disable",
                                      "hello_fx"]), 0)
            self.assertEqual(pm.main(["--home", home, "run", "hello_fx"]), 0)
            self.assertEqual(pm.main(["--home", home, "remove",
                                      "hello_fx"]), 0)
            self.assertEqual(pm.main(["--home", home, "info", "hello_fx"]), 1)


if __name__ == "__main__":
    unittest.main()
