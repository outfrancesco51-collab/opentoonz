"""FX presets must reference real shaders and only declared uniforms."""

import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SHADERS = ROOT / "fx" / "shaders"
PRESETS = ROOT / "fx" / "presets"

EXPECTED_SHADERS = {
    "cel_35mm_1990.frag", "film_grain.frag", "halation.frag",
    "gate_weave_flicker.frag", "vignette_chromatic.frag", "cel_shadow.frag",
    "broadcast_ntsc.frag", "broadcast_pal.frag", "rotoscope.frag",
}
EXPECTED_PRESETS = {
    "cel_camera_1990.json", "broadcast_ntsc_1990.json",
    "broadcast_pal_1990.json", "rotoscope.json",
}
# Host-provided uniforms: presets must not try to set these.
HOST_UNIFORMS = {"u_texture", "u_resolution", "u_time", "u_frame"}


def declared_uniforms(shader_path: Path) -> set[str]:
    text = shader_path.read_text(encoding="utf-8")
    return set(re.findall(r"uniform\s+\w+\s+(\w+)\s*;", text))


class ShaderTests(unittest.TestCase):
    def test_all_expected_shaders_exist_with_host_contract(self):
        self.assertEqual({p.name for p in SHADERS.glob("*.frag")},
                         EXPECTED_SHADERS)
        for shader in SHADERS.glob("*.frag"):
            text = shader.read_text(encoding="utf-8")
            self.assertTrue(text.startswith("#version 330"), shader.name)
            self.assertIn("uniform sampler2D u_texture;", text, shader.name)
            self.assertIn("in vec2 v_uv;", text, shader.name)
            self.assertIn("out vec4 frag_color;", text, shader.name)
            self.assertEqual(text.count("{"), text.count("}"), shader.name)


class PresetTests(unittest.TestCase):
    def test_presets_reference_real_shaders_and_declared_uniforms(self):
        self.assertEqual({p.name for p in PRESETS.glob("*.json")},
                         EXPECTED_PRESETS)
        for preset_path in PRESETS.glob("*.json"):
            preset = json.loads(preset_path.read_text(encoding="utf-8"))
            self.assertEqual(preset["name"], preset_path.stem)
            self.assertTrue(preset["passes"], preset_path.name)
            for fx_pass in preset["passes"]:
                shader = ROOT / fx_pass["shader"]
                self.assertTrue(shader.is_file(),
                                f"{preset_path.name}: {fx_pass['shader']}")
                declared = declared_uniforms(shader)
                for uniform, value in fx_pass["uniforms"].items():
                    self.assertIn(uniform, declared,
                                  f"{preset_path.name}: {uniform} not in "
                                  f"{shader.name}")
                    self.assertNotIn(uniform, HOST_UNIFORMS)
                    self.assertIsInstance(value, (int, float))
                # Every tunable (non-host) uniform gets a preset value, so
                # a preset fully determines the look.
                self.assertEqual(set(fx_pass["uniforms"]),
                                 declared - HOST_UNIFORMS,
                                 f"{preset_path.name} vs {shader.name}")


if __name__ == "__main__":
    unittest.main()
