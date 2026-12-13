"""Replay a fixed route in real time. Run this separately from the other tests."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from iskra_pipe_passage import FIRST_TRAIL


def measure(exe, directory, size, route, frames):
    width, height = size
    settings = directory / "display.ini"
    settings.write_text(f"width={width}\nheight={height}\nscreen_mode=0\nscaling=2\n"
                        "filter=1\nvsync=0\nsmart_enemies=0\n", encoding="ascii")
    report = directory / "profile.json"
    script = directory / "route.txt"
    script.write_text(route, encoding="ascii")
    subprocess.run([str(exe), "--smoke", "--frames", str(frames), "--level", "1-1",
                    "--settings-file", str(settings), "--game-save-file", str(directory / "unused.dat"),
                    "--input-script", str(script), "--report", str(report)],
                   cwd=exe.parent, check=True, timeout=100, capture_output=True)
    stats = json.loads(report.read_text(encoding="utf-8-sig"))
    assert stats["render_frames"] == frames == stats["core_ticks"]
    assert stats["max_camera_x"] > 128 and not stats["actual_vsync"]
    assert (stats["render_width"], stats["render_height"]) == size
    metrics = {k: stats[k] for k in (
        "render_frames", "core_ticks", "frame_work_samples", "elapsed_ms",
        "frame_work_ms_mean", "frame_work_ms_p95", "frame_work_ms_max",
        "presentation_interval_ms_p95", "presentation_interval_ms_max",
        "simulation_debt_dropped_ticks", "texture_uploads", "max_camera_x",
        "audio_initialized", "audio_overrun_events", "world_scene_type")}
    metrics["fps"] = round(1000 * frames / stats["elapsed_ms"], 2)
    return metrics, [stats[k] for k in ("ram_hash", "ppu_hash", "pixel_hash")]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--baseline", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    runs = [("current", args.executable.resolve())]
    if args.baseline:
        runs.insert(0, ("previous", args.baseline.resolve()))
    results = {}
    with TemporaryDirectory() as temp:
        for size in ((1920, 1080), (2560, 1080)):
            name = "%dx%d" % size
            results[name] = {}
            reference = None
            for label, exe in runs:
                metrics, hashes = measure(exe, Path(temp), size, FIRST_TRAIL, 1100)
                if reference is not None:
                    assert reference == hashes, f"Native simulation changed at {name}"
                reference = hashes
                results[name][label] = metrics
                print(name, label, metrics, flush=True)
    if args.output:
        args.output.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
