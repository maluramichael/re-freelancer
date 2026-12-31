# Windows XP frame benchmark

Run from the repository with the Win32 XP Release build of `freelancer.exe`,
an installed copy of the game on XP, and the xpctl client. Use an idle XP
desktop with both benchmark window sizes visible.

```sh
uv run --no-project python -I tools/benchmark_xp.py \
  --xpctl /path/to/xpctl.py --host xp-host \
  --exe .local/bin/freelancer.exe --revision "$(git rev-parse HEAD)" \
  --game 'E:\Games\Freelancer' --remote-root 'E:\Benchmarks' \
  --output .local/benchmark-xp
```

Pass the commit of the executable supplied with `--exe`. Use a remote
scratch root that permits uploads and removals in xpctl. The runner takes
an xpctl lock, checks for running Freelancer processes before each trial, and
uses a new directory on each run. Each trial has a three-minute timeout.
The game window runs without activation and the benchmark opens no audio device.

Each scene starts in a fresh process with default game settings, muted
audio, no performance overlay, and deterministic seeds. The benchmark warms the
renderer with 30 draws of the initial state, then measures:

| Workload | Frames | State |
| --- | ---: | --- |
| Manhattan city | 360 | Cityscape of Planet Manhattan |
| Manhattan bar | 360 | Bar with guests drawn using seed 8892 |
| M01a opening | 720 | Opening camera scripts through the dock and start of the Cityscape scene |
| Flight | 360 | Launch and flight outside Planet Manhattan, with ambient traffic disabled |
| Fight | 360 | First enemy attack in the Jersey debris field, with fixed initial state and history |

The runner repeats each workload three times at 800×600 and 1024×768.
The simulation advances by 100 ms of game time per M01a frame and one
sixtieth of a second per frame elsewhere. All CSV timings are elapsed wall
clock milliseconds. Simulation includes synchronous loads that happen during
a tick. Scene building covers animated geometry, lights, HUD and texture cache
invalidation. Direct3D submission includes driver calls and texture uploads.
Present measures the duration of the call and can include driver or GPU waits.
The frame total also includes scene destruction. It excludes window messages
and has no artificial sleep. The ratio between resolutions helps distinguish
pixel-dependent costs from simulation and geometry, with no GPU timestamp
queries.

The output directory keeps each raw CSV, the trial logs, a system snapshot,
the build SHA and executable hash, and `summary.json` with median, p95 and
p99 per stage and resolution. Load events include synchronous room and scene
activation, camera script loads, and traced preparation on the landing worker.
These events can overlap and should be read individually. The benchmark warms
the renderer only, so file loads can benefit from the operating system cache on
later repeats. Keep that in mind when comparing the first trial to later ones.
