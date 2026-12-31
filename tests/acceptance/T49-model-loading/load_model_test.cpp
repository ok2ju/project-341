#include "acceptance/T49-model-loading/gltf_text.h"

#include "render/file.h"
#include "render/image.h"
#include "render/model_file.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

// glTF is Y-up and the world is Z-up: the glTF vector (x, y, z) becomes (x, -z, y).

namespace {

// rgba.png is 5 x 3 and grey.png is 3 x 2. T47 checks every texel of them.
const std::string kImages = P341_SUPPORT_MAP_DIR "/../../acceptance/T47-world-textures/";

std::string bytesOf(const std::string &path) {
    const std::optional<std::string> content = readFile(path);
    REQUIRE(content.has_value());
    return content.value_or("");
}

// A triangle that leans along all three axes. Its front looks along (6, 3, 2) / 7.
gltf::Primitive leaningTriangle(gltf::File &file) {
    return {.positions = file.floats(3, {1, 0, 0, 0, 2, 0, 0, 0, 3}),
            .normals = file.floats(3, {6.0f / 7, 3.0f / 7, 2.0f / 7, 6.0f / 7, 3.0f / 7, 2.0f / 7,
                                       6.0f / 7, 3.0f / 7, 2.0f / 7}),
            .indices = file.indices({0, 1, 2})};
}

const ModelNode &nodeOf(const Model &model, std::string_view name) {
    for (const ModelNode &node : model.nodes) {
        if (node.name == name) {
            return node;
        }
    }
    FAIL("no node " << name);
    return model.nodes.front();
}

void checkTransform(const ModelNode &node, const glm::mat4 &target) {
    CAPTURE(node.name);
    for (int column = 0; column < 4; ++column) {
        CAPTURE(column);
        gltf::checkNear(glm::vec3(node.transform[column]), glm::vec3(target[column]));
        CHECK(node.transform[column].w == (column == 3 ? 1.0f : 0.0f));
    }
}

} // namespace

// Criterion A1, and the worry "mirrored, lying on its side". The game reads .glb files only, so the
// same model is read in both forms.
TEST_CASE("model: one mesh gives its numbers as written with the axes turned to Z-up") {
    gltf::File file;
    const gltf::Primitive parts{
        .positions = file.floats(3, {1, 2, 3, -4, 5, 6, 7, -8, 9, 10, 11, -12}),
        .normals = file.floats(3, {1, 0, 0, 0, 1, 0, 0, 0, 1, 0.6f, 0, -0.8f}),
        .uvs = file.floats(2, {0, 0, 1, 0.25f, 0.5f, 2, -0.5f, 0.75f}),
        .indices = file.indices({0, 1, 2, 2, 1, 3})};
    file.members = R"("nodes":[{"name":"body","mesh":0}],"meshes":[{"primitives":[)" +
                   gltf::primitive(parts) + "]}]";

    for (const std::string &path :
         {gltf::write("one_mesh.gltf", file.text()), gltf::write("one_mesh.glb", file.glb())}) {
        CAPTURE(path);
        const Model model = gltf::goodModel(path);

        REQUIRE(model.meshes.size() == 1U);
        const ModelMesh &mesh = model.meshes[0];
        CHECK(mesh.indices == std::vector<std::uint32_t>{0, 1, 2, 2, 1, 3});
        const ModelVertex vertices[] = {
            {{1, -3, 2}, {1, 0, 0}, {0, 0}},
            {{-4, -6, 5}, {0, 0, 1}, {1, 0.25f}},
            {{7, -9, -8}, {0, -1, 0}, {0.5f, 2}},
            {{10, 12, 11}, {0.6f, 0.8f, 0}, {-0.5f, 0.75f}},
        };
        REQUIRE(mesh.vertices.size() == 4U);
        for (std::size_t index = 0; index < 4; ++index) {
            CAPTURE(index);
            gltf::checkNear(mesh.vertices[index].position, vertices[index].position);
            gltf::checkNear(mesh.vertices[index].normal, vertices[index].normal);
            CHECK(mesh.vertices[index].uv.x == vertices[index].uv.x);
            CHECK(mesh.vertices[index].uv.y == vertices[index].uv.y);
        }
    }
}

// Criterion A2. The first primitive has the second material. The image of the texture is the second
// image of the file, and it lies in the data of the file or in a `data:` URI.
TEST_CASE("model: two materials keep their values and the image inside the file its pixels") {
    const std::string png = bytesOf(kImages + "rgba.png");
    const std::string otherPng = bytesOf(kImages + "grey.png");
    for (const bool inView : {true, false}) {
        CAPTURE(inView);
        gltf::File file;
        gltf::Primitive first = leaningTriangle(file);
        first.material = 1;
        gltf::Primitive second = first;
        second.material = 0;
        const std::string source =
            inView ? std::format(R"("mimeType":"image/png","bufferView":{})", file.view(png))
                   : std::format(R"("uri":"{}")", gltf::pngUri(png));
        file.members = R"("nodes":[{"mesh":0}],"meshes":[{"primitives":[)" +
                       gltf::primitive(first) + "," + gltf::primitive(second) + "]}]," +
                       R"("materials":[)"
                       R"({"name":"metal","pbrMetallicRoughness":{)"
                       R"("baseColorFactor":[0.25,0.5,0.75,1],"roughnessFactor":0.3}},)"
                       R"({"name":"team","pbrMetallicRoughness":{)"
                       R"("baseColorFactor":[0.9,0.1,0.05,1],"roughnessFactor":0.8,)"
                       R"("baseColorTexture":{"index":0}}}],)"
                       R"("textures":[{"source":1}],"images":[{"uri":")" +
                       gltf::pngUri(otherPng) + R"("},{)" + source + "}]";
        // The image in the data is read from a .glb file, as the export script writes it.
        const std::string path = inView ? gltf::write("two_materials.glb", file.glb())
                                        : gltf::write("two_materials.gltf", file.text());
        const Model model = gltf::goodModel(path);

        REQUIRE(model.meshes.size() == 2U);
        CHECK(model.meshes[0].material == 1);
        CHECK(model.meshes[1].material == 0);

        REQUIRE(model.materials.size() == 2U);
        const ModelMaterial &metal = model.materials[0];
        CHECK(metal.name == "metal");
        gltf::checkNear(metal.baseColor, {0.25f, 0.5f, 0.75f});
        CHECK(metal.roughness == doctest::Approx(0.3f));
        CHECK_FALSE(metal.image.has_value());

        const ModelMaterial &team = model.materials[1];
        CHECK(team.name == "team");
        gltf::checkNear(team.baseColor, {0.9f, 0.1f, 0.05f});
        CHECK(team.roughness == doctest::Approx(0.8f));
        REQUIRE(team.image.has_value());
        const Image image = team.image.value_or(Image{});
        CHECK(image.width == 5);
        CHECK(image.height == 3);
        REQUIRE(image.pixels.size() == 60U);
        const std::vector<std::uint8_t> top(image.pixels.begin(), image.pixels.begin() + 4);
        const std::vector<std::uint8_t> bottom(image.pixels.begin() + 40,
                                               image.pixels.begin() + 44);
        CHECK(top == std::vector<std::uint8_t>{10, 20, 200, 255});     // the top left texel
        CHECK(bottom == std::vector<std::uint8_t>{10, 180, 180, 155}); // the bottom left texel
        const bool samePixels = image.pixels == loadImage(kImages + "rgba.png").image.pixels;
        CHECK(samePixels);
    }
}

// Criterion A3, and the worry "a node transform that is skipped or applied twice". `muzzle` stands
// before its parent in the file. `grip` has its transform as a matrix, column by column. Three
// nodes draw the same mesh: each gives one mesh, in the order of the nodes in the file.
TEST_CASE("model: the nodes muzzle and grip have their full transforms in Z-up") {
    gltf::File file;
    file.roots = "0,2,3";
    file.members = R"("nodes":[{"mesh":0},)"
                   R"({"name":"muzzle","mesh":0,"translation":[10,20,30]},)"
                   // 90 degrees around the glTF axis Y: X turns to -Z, and Z turns to X.
                   R"({"name":"frame","mesh":0,"children":[1],"translation":[1,2,3],)"
                   R"("rotation":[0,0.70710678,0,0.70710678],"scale":[2,3,4]},)"
                   // 90 degrees around the glTF axis X: Y turns to Z, and Z turns to -Y.
                   R"({"name":"grip","matrix":[1,0,0,0, 0,0,1,0, 0,-1,0,0, -7,8,-9,1]}],)"
                   R"("meshes":[{"primitives":[)" +
                   gltf::primitive(leaningTriangle(file)) + "]}]";

    const Model model = gltf::goodModel(gltf::write("nodes.gltf", file.text()));

    REQUIRE(model.nodes.size() == 3U); // the node with no name is left out
    CHECK(model.nodes[0].name == "muzzle");
    CHECK(model.nodes[1].name == "frame");
    CHECK(model.nodes[2].name == "grip");
    // The columns: where the X, Y and Z axes of the node point in the model, then its place.
    checkTransform(nodeOf(model, "muzzle"),
                   {{0, 2, 0, 0}, {-4, 0, 0, 0}, {0, 0, 3, 0}, {121, 17, 62, 1}});
    checkTransform(nodeOf(model, "frame"),
                   {{0, 2, 0, 0}, {-4, 0, 0, 0}, {0, 0, 3, 0}, {1, -3, 2, 1}});
    checkTransform(nodeOf(model, "grip"),
                   {{1, 0, 0, 0}, {0, 0, 1, 0}, {0, -1, 0, 0}, {-7, 9, 8, 1}});

    // Where the first corner, (1, 0, 0) in the node, is for each of the three nodes.
    const glm::vec3 corners[] = {{1, 0, 0}, {121, 19, 62}, {1, -1, 2}};
    REQUIRE(model.meshes.size() == 3U);
    for (std::size_t index = 0; index < 3; ++index) {
        CAPTURE(index);
        REQUIRE(model.meshes[index].vertices.size() == 3U);
        gltf::checkNear(model.meshes[index].vertices[0].position, corners[index]);
    }
}

// Criterion R2, and the worries "mirrored", "applied twice" and "normals that follow a stretched
// node wrongly". Each target normal is at right angles to the target triangle and looks to the side
// from which its corners run counter-clockwise.
TEST_CASE("model: a mesh follows its node when the node is stretched or mirrored") {
    struct Row {
        std::string_view name;
        std::string_view nodes;
        glm::vec3 positions[3];
        glm::vec3 normal; // before it has the length 1
        std::vector<std::uint32_t> indices;
    };
    const Row rows[] = {
        {"moved and turned and stretched",
         R"({"mesh":0,"translation":[1,2,3],"rotation":[0,0.70710678,0,0.70710678],)"
         R"("scale":[2,3,4]})",
         {{1, -1, 2}, {1, -3, 8}, {13, -3, 2}},
         {1, 6, 2},
         {0, 1, 2}},
        {"mirrored",
         R"({"mesh":0,"translation":[1,2,3],"scale":[-2,3,4]})",
         {{-1, -3, 2}, {1, -3, 8}, {1, -15, 2}},
         {-6, -1, 2},
         {0, 2, 1}},
        {"mirrored by its parent and by itself",
         R"({"children":[1],"translation":[10,20,30],"scale":[-1,1,1]},)"
         R"({"mesh":0,"translation":[1,2,3],"scale":[1,1,-1]})",
         {{8, -33, 22}, {9, -33, 24}, {9, -30, 22}},
         {-6, 2, 3},
         {0, 1, 2}},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        gltf::File file;
        file.members = R"("nodes":[)" + std::string(row.nodes) + R"(],"meshes":[{"primitives":[)" +
                       gltf::primitive(leaningTriangle(file)) + "]}]";

        const Model model = gltf::goodModel(gltf::write("stretched.gltf", file.text()));

        REQUIRE(model.meshes.size() == 1U);
        const ModelMesh &mesh = model.meshes[0];
        CHECK(mesh.indices == row.indices);
        REQUIRE(mesh.vertices.size() == 3U);
        for (std::size_t index = 0; index < 3; ++index) {
            CAPTURE(index);
            gltf::checkNear(mesh.vertices[index].position, row.positions[index]);
            gltf::checkNear(mesh.vertices[index].normal, glm::normalize(row.normal));
        }
    }
}

// Criterion R3. The first primitive has no material and no indices, the second has the material
// with no values. No primitive has texture coordinates.
TEST_CASE("model: values that the file leaves out get their defaults") {
    gltf::File file;
    gltf::Primitive bare = leaningTriangle(file);
    bare.indices = -1;
    gltf::Primitive plain = leaningTriangle(file);
    plain.material = 0;
    file.members = R"("nodes":[{"mesh":0}],"materials":[{"name":"plain"}],)"
                   R"("meshes":[{"primitives":[)" +
                   gltf::primitive(bare) + "," + gltf::primitive(plain) + "]}]";

    const Model model = gltf::goodModel(gltf::write("defaults.gltf", file.text()));

    REQUIRE(model.meshes.size() == 2U);
    CHECK(model.meshes[0].material == 1); // the extra row at the end
    CHECK(model.meshes[1].material == 0);
    CHECK(model.meshes[0].indices == std::vector<std::uint32_t>{0, 1, 2});
    for (const ModelMesh &mesh : model.meshes) {
        REQUIRE(mesh.vertices.size() == 3U);
        for (const ModelVertex &vertex : mesh.vertices) {
            CHECK(vertex.uv.x == 0.0f);
            CHECK(vertex.uv.y == 0.0f);
        }
    }
    REQUIRE(model.materials.size() == 2U);
    CHECK(model.materials[0].name == "plain");
    CHECK(model.materials[1].name.empty());
    for (const ModelMaterial &material : model.materials) {
        gltf::checkNear(material.baseColor, {1, 1, 1});
        CHECK(material.roughness == 1.0f);
        CHECK_FALSE(material.image.has_value());
    }
}

// Criterion R5. T51 reads the skin and the clip. Until then such a file is a model as any other.
TEST_CASE("model: a file with a skin and a clip loads with its mesh") {
    gltf::File file;
    gltf::Primitive parts = leaningTriangle(file);
    // Each vertex follows the bone 0 of the skin only.
    const int joints = file.accessor(std::string(12, '\0'), 5121, "VEC4", 3);
    const int weights = file.floats(4, {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0});
    const std::string skinned = std::format(R"(,"JOINTS_0":{},"WEIGHTS_0":{})", joints, weights);
    parts.moreAttributes = skinned;
    const int times = file.floats(1, {0, 1});
    const int places = file.floats(3, {0, 0, 0, 5, 5, 5});
    file.roots = "0,1";
    file.members = R"("nodes":[{"mesh":0,"skin":0},{"name":"hips"}],"skins":[{"joints":[1]}],)"
                   R"("animations":[{"name":"run","channels":[{"sampler":0,"target":)"
                   R"({"node":1,"path":"translation"}}],"samplers":[)" +
                   std::format(R"({{"input":{},"output":{}}}]}}],)", times, places) +
                   R"("meshes":[{"primitives":[)" + gltf::primitive(parts) + "]}]";

    const Model model = gltf::goodModel(gltf::write("skinned.gltf", file.text()));

    REQUIRE(model.meshes.size() == 1U);
    REQUIRE(model.meshes[0].vertices.size() == 3U);
    gltf::checkNear(model.meshes[0].vertices[0].position, {1, 0, 0});
    gltf::checkNear(model.meshes[0].vertices[1].position, {0, 0, 2});
    gltf::checkNear(model.meshes[0].vertices[2].position, {0, -3, 0});
    REQUIRE(model.nodes.size() == 1U);
    CHECK(model.nodes[0].name == "hips");
}

// Criterion A5, with the rules that hold for every model. Every file counts, whatever its name ends
// with. Only the hidden files of the system, such as `.DS_Store`, are left out.
TEST_CASE("model: every model file of the game loads") {
    int files = 0;
    for (const auto &entry :
         std::filesystem::recursive_directory_iterator(P341_ASSET_DIR "/models")) {
        if (!entry.is_regular_file() || entry.path().filename().string().starts_with('.')) {
            continue;
        }
        ++files;
        const std::string path = entry.path().generic_string();
        CAPTURE(path);
        const Model model = gltf::goodModel(path);
        CHECK_FALSE(model.meshes.empty());
        for (const ModelMesh &mesh : model.meshes) {
            CHECK_FALSE(mesh.indices.empty());
            CHECK(mesh.indices.size() % 3 == 0U);
            CHECK(mesh.material >= 0);
            CHECK(mesh.material < static_cast<int>(model.materials.size()));
            int badIndices = 0;
            for (const std::uint32_t index : mesh.indices) {
                badIndices += index < mesh.vertices.size() ? 0 : 1;
            }
            CHECK(badIndices == 0);
            int badNormals = 0;
            for (const ModelVertex &vertex : mesh.vertices) {
                badNormals += glm::abs(glm::length(vertex.normal) - 1.0f) <= 0.001f ? 0 : 1;
            }
            CHECK(badNormals == 0);
        }
    }
    CHECK(files > 0);
}
