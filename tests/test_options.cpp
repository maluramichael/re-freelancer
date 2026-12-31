// The command line of freelancer: what it refuses, what it takes, and how the program ends on it.
#include <sstream>
#include <string>
#include <vector>

#include "app/options.h"
#include "core/files.h"
#include "re/file.h"
#include "re/launcher/system.h"
#include "re/test.h"
#include "temp_folder.h"

using re::test::check;

namespace {

Options read(const std::vector<std::string>& args) {
    return read_options(".", args);
}

re::launcher::RunResult run_program(const std::vector<std::string>& args) {
    re::launcher::Run program;
    program.exe = FREELANCER_EXE;
    program.args = args;
    program.capture = true;
    program.timeout_ms = 60000;  // a game that starts instead would wait for its player
    return re::launcher::run(program);
}

}  // namespace

RE_TEST(options_refuse_an_unknown_switch) {
    check(read({"-nosuch"}).error == "unknown switch -nosuch", "a mistyped switch");
    check(read({"-check", "-Shot", "a.bmp"}).error == "unknown switch -Shot", "the case counts");
    check(read({"word"}).error.empty(), "what is no switch is left alone");
}

RE_TEST(options_refuse_a_missing_value) {
    check(read({"-data"}).error == "-data needs a value", "last argument");
    const Options options = read({"-at", "-nosuch"});
    check(options.error.empty() && options.at == "-nosuch", "a value is not looked at as a switch");
}

RE_TEST(options_take_every_switch_of_the_table) {
    std::istringstream lines(help_text());
    int rows = 0;
    for (std::string line; std::getline(lines, line); ++rows) {
        const std::string name = line.substr(0, line.find(' '));
        // 1 is a value for a switch that takes one, and no switch or value of the next for one that does not.
        const std::string error = read({name, "1"}).error;
        check(error.empty(), name + ": " + error);
    }
    check(rows >= 18, "a line per switch");
}

RE_TEST(options_keep_skipintro_zero) {
    check(read({"-skipintro"}).skip_films, "leaves the films out");
    const Options options = read({"-skipintro", "0", "-check"});
    check(options.error.empty() && options.play_films && !options.skip_films && options.check, "0 shows them");
}

RE_TEST(program_ends_with_2_on_an_unknown_switch) {
    const re::launcher::RunResult result = run_program({"-nosuch"});
    check(result.started && !result.timed_out && result.exit_code == 2, "exit code 2");
    check(result.output.find("freelancer: unknown switch -nosuch") != std::string::npos, result.output);
}

RE_TEST(program_prints_help) {
    const re::launcher::RunResult result = run_program({"-help"});
    check(result.started && !result.timed_out && result.exit_code == 0, "exit code 0");
    check(result.output.find("-showcase-nomusic") != std::string::npos, result.output);
}

// The whole way of a folder from the command line to the files in it.
RE_TEST(report_program_reads_a_game_folder_with_any_name) {
    const std::string root = make_temp_folder("freelancer-test-program");
    const std::string game = root + "/Spi\xc3\xa4l \xd0\x96";
    for (const char* folder : {"", "/EXE", "/DATA"}) make_folder(game + folder);
    const std::string ini = "[Freelancer]\ndata path = ..\\DATA\n";
    const std::string files[] = {game + "/EXE/Freelancer.ini", game + "/DATA/one.ini"};
    for (const std::string& file : files) check(fl::write_file(file, ini.data(), ini.size()), "written " + file);
    const re::launcher::RunResult result = run_program({"-data", game, "-check"});
    check(result.started && !result.timed_out && result.exit_code == 0, "exit code 0");
    check(result.output.find("INI read: 1,") != std::string::npos, result.output);
    for (const std::string& file : files) fl::remove_file(file);
    for (const char* folder : {"/EXE", "/DATA", ""}) re::remove_dir(game + folder);
    re::remove_dir(root);
}
