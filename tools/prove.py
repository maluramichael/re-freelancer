"""The whole way of a player in one run: build the setup, install it into an empty folder, start the game through the
installed launcher, let the autopilot fly, let the game play the story by itself (-story), uninstall (Windows).
Unattended and silent: the game runs in background mode, nothing appears in the user's profile (setup /testroot).

    uv run --no-project python -I tools/prove.py [--game <game folder>] [--no-build] [--no-story] [--story-to M13]
        [--time-factor 8] [--memory-mb 1500]

The log is .local/prove.log.
"""
from __future__ import annotations

import argparse
import contextlib
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build
import machine
from machine import REPO, git
from setup_test import hidden

BIN = REPO / ".local/bin"
ROOT = REPO / ".local/prove"
APP = ROOT / "app"
LOG = REPO / ".local/prove.log"


def log(line: str) -> None:
    line = f"{time.strftime('%H:%M:%S')} {line}"
    print(line)
    with LOG.open("a", encoding="utf-8") as file:
        file.write(line + "\n")


def check(ok, what: str) -> None:
    if not ok:
        log(f"FAILED: {what}")
        sys.exit(f"prove: {what}")
    log(f"  ok: {what}")


def has_line(text: str, done: str) -> bool:
    return re.search(rf"(?m)^{done}\s*$", text) is not None


def run_setup(folder: Path, *arguments) -> int:
    code = machine.limited([folder / "re-freelancer-setup.exe", *arguments], 120, **hidden())
    if code is None:
        check(False, "setup not done after 120 s")
    return code


def children(parent: int, name: str) -> list[int]:
    """The processes of that name that `parent` started; it may have ended already."""
    import ctypes
    from ctypes import wintypes

    class Entry(ctypes.Structure):
        _fields_ = [("size", wintypes.DWORD), ("usage", wintypes.DWORD), ("pid", wintypes.DWORD),
                    ("heap", ctypes.c_size_t), ("module", wintypes.DWORD), ("threads", wintypes.DWORD),
                    ("parent", wintypes.DWORD), ("priority", wintypes.LONG), ("flags", wintypes.DWORD),
                    ("name", ctypes.c_wchar * 260)]

    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
    kernel.Process32FirstW.argtypes = kernel.Process32NextW.argtypes = [wintypes.HANDLE, ctypes.POINTER(Entry)]
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    snapshot = kernel.CreateToolhelp32Snapshot(2, 0)  # processes
    if snapshot == wintypes.HANDLE(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    entry, found = Entry(size=ctypes.sizeof(Entry)), []
    try:
        more = kernel.Process32FirstW(snapshot, ctypes.byref(entry))
        while more:
            if entry.parent == parent and entry.name.lower() == name.lower():
                found.append(entry.pid)
            more = kernel.Process32NextW(snapshot, ctypes.byref(entry))
    finally:
        kernel.CloseHandle(snapshot)
    return found


class Process:
    """A process that somebody else started, held by a handle: its path, its memory, its end."""

    def __init__(self, pid: int):
        import ctypes
        from ctypes import wintypes
        self.ctypes, self.kernel = ctypes, ctypes.WinDLL("kernel32", use_last_error=True)
        self.kernel.OpenProcess.restype = wintypes.HANDLE
        for function, arguments in (("WaitForSingleObject", [wintypes.DWORD]),
                                    ("TerminateProcess", [wintypes.UINT]),
                                    ("CloseHandle", []),
                                    ("K32GetProcessMemoryInfo", [wintypes.LPVOID, wintypes.DWORD]),
                                    ("QueryFullProcessImageNameW",
                                     [wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)])):
            getattr(self.kernel, function).argtypes = [wintypes.HANDLE, *arguments]
        # terminate, read memory, query, wait
        self.handle = self.kernel.OpenProcess(0x0001 | 0x0010 | 0x0400 | 0x00100000, False, pid)
        if not self.handle:
            raise ctypes.WinError(ctypes.get_last_error())

    def ended(self, wait_ms: int = 0) -> bool:
        return self.kernel.WaitForSingleObject(self.handle, wait_ms) != 0x102  # WAIT_TIMEOUT

    def path(self) -> Path:
        from ctypes import wintypes
        text, length = self.ctypes.create_unicode_buffer(1024), wintypes.DWORD(1024)
        if not self.kernel.QueryFullProcessImageNameW(self.handle, 0, text, self.ctypes.byref(length)):
            return Path()
        return Path(text.value)

    def private_mb(self) -> int:
        from ctypes import wintypes

        class Counters(self.ctypes.Structure):  # PROCESS_MEMORY_COUNTERS_EX
            _fields_ = [("size", wintypes.DWORD), ("faults", wintypes.DWORD),
                        *((name, self.ctypes.c_size_t) for name in (
                            "peak_set", "set", "peak_paged", "paged", "peak_nonpaged", "nonpaged", "pagefile",
                            "peak_pagefile", "private"))]

        counters = Counters(size=self.ctypes.sizeof(Counters))
        if not self.kernel.K32GetProcessMemoryInfo(self.handle, self.ctypes.byref(counters), counters.size):
            return 0
        return counters.private >> 20

    def close(self) -> None:
        """Ends the process if it still runs and gives the handle back."""
        if not self.ended():
            self.kernel.TerminateProcess(self.handle, 1)
            self.ended(30000)
        self.kernel.CloseHandle(self.handle)


def play(name: str, switches: list[str], done: str, seconds: int, what: str, memory_mb: int) -> None:
    """Starts the installed launcher, presses Play with these switches set, and watches the game until its output has
    the line `done`. The game is the only process of this run that is ever ended, by its own id."""
    out = ROOT / f"{name}.txt"
    arguments = ["-background", *(part for switch in switches for part in ("-set", switch)), "-play", "-quit"]
    with out.open("wb") as stdout, open(f"{out}.err", "wb") as stderr:
        launcher = subprocess.Popen([APP / "re-freelancer-launcher.exe", *arguments], cwd=ROOT, stdout=stdout,
                                    stderr=stderr)
    try:
        code = launcher.wait(60)
    except subprocess.TimeoutExpired:
        code = None
    check(code == 0, "the installed launcher presses Play")
    started = children(launcher.pid, "freelancer.exe")
    check(started, "the launcher started the game")
    peak, found, begin = 0, False, time.monotonic()
    with contextlib.closing(Process(started[0])) as game:
        check(game.path() == APP / "freelancer.exe", "it is the installed game")
        while not found and time.monotonic() - begin < seconds:
            ended = game.ended()  # before the look at the output: what an ended game wrote is all there
            if not ended:
                game.ended(500)
                peak = max(peak, game.private_mb())
                if peak > memory_mb:
                    break
            found = has_line(out.read_text(encoding="utf-8", errors="replace"), done)
            if ended:
                break
    for line in out.read_text(encoding="utf-8", errors="replace").splitlines():
        log(f"  game: {line}")
    check(peak <= memory_mb, f"memory stays under {memory_mb} MB (peak {peak} MB)")
    check(found, f"{what} ({time.monotonic() - begin:.0f} s)")


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--game", type=Path, metavar="FOLDER")
    p.add_argument("--no-build", action="store_true")
    p.add_argument("--no-story", action="store_true")
    p.add_argument("--story-to", default="M13", metavar="MISSION")
    p.add_argument("--time-factor", type=int, default=8)
    p.add_argument("--memory-mb", type=int, default=1500)
    o = p.parse_args(argv)
    if not machine.WINDOWS:
        sys.exit("tools/prove.py installs the Windows setup and runs on Windows")
    game = (o.game or build.game_folder()).resolve(strict=True)
    os.environ["FREELANCER_BACKGROUND"] = "1"

    LOG.parent.mkdir(parents=True, exist_ok=True)
    LOG.write_text(f"re-freelancer {git('rev-parse', '--short', 'HEAD')}, time factor {o.time_factor}\n",
                   encoding="utf-8")
    log("== build the setup")
    if not o.no_build:
        with LOG.open("ab") as file:
            code = subprocess.run([sys.executable, "-I", REPO / "tools/build.py", "--no-test", "--game", game],
                                  cwd=REPO, stdout=file, stderr=subprocess.STDOUT).returncode
        check(code == 0, "tools/build.py")
    check((BIN / "re-freelancer-setup.exe").is_file(), "setup built")

    log("== install into an empty folder")
    if ROOT.exists():
        shutil.rmtree(ROOT)
    ROOT.mkdir(parents=True)
    code = run_setup(BIN, "/S", "/testroot", ROOT, "/game", game)
    check(code == 0, f"setup installs (exit {code})")

    log("== start through the launcher, the autopilot flies")
    for base, seconds in (("Li01_02_Base", 300),   # the next planet, by trade lane
                          ("Br01_01_Base", 600)):  # another system, through jump gates
        play(f"flight-{base}", [f"-autopilot={base}", f"-timefactor={o.time_factor}"], f"docked: {base}", seconds,
             f"the autopilot docks at {base} at time factor {o.time_factor}", o.memory_mb)
    ini = (APP / "freelancer.ini").read_text(encoding="utf-8", errors="replace")
    check(f"folder = {game}" in ini or f"folder={game}" in ini, "Play keeps the game folder of the setup")

    if not o.no_story:
        log(f"== the installed game plays the story from New Game to {o.story_to}")
        # Time factor 1000: nobody watches, the story pilot flies as fast as the machine does.
        play("story", [f"-story={o.story_to}", "-timefactor=1000"], "story: success", 1500,
             f"the story is played to {o.story_to}", o.memory_mb)

    log("== uninstall")
    code = run_setup(APP, "/S", "/uninstall", "/testroot", ROOT)
    check(code == 0, f"uninstall (exit {code})")
    check(not (APP / "freelancer.exe").exists(), "the program is gone")
    log("passed")


if __name__ == "__main__":
    main()
