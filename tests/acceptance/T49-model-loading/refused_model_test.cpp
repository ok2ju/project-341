#include "acceptance/T49-model-loading/gltf_text.h"

#include "render/file.h"
#include "render/model_file.h"

#include <doctest/doctest.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

std::string pngBytes() {
    const std::optional<std::string> content =
        readFile(P341_SUPPORT_MAP_DIR "/../../acceptance/T47-world-textures/rgba.png");
    REQUIRE(content.has_value());
    return content.value_or("");
}

// The numbers of a good triangle. A test changes one of them.
struct Triangle {
    std::vector<float> positions{0, 0, 0, 1, 0, 0, 0, 1, 0};
    std::vector<float> normals{0, 0, 1, 0, 0, 1, 0, 0, 1};
    std::vector<float> uvs{0, 0, 1, 0, 0, 1};
    std::vector<std::uint32_t> indices{0, 1, 2};
};

// One node with one triangle. Its material has an image.
gltf::File fileOf(const Triangle &triangle) {
    gltf::File file;
    const gltf::Primitive parts{.positions = file.floats(3, triangle.positions),
                                .normals = file.floats(3, triangle.normals),
                                .uvs = file.floats(2, triangle.uvs),
                                .indices = file.indices(triangle.indices),
                                .material = 0};
    file.members = R"("nodes":[{"mesh":0}],"meshes":[{"primitives":[)" + gltf::primitive(parts) +
                   R"(]}],"materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}],)"
                   R"("textures":[{"source":0}],"images":[{"uri":")" +
                   gltf::pngUri(pngBytes()) + R"("}])";
    return file;
}

// `text` of a file from `fileOf`, with another count in the accessors of its vertices.
std::string withVertexCount(const std::string &text, int count) {
    const std::string vec3 = gltf::replaced(text, R"("count":3,"type":"VEC3")",
                                            std::format(R"("count":{},"type":"VEC3")", count));
    return gltf::replaced(vec3, R"("count":3,"type":"VEC2")",
                          std::format(R"("count":{},"type":"VEC2")", count));
}

// A mesh with `triangles` triangles, on each of `nodes` nodes.
std::string crowd(int triangles, int nodes) {
    gltf::File file;
    std::vector<std::uint32_t> indices;
    for (int index = 0; index < triangles; ++index) {
        indices.insert(indices.end(), {0, 1, 2});
    }
    const gltf::Primitive parts{.positions = file.floats(3, {0, 0, 0, 1, 0, 0, 0, 1, 0}),
                                .normals = file.floats(3, {0, 0, 1, 0, 0, 1, 0, 0, 1}),
                                .indices = file.indices(indices)};
    file.members = R"("nodes":[{"mesh":0})";
    for (int node = 1; node < nodes; ++node) {
        file.members += R"(,{"mesh":0})";
        file.roots += std::format(",{}", node);
    }
    file.members += R"(],"meshes":[{"primitives":[)" + gltf::primitive(parts) + "]}]";
    return file.glb();
}

} // namespace

// Criterion A4. The limit of the triangles is in the next test.
TEST_CASE("refused: a missing file and a file that is no model and a mesh with no normals") {
    const std::string good = fileOf({}).text();
    REQUIRE(loadModel(gltf::write("a4_good.gltf", good)).ok);

    const std::string missing = gltf::pathOf("a4_missing.glb");
    REQUIRE_FALSE(std::filesystem::exists(missing));
    gltf::checkRefused(missing);

    struct Row {
        std::string_view name;
        std::string content;
    };
    const Row rows[] = {
        {"empty", ""},
        {"text", "This is no model."},
        {"an image", pngBytes()},
        {"JSON but no glTF", R"({"name":"no model"})"},
        {"no mesh", R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],)"
                    R"("nodes":[{"name":"muzzle"}]})"},
        {"a mesh that no node uses",
         gltf::replaced(good, R"("nodes":[{"mesh":0}])", R"("nodes":[{"name":"muzzle"}])")},
        {"no normals", gltf::replaced(good, R"("NORMAL":1,)", "")},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        gltf::checkRefused(gltf::write("a4_row.gltf", row.content));
        gltf::checkRefused(gltf::write("a4_row.glb", row.content));
    }
}

// Criteria A4 and R1 (PLAN 10).
TEST_CASE("refused: a model over the triangle limit but not a model at the limit") {
    const Model full = gltf::goodModel(gltf::write("limit_full.glb", crowd(kMaxModelTriangles, 1)));
    REQUIRE(full.meshes.size() == 1U);
    CHECK(full.meshes[0].indices.size() == static_cast<std::size_t>(kMaxModelTriangles) * 3);

    gltf::checkRefused(gltf::write("limit_over.glb", crowd(kMaxModelTriangles + 1, 1)));

    // Two nodes draw the same mesh, so its triangles count twice.
    const int half = kMaxModelTriangles / 2;
    CHECK(gltf::goodModel(gltf::write("limit_two.glb", crowd(half, 2))).meshes.size() == 2U);
    gltf::checkRefused(gltf::write("limit_two_over.glb", crowd(half + 1, 2)));
}

// Criterion R4, and the worry "a broken file that crashes the game or passes as a good model".
// Each row has one fault, and the file without the fault loads.
TEST_CASE("refused: a file that is broken or that points outside itself") {
    const gltf::File goodFile = fileOf({});
    const std::string good = goodFile.text();
    REQUIRE(loadModel(gltf::write("r4_good.gltf", good)).ok);

    // The two files that a row names exist beside it and are good. A loader that opens them passes
    // the model, and that is the fault.
    gltf::write("r4_data.bin", goodFile.binary);
    gltf::write("r4_image.png", pngBytes());

    const std::string data = gltf::bufferUri(goodFile.binary);
    const std::string image = gltf::pngUri(pngBytes());
    const std::string node = R"("nodes":[{"mesh":0}])";
    const float noNumber = std::numeric_limits<float>::quiet_NaN();
    gltf::File noNumberFile = goodFile;
    noNumberFile.binary.replace(0, 4,
                                gltf::littleEndian(std::bit_cast<std::uint32_t>(noNumber), 4));

    struct Row {
        std::string_view name;
        std::string content;
    };
    const Row rows[] = {
        {"a buffer in another file", gltf::replaced(good, data, "r4_data.bin")},
        {"an image in another file", gltf::replaced(good, image, "r4_image.png")},
        {"an image that is text", gltf::replaced(good, image, gltf::pngUri("This is no image."))},
        // Without the last 8 bytes, which hold the indices.
        {"less data than the buffer says",
         gltf::replaced(good, data,
                        gltf::bufferUri(goodFile.binary.substr(0, goodFile.binary.size() - 8)))},
        // The fourth vertex would come out of the numbers that follow, and they look good.
        {"one vertex more than its part of the data holds", withVertexCount(good, 4)},
        {"far more vertices than the data holds", withVertexCount(good, 4000)},
        {"an index equal to the vertex count", fileOf({.indices = {0, 1, 3}}).text()},
        {"an index left over", fileOf({.indices = {0, 1, 2, 0}}).text()},
        {"fewer normals than positions", fileOf({.normals = {0, 0, 1, 0, 0, 1}}).text()},
        {"fewer texture coordinates than positions", fileOf({.uvs = {0, 0, 1, 0}}).text()},
        {"a normal with no length", fileOf({.normals = {0, 0, 1, 0, 0, 0, 0, 0, 1}}).text()},
        {"a position that is no number", noNumberFile.text()},
        {"lines in place of triangles", gltf::replaced(good, R"("mode":4)", R"("mode":1)")},
        {"a required extension",
         gltf::replaced(good, R"({"asset")",
                        R"({"extensionsUsed":["KHR_mesh_quantization"],)"
                        R"("extensionsRequired":["KHR_mesh_quantization"],"asset")")},
        {"two nodes that are the child of each other",
         gltf::replaced(good, node,
                        R"("nodes":[{"name":"root"},{"mesh":0,"children":[2]},{"children":[1]}])")},
        {"a node with a scale of zero",
         gltf::replaced(good, node, R"("nodes":[{"mesh":0,"scale":[1,0,1]}])")},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        gltf::checkRefused(gltf::write("r4_row.gltf", row.content));
    }

    // A .glb file that ends too early: in its header, in its text, in its data and at the last
    // byte.
    const std::string glb = goodFile.glb();
    REQUIRE(loadModel(gltf::write("r4_good.glb", glb)).ok);
    for (const std::size_t size : {std::size_t{4}, std::size_t{12}, std::size_t{20},
                                   std::size_t{200}, glb.size() - 60, glb.size() - 1}) {
        CAPTURE(size);
        gltf::checkRefused(gltf::write("r4_row.glb", glb.substr(0, size)));
    }
}
