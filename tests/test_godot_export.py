import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))
from godot_export import export_scene  # noqa: E402

SCENE = """<?xml version="1.0"?>
<tnz><scene><properties><fps>24</fps></properties>
<xsheet><columns>
<levelColumn><status>0</status><cells>
<cell>0 12 <level name="bg"/> 1 0</cell>
</cells></levelColumn>
<levelColumn><status>0</status><cells>
<cell>0 2 <level name="a"/> 1 1</cell>
<cell>12 12 <level name="a"/> 3 0</cell>
</cells></levelColumn>
<soundColumn><status>0</status></soundColumn>
</columns></xsheet></scene></tnz>
"""


class GodotExportTest(unittest.TestCase):
    def test_export(self):
        with tempfile.NamedTemporaryFile(
                "w", suffix=".tnz", delete=False) as fh:
            fh.write(SCENE)
            path = fh.name
        try:
            data = export_scene(path)
        finally:
            os.unlink(path)
        self.assertEqual(data["schemaVersion"], 1)
        self.assertEqual(data["fps"], 24.0)
        self.assertEqual(data["frameCount"], 24)
        self.assertEqual(data["columns"][0]["cells"],
                         [{"start": 0, "length": 12, "label": "bg_1"}])
        self.assertEqual(
            data["columns"][1]["cells"],
            [{"start": 0, "length": 1, "label": "a_1"},
             {"start": 1, "length": 1, "label": "a_2"},
             {"start": 12, "length": 12, "label": "a_3"}])
        self.assertEqual(data["columns"][2]["type"], "sound")
        json.dumps(data)  # serializable


if __name__ == "__main__":
    unittest.main()
