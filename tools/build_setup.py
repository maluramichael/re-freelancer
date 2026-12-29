"""Builds engine, launcher and setup with a version number, runs the tests that need no game data and tries the setup
(tools/setup_test.py) (Windows).

    uv run --no-project python -I tools/build_setup.py [--version 0.1.0] [--full]

The same steps as in .github/workflows/build.yml, so the setup is the same here and on GitHub. Without --version the
last one stays in the CMake cache (handy locally); the workflow always gives one (tag or "dev-<commit>"). --full runs
the tests and the trial of the setup with the game data too (only locally, GitHub has none).

Template: re-playbook/templates/tools/build_setup.py (handbook 13), plus the trial of the setup.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build
import machine
from machine import REPO, run

# Project
PROJECT = "re-freelancer"  # setup: .local/bin/re-freelancer-setup.exe
TEST_EXE = "freelancer_test.exe"  # test program in .local/bin
BACKGROUND_ENV = "FREELANCER_BACKGROUND"  # background mode (handbook 18)


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--version")
    p.add_argument("--full", action="store_true")
    o = p.parse_args(argv)
    if not machine.WINDOWS:
        sys.exit("the setup is for Windows and is built there")
    run(sys.executable, "-I", REPO / "tools/build.py", "--no-test", *(["--version", o.version] if o.version else []),
        failure="tools/build.py failed")
    setup = REPO / f".local/bin/{PROJECT}-setup.exe"
    if not setup.is_file():
        sys.exit(f"setup missing: {setup}")
    os.environ[BACKGROUND_ENV] = "1"  # no window in front, no sound, no message box
    empty = REPO / ".local/no-game"
    empty.mkdir(parents=True, exist_ok=True)
    test = REPO / ".local/bin" / TEST_EXE
    run(test, empty, failure=f"{TEST_EXE} without game data failed")
    game = build.game_folder() if o.full else None
    if game:
        run(test, game, failure=f"{TEST_EXE} with game data failed")
    run(sys.executable, "-I", REPO / "tools/setup_test.py", *(["--game", game] if game else []),
        failure="tools/setup_test.py failed")
    print(f"setup {o.version or '(version from the CMake cache)'}: {setup}")
    print(f"SHA256 {hashlib.sha256(setup.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    main()
