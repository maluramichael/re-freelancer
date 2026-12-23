// What re-freelancer-launcher adds to the launcher of anvil (re::launcher): the controls of this game, its ini file,
// its game folder, its key names and its box. One control per setting of freelancer.ini, per key binding and per start
// switch of freelancer.exe (tests/test_launcher.cpp holds this).
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "re/launcher/box_view.h"

namespace fl::launcher {

re::launcher::Info info();
// Colours, our own icon and our own picture: nothing of the game is in it.
re::launcher::ui::Theme theme();

// The box, storing keys under the names of freelancer.ini.
class View : public re::launcher::ui::BoxView {
public:
    using BoxView::BoxView;

protected:
    std::string key_name(const re::launcher::ui::KeyInput& input) const override;
};

class Launcher : public re::launcher::Launcher {
public:
    using re::launcher::Launcher::Launcher;

    void finished(const std::string& id) override;

protected:
    void declare() override;
    std::vector<std::string> folder_candidates() override;
    re::launcher::FolderState check_folder(const std::string& folder) override;
    std::optional<std::string> read_value(const re::launcher::Control& control, const re::launcher::IniFile& ini,
                                          const re::launcher::IniRef& ref) override;
    bool write_value(const re::launcher::Control& control, re::launcher::IniFile& ini,
                     const std::string& ini_id) override;
    void pressed(const std::string& id, re::launcher::Progress& progress) override;
    re::launcher::RunResult run_engine(const re::launcher::Run& r) override;

private:
    void add_game_pages();
    void add_keys();
    void add_workshop();

    std::string report_;  // of the installation check, written by its worker thread
};

}  // namespace fl::launcher
