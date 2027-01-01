#include "guns.h"

#include "acceptance/T49-model-loading/gltf_text.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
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

// A weapon model of one triangle. loadModel finds the type of a file from its content, so this text
// can stand in a .glb file.
std::string smallGun() {
    gltf::File file;
    file.roots = "0,1,2";
    const gltf::Primitive parts{.positions = file.floats(3, {0, 0, 0, 1, 0, 0, 0, 1, 0}),
                                .normals = file.floats(3, {0, 0, 1, 0, 0, 1, 0, 0, 1}),
                                .indices = file.indices({0, 1, 2})};
    file.members = R"("nodes":[{"mesh":0},{"name":"muzzle"},{"name":"grip"}],)"
                   R"("meshes":[{"primitives":[)" +
                   gltf::primitive(parts) + "]}]";
    return file.text();
}

} // namespace

// Criterion R6, and the worry "a weapon ID that shows the gun of another weapon".
TEST_CASE(
    "loadWeaponModels: the folder of the game gives the model of each look row by weapon ID") {
    const WeaponModels result = loadWeaponModels(guns::kFolder);

    INFO(result.message);
    REQUIRE(result.ok);
    CHECK(result.message.empty());
    const std::vector<guns::Gun> expected = guns::all();
    REQUIRE(result.models.size() == expected.size());
    for (std::size_t weapon = 0; weapon < expected.size(); ++weapon) {
        CAPTURE(weapon);
        const bool sameShape =
            guns::pointsOf(result.models[weapon]) == guns::pointsOf(expected[weapon].model);
        CHECK(sameShape);
        CHECK(result.models[weapon].materials.size() == expected[weapon].model.materials.size());
        CHECK_NEAR(guns::placeOf(result.models[weapon], "muzzle"),
                   guns::placeOf(expected[weapon].model, "muzzle"));
    }
}

// Criterion R6. One file is wrong at a time, so a check of the first file only is not enough.
TEST_CASE("loadWeaponModels: one missing or broken file or one without a muzzle or a grip refuses "
          "all (table: 4 faults in the file of each weapon)") {
    // It lies in the build folder, so debug and release can run together.
    const std::filesystem::path folder = std::filesystem::current_path() / "p341_T50_one_wrong";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const std::string dir = folder.generic_string();
    const std::string good = smallGun();
    REQUIRE(!weaponLooks().empty());
    for (const WeaponLook &look : weaponLooks()) {
        writeFile(folder / look.modelFile, good);
    }
    REQUIRE(loadWeaponModels(dir).ok);

    struct Fault {
        std::string_view name;
        std::string content; // empty: the file is missing
    };
    const std::vector<Fault> faults = {
        {"missing", ""},
        {"broken", "This is no model."},
        {"no muzzle", gltf::replaced(good, R"("name":"muzzle")", R"("name":"barrel")")},
        {"no grip", gltf::replaced(good, R"("name":"grip")", R"("name":"handle")")},
    };
    for (const WeaponLook &look : weaponLooks()) {
        CAPTURE(look.modelFile);
        for (const Fault &fault : faults) {
            CAPTURE(fault.name);
            std::filesystem::remove(folder / look.modelFile);
            if (!fault.content.empty()) {
                writeFile(folder / look.modelFile, fault.content);
            }
            const WeaponModels result = loadWeaponModels(dir);
            CHECK_FALSE(result.ok);
            CHECK(result.models.empty());
            CAPTURE(result.message);
            CHECK(result.message.find(dir) != std::string::npos);
            CHECK(result.message.find(look.modelFile) != std::string::npos);
        }
        writeFile(folder / look.modelFile, good);
    }
    std::filesystem::remove_all(folder);
}
