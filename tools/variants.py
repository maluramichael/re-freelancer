"""Flies one story test in several variants and says how often the first try succeeds. Few flights at a time and at low
priority, so that the machine stays usable.

  uv run --no-project python -I tools/variants.py data_story_m12_flown                 HESITATE 0 to 7
  ... --first-try                       a flight ends with its first lost ship or loaded save: for comparing tactics
  ... --variants 0-11 --env FREELANCER_PLAY_FROM=M12   more variants, further settings (docs/durchspielen.md)
"""

import argparse
import os
import pathlib
import re
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
MAC = sys.platform == "darwin"
SETBACK = re.compile(r"the ship is lost|the last saved game is loaded")


def numbers(text: str) -> list[int]:
    first, _, last = text.partition("-")
    return list(range(int(first), int(last or first) + 1))


def game_folder() -> pathlib.Path:
    places = [os.environ.get("FREELANCER_GAME_DIR"), ROOT / ".local/game", pathlib.Path.home() / "Games/freelancer"]
    for place in places:
        if place and (pathlib.Path(place) / "EXE").is_dir():
            return pathlib.Path(place)
    sys.exit("variants.py: no game data (docs/spieldaten.md)")


def start(args: argparse.Namespace, game: pathlib.Path, variant: int, log: pathlib.Path) -> subprocess.Popen:
    env = os.environ | dict(pair.split("=", 1) for pair in args.env)
    env |= {"FREELANCER_BACKGROUND": "1", "SDL_AUDIODRIVER": "dummy", args.variable: str(variant)}
    command = [str(args.exe), str(game), args.case]
    quiet = {"creationflags": subprocess.BELOW_NORMAL_PRIORITY_CLASS} if os.name == "nt" else {}
    if os.name != "nt":
        command = ["nice", "-n", "15", *command]
    with log.open("w") as out:
        return subprocess.Popen(
            command, stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env, **quiet
        )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("case")
    parser.add_argument("--variants", type=numbers, default="0-7")
    parser.add_argument("--variable", default="FREELANCER_HESITATE")
    parser.add_argument("--env", action="append", default=[], metavar="NAME=VALUE")
    parser.add_argument("--first-try", action="store_true")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--limit", type=float, default=300, help="seconds per flight")
    suffix = ".exe" if os.name == "nt" else ""
    folder = ".local/bin-mac" if MAC else ".local/bin"
    parser.add_argument("--exe", type=pathlib.Path, default=ROOT / folder / f"freelancer_test{suffix}")
    args = parser.parse_args()
    game, logs = game_folder(), ROOT / ".local/variants"
    logs.mkdir(parents=True, exist_ok=True)

    todo, flying, results = list(args.variants), {}, {}
    try:
        while todo or flying:
            while todo and len(flying) < args.jobs:
                variant = todo.pop(0)
                log = logs / f"{args.case}_{variant}.log"
                flying[variant] = (start(args, game, variant, log), log, time.monotonic())
            time.sleep(0.5)
            for variant, (flight, log, since) in list(flying.items()):
                ended = flight.poll() is not None
                setbacks = len(SETBACK.findall(log.read_text(errors="replace")))
                late = time.monotonic() - since > args.limit
                if not ended and not late and not (args.first_try and setbacks):
                    continue
                if not ended:
                    flight.kill()
                    flight.wait()
                verdict = "time limit" if late and not ended else "stopped" if not ended else ""
                verdict = verdict or ("ok" if flight.returncode == 0 else "FAILED")
                results[variant] = (verdict, setbacks)
                del flying[variant]
    finally:
        for flight, _, _ in flying.values():
            flight.kill()
    for variant, (verdict, setbacks) in sorted(results.items()):
        print(f"{variant:4} {verdict:10} setbacks {setbacks}")
    first = sum(verdict == "ok" and not setbacks for verdict, setbacks in results.values())
    good = sum(verdict == "ok" for verdict, _ in results.values())
    print(f"{args.case}: {first} of {len(results)} at the first try, {good} in the end; logs in .local/variants")
    return 0 if good == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
