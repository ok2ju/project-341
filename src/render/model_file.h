#pragma once

#include "render/image.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

// The most triangles that one model file can draw.
inline constexpr int kMaxModelTriangles = 20000; // [tune] (PLAN 10)

struct ModelVertex {
    glm::vec3 position{0.0f}; // Z-up, with the transform of its node applied, except with a skin
    glm::vec3 normal{0.0f};   // Z-up, unit length
    glm::vec2 uv{0.0f};       // as in the file: (0, 0) is the top left. (0, 0) when it has none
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

struct Model {
    std::vector<ModelMesh> meshes;
    std::vector<ModelMaterial> materials;
    std::vector<ModelNode> nodes; // each node with a name
};

struct ModelResult {
    bool ok = false;
    std::string message; // empty when ok
    Model model;         // empty when not ok
};

// Reads a .glb file, or a .gltf file with its data inside. A model file that names another file is
// refused. A skeleton and the clips are left out, and all nodes are read, whatever their scene.
// `path` is UTF-8. A message names the path.
ModelResult loadModel(std::string_view path);

// The first node with this name, or nullptr. It lives as long as `model`.
const ModelNode *findNode(const Model &model, std::string_view name);

// Turns the normals of a model that `transform` places. The result is not normalized.
glm::mat3 normalMatrix(const glm::mat4 &transform);

} // namespace p341
