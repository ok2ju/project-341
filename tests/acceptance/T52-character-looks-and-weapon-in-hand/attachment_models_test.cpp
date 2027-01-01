#include "attachments.h"

#include "render/file.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

void writeFile(const std::filesystem::path &path, std::string_view content) {
    std::ofstream file(path, std::ios::binary);
    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    file.close();
    REQUIRE(file.good());
}

// A model of one triangle. loadModel finds the type of a file from its content, so this text can
// stand in a .glb file.
std::string smallModel() {
    gltf::File file;
    const gltf::Primitive parts{.positions = file.floats(3, {0, 0, 0, 1, 0, 0, 0, 1, 0}),
                                .normals = file.floats(3, {0, 0, 1, 0, 0, 1, 0, 0, 1}),
                                .indices = file.indices({0, 1, 2})};
    file.members =
        R"("nodes":[{"mesh":0}],"meshes":[{"primitives":[)" + gltf::primitive(parts) + "]}]";
    return file.text();
}

// A model of two meshes with these points.
Model modelOf(const std::vector<glm::vec3> &first, const std::vector<glm::vec3> &second) {
    Model model;
    for (const std::vector<glm::vec3> &points : {first, second}) {
        ModelMesh mesh;
        for (const glm::vec3 point : points) {
            ModelVertex vertex;
            vertex.position = point;
            mesh.vertices.push_back(vertex);
        }
        model.meshes.push_back(mesh);
    }
    return model;
}

void checkRefused(const CharacterModels &result, std::string_view dir) {
    CHECK_FALSE(result.ok);
    CHECK(result.models.empty());
    CHECK(result.attachments.empty());
    CAPTURE(result.message);
    CHECK(result.message.find(dir) != std::string::npos);
}

} // namespace

// Criterion R1, and the worry "an attachment that is turned the wrong way". The centre of the
// bounds of the model is (3, 5, 8). It is not the origin, not the mean of the vertices and not the
// centre of one mesh.
TEST_CASE("attachment place: the centre of the bounds goes to the place and the model turns around "
          "it by X then Y then Z (table: 8 turns and scales)") {
    const glm::vec3 centre{3.0f, 5.0f, 8.0f};
    const Model model = modelOf({{1, 2, 3}, {1, 2, 4}, {2, 2, 3}}, {{5, 8, 13}, {5, 7, 3}});
    struct Row {
        std::string_view name;
        glm::vec3 turn;
        float scale;
        glm::vec3 x; // where a step of 1 along +X, +Y and +Z of the model goes
        glm::vec3 y;
        glm::vec3 z;
    };
    const Row rows[] = {
        {"no turn", {0, 0, 0}, 1, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
        {"around X", {90, 0, 0}, 1, {1, 0, 0}, {0, 0, 1}, {0, -1, 0}},
        {"around Y", {0, 90, 0}, 1, {0, 0, -1}, {0, 1, 0}, {1, 0, 0}},
        {"around Z", {0, 0, 90}, 1, {0, 1, 0}, {-1, 0, 0}, {0, 0, 1}},
        {"X then Y", {90, 90, 0}, 1, {0, 0, -1}, {1, 0, 0}, {0, -1, 0}},
        {"Y then Z", {0, -90, 90}, 1, {0, 0, 1}, {-1, 0, 0}, {0, -1, 0}},
        {"X then Z", {90, 0, 90}, 1, {0, 1, 0}, {0, 0, 1}, {1, 0, 0}},
        {"around Z with a scale", {0, 0, 90}, 0.5f, {0, 0.5f, 0}, {-0.5f, 0, 0}, {0, 0, 0.5f}},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const Attachment item{.modelFile = "no.glb",
                              .bone = "no bone",
                              .place = {-4.0f, 9.0f, 20.0f},
                              .turn = row.turn,
                              .scale = row.scale};
        const glm::mat4 transform = attachmentTransform(item, model);
        CHECK_NEAR(rig::moved(transform, centre), item.place);
        CHECK_NEAR(rig::moved(transform, centre + glm::vec3(1, 0, 0)), item.place + row.x);
        CHECK_NEAR(rig::moved(transform, centre + glm::vec3(0, 1, 0)), item.place + row.y);
        CHECK_NEAR(rig::moved(transform, centre + glm::vec3(0, 0, 1)), item.place + row.z);
    }
}

// Criterion R2, the good folder.
TEST_CASE("loadCharacterModels: the folder of the game gives each file once and the parts of each "
          "character with their bones and places") {
    const Model &body = bodies::models().front();
    const CharacterModels result = loadCharacterModels(attachments::kFolder, body);

    INFO(result.message);
    REQUIRE(result.ok);
    CHECK(result.message.empty());
    const std::vector<attachments::Look> looks = attachments::all();
    REQUIRE(result.attachments.size() == looks.size());
    std::set<std::string_view> files;
    for (std::size_t id = 0; id < looks.size(); ++id) {
        CAPTURE(looks[id].name);
        const std::span<const Attachment> used = attachmentsOf(looks[id].row);
        REQUIRE(result.attachments[id].size() == used.size());
        for (std::size_t index = 0; index < used.size(); ++index) {
            CAPTURE(index);
            files.insert(used[index].modelFile);
            const PlacedAttachment &placed = result.attachments[id][index];
            CHECK(placed.bone == findBone(body, used[index].bone));
            REQUIRE(placed.model >= 0);
            REQUIRE(static_cast<std::size_t>(placed.model) < result.models.size());
            const Model &model = result.models[static_cast<std::size_t>(placed.model)];
            const Model &expected = attachments::modelOf(used[index].modelFile);
            const glm::mat4 one(1.0f);
            const bool sameShape =
                attachments::pointsOf(model, one) == attachments::pointsOf(expected, one);
            CHECK(sameShape);
            CHECK(model.materials.size() == expected.materials.size());
            const glm::mat4 place = attachmentTransform(used[index], expected);
            for (int column = 0; column < 4; ++column) {
                CHECK_NEAR(glm::vec3(placed.transform[column]), glm::vec3(place[column]));
            }
        }
    }
    CHECK(result.models.size() == files.size());
}

// Criterion R2, and the worry "a missing file or bone that crashes the start". One file or bone is
// wrong at a time, so a check of the first one only is not enough.
TEST_CASE("loadCharacterModels: one missing or broken file or a body without one of the bones "
          "refuses all (table: 2 faults in each file and each bone)") {
    // It lies in the build folder, so debug and release can run together.
    const std::filesystem::path folder = std::filesystem::current_path() / "p341_T52_one_wrong";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const std::string dir = folder.generic_string();
    const Model &body = bodies::models().front();
    const std::string good = smallModel();
    std::set<std::string_view> files;
    std::set<std::string_view> bones;
    for (const attachments::Look &look : attachments::all()) {
        for (const Attachment &item : attachmentsOf(look.row)) {
            files.insert(item.modelFile);
            bones.insert(item.bone);
            writeFile(folder / item.modelFile, good);
        }
    }
    REQUIRE(!files.empty());
    REQUIRE(loadCharacterModels(dir, body).ok);

    for (const std::string_view file : files) {
        CAPTURE(file);
        for (const bool isMissing : {true, false}) {
            CAPTURE(isMissing);
            std::filesystem::remove(folder / file);
            if (!isMissing) {
                writeFile(folder / file, "This is no model.");
            }
            const CharacterModels result = loadCharacterModels(dir, body);
            checkRefused(result, dir);
            CAPTURE(result.message);
            CHECK(result.message.find(file) != std::string::npos);
        }
        writeFile(folder / file, good);
    }
    for (const std::string_view bone : bones) {
        CAPTURE(bone);
        Model other = body;
        other.bones[rig::boneOf(body, bone)].name = "other";
        const CharacterModels result = loadCharacterModels(dir, other);
        checkRefused(result, dir);
        CAPTURE(result.message);
        CHECK(result.message.find(bone) != std::string::npos);
    }
    std::filesystem::remove_all(folder);
}

// Criterion R6 (PLAN 10, "Models"; decision 687). An attachment with no `accent` does not show the
// colour of its character.
TEST_CASE("attachment models: none has an image or a skeleton and every character shows its accent "
          "colour on a part (table: every character)") {
    for (const attachments::Look &look : attachments::all()) {
        CAPTURE(look.name);
        std::size_t accentCorners = 0;
        for (const Attachment &item : attachmentsOf(look.row)) {
            CAPTURE(item.modelFile);
            const Model &model = attachments::modelOf(item.modelFile);
            CHECK(model.bones.empty());
            CHECK(model.clips.empty());
            for (const ModelMaterial &material : model.materials) {
                CAPTURE(material.name);
                CHECK_FALSE(material.image.has_value());
            }
            // The loader reads the base colour image only. The text of the file also shows a normal
            // or a roughness image, and one that no material uses.
            const std::optional<std::string> file =
                readFile(attachments::kFolder + "/" + std::string(item.modelFile));
            REQUIRE(file.has_value());
            CHECK(file.value_or("").find(R"("images")") == std::string::npos);
            for (const ModelMesh &mesh : model.meshes) {
                const auto material = static_cast<std::size_t>(mesh.material);
                accentCorners +=
                    model.materials.at(material).name == kAccentMaterial ? mesh.indices.size() : 0;
            }
        }
        CHECK(accentCorners >= 3U);
    }
}
