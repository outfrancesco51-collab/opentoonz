"""Tests for tools/extract_frames.py -- mock runner + dry-run, no ffmpeg."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import extract_frames as ef  # noqa: E402


class BuildCommandTests(unittest.TestCase):
    def test_defaults_keep_source_fps_png_pattern(self):
        cmd = ef.build_command(ef.ExtractOptions("in.mp4", "frames"))
        self.assertEqual(cmd[:2], ["ffmpeg", "-hide_banner"])
        self.assertIn("-n", cmd)  # no overwrite by default
        self.assertNotIn("-vf", cmd)
        self.assertTrue(cmd[-1].endswith("frame_%06d.png"))

    def test_fps_scale_window_and_jpg_quality(self):
        cmd = ef.build_command(ef.ExtractOptions(
            "in.mp4", "frames", fps=12, start="00:00:05", end="00:00:20",
            image_format="jpg", scale="1280:-2", quality=3, overwrite=True))
        self.assertIn("-y", cmd)
        self.assertLess(cmd.index("-ss"), cmd.index("-i"))  # input seek
        self.assertEqual(cmd[cmd.index("-vf") + 1], "fps=12,scale=1280:-2")
        self.assertEqual(cmd[cmd.index("-q:v") + 1], "3")
        self.assertTrue(cmd[-1].endswith("frame_%06d.jpg"))

    def test_invalid_options_rejected(self):
        for kwargs in ({"fps": 0}, {"fps": 1000}, {"start": "soon"},
                       {"image_format": "bmp"}, {"scale": "big"},
                       {"quality": 99}):
            with self.assertRaises(ValueError, msg=str(kwargs)):
                ef.build_command(ef.ExtractOptions("in.mp4", "f", **kwargs))


class RunTests(unittest.TestCase):
    def test_dry_run_touches_nothing_and_needs_no_ffmpeg(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "frames"
            result = ef.run_extraction(
                ef.ExtractOptions("missing.mp4", str(out), fps=12,
                                  ffmpeg="definitely-not-ffmpeg"),
                dry_run=True)
            self.assertTrue(result["dry_run"])
            self.assertIsNone(result["returncode"])
            self.assertFalse(out.exists())

    def test_mock_runner_success_lists_frames(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "frames"

            def fake_runner(command, capture_output, text):
                out.mkdir(parents=True, exist_ok=True)
                (out / "frame_000001.png").write_bytes(b"png")
                (out / "frame_000002.png").write_bytes(b"png")
                return subprocess.CompletedProcess(command, 0, "", "")

            result = ef.run_extraction(
                ef.ExtractOptions("in.mp4", str(out)), runner=fake_runner)
            self.assertEqual(result["returncode"], 0)
            self.assertEqual(len(result["frames"]), 2)

    def test_mock_runner_failure_raises_with_stderr(self):
        with tempfile.TemporaryDirectory() as tmp:
            def fake_runner(command, capture_output, text):
                return subprocess.CompletedProcess(
                    command, 1, "", "Invalid data found")

            with self.assertRaises(RuntimeError) as ctx:
                ef.run_extraction(
                    ef.ExtractOptions("in.mp4", str(Path(tmp) / "f")),
                    runner=fake_runner)
            self.assertIn("Invalid data", str(ctx.exception))

    def test_cli_dry_run_prints_command(self):
        with mock.patch("sys.stdout") as stdout:
            code = ef.main(["in.mp4", "--out", "frames", "--fps", "12",
                            "--dry-run"])
        self.assertEqual(code, 0)
        printed = "".join(call.args[0] for call in stdout.write.call_args_list)
        self.assertIn("fps=12", printed)
        self.assertIn("frame_%06d.png", printed)


if __name__ == "__main__":
    unittest.main()
