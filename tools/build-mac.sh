#!/bin/sh
# Builds the engine natively on macOS with clang and SDL2 (docs/macos.md) into .local/bin-mac, on Linux (docs/linux.md,
# as tools/build-linux.sh) into .local/bin-linux.
#   sh tools/build-mac.sh [-t [filter]]    -t runs freelancer_test afterwards, hidden and silent: every case in a process
#                                          of its own, several at once. With a filter only the cases whose name has it.
# Game data: FREELANCER_GAME_DIR, else .local/game, else ~/Games/freelancer. Without any those cases are skipped.
# JOBS=<n> sets how many compile or test at once. ANVIL_DIR=<path> takes a local checkout of anvil.
# Needs on macOS: brew install cmake sdl2 ffmpeg pkgconf (without the last two the game skips its films)
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
case $(uname -s) in
  Darwin) system=mac cores=$(sysctl -n hw.ncpu) ;;
  *) system=linux cores=$(nproc) ;;
esac
build="$root/.local/build-$system"
bin="$root/.local/bin-$system"
jobs=${JOBS:-$((cores * 2 / 3))}
[ "$jobs" -gt 0 ] || jobs=1

cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=$bin" \
  ${ANVIL_DIR:+"-DFETCHCONTENT_SOURCE_DIR_ANVIL=$ANVIL_DIR"} > /dev/null
nice cmake --build "$build" --parallel "$jobs"
[ "${1:-}" = "-t" ] || exit 0

game=${FREELANCER_GAME_DIR:-}
for folder in "$root/.local/game" "$HOME/Games/freelancer"; do
  if [ -z "$game" ] && [ -f "$folder/EXE/Freelancer.ini" ]; then game=$folder; fi
done
[ -n "$game" ] || echo "build-mac.sh: no game data, those cases are skipped" >&2

# The names come from the sources: the test program has no switch that lists them. Its filter is a part of a name, so
# a name that lies in a longer one runs that case too.
logs="$bin/logs"
mkdir -p "$logs"
rm -f "$logs"/*.log "$logs/failed.txt"
sed -nE 's/^(RE_TEST|RE_TEST_DATA|FL_LONG_FLIGHT)\(([a-z0-9_]+)\).*/\2/p' "$root"/tests/*.cpp |
  { grep -e "${2:-}" || true; } | sort > "$logs/cases.txt"
[ -s "$logs/cases.txt" ] || { echo "build-mac.sh: no case has \"${2:-}\" in its name" >&2; exit 1; }
export FREELANCER_BACKGROUND=1 SDL_AUDIODRIVER=dummy
# The window tests of SDL need a screen, a virtual one: over SSH there is none, and none of the player's is touched.
if [ $system = linux ]; then export SDL_VIDEODRIVER=offscreen; fi
# shellcheck disable=SC2016  # expanded by the inner shell
nice xargs -P "$jobs" -n 1 sh -c '
  if "$0/freelancer_test" "$1" "$3" > "$2/$3.log" 2>&1; then exit 0; fi
  grep -q "kein Testfall lief" "$2/$3.log" && exit 0  # a case of the Windows build
  echo "$3" >> "$2/failed.txt"' "$bin" "${game:-$root/.local/no-game}" "$logs" < "$logs/cases.txt"

windows=$({ grep -l "kein Testfall lief" "$logs"/*.log || true; } | wc -l | tr -d ' ')
total=$(wc -l < "$logs/cases.txt" | tr -d ' ')
# These fail on the Mac for a known cause (docs/macos.md): reported, but no failure of the run.
known=""
for name in $known; do
  grep -qx "$name" "$logs/cases.txt" || continue
  if [ -f "$logs/failed.txt" ] && grep -qx "$name" "$logs/failed.txt"; then
    echo "known failure: $name"
    { grep -vx "$name" "$logs/failed.txt" || true; } > "$logs/rest.txt"
    mv "$logs/rest.txt" "$logs/failed.txt"
    total=$((total - 1))
  elif [ -n "$game" ]; then
    echo "passes again, take it off the list in tools/build-mac.sh: $name"
  fi
done
if [ -s "$logs/failed.txt" ]; then
  for name in $(sort "$logs/failed.txt"); do
    echo "== $name"
    grep -E "^FAIL" "$logs/$name.log" || tail -n 5 "$logs/$name.log"
  done
  echo "tests: $(wc -l < "$logs/failed.txt" | tr -d ' ') of $total cases failed, whole output in $logs" >&2
  exit 1
fi
echo "tests: $((total - windows)) cases passed or skipped, $windows only exist on Windows"
