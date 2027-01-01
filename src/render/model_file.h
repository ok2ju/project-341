#pragma once

#include "render/image.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_precision.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

// The most triangles that one model file can draw.
inline constexpr int kMaxModelTriangles = 20000; // [tune] (PLAN 10)

// The most bones of one model (PLAN 10). model.vert and shadow_model.vert hold the same number.
inline constexpr int kMaxBones = 65;

struct ModelVertex {
    // Z-up, with the transform of its node applied. With a skin: in the bind pose
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f}; // Z-up, unit length
    glm::vec2 uv{0.0f};     // as in the file: (0, 0) is the top left. (0, 0) when it has none
    // Indices into Model::bones, and the share of each. The shares add up to 1. In a model with no
    // skin every vertex keeps these values.
    glm::u8vec4 bones{0};
    glm::vec4 weights{1.0f, 0.0f, 0.0f, 0.0f};
};

struct ModelMaterial {
    std::string name;
    glm::vec3 baseColor{1.0f}; // linear, as in the file
    float roughness = 1.0f;
    std::optional<Image> image; // the base colour image: sRGB, the top row first
};

// One draw: the triangles of one node that have one material.
struct ModelMesh {
    std::vector<ModelVertex> vertices;
    std::vector<uint32_t> indices; // three for each triangle
    int material = 0;              // an index into Model::materials, always valid
};

struct ModelNode {
    std::string name;
    glm::mat4 transform{1.0f}; // from the node to the model, both in Z-up axes, parents included
};

// The place of a bone in the axes of its parent.
struct BonePlace {
    glm::vec3 pos{0.0f};
    glm::quat turn{1.0f, 0.0f, 0.0f, 0.0f}; // w, x, y, z. Unit length
    glm::vec3 scale{1.0f};
};

struct ModelBone {
    std::string name;
    int parent = -1;           // an index below the own one, or -1
    BonePlace rest;            // where the bone is when no clip moves it
    glm::mat4 base{1.0f};      // with no parent: the transform of the nodes above the bone
    glm::mat4 fromModel{1.0f}; // from the model in the bind pose to the bone
};

enum class BoneValue : uint8_t { Pos, Turn, Scale };

// The keys of one value of one bone.
struct BoneTrack {
    int bone = 0; // an index into Model::bones
    BoneValue value = BoneValue::Pos;
    bool steps = false;            // true: a value holds until the next key
    std::vector<float> times;      // seconds, growing. At least one
    std::vector<glm::vec4> values; // one for each time. Turn: x, y, z, w. Else xyz
};

struct ModelClip {
    std::string name;
    float seconds = 0.0f; // the last key. 0 for a clip with one key
    std::vector<BoneTrack> tracks;
};

struct Model {
    std::vector<ModelMesh> meshes;
    std::vector<ModelMaterial> materials;
    std::vector<ModelNode> nodes; // each node with a name
    std::vector<ModelBone> bones; // a parent comes before its children. Empty with no skin
    std::vector<ModelClip> clips; // empty with no skin
};

struct ModelResult {
    bool ok = false;
    std::string message; // empty when ok
    Model model;         // empty when not ok
};

// Reads a .glb file, or a .gltf file with its data inside. A model file that names another file is
// refused. The skeleton and the clips are turned to Z-up like the vertices. The clips of a file
// with no skin are left out. All nodes are read, whatever their scene. `path` is UTF-8. A message
// names the path.
ModelResult loadModel(std::string_view path);

// The first node with this name, or nullptr. It lives as long as `model`.
const ModelNode *findNode(const Model &model, std::string_view name);

// The index of the first bone or clip with this name, or -1.
int findBone(const Model &model, std::string_view name);
int findClip(const Model &model, std::string_view name);

// Turns the normals of a model that `transform` places. The result is not normalized.
glm::mat3 normalMatrix(const glm::mat4 &transform);

} // namespace p341
