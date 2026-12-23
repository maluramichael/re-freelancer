// The tunnel between two systems: a tube around the ship with the sizes and colours of its [gate_tunnel].
#pragma once
#include <vector>

#include "assets/mesh.h"
#include "data/jump.h"
#include "render/scene.h"

namespace fl {

class JumpTunnel {
public:
    // The tube around a ship at `hull`, `time` seconds into the tunnel. The scene must not outlive the next call.
    void add(Scene& scene, const GateTunnel& tunnel, const Mat4& hull, double time);

private:
    std::vector<Vertex> vertices_;
    std::vector<std::uint16_t> indices_;
};

}  // namespace fl
