#include "game/puppet.h"

#include "core/files.h"
#include "core/text.h"

namespace fl {

Puppet::Puppet(const Person& person) {
    add_part(person.body, "");
    add_part(person.head, "hp_neck");
    add_part(person.left, "hp_left b");
    add_part(person.right, "hp_right b");
    const bool walks = false;
    pose({}, walks);
}

void Puppet::add_part(const std::string& path, const char* joint) {
    if (path.empty()) return;
    auto part = std::make_unique<Part>();
    const Utf utf = Utf::parse(read_file(path));
    part->figure = load_figure(utf);
    part->materials.add(utf);
    part->joint = joint;
    parts_.push_back(std::move(part));
}

void Puppet::pose(const std::vector<Layer>& layers, bool walks) {
    for (const auto& part : parts_) {
        part->bones = fl::pose(part->figure, layers, walks);
        if (part->joint.empty()) continue;
        Mat4 there, here;
        const Part& body = *parts_.front();
        part->there = hardpoint_at(body.figure, body.bones, part->joint, there) &&
                      hardpoint_at(part->figure, part->bones, part->joint, here);
        if (part->there) part->place = there * inverse_rigid(here);
    }
}

bool Puppet::find(const std::string& name, Mat4& out) const {
    const std::string wanted = lower(name);
    for (const auto& part : parts_) {
        if (!part->there) continue;
        Mat4 found;
        bool here = hardpoint_at(part->figure, part->bones, wanted, found);
        for (size_t i = 0; !here && i < part->figure.bones.size(); ++i) {
            here = part->figure.bones[i].name == wanted;
            if (here) found = part->bones[i];
        }
        if (!here) continue;
        out = part->place * found;
        return true;
    }
    return false;
}

void Puppet::draw(Scene& scene, const Mat4& place, std::uint32_t shade) {
    for (const auto& part : parts_) {
        if (!part->there) continue;
        skin(part->figure, part->bones, part->posed);
        for (Vertex& vertex : part->posed) vertex.color = shade;
        for (const FigureGroup& group : part->figure.groups) {
            if (group.indices.empty()) continue;
            Draw draw;
            draw.vertices = part->posed.data();
            draw.vertex_count = part->posed.size();
            draw.indices = group.indices.data();
            draw.index_count = group.indices.size();
            draw.world = place * part->place;
            draw.two_sided = true;
            draw.prelit = true;
            if (const Material* material = part->materials.material(group.material)) {
                draw.texture = part->materials.texture(material->texture);
                draw.color = material->color;
            }
            scene.draws.push_back(draw);
        }
    }
}

}  // namespace fl
