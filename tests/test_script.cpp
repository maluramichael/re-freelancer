// Scene scripts: both forms, and in the game data that every one of them can be read.
#include <string>

#include "core/files.h"
#include "data/install.h"
#include "data/script.h"
#include "re/test.h"

namespace {
using re::test::check;
}

RE_TEST(script_text_gives_tables_and_constants) {
    const std::string source =
        "duration = 2.5 -- seconds\r\nentities = { { name = \"a\\b\", flags = LIT + DYN,\r\n"
        "pos = { -1, 2, 3 } }, }\r\n";
    const fl::ScriptValue script = fl::parse_script(fl::Bytes(source.begin(), source.end()));
    check(script.find("duration")->number == 2.5, "number");
    const fl::ScriptValue& entity = script.find("Entities")->items.at(0);
    check(entity.find("name")->text == "a\\b" && entity.find("flags")->text == "LIT+DYN", "string and flags");
    const fl::ScriptValue& pos = *entity.find("pos");
    check(pos.items.size() == 3 && pos.items[0].number == -1 && pos.items[2].number == 3, "list");
}

#ifdef _WIN32
RE_TEST_DATA(data_scripts_all_load) {
    const fl::Install install = fl::open_install(game_dir);
    size_t scripts = 0;
    size_t entities = 0;
    std::string broken;
    for (const std::string& path : fl::list_files(fl::resolve(install.data_dir, "scripts"))) {
        if (fl::extension(path) != ".thn") continue;
        ++scripts;
        try {
            const fl::ScriptValue script = fl::parse_script(fl::read_file(path));
            const fl::ScriptValue* list = script.find("entities");
            if (list) entities += list->items.size();
            if (!list) broken += " " + path + " (no entities)";
        } catch (const std::exception& error) {
            broken += " " + path + " (" + error.what() + ")";
        }
    }
    check(broken.empty(), "broken:" + broken.substr(0, 600));
    check(scripts > 1400 && entities > 20000, std::to_string(scripts) + " scripts, " + std::to_string(entities));
}
#endif
