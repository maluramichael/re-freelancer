#include <cmath>
#include <utility>

#include "re/test.h"
#include "render/model_scene.h"

RE_TEST(model_visibility_keeps_parts_touching_the_view) {
    fl::Model model;
    fl::VMesh mesh;
    mesh.vertices = {{{-0.5f, -0.5f, 0}}, {{0.5f, -0.5f, 0}}, {{0, 0.5f, 0}}};
    mesh.indices = {0, 1, 2};
    mesh.groups = {{0, 3, 0, {0, 3}}};
    model.meshes.emplace(1, std::move(mesh));
    const fl::MeshRef level{1, 0, 0, 1, {}, 1, 1};
    model.parts = {{"root", {}, {level}}, {"wing", fl::translation({3, 0, 0}), {level}}};
    model.rest_bounds = {{1.5f, 0, 0}, 2.5f};
    const fl::MaterialLibrary materials;
    fl::Scene scene;
    scene.projection = fl::perspective(3.14159265f / 2, 1, 1, 100);
    fl::add_model(scene, model, materials, fl::translation({0, 0, 5}));
    re::test::check(scene.draws.empty(), "the model behind the near plane contributes no draw");
    fl::add_model(scene, model, materials, fl::translation({0, 0, -200}));
    re::test::check(scene.draws.empty(), "the model beyond the far plane contributes no draw");

    const float edge = 5 + std::sqrt(2.0f);
    fl::add_model(scene, model, materials, fl::translation({edge, 0, -5}));
    re::test::check(scene.draws.size() == 1, "the tangent root stays, the wing lies outside");
    scene.draws.clear();

    fl::ModelJoint joint;
    joint.kind = fl::ModelJoint::Kind::Slide;
    joint.origin = {3, 0, 0};
    joint.axis = {1, 0, 0};
    joint.low = -10;
    model.joints.emplace("wing", joint);
    fl::Posed moved{fl::translation({12, 0, -5}), {}};
    moved.pose.angles["wing"] = -10;
    fl::add_model(scene, model, materials, moved);
    re::test::check(scene.draws.size() == 1, "a moving part can enter the view beyond the resting bounds");

    scene.draws.clear();
    scene.culling = fl::Culling::None;
    fl::add_model(scene, model, materials, fl::translation({0, 0, 5}));
    re::test::check(scene.draws.size() == 2, "scene inspection can count both parts behind the camera");
}
