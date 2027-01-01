#include "render/model_file.h"

#include "acceptance/T49-model-loading/gltf_text.h"
#include "acceptance/T51-skinned-characters/rig.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

// The refusals of loadModel that the acceptance tests of T49 and T51 do not reach.

namespace {

// One node with one triangle and one material. `more` holds more members of the file.
gltf::File triangleFile(std::vector<float> uvs = {0, 0, 1, 0, 0, 1}, std::string_view more = "") {
    gltf::File file;
    const gltf::Primitive parts{.positions = file.floats(3, {0, 0, 0, 1, 0, 0, 0, 1, 0}),
                                .normals = file.floats(3, {0, 0, 1, 0, 0, 1, 0, 0, 1}),
                                .uvs = file.floats(2, uvs),
                                .indices = file.indices({0, 1, 2}),
                                .material = 0};
    file.members = R"("nodes":[{"mesh":0}],"meshes":[{"primitives":[)" + gltf::primitive(parts) +
                   R"(]}],"materials":[{"pbrMetallicRoughness":{"roughnessFactor":0.5}}])" +
                   std::string(more);
    return file;
}

struct Row {
    std::string_view name;
    std::string content;
    std::string_view reason; // a part of the message, so that no other check refuses the file
};

// ctest can run two cases at the same time, so each case has its own `file`.
void checkRows(std::string_view file, const std::vector<Row> &rows) {
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const std::string path = gltf::write(file, row.content);
        gltf::checkRefused(path);
        CHECK(loadModel(path).message.find(row.reason) != std::string::npos);
    }
}

constexpr float kNoNumber = std::numeric_limits<float>::quiet_NaN();

std::string changedRig(const std::function<void(rig::Rig &)> &change) {
    rig::Rig rig = rig::wave();
    change(rig);
    return rig::textOf(rig);
}

} // namespace

// Each row fails when its own check is gone. cgltf reads outside its memory for some of them
// (decision 722).
TEST_CASE("model file: sizes and places that cgltf does not check are refused") {
    const gltf::File file = triangleFile();
    const std::string good = file.text();
    gltf::goodModel(gltf::write("unit_sizes_good.gltf", good));

    const std::string huge = "4611686018427387904"; // 2^62: four times this number is 0
    const std::string view = R"({"buffer":0,"byteOffset":0,"byteLength":36)";
    const std::string positions = R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3")";
    const std::string indices = R"("bufferView":3,"componentType":5123,"count":3)";
    // The accessor of the positions with a sparse part. `places` and `values` hold more members of
    // the two parts of it.
    const auto sparse = [&](std::string_view count, std::string_view places,
                            std::string_view values = "") {
        return gltf::replaced(
            good, positions,
            positions + std::format(R"(,"sparse":{{"count":{},"indices":{{"bufferView":3,{}}},)"
                                    R"("values":{{"bufferView":1{}}}}})",
                                    count, places, values));
    };
    const std::string_view outside = "an accessor points outside its data";
    const std::string_view viewOutside = "a buffer view points outside its buffer";
    const std::string_view notAligned = "does not start at a multiple";
    checkRows(
        "unit_sizes_row.gltf",
        {
            {"a buffer that is too large",
             gltf::replaced(good, std::format(R"("byteLength":{},"uri")", file.binary.size()),
                            R"("byteLength":1073741825,"uri")"),
             "its data are too large"},
            {"a buffer with no data", file.json(""), "a buffer has no data"},
            {"a view that starts after its buffer",
             gltf::replaced(good, view, R"({"buffer":0,"byteOffset":100000,"byteLength":36)"),
             viewOutside},
            {"a view that ends after its buffer",
             gltf::replaced(good, view, R"({"buffer":0,"byteOffset":0,"byteLength":36000)"),
             viewOutside},
            {"a step from vertex to vertex that overflows",
             gltf::replaced(good, view, view + R"(,"byteStride":)" + huge), viewOutside},
            {"a step that is no multiple of 4",
             gltf::replaced(good, view, view + R"(,"byteStride":6)"), notAligned},
            {"a start that overflows",
             gltf::replaced(good, positions, positions + R"(,"byteOffset":)" + huge), outside},
            {"a start that is no multiple of 4",
             gltf::replaced(good, positions, positions + R"(,"byteOffset":2)"), notAligned},
            {"a count that overflows",
             gltf::replaced(good, indices,
                            R"("bufferView":3,"componentType":5125,"count":4611686018427387905)"),
             outside},
            {"a sparse count that overflows", sparse(huge, R"("componentType":5125)"), outside},
            {"sparse places with a start that overflows",
             sparse("1", R"("componentType":5123,"byteOffset":)" + huge), outside},
            {"sparse values with a start that overflows",
             sparse("1", R"("componentType":5123)", R"(,"byteOffset":)" + huge), outside},
            {"sparse places with a start that is no multiple of 4",
             sparse("1", R"("componentType":5125,"byteOffset":2)"), notAligned},
            {"a sparse accessor", sparse("1", R"("componentType":5123)"),
             "a mesh has a sparse accessor"},
            {"texture coordinates with no data", gltf::replaced(good, R"("bufferView":2,)", ""),
             "coordinates that cannot be read"},
            {"indices with no data", gltf::replaced(good, R"("bufferView":3,)", ""),
             "indices that cannot be read"},
        });
}

TEST_CASE("model file: a header or a material or a node that is wrong is refused") {
    const std::string good = triangleFile().text();
    gltf::goodModel(gltf::write("unit_parts_good.gltf", good));
    const std::string version = R"("asset":{"version":"2.0"})";
    const std::string node = R"("nodes":[{"mesh":0}])";
    const std::string roughness = R"("roughnessFactor":0.5)";
    checkRows(
        "unit_parts_row.gltf",
        {
            {"no version", gltf::replaced(good, version, R"("asset":{})"), "no valid glTF 2.0"},
            {"version 3", gltf::replaced(good, version, R"("asset":{"version":"3.0"})"),
             "no valid glTF 2.0"},
            {"a texture with no image",
             gltf::replaced(triangleFile({0, 0, 1, 0, 0, 1}, R"(,"textures":[{}])").text(),
                            roughness, R"("baseColorTexture":{"index":0})"),
             "a texture has no image"},
            {"a roughness that is too large for a number",
             gltf::replaced(good, roughness, R"("roughnessFactor":1e999)"), "a roughness"},
            {"a base colour that is too large for a number",
             gltf::replaced(good, roughness, R"("baseColorFactor":[1,1e999,1,1])"),
             "a base colour"},
            {"a texture coordinate with a first part that is no number",
             triangleFile({0, 0, kNoNumber, 0, 0, 1}).text(), "a texture coordinate"},
            {"a texture coordinate with a second part that is no number",
             triangleFile({0, 0, 1, kNoNumber, 0, 1}).text(), "a texture coordinate"},
            {"a matrix with a perspective",
             gltf::replaced(good, node,
                            R"("nodes":[{"mesh":0,"matrix":[1,0,0,1,0,1,0,0,0,0,1,0,0,0,0,1]}])"),
             "a node has a transform"},
            {"a named node with no mesh that is flat",
             gltf::replaced(good, node, R"("nodes":[{"mesh":0},{"name":"grip","scale":[1,0,1]}])"),
             "a node has a transform"},
        });
}

// A small file must not fill the memory: each draw copies all vertices of its primitive.
TEST_CASE("model file: many nodes that draw a mesh with many unused vertices are refused") {
    constexpr int kVertices = 10'000;
    const auto crowd = [](int nodes) {
        gltf::File file;
        std::vector<float> positions(std::size_t{kVertices} * 3, 0.0f);
        positions[3] = 1.0f;
        positions[7] = 1.0f;
        std::vector<float> normals;
        for (int vertex = 0; vertex < kVertices; ++vertex) {
            normals.insert(normals.end(), {0.0f, 0.0f, 1.0f});
        }
        const gltf::Primitive parts{.positions = file.floats(3, positions),
                                    .normals = file.floats(3, normals),
                                    .indices = file.indices({0, 1, 2})};
        file.members = R"("nodes":[{"mesh":0})";
        for (int node = 1; node < nodes; ++node) {
            file.members += R"(,{"mesh":0})";
        }
        file.members += R"(],"meshes":[{"primitives":[)" + gltf::primitive(parts) + "]}]";
        return file.glb();
    };
    // 1,000,000 vertices are the limit (decision 724).
    CHECK(gltf::goodModel(gltf::write("unit_vertices_good.glb", crowd(100))).meshes.size() == 100U);
    const std::string path = gltf::write("unit_vertices_over.glb", crowd(101));
    gltf::checkRefused(path);
    CHECK(loadModel(path).message.find("vertices, and the limit") != std::string::npos);
}

// The bones place a mesh with a skin, so glTF ignores the transform of its node.
TEST_CASE("model file: the transform of a node with a skin does not move the mesh") {
    const std::string content =
        gltf::replaced(rig::textOf(rig::wave()), R"({"mesh":0,"skin":0})",
                       R"({"mesh":0,"skin":0,"scale":[100,100,100],"translation":[5,0,0]})");
    const Model model = gltf::goodModel(gltf::write("unit_skin.gltf", content));
    REQUIRE(model.meshes.size() == 1U);
    gltf::checkNear(model.meshes[0].vertices[1].position, {1, 0, 12});
}

TEST_CASE("model file: a mesh that does not use the skin and a track of a wrong kind are refused") {
    const std::string good = rig::textOf(rig::wave());
    checkRows(
        "unit_skin_row.gltf",
        {
            {"a mesh with no skin", gltf::replaced(good, R"("mesh":0,"skin":0)", R"("mesh":0)"),
             "a mesh does not use it"},
            {"a turn with the values of a scale",
             gltf::replaced(good, R"("path":"scale")", R"("path":"rotation")"),
             "a track that cannot be read"},
            {"a track of something that glTF does not know",
             gltf::replaced(good, R"("path":"scale")", R"("path":"pointer")"),
             "something other than the place"},
            // 4 and 5 are the times and the values of the first track.
            {"a track with no key",
             gltf::replaced(gltf::replaced(good, R"("bufferView":4,"componentType":5126,"count":3)",
                                           R"("bufferView":4,"componentType":5126,"count":0)"),
                            R"("bufferView":5,"componentType":5126,"count":3)",
                            R"("bufferView":5,"componentType":5126,"count":0)"),
             "not one value for each time"},
            {"a flat node above the bones", changedRig([](rig::Rig &rig) {
                 rig.nodes += R"(,{"name":"above","scale":[1,0,1],"children":[1]})";
                 rig.roots = "0,3";
             }),
             "a node above the bones"},
            {"bones that are floats",
             gltf::replaced(good, R"("JOINTS_0":2)", R"("JOINTS_0":3)"), // the weights
             "bones of the wrong type"},
            {"a bind matrix with a last row that is no number",
             changedRig([](rig::Rig &rig) { rig.toBones[1][0][3] = kNoNumber; }), "a last row"},
            {"a bind matrix with a last row of zeros",
             changedRig([](rig::Rig &rig) { rig.toBones[1][3][3] = 0.0f; }), "a last row"},
        });
}

// The fixtures and the body of the game have bone numbers of 8 bits.
TEST_CASE("model file: a mesh can have bone numbers of 16 bits") {
    const Model small =
        gltf::goodModel(gltf::write("unit_joints_8.gltf", changedRig([](auto &) {})));
    const std::string content = changedRig([](rig::Rig &rig) {
        std::vector<std::uint32_t> bytes;
        for (const std::uint32_t joint : rig.joints) {
            bytes.insert(bytes.end(), {joint, 0U});
        }
        rig.joints = bytes;
    });
    // 2 is the accessor of the bone numbers.
    const Model large = gltf::goodModel(
        gltf::write("unit_joints_16.gltf",
                    gltf::replaced(content, R"("bufferView":2,"componentType":5121,"count":6)",
                                   R"("bufferView":2,"componentType":5123,"count":3)")));
    REQUIRE(small.meshes.size() == 1U);
    REQUIRE(large.meshes.size() == 1U);
    REQUIRE(large.meshes[0].vertices.size() == small.meshes[0].vertices.size());
    for (std::size_t vertex = 0; vertex < small.meshes[0].vertices.size(); ++vertex) {
        CAPTURE(vertex);
        CHECK(large.meshes[0].vertices[vertex].bones == small.meshes[0].vertices[vertex].bones);
    }
    CHECK(large.meshes[0].vertices[0].bones.x == 1U);
}

TEST_CASE("model file: a rounding error in the last row of a bind matrix leaves the model") {
    const std::string content =
        changedRig([](rig::Rig &rig) { rig.toBones[1][3][3] = 0.99999994f; });
    const Model model = gltf::goodModel(gltf::write("unit_bind_row.gltf", content));
    REQUIRE(model.bones.size() == 2U);
    CHECK(model.bones[1].fromModel[3][3] == 1.0f);
}

// A small file must not fill the memory: each track copies its keys.
TEST_CASE("model file: many tracks that share many keys are refused") {
    constexpr int kKeys = 10'000;
    rig::Rig rig = rig::wave();
    rig.tracks.resize(1);
    rig.tracks[0].times.clear();
    rig.tracks[0].values.assign(std::size_t{kKeys} * 3, 1.0f);
    for (int key = 0; key < kKeys; ++key) {
        rig.tracks[0].times.push_back(static_cast<float>(key));
    }
    const std::string one = rig::textOf(rig);
    const std::string channel = R"({"sampler":0,"target":{"node":1,"path":"translation"}})";
    const auto shared = [&](int tracks) {
        std::string channels = channel;
        for (int track = 1; track < tracks; ++track) {
            channels += "," + channel;
        }
        return gltf::replaced(one, channel, channels);
    };
    // 1,000,000 keys are the limit (decision 754).
    const Model model = gltf::goodModel(gltf::write("unit_keys_good.gltf", shared(100)));
    REQUIRE(model.clips.size() == 1U);
    CHECK(model.clips[0].tracks.size() == 100U);
    checkRows("unit_keys_row.gltf", {{"one track too many", shared(101), "keys"}});
}
