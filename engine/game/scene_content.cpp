#include "game/scene_content.h"

#include <cstdio>

#include "core/files.h"
#include "core/load_trace.h"
#include "core/text.h"
#include "data/motion_library.h"

namespace fl {

SceneContent::SceneContent(const Install& install, const std::string& path, bool room_effects, RoomAssets& assets) {
    const LoadTimer loading("scene_content", path);
    script = read_scene_script(parse_script(read_file(path)));
    if (room_effects) return;
    std::set<std::string> wanted;
    for (const SceneEvent& event : script.events)
        if (event.kind == SceneEventKind::Motion) wanted.insert(lower(text_in(&event.props, "animation")));
    motions = load_character_motions(install, wanted);
    people.resize(script.entities.size());
    for (size_t i = 0; i < script.entities.size(); ++i) {
        const SceneEntity& entity = script.entities[i];
        if (entity.kind != SceneEntityKind::Person) continue;
        try {
            const Person person = load_costume(install, lower(entity.template_name));
            if (!person.body.empty()) people[i] = std::make_unique<Puppet>(person, assets);
        } catch (const std::exception& error) {
            std::printf("scene, %s: %s\n", entity.name.c_str(), error.what());
        }
    }
}

}  // namespace fl
