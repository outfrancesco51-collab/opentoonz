#!/usr/bin/env python3
"""Extract frames from a video with ffmpeg, for rotoscoping reference.

    extract_frames.py INPUT.mp4 --out frames/ [--fps 12] [--start 00:00:05]
                      [--end 00:00:20] [--format png|jpg] [--scale 1280:-2]
                      [--dry-run] [--ffmpeg PATH]

Frames land as ``frame_000001.png`` ... in the output directory, which is
created if needed.  ``--dry-run`` prints the exact ffmpeg command (shell
quoted) and touches nothing -- it does not even require ffmpeg to exist.
The command builder is pure (``build_command``) so tests can assert on it
with a mocked runner; ``run_extraction`` takes an injectable ``runner``.

Standard library only.  ffmpeg itself is an external dependency, checked at
run time with a clear error if missing.
"""

from __future__ import annotations

import argparse
import re
import shlex
import shutil
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Callable

_TIME_RE = re.compile(r"^(\d+(\.\d+)?|\d{1,2}:\d{2}(:\d{2}(\.\d+)?)?)$")
_SCALE_RE = re.compile(r"^-?\d+:-?\d+$")
_FORMATS = ("png", "jpg")


@dataclass(frozen=True)
class ExtractOptions:
    input: str
    out_dir: str
    fps: float | None = None        # None = keep the source frame rate
    start: str | None = None        # seconds or HH:MM:SS[.mmm]
    end: str | None = None
    image_format: str = "png"
    scale: str | None = None        # ffmpeg scale expr, e.g. "1280:-2"
    quality: int = 2                # jpg only: ffmpeg -q:v (2 best .. 31)
    overwrite: bool = False
    ffmpeg: str = "ffmpeg"

    def validate(self) -> None:
        if self.fps is not None and not (0 < self.fps <= 240):
            raise ValueError(f"fps must be in (0, 240], got {self.fps}")
        for label, value in (("start", self.start), ("end", self.end)):
            if value is not None and not _TIME_RE.match(value):
                raise ValueError(
                    f"{label} must be seconds or HH:MM:SS, got {value!r}")
        if self.image_format not in _FORMATS:
            raise ValueError(f"format must be one of {_FORMATS}")
        if self.scale is not None and not _SCALE_RE.match(self.scale):
            raise ValueError(f"scale must look like 1280:-2, got {self.scale!r}")
        if not (2 <= self.quality <= 31):
            raise ValueError("quality (-q:v) must be in [2, 31]")


def frame_pattern(out_dir: str, image_format: str) -> str:
    return str(Path(out_dir) / f"frame_%06d.{image_format}")


def build_command(options: ExtractOptions) -> list[str]:
    """The exact ffmpeg argv for these options. Pure; no I/O."""
    options.validate()
    command = [options.ffmpeg, "-hide_banner", "-loglevel", "error"]
    command.append("-y" if options.overwrite else "-n")
    if options.start is not None:
        command += ["-ss", options.start]  # input seek: fast, keyframe-accurate
    command += ["-i", options.input]
    if options.end is not None:
        command += ["-to", options.end]
    filters: list[str] = []
    if options.fps is not None:
        filters.append(f"fps={options.fps:g}")
    if options.scale is not None:
        filters.append(f"scale={options.scale}")
    if filters:
        command += ["-vf", ",".join(filters)]
    if options.image_format == "jpg":
        command += ["-q:v", str(options.quality)]
    command.append(frame_pattern(options.out_dir, options.image_format))
    return command


def run_extraction(options: ExtractOptions, dry_run: bool = False,
                   runner: Callable[..., subprocess.CompletedProcess] | None = None
                   ) -> dict:
    """Run (or, with dry_run, only describe) the extraction.

    Returns {"command": [...], "dry_run": bool, "returncode": int|None,
    "frames": [paths...]}.  ``runner`` defaults to subprocess.run and is
    injectable so tests never need a real ffmpeg or video file.
    """
    command = build_command(options)
    if dry_run:
        return {"command": command, "dry_run": True,
                "returncode": None, "frames": []}
    if runner is None:
        if shutil.which(options.ffmpeg) is None and not Path(options.ffmpeg).is_file():
            raise RuntimeError(
                f"ffmpeg not found ({options.ffmpeg!r}); install ffmpeg or "
                "pass --ffmpeg /path/to/ffmpeg")
        if not Path(options.input).is_file():
            raise RuntimeError(f"input video not found: {options.input}")
        runner = subprocess.run
    Path(options.out_dir).mkdir(parents=True, exist_ok=True)
    proc = runner(command, capture_output=True, text=True)
    if proc.returncode != 0:
        raise RuntimeError(
            f"ffmpeg failed (exit {proc.returncode}): "
            f"{(proc.stderr or '').strip()[:500]}")
    frames = sorted(str(p) for p in Path(options.out_dir).glob(
        f"frame_*.{options.image_format}"))
    return {"command": command, "dry_run": False,
            "returncode": proc.returncode, "frames": frames}


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="extract_frames.py",
        description="Extract video frames with ffmpeg (rotoscoping reference)")
    parser.add_argument("input", help="input video file")
    parser.add_argument("--out", required=True, help="output directory")
    parser.add_argument("--fps", type=float,
                        help="frames per second to extract (default: source rate)")
    parser.add_argument("--start", help="start time (seconds or HH:MM:SS)")
    parser.add_argument("--end", help="end time (seconds or HH:MM:SS)")
    parser.add_argument("--format", choices=_FORMATS, default="png")
    parser.add_argument("--scale", help="ffmpeg scale, e.g. 1280:-2")
    parser.add_argument("--quality", type=int, default=2,
                        help="jpg quality -q:v, 2 (best) .. 31")
    parser.add_argument("--overwrite", action="store_true")
    parser.add_argument("--ffmpeg", default="ffmpeg", help="ffmpeg executable")
    parser.add_argument("--dry-run", action="store_true",
                        help="print the ffmpeg command and exit")
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    options = ExtractOptions(
        input=args.input, out_dir=args.out, fps=args.fps, start=args.start,
        end=args.end, image_format=args.format, scale=args.scale,
        quality=args.quality, overwrite=args.overwrite, ffmpeg=args.ffmpeg)
    try:
        result = run_extraction(options, dry_run=args.dry_run)
    except (ValueError, RuntimeError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    if result["dry_run"]:
        print(shlex.join(result["command"]))
    else:
        print(f"extracted {len(result['frames'])} frame(s) to {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
