#include "game/puppet.h"

#include "core/text.h"
#include "render/visibility.h"

namespace fl {
namespace {

void legacy_neck(const Figure& figure, const std::vector<Mat4>& pose, Mat4& neck) {
    for (size_t i = 0; i < figure.bones.size(); ++i) {
        const Bone& bone = figure.bones[i];
        if (bone.name != "body_head") continue;
        Mat4 bind;
        if (hardpoint_at(figure, bind_pose(figure), "hp_neck", bind)) neck = pose[i] * inverse_rigid(bone.bind) * bind;
        return;
    }
}

}  // namespace

Puppet::Puppet(const Person& person, RoomAssets& assets) {
    add_part(person.body, "", assets);
    add_part(person.head, "hp_neck", assets);
    add_part(person.left, "hp_left b", assets);
    add_part(person.right, "hp_right b", assets);
    const bool walks = false;
    pose({}, walks);
    for (const auto& part : parts_) part->made = part->place;
}

void Puppet::add_part(const std::string& path, const char* joint, RoomAssets& assets) {
    if (path.empty()) return;
    auto part = std::make_unique<Part>();
    part->asset = assets.figure(path);
    part->joint = joint;
    parts_.push_back(std::move(part));
}

void Puppet::pose(const std::vector<Layer>& layers, bool walks) {
    for (const auto& part : parts_) part->bones = fl::pose(part->asset->figure, layers, walks);
    join();
}

void Puppet::join() {
    for (const auto& part : parts_) {
        if (part->joint.empty()) continue;
        const Part& body = *parts_.front();
        Mat4 there, here;
        const auto meet = [&](const std::string& name) {
            return hardpoint_at(body.asset->figure, body.bones, name, there) &&
                   hardpoint_at(part->asset->figure, part->bones, name, here);
        };
        const bool head = part->joint == "hp_neck";
        const bool at_head = head && meet("hp_head");
        part->there = at_head || meet(part->joint);
        if (!part->there) continue;
        if (head && !at_head) legacy_neck(body.asset->figure, body.bones, there);
        part->place = there * inverse_rigid(here);
        const Mat4 into = inverse_rigid(part->place);
        for (const FigureHardpoint& point : part->asset->figure.hardpoints) {
            if (point.external && hardpoint_at(body.asset->figure, body.bones, point.name, there))
                part->bones[static_cast<size_t>(point.bone)] = into * there * inverse_rigid(point.local);
        }
    }
}

int Puppet::depth(const std::string& bone) const {
    for (const auto& part : parts_) {
        const std::vector<Bone>& bones = part->asset->figure.bones;
        for (size_t i = 0; i < bones.size(); ++i) {
            if (bones[i].name != bone) continue;
            int steps = 0;
            for (int at = bones[i].parent; at >= 0; at = bones[static_cast<size_t>(at)].parent) ++steps;
            // The head and what is in it hang on the body, further out than any joint of the body itself.
            return part->joint == "hp_neck" ? steps + static_cast<int>(parts_.front()->asset->figure.bones.size())
                                            : steps;
        }
    }
    return 0;
}

void Puppet::aim(std::vector<Aim> aims) {
    std::stable_sort(aims.begin(), aims.end(),
                     [this](const Aim& a, const Aim& b) { return depth(a.bone) < depth(b.bone); });
    for (const Aim& one : aims) aim_one(one);
}

void Puppet::aim_one(Aim aim) {
    constexpr Vec3 kAhead{0, 0, -1};  // people face -z
    for (const auto& part : parts_) {
        if (!part->there) continue;
        for (size_t i = 0; i < part->asset->figure.bones.size(); ++i) {
            if (part->asset->figure.bones[i].name != aim.bone) continue;
            // An axis that points into the back of the head as the figure is made stands for its opposite (the eyes).
            if (dot(transform_direction(part->made * part->asset->figure.bones[i].bind, aim.front), kAhead) < -0.5f)
                aim.front = aim.front * -1.0f;
            const Mat4 into = inverse_rigid(part->place);
            aim.target = transform_point(into, aim.target);
            aim.upward = transform_direction(into, aim.upward);
            fl::aim(part->asset->figure, part->bones, aim);
            join();
            return;
        }
    }
}

bool Puppet::find(const std::string& name, Mat4& out) const {
    const std::string wanted = lower(name);
    for (const auto& part : parts_) {
        if (!part->there) continue;
        Mat4 found;
        bool here = hardpoint_at(part->asset->figure, part->bones, wanted, found);
        for (size_t i = 0; !here && i < part->asset->figure.bones.size(); ++i) {
            here = part->asset->figure.bones[i].name == wanted;
            if (here) found = part->bones[i];
        }
        if (!here) continue;
        out = part->place * found;
        return true;
    }
    return false;
}

void Puppet::draw(Scene& scene, const Mat4& place, const Lighting& lighting, LitBy by) {
    Bounds3 bounds;
    for (const auto& part : parts_) {
        if (!part->there) continue;
        skin(part->asset->figure, part->bones, part->posed);
        const Mat4 world = place * part->place;
        for (const Vertex& vertex : part->posed) bounds.include(transform_point(world, vertex.position));
    }
    low_ = bounds.low;
    high_ = bounds.high;
    if (!in_view(scene, bounds)) return;
    for (const auto& part : parts_) {
        if (!part->there) continue;
        const Mat4 world = place * part->place;
        for (Vertex& vertex : part->posed) {
            const Vec3 point = transform_point(world, vertex.position);
            const Vec3 normal = normalize(transform_direction(world, vertex.normal));
            vertex.color = argb(light_at(lighting, point, normal, by));
        }
        for (const FigureGroup& faces : part->asset->figure.groups) {
            if (faces.indices.empty()) continue;
            Draw draw;
            draw.vertices = part->posed.data() + faces.vertices.first;
            draw.vertex_count = faces.vertices.count;
            draw.indices = faces.indices.data();
            draw.index_count = faces.indices.size();
            draw.world = world;
            draw.two_sided = true;
            draw.prelit = true;
            if (const Material* material = part->asset->materials.material(faces.material)) {
                draw.texture = part->asset->materials.texture(material->texture);
                draw.color = material->color;
            }
            scene.draws.push_back(draw);
        }
    }
}

}  // namespace fl
