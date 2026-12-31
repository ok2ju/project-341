#include "render/world_mesh.h"

#include "core/log.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace p341 {

namespace {

// The two world axes that the texture coordinates of a face lie on.
struct UvAxes {
    glm::vec3 u;
    glm::vec3 v;
};

// The world axes, seen along the one that the face looks along most.
UvAxes uvAxes(glm::vec3 normal) {
    constexpr glm::vec3 kX(1.0f, 0.0f, 0.0f);
    constexpr glm::vec3 kY(0.0f, 1.0f, 0.0f);
    constexpr glm::vec3 kZ(0.0f, 0.0f, 1.0f);
    const glm::vec3 size = glm::abs(normal);
    if (size.z >= size.x && size.z >= size.y) {
        return {.u = kX, .v = kY};
    }
    return size.x >= size.y ? UvAxes{.u = kY, .v = kZ} : UvAxes{.u = kX, .v = kZ};
}

// Collects the vertices of each material, so that each one becomes one batch.
class MeshBuilder {
  public:
    void addBrush(const Brush &brush) {
        for (std::size_t index = 0; index < brush.faces.size(); ++index) {
            addFace(brush.faces[index], brush.planes[index].normal);
        }
    }

    WorldMesh build() const {
        WorldMesh mesh;
        for (std::size_t index = 0; index < byMaterial.size(); ++index) {
            const std::vector<WorldVertex> &vertices = byMaterial[index];
            if (vertices.empty()) {
                continue;
            }
            mesh.batches.push_back({
                .material = static_cast<Material>(index),
                .firstVertex = static_cast<int>(mesh.vertices.size()),
                .vertexCount = static_cast<int>(vertices.size()),
            });
            mesh.vertices.insert(mesh.vertices.end(), vertices.begin(), vertices.end());
        }
        return mesh;
    }

  private:
    void addFace(const Face &face, glm::vec3 normal) {
        const std::optional<Material> material = materialOf(face.material);
        if (!material) {
            return;
        }
        if (*material == Material::Wall && face.material != "wall") {
            logUnknown(face.material);
        }
        std::vector<WorldVertex> &vertices = byMaterial[static_cast<std::size_t>(*material)];
        const UvAxes axes = uvAxes(normal);
        const float repeatUnits = materialRow(*material).repeatUnits;
        // The axes, turned into the face. A cross product would not do: the same axes serve the
        // faces of both directions, so half of the faces are mirrored.
        const glm::vec3 tangent = glm::normalize(axes.u - (normal * glm::dot(axes.u, normal)));
        const glm::vec3 bitangent = glm::normalize(axes.v - (normal * glm::dot(axes.v, normal)) -
                                                   (tangent * glm::dot(axes.v, tangent)));
        for (std::size_t index = 1; index + 1 < face.vertices.size(); ++index) {
            for (const std::size_t corner : {std::size_t{0}, index, index + 1}) {
                const glm::vec3 position = face.vertices[corner];
                vertices.push_back({
                    .position = position,
                    .normal = normal,
                    .uv = glm::vec2(glm::dot(position, axes.u), glm::dot(position, axes.v)) /
                          repeatUnits,
                    .tangent = tangent,
                    .bitangent = bitangent,
                });
            }
        }
    }

    void logUnknown(const std::string &name) {
        if (std::ranges::find(unknownNames, name) == unknownNames.end()) {
            logWarn("unknown material " + name + ", drawn as wall");
            unknownNames.push_back(name);
        }
    }

    std::array<std::vector<WorldVertex>, kMaterialCount> byMaterial;
    std::vector<std::string> unknownNames; // the names that are logged
};

} // namespace

WorldMesh buildWorldMesh(const MapData &map) {
    MeshBuilder builder;
    for (const Brush &brush : map.brushes) {
        builder.addBrush(brush);
    }
    if (map.zone) {
        builder.addBrush(*map.zone);
    }
    for (const PushTrigger &trigger : map.pushTriggers) {
        builder.addBrush(trigger.volume);
    }
    return builder.build();
}

} // namespace p341
