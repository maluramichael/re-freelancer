"""Tests of the order in which tools/test_cases.py starts the cases:

    uv run --no-project python -I tools/test_test_cases.py

tools/test_tools.py tests the rest of run_each; it comes from re-playbook/templates and stays as it is there.
"""
from __future__ import annotations

import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import test_cases

# Stands in for freelancer_test: --list, else <game folder> =<case>, and the case takes as long as its name says.
PROGRAM = """
import sys, time
if sys.argv[1] == "--list":
    sys.exit(print("quick", "slow", sep="\\n"))
name = sys.argv[2][1:]
print(f"== {name}", flush=True)
time.sleep(1.5 if name == "slow" else 0)
"""


class Order(unittest.TestCase):
    def test_the_longest_case_of_the_last_run_starts_first(self):
        with tempfile.TemporaryDirectory() as name:
            file = Path(name) / test_cases.SECONDS_FILE
            names = ["short", "long", "middle", "new"]
            self.assertEqual(test_cases.longest_first(names, file), names, "without a last run: as listed")
            file.write_text('{"short": 0.1, "long": 972.0, "middle": 30.5, "gone": 99}', encoding="utf-8")
            self.assertEqual(test_cases.longest_first(names, file), ["new", "long", "middle", "short"])
            file.write_text("{", encoding="utf-8")
            self.assertEqual(test_cases.longest_first(names, file), names, "a broken file: as listed")

    def test_a_run_records_its_times_and_the_next_starts_the_slow_case_first(self):
        with tempfile.TemporaryDirectory() as name, contextlib.redirect_stdout(io.StringIO()) as out:
            folder = Path(name)
            (folder / "program.py").write_text(PROGRAM, encoding="utf-8")
            program = [sys.executable, "-I", folder / "program.py"]
            with mock.patch.object(test_cases, "GRACE_S", 0):
                test_cases.run_each(program, folder, folder, seconds=10, jobs=1)
                seconds = json.loads((folder / test_cases.SECONDS_FILE).read_text(encoding="utf-8"))
                second = out.getvalue()
                test_cases.run_each(program, folder, folder, seconds=10, jobs=1)
        self.assertEqual(sorted(seconds), ["quick", "slow"])
        self.assertGreater(seconds["slow"], seconds["quick"])
        first_run, second_run = second, out.getvalue()[len(second):]
        self.assertLess(first_run.index("ok   quick"), first_run.index("ok   slow"), "first run: as listed")
        self.assertLess(second_run.index("ok   slow"), second_run.index("ok   quick"), "then the slow one first")


if __name__ == "__main__":
    unittest.main()
