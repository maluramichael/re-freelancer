"""Runs the cases of a test program in processes of their own, several at once (tools/build.py, tools/check.py --full,
tools/progress.py --run). One case that hangs or crashes ends only itself, and the flight of the whole story does not
hold up the rest. sh tools/build-mac.sh -t does the same on macOS and Linux.
"""
from __future__ import annotations

import json
import math
import os
import re
import subprocess
import sys
import time
from collections.abc import Sequence
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
from typing import NamedTuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
import machine

DATA_FILE = "EXE/Freelancer.ini"  # marks a game folder, as in tests/CMakeLists.txt
CASE_TIMEOUT_S = 1800
TIMEOUT_ENV = "FREELANCER_TEST_TIMEOUT_S"  # the limit the test program sets itself, 1800 without it
# At most half the cores: the machine is in use.
JOBS = max(1, (os.cpu_count() or 2) // 2)
GRACE_S = 10  # longer than the program gives itself: its own message about the time is better than none
SECONDS_FILE = "test-seconds.json"  # how long each case took in the last run, for the order of the next one
BELOW_NORMAL = 0x4000 if machine.WINDOWS else 0


class Case(NamedTuple):
    name: str
    code: int | None  # None: the time limit ended it
    seconds: float
    output: str

    def skipped(self) -> bool:
        return self.code == 0 and f"== {self.name} (" in self.output

    def why(self) -> str:
        """The failed checks, else the last lines, for a case that crashed."""
        lines = self.output.splitlines()
        found = [line for line in lines if line.startswith("FAIL")] or lines[-5:]
        end = "stopped by the time limit" if self.code is None else f"exit code {self.code}"
        return "\n".join([f"== {self.name}: {end}, {self.seconds:.0f} s", *found])


def has_data(game: Path) -> bool:
    return (game / DATA_FILE).is_file()


def longest_first(names: list[str], file: Path) -> list[str]:
    """The cases that took longest in the last run start first, new ones before them. In the order of the list the
    longest case started late and alone decided when the run ended."""
    try:
        last = json.loads(file.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return list(names)
    return sorted(names, key=lambda name: -last.get(name, math.inf))


def run_each(program: Sequence, game: Path, folder: Path, seconds: int = CASE_TIMEOUT_S, jobs: int = JOBS) -> list[Case]:
    """Runs every case of `program` and prints the failed ones at the end. Each has `seconds`. The output of each goes
    to `folder`/logs, all results to `folder`/test-results.json, as a run in one process writes them, and the time of
    each to `folder`/test-seconds.json."""
    listed = subprocess.run([*map(str, program), "--list"], cwd=machine.REPO, stdout=subprocess.PIPE, encoding="utf-8",
                            timeout=60)
    names = listed.stdout.split()
    if listed.returncode or not names:
        sys.exit(f"{program[-1]} --list names no cases, exit code {listed.returncode}")
    results = folder / "test-results.json"
    results.unlink(missing_ok=True)  # after a crash no old state may be recorded
    logs = folder / "logs"
    logs.mkdir(parents=True, exist_ok=True)
    for old in logs.glob("*.log"):
        old.unlink()
    env = {**os.environ, TIMEOUT_ENV: str(seconds)}

    def one(name: str) -> Case:
        log = logs / f"{name}.log"
        begin = time.monotonic()
        with log.open("wb") as out:
            code = machine.limited([*program, game, f"={name}"], seconds + GRACE_S, stdin=subprocess.DEVNULL, stdout=out,
                                   stderr=subprocess.STDOUT, env=env, creationflags=BELOW_NORMAL)
        return Case(name, code, time.monotonic() - begin, log.read_text(encoding="utf-8", errors="replace"))

    print(f"{len(names)} cases, {jobs} at once, at most {seconds} s each, output in {logs}")
    begin = time.monotonic()
    done = []
    times = folder / SECONDS_FILE
    with ThreadPoolExecutor(jobs) as pool:
        for running in as_completed([pool.submit(one, name) for name in longest_first(names, times)]):
            case = running.result()
            done.append(case)
            word = "FAIL" if case.code != 0 else "skip" if case.skipped() else "ok  "
            print(f"{word} {case.name} {case.seconds:.1f} s ({len(done)}/{len(names)})")
    done.sort(key=lambda case: names.index(case.name))
    write_results(done, results)
    times.write_text(json.dumps({case.name: round(case.seconds, 1) for case in done}, indent=0) + "\n", encoding="utf-8")
    failed = [case for case in done if case.code != 0]
    print(*(case.why() for case in failed), sep="\n", end="\n" if failed else "")
    skipped = sum(case.skipped() for case in done)
    print(f"tests: {len(failed)} of {len(done)} cases failed, {skipped} skipped, {time.monotonic() - begin:.0f} s")
    if failed:
        print("failed: " + ", ".join(case.name for case in failed))
    return done


def write_results(cases: list[Case], file: Path) -> None:
    """What the test program writes after a run of all cases (tools/progress.py reads it)."""
    progress = {}
    for case in cases:
        for key, done, total in re.findall(r"^     Fortschritt (.+): (\d+) von (\d+)", case.output, re.M):
            progress[key] = [int(done), int(total)]
    file.write_text(json.dumps({"failures": sum(case.code != 0 for case in cases),
                                "cases": {case.name: case.code == 0 for case in cases if not case.skipped()},
                                "skipped": [case.name for case in cases if case.skipped()],
                                "progress": progress}, indent=2) + "\n", encoding="utf-8")
