"""Tries the built setup, unseen and only in .local/setup-test (switch /testroot, docs/installer.md): nothing of it
shows up in the user's Start menu, desktop or apps (Windows).

    uv run --no-project python -I tools/setup_test.py [--game <game folder>]

Without --game only that a folder without the game is refused (that is how it runs on GitHub). With it: silent install,
start the installed program without -data, uninstall and look for leftovers.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import machine
from machine import REPO

SETUP = REPO / ".local/bin/re-freelancer-setup.exe"
ROOT = REPO / ".local/setup-test"
APP = ROOT / "app"
LINK = ROOT / "startmenu/re-freelancer/re-freelancer.lnk"
DESKTOP = ROOT / "desktop/re-freelancer.lnk"
# Anvil isolates each /testroot by the first 16 hex digits of its normalized path hash.
ROOT_ID = hashlib.sha256(os.fsencode(ROOT).lower()).hexdigest()[:16]
TEST_KEY = rf"Software\anvil-setup-test\{ROOT_ID}\re-freelancer"
INSTALLED = ("freelancer.exe", "re-freelancer-launcher.exe", "re-freelancer-setup.exe", "LICENSE.txt", "NOTICE.txt",
             "THIRD_PARTY.txt", "freelancer.ini")


def check(ok, what: str) -> None:
    if not ok:
        sys.exit(f"setup test: {what}")
    print(f"  ok: {what}")


def hidden() -> dict:
    return {"startupinfo": subprocess.STARTUPINFO(dwFlags=subprocess.STARTF_USESHOWWINDOW, wShowWindow=0)}


def program(file: Path, *arguments, seconds: int = 60) -> int:
    """Exit code, after it surely nothing runs any more."""
    code = machine.limited([file, *arguments], seconds, **hidden())
    if code is None:
        sys.exit(f"setup test: {file} not done after {seconds} s")
    return code


def gone(path: Path) -> bool:
    """The installed copy removes itself shortly after it has ended."""
    for _ in range(100):
        if not path.exists():
            break
        time.sleep(0.1)
    return not path.exists()


def starts() -> bool:
    """Starts the installed program without arguments until it reports the main menu, then ends it."""
    out = ROOT / "start.txt"
    with out.open("wb") as log:
        game = subprocess.Popen([APP / "freelancer.exe"], cwd=ROOT, stdout=log)
        try:
            for _ in range(600):
                ended = game.poll() is not None  # before the look: what an ended program wrote is all there
                if b"screen: menu" in out.read_bytes():
                    return True
                if ended:
                    break
                time.sleep(0.1)
            return False
        finally:
            if game.poll() is None:
                machine.kill_tree(game.pid)
                game.wait()


def registry(value: str | None = None):
    """Whether this test install has an Apps entry, or a value of that entry."""
    import winreg
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, TEST_KEY) as key:
            return winreg.QueryValueEx(key, value)[0] if value else True
    except FileNotFoundError:
        return None


def link_target(link: Path) -> Path:
    # Only the shell of Windows reads .lnk files; its COM object is one call away in the PowerShell Windows brings.
    script = "(New-Object -ComObject WScript.Shell).CreateShortcut($env:LINK_FILE).TargetPath"
    done = subprocess.run(["powershell", "-NoProfile", "-Command", script], capture_output=True, encoding="oem",
                          env={**os.environ, "LINK_FILE": str(link)}, timeout=60)
    return Path(done.stdout.strip())


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--game", type=Path, metavar="FOLDER")
    o = p.parse_args(argv)
    if not machine.WINDOWS:
        sys.exit("the setup is for Windows and is tried there")
    os.environ["FREELANCER_BACKGROUND"] = "1"
    if ROOT.exists():
        shutil.rmtree(ROOT)
    empty = ROOT / "no-game"
    empty.mkdir(parents=True)

    print("== a folder without the game")
    code = program(SETUP, "/S", "/testroot", ROOT, "/game", empty)
    check(code == 3, f"exit code 3 (was {code})")
    check(not APP.exists(), "nothing installed")
    check(not registry(), "no entry in the registry")
    if not o.game:
        print("without a game folder: the rest is skipped")
        return
    game = o.game.resolve(strict=True)

    print("== install")
    install = ("/S", "/desktop", "/testroot", ROOT, "/game", game)
    code = program(SETUP, *install)
    check(code == 0, f"exit code 0 (was {code})")
    for name in INSTALLED:
        check((APP / name).is_file(), f"installed: {name}")
    files = sum(1 for f in APP.rglob("*") if f.is_file())
    check(files == len(INSTALLED), f"nothing else in the program folder ({files} files)")
    for link in (LINK, DESKTOP):
        check(link_target(link) == APP / "re-freelancer-launcher.exe", f"link to the launcher: {link.parent.name}")
    check(Path(registry("GameDir") or "") == game, "the apps entry keeps the game folder")
    version = registry("DisplayVersion")
    check(version, f"the apps entry names the version {version}")

    print("== start the installed program")
    check(starts(), "finds the game data without -data and shows the main menu")
    ini = APP / "freelancer.ini"
    ini.rename(APP / "freelancer.ini.away")
    check(not starts(), "cross-check: without the freelancer.ini of the setup it does not find them")
    (APP / "freelancer.ini.away").rename(ini)
    check(program(APP / "re-freelancer-launcher.exe", "-background", "-quit") == 0, "the installed launcher starts")

    print("== uninstall")
    (APP / "freelancer.log").write_text("test\n", encoding="ascii")  # as after a start of the game
    uninstall = ("/S", "/uninstall", "/testroot", ROOT)
    code = program(APP / "re-freelancer-setup.exe", *uninstall)
    check(code == 0, f"exit code 0 (was {code})")
    check(gone(APP), "program folder gone")
    check(not LINK.parent.exists(), "Start menu folder gone")
    check(not DESKTOP.exists(), "desktop link gone")
    check(not registry(), "no entry in the registry")

    print("== the player's own files stay")
    check(program(SETUP, *install) == 0, "installed again")
    with ini.open("ab") as file:
        file.write(b"[audio]\r\nmusic_volume = 30\r\n")
    save = APP / "saves/autosave.fl"
    save.parent.mkdir()
    save.write_bytes(b"saved game")
    settings = ini.read_bytes()
    check(program(SETUP, "/S", "/testroot", ROOT) == 0, "update using the previous GameDir")
    check(ini.read_bytes() == settings and save.read_bytes() == b"saved game", "update keeps settings and saves")
    code = program(APP / "re-freelancer-setup.exe", *uninstall)
    check(code == 0, f"exit code 0 (was {code})")
    check(gone(APP / "re-freelancer-setup.exe"), "copy of the setup gone")
    left = sorted(f.relative_to(APP).as_posix() for f in APP.rglob("*") if f.is_file())
    check(left == ["freelancer.ini", "saves/autosave.fl"], f"left: {left}")
    check(ini.read_bytes() == settings and save.read_bytes() == b"saved game", "uninstall keeps settings and saves")
    check(not registry(), "no entry in the registry")
    shutil.rmtree(ROOT)
    print("setup test passed")


if __name__ == "__main__":
    main()
