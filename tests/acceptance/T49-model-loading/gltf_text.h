#pragma once

#include "render/model_file.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

// Small glTF 2.0 files for the tests of this folder, written from numbers that the test shows.
namespace gltf {

inline std::string base64(std::string_view bytes) {
    constexpr std::string_view kDigits =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string text;
    for (std::size_t first = 0; first < bytes.size(); first += 3) {
        const std::string_view group = bytes.substr(first, 3);
        std::uint32_t bits = 0;
        for (std::size_t index = 0; index < 3; ++index) {
            const char byte = index < group.size() ? group[index] : '\0';
            bits = (bits << 8U) | static_cast<std::uint8_t>(byte);
        }
        for (std::size_t digit = 0; digit < 4; ++digit) {
            const std::uint32_t value = (bits >> (18U - (6U * digit))) & 63U;
            text += digit <= group.size() ? kDigits[value] : '=';
        }
    }
    return text;
}

// The lowest `size` bytes of `value`, the low byte first.
inline std::string littleEndian(std::uint32_t value, int size) {
    std::string bytes;
    for (int index = 0; index < size; ++index) {
        bytes += static_cast<char>((value >> (8U * static_cast<unsigned>(index))) & 255U);
    }
    return bytes;
}

inline std::string bufferUri(std::string_view bytes) {
    return "data:application/octet-stream;base64," + base64(bytes);
}

inline std::string pngUri(std::string_view bytes) {
    return "data:image/png;base64," + base64(bytes);
}

// `text` with every `from` changed to `to`. At least one must be there.
inline std::string replaced(std::string text, std::string_view from, std::string_view to) {
    std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    while (at != std::string::npos) {
        text.replace(at, from.size(), to);
        at = text.find(from, at + to.size());
    }
    return text;
}

// The accessors of one primitive. -1: the primitive has none.
struct Primitive {
    int positions = -1;
    int normals = -1;
    int uvs = -1;
    int indices = -1;
    int material = -1;
    std::string_view moreAttributes; // starts with a comma
};

inline std::string primitive(const Primitive &parts) {
    std::string text = std::format(R"({{"mode":4,"attributes":{{"POSITION":{})", parts.positions);
    if (parts.normals >= 0) {
        text += std::format(R"(,"NORMAL":{})", parts.normals);
    }
    if (parts.uvs >= 0) {
        text += std::format(R"(,"TEXCOORD_0":{})", parts.uvs);
    }
    text += std::string(parts.moreAttributes) + "}";
    if (parts.indices >= 0) {
        text += std::format(R"(,"indices":{})", parts.indices);
    }
    if (parts.material >= 0) {
        text += std::format(R"(,"material":{})", parts.material);
    }
    return text + "}";
}

// One file. The test writes the members `nodes`, `meshes`, `materials` and so on as JSON, and adds
// the numbers with the functions below. Each of them gives the index of its accessor or view.
struct File {
    std::string members;
    std::string roots = "0"; // the nodes of the scene that have no parent
    std::string binary;
    std::vector<std::string> views;
    std::vector<std::string> accessors;

    int view(std::string_view bytes) {
        views.push_back(std::format(R"({{"buffer":0,"byteOffset":{},"byteLength":{}}})",
                                    binary.size(), bytes.size()));
        binary += bytes;
        binary.resize((binary.size() + 3) / 4 * 4); // an accessor starts at a multiple of 4
        return static_cast<int>(views.size()) - 1;
    }

    int accessor(std::string_view bytes, int componentType, std::string_view type,
                 std::size_t count, std::string_view more = "") {
        const int source = view(bytes);
        accessors.push_back(
            std::format(R"({{"bufferView":{},"componentType":{},"count":{},"type":"{}"{}}})",
                        source, componentType, count, type, more));
        return static_cast<int>(accessors.size()) - 1;
    }

    // `parts` floats for each element: 1 is a SCALAR, 2 to 4 is a VEC2 to a VEC4.
    int floats(std::size_t parts, const std::vector<float> &values) {
        REQUIRE(values.size() % parts == 0U);
        std::string bytes;
        std::string low;
        std::string high;
        for (const float value : values) {
            bytes += littleEndian(std::bit_cast<std::uint32_t>(value), 4);
        }
        for (std::size_t part = 0; part < parts; ++part) {
            float lowest = values[part];
            float highest = values[part];
            for (std::size_t index = part; index < values.size(); index += parts) {
                lowest = std::min(lowest, values[index]);
                highest = std::max(highest, values[index]);
            }
            const std::string_view comma = part == 0 ? "" : ",";
            low += std::format("{}{}", comma, lowest);
            high += std::format("{}{}", comma, highest);
        }
        const std::string type = parts == 1 ? "SCALAR" : std::format("VEC{}", parts);
        return accessor(bytes, 5126, type, values.size() / parts,
                        std::format(R"(,"min":[{}],"max":[{}])", low, high));
    }

    int indices(const std::vector<std::uint32_t> &values) {
        std::string bytes;
        for (const std::uint32_t value : values) {
            bytes += littleEndian(value, 2);
        }
        return accessor(bytes, 5123, "SCALAR", values.size());
    }

    // The JSON text. `uri` is the member of the buffer with the data, or empty in a .glb file.
    std::string json(std::string_view uri) const {
        const auto list = [](const std::vector<std::string> &rows) {
            std::string text;
            for (const std::string &row : rows) {
                text += (text.empty() ? "" : ",") + row;
            }
            return text;
        };
        return std::format(R"({{"asset":{{"version":"2.0"}},"scene":0,"scenes":[{{"nodes":[{}]}}],)"
                           R"({},"buffers":[{{"byteLength":{}{}}}],"bufferViews":[{}],)"
                           R"("accessors":[{}]}})",
                           roots, members, binary.size(), uri, list(views), list(accessors));
    }

    // A .gltf file with its data inside.
    std::string text() const { return json(std::format(R"(,"uri":"{}")", bufferUri(binary))); }

    // A .glb file: a header of 12 bytes, the part with the JSON text, the part with the data.
    std::string glb() const {
        std::string head = json("");
        head.resize((head.size() + 3) / 4 * 4, ' ');
        const std::string parts = littleEndian(static_cast<std::uint32_t>(head.size()), 4) +
                                  "JSON" + head +
                                  littleEndian(static_cast<std::uint32_t>(binary.size()), 4) +
                                  std::string("BIN\0", 4) + binary;
        return "glTF" + littleEndian(2, 4) +
               littleEndian(static_cast<std::uint32_t>(parts.size() + 12), 4) + parts;
    }
};

// Writes a file into a folder of the build and gives its path. debug and release have a folder
// each. ctest can run two tests at the same time, so each test uses its own names.
inline std::string pathOf(std::string_view name) {
    const std::filesystem::path folder = std::filesystem::current_path() / "p341_T49";
    std::filesystem::create_directories(folder);
    return (folder / name).generic_string();
}

inline std::string write(std::string_view name, std::string_view content) {
    std::string path = pathOf(name);
    std::ofstream file(path, std::ios::binary);
    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    file.close();
    REQUIRE(file.good());
    return path;
}

inline p341::Model goodModel(const std::string &path) {
    CAPTURE(path);
    p341::ModelResult result = p341::loadModel(path);
    INFO(result.message);
    REQUIRE(result.ok);
    CHECK(result.message.empty());
    return result.model;
}

// An error with a message that holds the path, and no part of a model.
inline void checkRefused(const std::string &path) {
    const p341::ModelResult result = p341::loadModel(path);
    CHECK_FALSE(result.ok);
    CAPTURE(result.message);
    CHECK(result.message.find(path) != std::string::npos);
    CHECK(result.model.meshes.empty());
    CHECK(result.model.materials.empty());
    CHECK(result.model.nodes.empty());
}

inline std::string shown(glm::vec3 value) {
    return std::format("({}, {}, {})", value.x, value.y, value.z);
}

inline void checkNear(glm::vec3 value, glm::vec3 target) {
    constexpr float kTolerance = 0.0001f;
    CAPTURE(shown(value));
    CAPTURE(shown(target));
    CHECK(glm::all(glm::lessThanEqual(glm::abs(value - target), glm::vec3(kTolerance))));
}

} // namespace gltf
