#pragma once

// Helpers for the tests of T51: a small glTF file with a skeleton and one clip, and the comparison
// of turns and matrices. A `Rig` holds the numbers of the file, in the axes of glTF: Y is up.

// First, so that the missing header of T51 is the first error of a program without the code.
#include "render/body.h"

#include <doctest/doctest.h>

#include "render/model_file.h"
#include "render/pose.h"

#include "acceptance/T08-world-rendering-and-camera/scene.h"
#include "acceptance/T49-model-loading/gltf_text.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace rig {

// --- Axes ----------------------------------------------------------------------------------------

// A point of glTF in the axes of the world (PLAN 10), and back.
inline glm::vec3 toWorld(glm::vec3 file) { return {file.x, -file.z, file.y}; }
inline glm::vec3 toFile(glm::vec3 world) { return {world.x, world.z, -world.y}; }

inline glm::vec3 moved(const glm::mat4 &transform, glm::vec3 point) {
    return glm::vec3(transform * glm::vec4(point, 1.0f));
}

// A turn in degrees.
inline glm::quat turned(float degrees, glm::vec3 axis) {
    return glm::angleAxis(glm::radians(degrees), glm::normalize(axis));
}

// The angle in degrees between two turns. A quaternion and its negative are the same turn.
inline float angleBetween(const glm::mat3 &a, const glm::mat3 &b) {
    float widest = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        const glm::vec3 from = glm::normalize(a[axis]);
        const glm::vec3 to = glm::normalize(b[axis]);
        widest = std::max(widest, glm::degrees(std::atan2(glm::length(glm::cross(from, to)),
                                                          glm::dot(from, to))));
    }
    return widest;
}

inline float angleBetween(glm::quat a, glm::quat b) {
    return angleBetween(glm::mat3_cast(a), glm::mat3_cast(b));
}

// --- The file ------------------------------------------------------------------------------------

struct Track {
    int node = 0;
    std::string_view path; // translation, rotation or scale
    std::string_view interpolation;
    std::vector<float> times;
    std::vector<float> values;
};

struct Rig {
    std::string nodes; // the list of nodes as JSON. One has the members "mesh":0,"skin":0
    std::string roots;
    std::vector<int> bones;         // the nodes that are bones, in the order of the file
    std::vector<glm::mat4> toBones; // the inverse bind matrix of each bone
    std::vector<float> positions;
    std::vector<std::uint32_t> joints; // four for each vertex: indices into `bones`
    std::vector<float> weights;        // four for each vertex
    std::vector<Track> tracks;
    std::string_view moreAttributes; // of the mesh. Starts with a comma
};

inline std::string typeName(int parts) {
    return parts == 1 ? "SCALAR" : parts == 16 ? "MAT4" : std::format("VEC{}", parts);
}

// Like File::floats, with no limits in the JSON text, so a value may be no number.
inline int floats(gltf::File &file, int parts, const std::vector<float> &values) {
    std::string bytes;
    for (const float value : values) {
        bytes += gltf::littleEndian(std::bit_cast<std::uint32_t>(value), 4);
    }
    return file.accessor(bytes, 5126, typeName(parts),
                         values.size() / static_cast<std::size_t>(parts));
}

inline std::string textOf(const Rig &rig) {
    gltf::File file;
    file.roots = rig.roots;
    const std::size_t vertices = rig.positions.size() / 3;
    std::vector<float> normals;
    std::vector<std::uint32_t> indices;
    for (std::size_t vertex = 0; vertex < vertices; ++vertex) {
        normals.insert(normals.end(), {0.0f, 0.0f, 1.0f});
        indices.push_back(static_cast<std::uint32_t>(vertex));
    }
    const int positions = file.floats(3, rig.positions);
    const int normalsAt = file.floats(3, normals);
    std::string joints;
    for (const std::uint32_t joint : rig.joints) {
        joints += gltf::littleEndian(joint, 1);
    }
    std::string attributes;
    if (!rig.joints.empty()) {
        attributes = std::format(R"(,"JOINTS_0":{})",
                                 file.accessor(joints, 5121, "VEC4", rig.joints.size() / 4));
    }
    if (!rig.weights.empty()) {
        attributes += std::format(R"(,"WEIGHTS_0":{})", floats(file, 4, rig.weights));
    }
    attributes += rig.moreAttributes;

    std::vector<float> matrices;
    for (const glm::mat4 &matrix : rig.toBones) {
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                matrices.push_back(matrix[column][row]);
            }
        }
    }
    std::string bones;
    for (const int bone : rig.bones) {
        bones += (bones.empty() ? "" : ",") + std::to_string(bone);
    }
    std::string samplers;
    std::string channels;
    for (std::size_t index = 0; index < rig.tracks.size(); ++index) {
        const Track &track = rig.tracks[index];
        const std::string_view comma = index == 0 ? "" : ",";
        const int input = file.floats(1, track.times);
        const int output = floats(file, track.path == "rotation" ? 4 : 3, track.values);
        samplers += std::format(R"({}{{"input":{},"output":{},"interpolation":"{}"}})", comma,
                                input, output, track.interpolation);
        channels += std::format(R"({}{{"sampler":{},"target":{{"node":{},"path":"{}"}}}})", comma,
                                index, track.node, track.path);
    }
    const gltf::Primitive parts{.positions = positions,
                                .normals = normalsAt,
                                .indices = file.indices(indices),
                                .moreAttributes = attributes};
    file.members = R"("nodes":[)" + rig.nodes + R"(],"meshes":[{"primitives":[)" +
                   gltf::primitive(parts) + "]}]," +
                   std::format(R"("skins":[{{"joints":[{}],"inverseBindMatrices":{}}}])", bones,
                               floats(file, 16, matrices));
    if (!rig.tracks.empty()) {
        file.members +=
            std::format(R"(,"animations":[{{"name":"wave","samplers":[{}],"channels":[{}]}}])",
                        samplers, channels);
    }
    return file.text();
}

// Two bones, one above the other, and the clip `wave` of 2 seconds. In the axes of the world:
// - `root` is at (0, 0, 10) and is turned by 90 degrees around Z. It moves to (4, 0, 10) until 0.5
//   seconds and then back.
// - `tip` is 5 above `root`. It turns by 90 degrees around its X until 0.5 seconds and then back,
//   and its scale is 2 from 0.5 seconds to the end. The key at 0.5 is the negative quaternion,
//   which is the same turn.
// - Vertex 0 is at (0, 0, 17) on `tip`, vertex 1 at (1, 0, 12) on `root`, and vertex 2 at
//   (0, 2, 15) is on both with half of its weight.
inline Rig wave() {
    constexpr float kHalf = 0.70710678f; // the sine and the cosine of 45 degrees
    const glm::mat4 one(1.0f);
    const glm::mat4 turn = glm::rotate(one, glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    Rig rig;
    rig.nodes = R"({"mesh":0,"skin":0},)"
                R"({"name":"root","translation":[0,10,0],"rotation":[0,0.70710678,0,0.70710678],)"
                R"("children":[2]},{"name":"tip","translation":[0,5,0]})";
    rig.roots = "0,1";
    rig.bones = {1, 2};
    rig.toBones = {glm::inverse(glm::translate(one, glm::vec3(0.0f, 10.0f, 0.0f)) * turn),
                   glm::inverse(glm::translate(one, glm::vec3(0.0f, 15.0f, 0.0f)) * turn)};
    rig.positions = {0, 17, 0, 1, 12, 0, 0, 15, -2};
    rig.joints = {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0};
    rig.weights = {1, 0, 0, 0, 1, 0, 0, 0, 0.5f, 0.5f, 0, 0};
    rig.tracks = {
        {1, "translation", "LINEAR", {0, 0.5f, 2}, {0, 10, 0, 4, 10, 0, 0, 10, 0}},
        {2, "rotation", "LINEAR", {0, 0.5f, 2}, {0, 0, 0, 1, -kHalf, 0, 0, -kHalf, 0, 0, 0, 1}},
        {2, "scale", "STEP", {0, 0.5f, 2}, {1, 1, 1, 2, 2, 2, 1, 1, 1}},
    };
    return rig;
}

// The same model in a file that lists the child before its parent.
inline Rig childFirst(Rig rig) {
    REQUIRE(rig.bones.size() == 2U);
    std::swap(rig.bones[0], rig.bones[1]);
    std::swap(rig.toBones[0], rig.toBones[1]);
    for (std::size_t index = 0; index < rig.joints.size(); ++index) {
        if (rig.weights[index] > 0.0f) {
            rig.joints[index] = 1 - rig.joints[index];
        }
    }
    return rig;
}

// --- The model -----------------------------------------------------------------------------------

inline std::size_t boneOf(const p341::Model &model, std::string_view name) {
    CAPTURE(name);
    const int bone = p341::findBone(model, name);
    REQUIRE(bone >= 0);
    REQUIRE(static_cast<std::size_t>(bone) < model.bones.size());
    REQUIRE(model.bones[static_cast<std::size_t>(bone)].name == name);
    return static_cast<std::size_t>(bone);
}

inline const p341::ModelClip &clipOf(const p341::Model &model, std::string_view name) {
    CAPTURE(name);
    const int clip = p341::findClip(model, name);
    REQUIRE(clip >= 0);
    REQUIRE(static_cast<std::size_t>(clip) < model.clips.size());
    REQUIRE(model.clips[static_cast<std::size_t>(clip)].name == name);
    return model.clips[static_cast<std::size_t>(clip)];
}

// Where the bones put a vertex: the sum that the shader makes.
inline glm::vec3 skinned(const p341::ModelVertex &vertex, const p341::BoneMatrices &skin) {
    glm::vec3 position{0.0f};
    for (int part = 0; part < 4; ++part) {
        if (vertex.weights[part] != 0.0f) {
            const glm::mat4 &bone = skin.bones.at(vertex.bones[part]);
            position += vertex.weights[part] * moved(bone, vertex.position);
        }
    }
    return position;
}

// The skinned vertices of all meshes, in the order of the model.
inline std::vector<glm::vec3> skinnedPoints(const p341::Model &model,
                                            const p341::BoneMatrices &toModel) {
    const p341::BoneMatrices skin = p341::skinMatrices(model, toModel);
    std::vector<glm::vec3> points;
    for (const p341::ModelMesh &mesh : model.meshes) {
        for (const p341::ModelVertex &vertex : mesh.vertices) {
            points.push_back(skinned(vertex, skin));
        }
    }
    REQUIRE(!points.empty());
    return points;
}

} // namespace rig
