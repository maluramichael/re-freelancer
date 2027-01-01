"""Table and settings of tools/affected.py for re-freelancer (the engine is a copy of re-playbook templates/tools)."""

from pathlib import Path

EVERYTHING = "*"

SOURCES = r"(engine|app|launcher|pilot|setup|tests)/.+\.(cpp|h|mm)$"  # C++ read for the include graph
INCLUDE_DIRS = ("engine", "pilot", "launcher", "setup", "app", "")  # after the folder of the including file
TESTS = r"tests/[^/]+\.cpp$"  # the test sources, each with its cases
CASE = r"^(?:RE_TEST|RE_TEST_DATA|RE_TEST_NEEDS|FL_LONG_FLIGHT)\((\w+)\)"
# Tests that start a program (FREELANCER_EXE, the launcher beside the test) need all its code.
STARTS = {
    r"tests/test_(front_end|options|showcase)\.cpp$": ("app/main.cpp",),
    r"tests/test_launcher(_program)?\.cpp$": ("launcher/main.cpp", "app/main.cpp"),
}
SMOKE = ()  # every case without game data runs anyway, in one process (2 s)

# The normal build of the project, so --run finds what the work before it has built.
PROGRAM = {"win32": ".local/bin/freelancer_test.exe", "darwin": ".local/bin-mac/freelancer_test",
           "linux": ".local/bin-linux/freelancer_test"}
BUILD = {"win32": [["uv", "run", "--no-project", "python", "-I", "tools/build.py", "--no-test"]],
         "darwin": [["sh", "tools/build-mac.sh"]], "linux": [["sh", "tools/build-linux.sh"]]}
# --record, Windows only: a Release build of its own with a linker map, which tells what each case ran.
RECORD_DIR = ".local/build-record"
RECORD_PROGRAM = f"{RECORD_DIR}/bin/Release/freelancer_test.exe"
RECORD_BUILD = [["cmake", "-S", ".", "-B", RECORD_DIR, "-G", "Visual Studio 17 2022", "-A", "Win32", "-T", "v141_xp",
                 "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO /MAP /OPT:REF /OPT:NOICF",
                 f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY={Path(__file__).resolve().parent.parent.as_posix()}/{RECORD_DIR}/bin"],
                ["cmake", "--build", RECORD_DIR, "--config", "Release", "--target", "freelancer_test", "--", "/nologo",
                 "/v:minimal", "/m:4", "/p:XPDeprecationWarning=false"]]
CACHE = {"win32": ".local/build/CMakeCache.txt", "darwin": ".local/build-mac/CMakeCache.txt",
         "linux": ".local/build-linux/CMakeCache.txt"}
GAME = ".local/game"  # in the main work tree
GAME_FILE = "EXE/Freelancer.ini"
ENV = {"FREELANCER_BACKGROUND": "1", "FREELANCER_TEST_TIMEOUT_S": "3600"}
CASE_TIMEOUT_S = 3700

# (pattern at the start of the path, tests, reason); the first that matches wins. Tests: EVERYTHING, or a tuple of
# test sources and patterns of case names. A C++ source also selects what the include graph gives.
RULES = (
    (r"(docs|progress)/|[^/]+\.md$|LICENSE$|NOTICE$|\.github/|\.githooks/|\.clang-format$|\.clang-tidy$|"
     r"\.editorconfig$|\.gitignore$|\.recomp\.json$|\.sauber-basis\.json$|tools/release-notes\.md$",
     (), "documentation and settings of the checks"),
    (r"(.*/)?CMakeLists\.txt$|cmake/|\.gitattributes$|tests/lsan\.supp$", EVERYTHING, "build system"),
    (r"tools/(affected|affected_rules|build|test_cases|machine)\.py$|tools/build-(mac|linux)\.sh$", EVERYTHING,
     "builds or runs the tests"),
    (r"tools/", (), "tool, its own tests are tools/test_*.py"),
    (r"app/options\.cpp$|engine/config/settings\.cpp$", ("tests/test_launcher.cpp",), "read as text by the test"),
    (r"launcher/art/", ("tests/test_launcher.cpp", "tests/test_launcher_program.cpp"), "picture built into the launcher"),
    (r"(app|launcher)/.*\.(rc|ico)$", (), "resources of the Windows programs, no test reads them"),
    (r"setup/(setup|installer|game_hooks)\.(cpp|h)$|setup/setup\.(rc|manifest)$", (),
     "the setup program, tested by tools/setup_test.py"),
)
