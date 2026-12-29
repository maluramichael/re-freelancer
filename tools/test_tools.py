"""Tests of the logic of the tools:

    uv run --no-project --with pillow python -I tools/test_tools.py

Template: re-playbook/templates/tools/test_tools.py, plus the time limit and the parts of prove.py.
"""
from __future__ import annotations

import contextlib
import io
import os
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import build
import build_setup
import check
import check_names
import check_recomp
import machine
import prove
import release
import setup_test

try:
    import make_icon
except ImportError:  # no pillow
    make_icon = None

RECOMP = b'{"game": "g", "system": "s", "type": "port", "status": "playable"%s}'


class Machine(unittest.TestCase):
    @unittest.skipUnless(machine.WINDOWS, "named mutexes")
    def test_a_taken_mutex_stops_after_the_limit_and_a_killed_holder_frees_it(self):
        name = f"re-test-slot-{os.getpid()}"
        hold = (f"import sys, time; sys.path.insert(0, {str(TOOLS)!r}); import machine\n"
                f"with machine.mutex(({name!r},), 10, 'busy'): print('held', flush=True); time.sleep(60)")
        with subprocess.Popen([sys.executable, "-c", hold], stdout=subprocess.PIPE, encoding="utf-8") as holder:
            self.assertEqual(holder.stdout.readline().strip(), "held")
            begin = time.monotonic()
            with self.assertRaisesRegex(SystemExit, "busy"), machine.mutex((name,), 1.5, "busy"):
                pass
            self.assertLess(time.monotonic() - begin, 5)
            holder.kill()
            holder.wait()
        with machine.mutex((name,), 5, "busy"):  # abandoned: ours
            pass

    @unittest.skipUnless(machine.WINDOWS, "taskkill")
    def test_the_time_limit_ends_the_whole_tree(self):
        self.assertEqual(machine.limited([sys.executable, "-c", "raise SystemExit(3)"], 60), 3)
        parent = ("import subprocess, sys; "
                  "subprocess.run([sys.executable, '-c', 'import time; time.sleep(60)'])")
        begin = time.monotonic()
        # The grandchild holds the pipe: it only closes when the whole tree is gone.
        read, write = os.pipe()
        self.assertIsNone(machine.limited([sys.executable, "-c", parent], 2, stdout=write))
        os.close(write)
        self.assertEqual(os.read(read, 1), b"")
        os.close(read)
        self.assertLess(time.monotonic() - begin, 30)


class Check(unittest.TestCase):
    def test_steps(self):
        self.assertEqual(check.options([]).steps, ["format", "tidy", "asan", "linux"])
        self.assertEqual(check.options(["--full"]).steps, list(check.STEPS))
        self.assertEqual(check.options(["--only", "format,tidy"]).steps, ["format", "tidy"])
        self.assertEqual(check.options(["--fix"]).steps, ["format"])
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            check.options(["--only", "test"])

    def test_leaks(self):
        self.assertEqual(check.leak_problem("x\nleaks: 0 bytes in 3 measurements\n"), "")
        self.assertIn("5 bytes", check.leak_problem("leaks: 5 bytes in 3 measurements\n"))
        self.assertIn("nothing", check.leak_problem("all tests passed\n"))

    def test_settings_are_lines_that_check_sh_can_read(self):
        text = (TOOLS / "check.py").read_text(encoding="utf-8")
        for name in ("ARCH", "FOLDERS", "EXTENSIONS", "TEST_EXE", "BACKGROUND_ENV", "DATA_ENV", "BUILD_TARGET", "TIDY_SKIP"):
            self.assertRegex(text, rf'(?m)^{name} = "', name)
        self.assertRegex(text, r"(?m)^TEST_ARGS = \[")


class Names(unittest.TestCase):
    def test_the_same_name_in_two_headers_stops(self):
        with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()) as out:
            (Path(folder) / "engine").mkdir()
            (Path(folder) / "engine/a.h").write_text("namespace a {\nstruct Vertex {\n};\n}  // namespace a\n",
                                                     encoding="utf-8")
            (Path(folder) / "engine/b.h").write_text("struct Vertex {\n};\n", encoding="utf-8")
            check_names.main(Path(folder))
            (Path(folder) / "engine/c.h").write_text("class Vertex : Base {\n", encoding="utf-8")
            with self.assertRaises(SystemExit):
                check_names.main(Path(folder))
        self.assertIn("Vertex: engine/b.h, engine/c.h", out.getvalue())


class Recomp(unittest.TestCase):
    def test_good_and_bad(self):
        self.assertEqual(check_recomp.problems(RECOMP % b""), [])
        bad = "\n".join(check_recomp.problems(RECOMP % b', "version": "1", "notes": "bring your ISO"'))
        self.assertIn("unknown field 'version'", bad)
        self.assertIn("never ROM, ISO", bad)
        self.assertIn("not valid JSON", check_recomp.problems(b"{")[0])


class Windows(unittest.TestCase):
    def test_elsewhere_the_windows_tools_say_so(self):
        with mock.patch.object(machine, "WINDOWS", False):
            for tool in (build.main, build_setup.main, setup_test.main, prove.main):
                with self.assertRaisesRegex(SystemExit, "Windows"):
                    tool([])

    def test_release_wants_three_numbers(self):
        with mock.patch.object(sys, "argv", ["release.py", "1.0"]), self.assertRaisesRegex(SystemExit, "0.3.0"):
            release.main()

    def test_the_line_the_game_prints(self):
        self.assertTrue(prove.has_line("x\r\nstory: success\r\n", "story: success"))
        self.assertFalse(prove.has_line("story: successful\n", "story: success"))

    @unittest.skipUnless(machine.WINDOWS, "Windows processes")
    def test_a_started_process_is_found_watched_and_ended(self):
        with subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"]) as child:
            name = Path(sys.executable).name
            # a venv python.exe starts the real one as its own child
            found = prove.children(os.getpid(), name)
            self.assertIn(child.pid, found)
            process = prove.Process(child.pid)
            self.assertEqual(process.path().name.lower(), name.lower())
            self.assertGreaterEqual(process.private_mb(), 0)  # a venv python.exe is under 1 MB
            self.assertGreater(prove.Process(os.getpid()).private_mb(), 0)
            self.assertFalse(process.ended())
            process.close()
            self.assertIsNotNone(child.wait(30))


@unittest.skipUnless(make_icon, "needs pillow")
class Icon(unittest.TestCase):
    def test_ico_has_all_sizes_as_bmp(self):
        from PIL import Image
        frames = [Image.new("RGBA", (size, size), (1, 2, 3, 255)) for size in make_icon.SIZES]
        data = make_icon.ico(frames)
        self.assertEqual(struct.unpack_from("<HHH", data), (0, 1, 5))
        for i, size in enumerate(make_icon.SIZES):
            width, *_, length, offset = struct.unpack_from("<BBBBHHII", data, 6 + 16 * i)
            self.assertEqual(width, size % 256)
            self.assertEqual(struct.unpack_from("<Iii", data, offset), (40, size, 2 * size))
            self.assertEqual(length, 40 + size * size * 4 + (size + 31) // 32 * 4 * size)


if __name__ == "__main__":
    unittest.main()
