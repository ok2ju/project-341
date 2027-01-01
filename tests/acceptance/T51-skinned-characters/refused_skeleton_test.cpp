#include "rig.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using rig::Rig;

namespace {

// The model of rig::wave with more bones below `root`, `bones` in all.
Rig withBones(int bones) {
    Rig rig = rig::wave();
    std::string children = "2";
    while (static_cast<int>(rig.bones.size()) < bones) {
        const int node = static_cast<int>(rig.bones.size()) + 1;
        rig.nodes += std::format(R"(,{{"name":"more {}"}})", node);
        children += std::format(",{}", node);
        rig.bones.push_back(node);
        rig.toBones.emplace_back(1.0f);
    }
    rig.nodes = gltf::replaced(rig.nodes, R"("children":[2])", R"("children":[)" + children + "]");
    return rig;
}

template <typename Edit> std::string changed(Edit edit) {
    Rig rig = rig::wave();
    edit(rig);
    return rig::textOf(rig);
}

// The file of rig::wave with `from` changed to `to` in its JSON text.
std::string replacedIn(std::string_view from, std::string_view to) {
    return gltf::replaced(rig::textOf(rig::wave()), from, to);
}

} // namespace

// Criterion R2, and the worry "a broken skeleton in a file that crashes the loader". Each row has
// one fault, and the file without the fault loads.
TEST_CASE("loadModel: a broken skeleton or clip is refused with the path and gives no part of a "
          "model (table: 22 faults)") {
    const Model good = gltf::goodModel(gltf::write("t51_r2_good.gltf", rig::textOf(rig::wave())));
    REQUIRE(good.bones.size() == 2U);
    REQUIRE(good.clips.size() == 1U);
    const Model full =
        gltf::goodModel(gltf::write("t51_r2_full.gltf", rig::textOf(withBones(kMaxBones))));
    CHECK(full.bones.size() == static_cast<std::size_t>(kMaxBones));

    // A sum that is off by less than 0.01 is no fault. The loader divides the weights by it.
    const Model rounded = gltf::goodModel(
        gltf::write("t51_r2_rounded.gltf", changed([](Rig &rig) { rig.weights[8] = 0.495f; })));
    REQUIRE(rounded.meshes.size() == 1U);
    REQUIRE(rounded.meshes[0].vertices.size() == 3U);
    const glm::vec4 weights = rounded.meshes[0].vertices[2].weights;
    CHECK_NEAR(weights.x + weights.y + weights.z + weights.w, 1.0f);

    constexpr float kNoNumber = std::numeric_limits<float>::quiet_NaN();
    struct Row {
        std::string_view name;
        std::string content;
    };
    const Row rows[] = {
        {"one bone too many", rig::textOf(withBones(kMaxBones + 1))},
        // The second skin is whole: with no bind matrices, each of them is the identity.
        {"two skins", replacedIn(R"(}],"animations")", R"(},{"joints":[1,2]}],"animations")")},
        // The place of `tip` as a matrix, and no track for it.
        {"a bone with a matrix", changed([](Rig &rig) {
             rig.nodes =
                 gltf::replaced(rig.nodes, R"("name":"tip","translation":[0,5,0])",
                                R"("name":"tip","matrix":[1,0,0,0,0,1,0,0,0,0,1,0,0,5,0,1])");
             rig.tracks.resize(1);
         })},
        {"a bone with a flat rest place", changed([](Rig &rig) {
             rig.nodes =
                 gltf::replaced(rig.nodes, R"("name":"tip",)", R"("name":"tip","scale":[1,0,1],)");
         })},
        {"a node between two bones that is no bone", changed([](Rig &rig) {
             rig.nodes = gltf::replaced(rig.nodes, R"("children":[2])", R"("children":[3])") +
                         R"(,{"name":"between","translation":[0,1,0],"children":[2]})";
         })},
        {"a bone that is no node", changed([](Rig &rig) { rig.bones[1] = 99; })},
        {"fewer bind matrices than bones", changed([](Rig &rig) { rig.toBones.pop_back(); })},
        {"a bind matrix that is no number",
         changed([](Rig &rig) { rig.toBones[1][3][0] = kNoNumber; })},
        {"a weight on a missing bone", changed([](Rig &rig) { rig.joints[0] = 2; })},
        {"weights with the sum 0.5", changed([](Rig &rig) { rig.weights[0] = 0.5f; })},
        {"a weight that is no number", changed([](Rig &rig) { rig.weights[0] = kNoNumber; })},
        {"a weight below 0", changed([](Rig &rig) {
             rig.weights[0] = 1.5f;
             rig.weights[1] = -0.5f;
         })},
        {"no bones and no weights for the vertices", changed([](Rig &rig) {
             rig.joints.clear();
             rig.weights.clear();
         })},
        {"bones and weights for two of three vertices", changed([](Rig &rig) {
             rig.joints.resize(8);
             rig.weights.resize(8);
         })},
        // PLAN 10: a vertex has at most 4 weights. 2 and 3 are the accessors of the first set.
        {"a second set of weights",
         changed([](Rig &rig) { rig.moreAttributes = R"(,"JOINTS_1":2,"WEIGHTS_1":3)"; })},
        // A cubic track has three values for each key, so nothing else is wrong with this one.
        {"a cubic track", changed([](Rig &rig) {
             const std::vector<float> once = rig.tracks[0].values;
             rig.tracks[0].interpolation = "CUBICSPLINE";
             rig.tracks[0].values.insert(rig.tracks[0].values.end(), once.begin(), once.end());
             rig.tracks[0].values.insert(rig.tracks[0].values.end(), once.begin(), once.end());
         })},
        {"a time below 0", changed([](Rig &rig) { rig.tracks[0].times = {-1, 0.5f, 2}; })},
        {"times that go back", changed([](Rig &rig) { rig.tracks[0].times = {0, 2, 0.5f}; })},
        {"fewer values than times", changed([](Rig &rig) { rig.tracks[0].values.resize(6); })},
        {"a value that is no number",
         changed([](Rig &rig) { rig.tracks[0].values[3] = kNoNumber; })},
        {"a turn of length 0",
         changed([](Rig &rig) { rig.tracks[1].values = {0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1}; })},
        {"a track on a node that is no bone", changed([](Rig &rig) { rig.tracks[0].node = 0; })},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const std::string path = gltf::write("t51_r2_row.gltf", row.content);
        gltf::checkRefused(path);
        const ModelResult result = loadModel(path);
        CHECK(result.model.bones.empty());
        CHECK(result.model.clips.empty());
    }
}
