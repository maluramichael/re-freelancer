// The folder of saves and its list, without game data.
#include <fstream>
#include <string>

#include "core/files.h"
#include "data/save_slots.h"
#include "re/test.h"
#include "temp_folder.h"

namespace {

using re::test::check;

void put(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

}  // namespace

RE_TEST(save_folder_is_made) {
    const std::string folder = make_temp_folder("save_folder");
    check(fl::make_folder(folder + "/saves") && fl::make_folder(folder + "/saves"), "made, and there the next time");
    check(!fl::make_folder(folder + "/no/such"), "one level at a time");
    put(folder + "/file", "x");
    check(!fl::make_folder(folder + "/file"), "a file is no folder");
}

RE_TEST(save_slots_are_listed_newest_first) {
    const std::string folder = empty_folder("save_slots_order");
    put(folder + "/autosave.fl", "[Player]\nbase = Li01_01_Base\ntstamp = 27111902,3587643008\n");
    put(folder + "/save-1.fl", "[Player]\nbase = Li01_02_Base\ntstamp = 27111902,3607643008\n");
    put(folder + "/save-2.fl", "[Player]\nbase = Li01_03_Base\ntstamp = 27111902,3597643008\n");
    put(folder + "/save-3.fl", "[Player]\nbase = Li01_04_Base\n");
    const auto slots = fl::list_saves(folder);
    check(slots.size() == 4, "all four");
    check(slots[0].time == 3 && slots[1].time == 2 && slots[2].time == 1 && slots[3].time == 0, "newest first");
    check(slots[2].autosave && !slots[0].autosave && slots[0].player.base == "Li01_02_Base", "what they are");
}

RE_TEST(save_slots_take_the_autosave_of_an_older_version) {
    const std::string folder = empty_save_folder("save_slots_older");
    const std::string older = folder.substr(0, folder.rfind('/') + 1) + "autosave.fl";
    check(fl::list_saves(folder, older).empty(), "no file there, nothing added");
    put(older, "[Player]\nbase = Li01_01_Base\n");
    auto slots = fl::list_saves(folder, older);
    check(slots.size() == 1 && slots[0].file == older && slots[0].autosave, "the old one is listed, as the autosave");
    put(folder + "/autosave.fl", "[Player]\nbase = Li01_02_Base\n");
    slots = fl::list_saves(folder, older);
    check(slots.size() == 1 && slots[0].player.base == "Li01_02_Base", "until the folder has its own");
}

RE_TEST(save_slots_skip_broken_files) {
    const std::string folder = empty_folder("save_slots_broken");
    put(folder + "/good.FL", "[Player]\nbase = Li01_01_Base\n");
    put(folder + "/nothing.fl", "[Player]\nmoney = 5\n");
    put(folder + "/damaged.fl", "BINI and then nothing of it");
    put(folder + "/notes.txt", "[Player]\nbase = Li01_01_Base\n");
    put(folder + "/huge.fl", "[Player]\nbase = Li01_01_Base\n;" + std::string(16 * 1024 * 1024, 'x'));
    make_folder(folder + "/folder.fl");
    const auto slots = fl::list_saves(folder);
    check(slots.size() == 1 && fl::extension(slots[0].file) == ".fl", "only the good one");
    check(fl::list_saves(folder + "/missing").empty(), "no folder, no saves");
}

RE_TEST(save_slots_number_new_files) {
    const std::string folder = empty_folder("save_slots_numbers");
    fl::PlayerState player;
    player.base = "Li01_01_Base";
    const std::string first = fl::write_save(folder, player, "first");
    const std::string second = fl::write_save(folder, player, "second");
    check(first == folder + "/save-1.fl" && second == folder + "/save-2.fl", "counted up: " + second);
    put(folder + "/save-9.fl", "not a save");
    check(fl::write_save(folder, player, "third") == folder + "/save-10.fl", "behind the highest, never over one");
    const auto slots = fl::list_saves(folder);
    check(slots.size() == 3 && slots[0].time > 0, "three, with a time");
    check(slots[2].description == "first" && slots[0].description == "third", "what was said about them");
    check(fl::write_save(first + "/under", player, "x").empty(), "a folder that cannot be made");
}

RE_TEST(save_slot_is_deleted) {
    const std::string folder = empty_folder("save_slots_delete");
    fl::PlayerState player;
    player.base = "Li01_01_Base";
    const std::string file = fl::write_save(folder, player, "gone soon");
    check(fl::delete_save(file) && fl::list_saves(folder).empty(), "gone");
    check(!fl::delete_save(file), "only once");
}
