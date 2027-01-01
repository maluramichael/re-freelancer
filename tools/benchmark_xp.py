"""Run the five Freelancer workloads on an idle XP desktop and retain every sample."""

import argparse
import csv
import hashlib
import json
import math
import re
import statistics
import subprocess
import sys
import uuid
from collections import defaultdict
from pathlib import Path, PureWindowsPath

SCENES = {"city": 360, "bar": 360, "m01a": 720, "flight": 360, "fight": 360}
RESOLUTIONS = ("800x600", "1024x768")
FRAME_COLUMNS = ("total_ms", "simulation_ms", "build_ms", "submit_ms", "present_ms")
REPEATS = 3
TRIAL_TIMEOUT = 180


def windows_path(value):
    path = PureWindowsPath(value)
    if not path.is_absolute() or not re.fullmatch(r"[A-Za-z]:[\\/][A-Za-z0-9_ .\\/()\-]+", value):
        raise argparse.ArgumentTypeError("use an absolute XP drive path with ordinary filenames")
    if ".." in path.parts:
        raise argparse.ArgumentTypeError("use a path without parent components")
    return path


def percentiles(values):
    ordered = sorted(values)
    return {
        "median": statistics.median(ordered),
        "p95": ordered[math.ceil(0.95 * len(ordered)) - 1],
        "p99": ordered[math.ceil(0.99 * len(ordered)) - 1],
    }


def number(row, column):
    value = float(row[column])
    if not math.isfinite(value) or value < 0:
        raise ValueError(f"invalid {column}: {value}")
    return value


def read_trial(path, scene, resolution):
    frames = []
    loads = defaultdict(list)
    with path.open(newline="", encoding="utf-8") as file:
        for row in csv.DictReader(file):
            if row["kind"] == "frame":
                if row["name"] != f"{scene}@{resolution}" or int(row["frame"]) != len(frames):
                    raise ValueError(f"unexpected frame in {path.name}")
                frames.append({column: number(row, column) for column in FRAME_COLUMNS})
            else:
                loads[(row["kind"], row["name"])].append(number(row, "total_ms"))
    if len(frames) != SCENES[scene]:
        raise ValueError(f"{path.name}: expected {SCENES[scene]} frames, got {len(frames)}")
    expected = {"city": {("room", "cityscape")}, "bar": {("room", "bar")},
                "m01a": {("room", "cityscape")}}.get(scene, set())
    if not expected.issubset({(kind, name.lower()) for kind, name in loads}):
        raise ValueError(f"{path.name}: missing room load sample")
    if scene == "m01a" and not {"camera", "scene", "scene_content"}.issubset(kind for kind, _ in loads):
        raise ValueError(f"{path.name}: missing M01a scene load sample")
    return frames, loads


def summarize(output):
    report = {}
    for scene in SCENES:
        report[scene] = {}
        for resolution in RESOLUTIONS:
            frames = []
            loads = defaultdict(list)
            for repeat in range(1, REPEATS + 1):
                trial_frames, trial_loads = read_trial(
                    output / f"{scene}-{resolution}-{repeat}.csv", scene, resolution
                )
                frames.extend(trial_frames)
                for key, values in trial_loads.items():
                    loads[key].extend(values)
            frame_ms = {column: percentiles([row[column] for row in frames]) for column in FRAME_COLUMNS}
            report[scene][resolution] = {
                "frames": len(frames),
                "frame_ms": frame_ms,
                "cost_order": sorted(FRAME_COLUMNS[1:], key=lambda column: -frame_ms[column]["median"]),
                "load_ms": [
                    {"kind": kind, "name": name, "samples": len(values), **percentiles(values)}
                    for (kind, name), values in sorted(loads.items())
                ],
            }
    (output / "summary.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    for scene, measurements in report.items():
        for resolution, entry in measurements.items():
            total = entry["frame_ms"]["total_ms"]
            costs = ", ".join(f"{key}={entry['frame_ms'][key]['median']:.2f}" for key in entry["cost_order"])
            print(f"{scene:6} {resolution:9} median {total['median']:7.2f}  "
                  f"p95 {total['p95']:7.2f}  p99 {total['p99']:7.2f} ms  {costs}")


def run(args):
    command = [sys.executable, "-I", str(args.xpctl), "--host", args.host]

    def xp(*words, timeout=60):
        result = subprocess.run(
            [*command, *map(str, words)], capture_output=True, stdin=subprocess.DEVNULL, timeout=timeout, check=False
        )
        output = result.stdout.decode("utf-8", errors="replace")
        if result.returncode:
            error = result.stderr.decode("utf-8", errors="replace")
            raise RuntimeError(f"xpctl {words[0]} exited {result.returncode}\n{output}{error}")
        return output

    def idle():
        # Process rows are "<pid> <memory> KB <name>" in every language of the client, the "none" text is not.
        if re.search(r"^\s*\d+\s+\d+ KB\s", xp("ps", "freelancer"), re.MULTILINE):
            raise RuntimeError("a Freelancer process is running on XP")

    owner = f"frl-benchmark-{uuid.uuid4().hex[:12]}"
    remote = args.remote_root / owner
    exe = remote / "freelancer-benchmark.exe"
    csv_path = remote / "benchmark.csv"
    xp("ping", timeout=15)
    xp("lock", owner, "--minutes", 120)
    uploaded = False
    try:
        idle()
        args.output.mkdir(parents=True, exist_ok=False)
        metadata = {
            "revision": args.revision,
            "binary_sha256": hashlib.sha256(args.exe.read_bytes()).hexdigest(),
            "renderer": "Direct3D 9 HAL, windowed, immediate Present",
            "settings": "engine defaults, no user INI or saves, silent, no FPS overlay",
            "seed": {"bar_guests": 8892, "traffic_and_battle": "deterministic engine seeds"},
            "warmup_frames": 30,
            "measured_frames_per_trial": SCENES,
            "game_step_seconds": {"m01a": 0.1, "other": 1 / 60},
            "repeats": REPEATS,
            "resolutions": RESOLUTIONS,
        }
        (args.output / "settings.json").write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")
        (args.output / "xp-system.txt").write_text(xp("sysinfo"), encoding="utf-8")
        xp("put", args.exe, exe, "--mkdir", timeout=120)
        uploaded = True
        for repeat in range(1, REPEATS + 1):
            resolutions = RESOLUTIONS if repeat % 2 else tuple(reversed(RESOLUTIONS))
            for scene in SCENES:
                for resolution in resolutions:
                    idle()
                    stem = f"{scene}-{resolution}-{repeat}"
                    print(stem, flush=True)
                    log = xp("run", "--cwd", remote, "--timeout", TRIAL_TIMEOUT,
                             "freelancer-benchmark.exe", "-data", f'"{args.game}"',
                             "-benchmark", f"{scene}@{resolution}", timeout=TRIAL_TIMEOUT + 30)
                    (args.output / f"{stem}.log").write_text(log, encoding="utf-8")
                    local = args.output / f"{stem}.csv"
                    xp("get", csv_path, local)
                    read_trial(local, scene, resolution)
                    xp("rm", csv_path)
        summarize(args.output)
    finally:
        try:
            if uploaded:
                xp("rm", "-r", remote)
        finally:
            xp("unlock", owner)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xpctl", type=Path, required=True, help="path to xpctl.py")
    parser.add_argument("--host", required=True, help="address of the idle XP system")
    parser.add_argument("--exe", type=Path, required=True, help="path to the local XP build of freelancer.exe")
    parser.add_argument("--revision", required=True, help="source commit of the supplied build")
    parser.add_argument("--game", type=windows_path, required=True, help="existing game data folder on XP")
    parser.add_argument("--remote-root", type=windows_path, required=True,
                        help="XP scratch directory where xpctl allows upload and removal")
    parser.add_argument("--output", type=Path, required=True, help="new directory for raw samples and the report")
    args = parser.parse_args()
    if not args.exe.is_file() or not args.xpctl.is_file():
        parser.error("--exe and --xpctl must name existing files")
    if not re.fullmatch(r"[0-9a-f]{40}", args.revision):
        parser.error("--revision must be the full Git SHA of the build")
    try:
        run(args)
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as error:
        sys.exit(f"benchmark: {error}")


if __name__ == "__main__":
    main()
