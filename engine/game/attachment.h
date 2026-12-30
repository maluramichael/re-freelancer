// The equipment on the outside of the player's ship as models: each piece hangs with its own hardpoint HP_child on the
// one of the ship it is mounted on (rooms: freelancer.exe 0x004581b0 and 0x00457fe0, flight: common.dll 0x062932a0).
#pragma once
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "data/loadout.h"
#include "data/moving.h"
#include "data/scenery.h"
#include "render/scene.h"

namespace fl {

// Which distances switch the levels of detail: LODranges of the INI files, as in flight, or those of the model itself,
// as in the rooms, which load the model file alone.
enum class LevelsBy { Ini, Model };

// Throws std::runtime_error on damaged files.
std::unique_ptr<Asset> load_equipment(const EquipmentLook& look, LevelsBy levels);
// From the hardpoint of the ship to the model, which is held by its own.
Mat4 from_seat(const Model& equipment, const EquipmentLook& look);

struct Attachment {
    std::shared_ptr<const Asset> asset;
    Mat4 place;  // in the ship's own space, at rest
    bool aims = false;
};

void add_attachment(Scene& scene, const Attachment& piece, const Mat4& hull);

// Keeps what it has loaded.
class AttachmentLibrary {
public:
    explicit AttachmentLibrary(Install install) : install_(std::move(install)) {}

    // What sits inside, has no model or names a hardpoint the ship does not have is left out.
    std::vector<Attachment> of(const Model& ship, const std::vector<Mounted>& equipment, LevelsBy levels);

private:
    std::shared_ptr<const Asset> asset(const std::string& item, const EquipmentLook& look, LevelsBy levels);

    Install install_;
    bool read_ = false;
    std::map<std::string, EquipmentLook> looks_;
    std::map<std::pair<std::string, LevelsBy>, std::shared_ptr<const Asset>> assets_;  // nullptr: it cannot be read
};

}  // namespace fl
