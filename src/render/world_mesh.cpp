#include "render/world_mesh.h"

#include "core/log.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace p341 {

namespace {

constexpr float kGridCellUnits = 64.0f; // the world size of one cell of the grid texture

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
        for (std::size_t index = 1; index + 1 < face.vertices.size(); ++index) {
            for (const std::size_t corner : {std::size_t{0}, index, index + 1}) {
                const glm::vec3 position = face.vertices[corner];
                vertices.push_back({
                    .position = position,
                    .normal = normal,
                    .uv = gridUv(position, normal),
                });
            }
        }
    }

    // The grid lies on the world axes, seen along the axis that the face looks along most.
    static glm::vec2 gridUv(glm::vec3 position, glm::vec3 normal) {
        const glm::vec3 size = glm::abs(normal);
        const glm::vec3 cell = position / kGridCellUnits;
        if (size.z >= size.x && size.z >= size.y) {
            return {cell.x, cell.y};
        }
        return size.x >= size.y ? glm::vec2(cell.y, cell.z) : glm::vec2(cell.x, cell.z);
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
