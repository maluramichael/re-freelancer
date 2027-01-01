"""The XP runner against a stand-in for xpctl: every trial, the idle check and the report, without a machine.

uv run --no-project python -I -m unittest discover -s tools -p test_benchmark_xp.py
"""

import contextlib
import importlib.util
import io
import json
import tempfile
import unittest
from argparse import Namespace
from pathlib import Path, PureWindowsPath

SPEC = importlib.util.spec_from_file_location("benchmark_xp", Path(__file__).with_name("benchmark_xp.py"))
RUNNER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(RUNNER)

FAKE = """
import sys
from pathlib import Path
words = sys.argv[3:]  # after --host <address>
state = Path(__file__).with_name("selection.txt")
frames = {frames}
if words[0] == "ps":
    print({processes!r})
elif words[0] == "run":
    state.write_text(words[-1])
elif words[0] == "get":
    selection = state.read_text()
    scene = selection.split("@")[0]
    rows = ["kind,name,frame,total_ms,simulation_ms,build_ms,submit_ms,present_ms"]
    rows += [f"frame,{{selection}},{{i}},10,1,2,3,4" for i in range(frames[scene])]
    rows += [f"{{kind}},{{name}},,5,,,," for kind, name in
             [("room", "bar" if scene == "bar" else "Cityscape"), ("camera", "a"), ("scene", "b"), ("scene_content", "c")]]
    Path(words[2]).write_text("\\n".join(rows) + "\\n")
"""


class BenchmarkRunner(unittest.TestCase):
    def run_against(self, processes):
        with tempfile.TemporaryDirectory(dir=Path.cwd()) as folder:
            here = Path(folder)
            (here / "xpctl.py").write_text(FAKE.format(frames=RUNNER.SCENES, processes=processes))
            (here / "freelancer.exe").write_bytes(b"MZ")
            args = Namespace(xpctl=here / "xpctl.py", host="xp", exe=here / "freelancer.exe", revision="0" * 40,
                             game=PureWindowsPath(r"E:\Games\Freelancer"),
                             remote_root=PureWindowsPath(r"E:\Benchmarks"), output=here / "out")
            with contextlib.redirect_stdout(io.StringIO()):
                RUNNER.run(args)
            return json.loads((here / "out" / "summary.json").read_text())

    def test_an_idle_machine_gives_a_report_in_either_language(self):
        for nothing in ("no process with 'freelancer'", "kein Prozess mit 'freelancer'"):
            report = self.run_against(nothing)
            self.assertEqual(report["city"]["800x600"]["frames"], 360 * RUNNER.REPEATS)
            self.assertEqual(report["fight"]["1024x768"]["cost_order"][0], "present_ms")

    def test_a_running_game_stops_the_run(self):
        with self.assertRaisesRegex(RuntimeError, "running on XP"):
            self.run_against("  1234     51200 KB  freelancer.exe")


if __name__ == "__main__":
    unittest.main()
