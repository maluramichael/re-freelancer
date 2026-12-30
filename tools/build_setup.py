"""Builds engine, launcher and setup with a version number, runs the tests that need no game data and tries the setup
(tools/setup_test.py) (Windows).

    uv run --no-project python -I tools/build_setup.py [--version 0.1.0] [--full] [--portable]

The same steps as in .github/workflows/build.yml, so the setup is the same here and on GitHub. Without --version it
comes from git (cmake/Version.cmake); the workflow always gives one (tag or "dev-<commit>"). --full runs
the tests and the trial of the setup with the game data too (only locally, GitHub has none). --portable also packs
.local/bin/re-freelancer-<version>-portable.zip with the files the setup installs, the same bytes on every run.

Template: re-playbook/templates/tools/build_setup.py (handbook 13), plus the trial of the setup.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build
import machine
from machine import REPO, run

# Project
PROJECT = "re-freelancer"  # setup: .local/bin/re-freelancer-setup.exe
TEST_EXE = "freelancer_test.exe"  # test program in .local/bin
BACKGROUND_ENV = "FREELANCER_BACKGROUND"  # background mode (handbook 18)
# The portable zip: file in the repo and its name in the zip. The same files as kPayload in setup/installer.cpp.
PORTABLE = ((".local/bin/freelancer.exe", "freelancer.exe"),
            (".local/bin/re-freelancer-launcher.exe", "re-freelancer-launcher.exe"),
            ("LICENSE", "LICENSE.txt"), ("NOTICE", "NOTICE.txt"), ("THIRD_PARTY.md", "THIRD_PARTY.txt"))


def readme() -> str:
    return (f"{PROJECT} (portable)\n\n"
            f"{PROJECT} is a new engine for the original game. It needs your own copy of the game, which is not\n"
            "in this zip, and does not change it.\n\n"
            "Extract this folder anywhere you can write to, not into Program Files. Start\n"
            "re-freelancer-launcher.exe, choose the folder of your copy of the game there and press Play.\n\n"
            "To remove it, delete the folder. Settings and saves lie in it, nothing is written to the registry\n"
            "or the Start menu.\n")


def portable(version: str, repo: Path = REPO) -> Path:
    """The files of the setup as a zip to unpack. Fixed order and time stamps: two runs give the same bytes."""
    missing = [source for source, _ in PORTABLE if not (repo / source).is_file()]
    if missing:
        sys.exit(f"portable zip: missing {', '.join(missing)}")
    files = [(name, (repo / source).read_bytes()) for source, name in PORTABLE]
    files.append(("README.txt", readme().replace("\n", "\r\n").encode()))
    archive = repo / f".local/bin/{PROJECT}-{version}-portable.zip"
    archive.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive, "w") as out:
        for name, data in files:
            info = zipfile.ZipInfo(f"{PROJECT}/{name}", date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.create_system = 0  # else it differs between Windows and the rest
            out.writestr(info, data)
    return archive


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--version")
    p.add_argument("--full", action="store_true")
    p.add_argument("--portable", action="store_true")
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
    if o.portable:
        print(f"portable: {portable(o.version or 'dev')}")
    print(f"setup {o.version or '(version from git)'}: {setup}")
    print(f"SHA256 {hashlib.sha256(setup.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    main()
