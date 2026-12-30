"""Builds freelancer.exe, re-freelancer-launcher.exe, re-freelancer-setup.exe and freelancer_test.exe (Release, Win32,
v141_xp) into .local/bin and runs the tests (Windows).

    uv run --no-project python -I tools/build.py [--no-test] [--game <folder>] [--version 0.1.0]
        [--build-timeout 1800] [--test-timeout 1200]

With game data every case runs in a process of its own, several at once (tools/test_cases.py), and --test-timeout is the
limit of each. Without, all run in one process within that limit.

--version sets the version of launcher and setup, else it comes from git (cmake/Version.cmake).
Needs Visual Studio 2022 with "MSVC v141 x86/x64 (14.16)" and "C++ Windows XP Support for VS 2017 (v141)". On macOS it is sh tools/build-mac.sh (docs/macos.md).
"""
from __future__ import annotations

import argparse
import os
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_names
import machine
import test_cases
from machine import REPO, run

BUILT = ("app/Release/freelancer.exe", "launcher/Release/re-freelancer-launcher.exe",
         "tests/Release/freelancer_test.exe", "setup/Release/re-freelancer-setup.exe")


def game_folder() -> Path:
    """.local/game here, else the one of the main work tree (work trees have no copy)."""
    own = REPO / ".local/game"
    return own if own.exists() else machine.main_worktree() / ".local/game"


def step(what: str, seconds: int, *command) -> None:
    code = machine.limited(list(command), seconds)
    if code is None:
        sys.exit(f"{what} stopped after {seconds} s (time limit)")
    if code:
        sys.exit(f"{what} failed, exit code {code}")


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--no-test", action="store_true")
    p.add_argument("--game", type=Path, metavar="FOLDER")
    p.add_argument("--version")
    p.add_argument("--build-timeout", type=int, default=1800, metavar="SECONDS")
    p.add_argument("--test-timeout", type=int, default=1200, metavar="SECONDS")
    o = p.parse_args(argv)
    if not machine.WINDOWS:
        sys.exit("tools/build.py builds the Windows programs; on macOS: sh tools/build-mac.sh -t (docs/macos.md)")
    check_names.main()  # the same type name in two headers stops the build
    game = o.game.resolve() if o.game else game_folder()
    build, bin_ = REPO / ".local/build", REPO / ".local/bin"

    generator = () if (build / "CMakeCache.txt").is_file() else (
        "-G", "Visual Studio 17 2022", "-A", "Win32", "-T", "v141_xp")
    # Configures on every run: cmake/Version.cmake reads git then. Empty means from git, not the last --version.
    run("cmake", "-S", REPO, "-B", build, *generator, f"-DFREELANCER_VERSION={o.version or ''}",
        failure="CMake configure failed")
    # At most two heavy builds on the machine at a time.
    with machine.mutex(machine.SLOTS, o.build_timeout, f"no free build slot after {o.build_timeout} s"):
        step("build", o.build_timeout, "cmake", "--build", build, "--config", "Release", "--", "/nologo", "/v:minimal",
             "/m:4", "/p:XPDeprecationWarning=false")

    bin_.mkdir(parents=True, exist_ok=True)
    for exe in BUILT:
        shutil.copy2(build / exe, bin_)
    print(f"built to {bin_}: {', '.join(Path(exe).name for exe in BUILT)}")

    if not o.no_test:
        os.environ["FREELANCER_BACKGROUND"] = "1"
        exe = bin_ / "freelancer_test.exe"
        if not test_cases.has_data(game):
            step("freelancer_test", o.test_timeout, exe, game)
        elif any(case.code != 0 for case in test_cases.run_each([exe], game, bin_, o.test_timeout)):
            sys.exit("freelancer_test failed")


if __name__ == "__main__":
    main()
