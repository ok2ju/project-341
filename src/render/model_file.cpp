#include "render/model_file.h"

#include "render/file.h"

#include <cgltf.h>
#include <glm/gtc/matrix_access.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>

namespace p341 {

namespace {

// No size or place in a file is larger, so no sum or product of them overflows.
constexpr cgltf_size kMaxBytes = cgltf_size{1} << 30U;

// Each draw copies all vertices of its primitive, also those that no triangle uses. Without this
// limit, a small file with many nodes could fill the memory.
constexpr std::size_t kMaxModelVertices = 1'000'000;

using Data = std::unique_ptr<cgltf_data, decltype(&cgltf_free)>;

// A function below that returns a text gives the reason to refuse the model. Empty: it is good.

// The change from the axes of glTF, with Y up, to the axes of the world: (x, y, z) becomes
// (x, -z, y).
constexpr glm::mat4 kToWorldAxes{{1, 0, 0, 0}, {0, 0, 1, 0}, {0, -1, 0, 0}, {0, 0, 0, 1}};

ModelResult refused(std::string_view path, std::string_view reason) {
    return {
        .ok = false,
        .message = "the model cannot be read: " + std::string(path) + ": " + std::string(reason),
        .model = {},
    };
}

std::string_view reasonOf(cgltf_result result) {
    switch (result) {
    case cgltf_result_success:
        return {};
    case cgltf_result_data_too_short:
        return "it ends too early, or it points outside its data";
    case cgltf_result_out_of_memory:
        return "not enough memory";
    default:
        return "it is no valid glTF 2.0 file";
    }
}

bool isData(const char *uri) { return std::string_view(uri).starts_with("data:"); }

// What the loader does not support, and sizes that are too large. No data are loaded yet.
std::string checkHeader(const cgltf_data &data) {
    if (data.asset.version == nullptr || !std::string_view(data.asset.version).starts_with("2.")) {
        return "it is no valid glTF 2.0 file";
    }
    if (data.extensions_required_count > 0) {
        return "it needs the extension " + std::string(data.extensions_required[0]);
    }
    for (const cgltf_buffer &buffer : std::span(data.buffers, data.buffers_count)) {
        if (buffer.uri != nullptr && !isData(buffer.uri)) {
            return "its data are in another file";
        }
        if (buffer.size > kMaxBytes) {
            return "its data are too large";
        }
    }
    for (const cgltf_image &image : std::span(data.images, data.images_count)) {
        if (image.uri != nullptr && !isData(image.uri)) {
            return "an image is in another file";
        }
    }
    return {};
}

// glTF asks that each number starts at a multiple of its size. cgltf reads it as if it does.
bool isAligned(const cgltf_buffer_view &view, cgltf_size offset, cgltf_component_type type) {
    const cgltf_size size = cgltf_component_size(type);
    const auto start = std::bit_cast<std::uintptr_t>(view.buffer->data) + view.offset + offset;
    return size != 0 && start % size == 0 && view.stride % size == 0;
}

// cgltf_validate adds sizes with no check for an overflow, and it reads the indices of a sparse
// accessor before it checks their buffer view. So these checks come before it.
std::string_view checkSizes(const cgltf_data &data) {
    for (const cgltf_buffer &buffer : std::span(data.buffers, data.buffers_count)) {
        if (buffer.data == nullptr) {
            return "a buffer has no data";
        }
    }
    for (const cgltf_buffer_view &view : std::span(data.buffer_views, data.buffer_views_count)) {
        if (view.offset > view.buffer->size || view.size > view.buffer->size - view.offset ||
            view.stride > kMaxBytes) {
            return "a buffer view points outside its buffer";
        }
    }
    for (const cgltf_accessor &accessor : std::span(data.accessors, data.accessors_count)) {
        if (accessor.offset > kMaxBytes || accessor.count > kMaxBytes ||
            accessor.sparse.count > kMaxBytes || accessor.sparse.indices_byte_offset > kMaxBytes ||
            accessor.sparse.values_byte_offset > kMaxBytes) {
            return "an accessor points outside its data";
        }
        const cgltf_accessor_sparse &sparse = accessor.sparse;
        if ((accessor.buffer_view != nullptr &&
             !isAligned(*accessor.buffer_view, accessor.offset, accessor.component_type)) ||
            (accessor.is_sparse != 0 &&
             !isAligned(*sparse.indices_buffer_view, sparse.indices_byte_offset,
                        sparse.indices_component_type))) {
            return "an accessor does not start at a multiple of the size of its numbers";
        }
    }
    return {};
}

// The accessors of one primitive.
struct Source {
    const cgltf_accessor *positions = nullptr;
    const cgltf_accessor *normals = nullptr;
    const cgltf_accessor *uvs = nullptr;     // may be missing
    const cgltf_accessor *indices = nullptr; // may be missing
};

Source sourceOf(const cgltf_primitive &primitive) {
    return {
        .positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0),
        .normals = cgltf_find_accessor(&primitive, cgltf_attribute_type_normal, 0),
        .uvs = cgltf_find_accessor(&primitive, cgltf_attribute_type_texcoord, 0),
        .indices = primitive.indices,
    };
}

bool isReadable(const cgltf_accessor &accessor, cgltf_type type) {
    return accessor.type == type && accessor.buffer_view != nullptr;
}

// The number of indices, also for a primitive that has none and counts up.
std::size_t indexCount(const Source &source) {
    return source.indices != nullptr ? source.indices->count : source.positions->count;
}

std::string_view checkPrimitive(const cgltf_primitive &primitive) {
    if (primitive.type != cgltf_primitive_type_triangles) {
        return "a mesh is not made of triangles";
    }
    const Source source = sourceOf(primitive);
    for (const cgltf_accessor *accessor :
         {source.positions, source.normals, source.uvs, source.indices}) {
        if (accessor != nullptr && accessor->is_sparse != 0) {
            return "a mesh has a sparse accessor";
        }
    }
    if (source.positions == nullptr || !isReadable(*source.positions, cgltf_type_vec3)) {
        return "a mesh has no positions";
    }
    if (source.normals == nullptr || !isReadable(*source.normals, cgltf_type_vec3)) {
        return "a mesh has no normals";
    }
    if (source.uvs != nullptr && !isReadable(*source.uvs, cgltf_type_vec2)) {
        return "a mesh has texture coordinates that cannot be read";
    }
    if (source.indices != nullptr && !isReadable(*source.indices, cgltf_type_scalar)) {
        return "a mesh has indices that cannot be read";
    }
    if (source.normals->count != source.positions->count ||
        (source.uvs != nullptr && source.uvs->count != source.positions->count)) {
        return "a mesh has not the same number of positions, normals and texture coordinates";
    }
    if (indexCount(source) == 0 || indexCount(source) % 3 != 0) {
        return "a mesh has a triangle with less than three corners";
    }
    return {};
}

// Checks each primitive that a node draws, and the number of their triangles and vertices.
std::string checkMeshes(const cgltf_data &data) {
    std::size_t triangles = 0;
    std::size_t vertices = 0;
    for (const cgltf_node &node : std::span(data.nodes, data.nodes_count)) {
        if (node.mesh == nullptr) {
            continue;
        }
        for (const cgltf_primitive &primitive :
             std::span(node.mesh->primitives, node.mesh->primitives_count)) {
            const std::string_view reason = checkPrimitive(primitive);
            if (!reason.empty()) {
                return std::string(reason);
            }
            const Source source = sourceOf(primitive);
            triangles += indexCount(source) / 3;
            vertices += source.positions->count;
        }
    }
    if (triangles == 0) {
        return "it has no mesh";
    }
    if (triangles > static_cast<std::size_t>(kMaxModelTriangles)) {
        return "it has " + std::to_string(triangles) + " triangles, and the limit is " +
               std::to_string(kMaxModelTriangles);
    }
    if (vertices > kMaxModelVertices) {
        return "it has " + std::to_string(vertices) + " vertices, and the limit is " +
               std::to_string(kMaxModelVertices);
    }
    return {};
}

bool isFinite(glm::vec3 value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

// From the node to the model, both in the axes of glTF. Nothing when the transform is broken or
// presses the node flat: such a node has no normals and no directions.
std::optional<glm::mat4> transformOf(const cgltf_node &node) {
    glm::mat4 transform{1.0f};
    cgltf_node_transform_world(&node, glm::value_ptr(transform));
    const glm::mat3 axes(transform);
    const float volume = std::abs(glm::determinant(axes));
    const float box = glm::length(axes[0]) * glm::length(axes[1]) * glm::length(axes[2]);
    constexpr float kFlat = 1e-6f; // the rounding error of a determinant, for a box of 1
    const bool isSolid = std::isfinite(volume) && volume > kFlat * box; // false for no number
    if (!isSolid || !isFinite(glm::vec3(transform[3])) ||
        glm::row(transform, 3) != glm::vec4(0, 0, 0, 1)) {
        return std::nullopt;
    }
    return transform;
}

// Adds one primitive that passed checkPrimitive. `toWorld` goes from the axes of glTF, in the space
// of the primitive, to the model in the axes of the world.
std::string_view addMesh(const cgltf_primitive &primitive, const glm::mat4 &toWorld, int material,
                         Model &model) {
    const Source source = sourceOf(primitive);
    const glm::mat3 axes(toWorld);
    const glm::mat3 normalToWorld = normalMatrix(toWorld);
    ModelMesh mesh;
    mesh.material = material;

    mesh.vertices.resize(source.positions->count);
    for (std::size_t index = 0; index < mesh.vertices.size(); ++index) {
        glm::vec3 position{0.0f};
        glm::vec3 normal{0.0f};
        glm::vec2 uv{0.0f};
        cgltf_accessor_read_float(source.positions, index, glm::value_ptr(position), 3);
        cgltf_accessor_read_float(source.normals, index, glm::value_ptr(normal), 3);
        if (source.uvs != nullptr) {
            cgltf_accessor_read_float(source.uvs, index, glm::value_ptr(uv), 2);
        }
        position = glm::vec3(toWorld * glm::vec4(position, 1.0f));
        normal = normalToWorld * normal;
        const float length = glm::length(normal);
        if (!isFinite(position) || !std::isfinite(length) || length <= 0.0f) {
            return "a mesh has a position that is no number, or a normal with no direction";
        }
        if (!std::isfinite(uv.x) || !std::isfinite(uv.y)) {
            return "a mesh has a texture coordinate that is no number";
        }
        mesh.vertices[index] = {.position = position, .normal = normal / length, .uv = uv};
    }

    mesh.indices.resize(indexCount(source));
    for (std::size_t place = 0; place < mesh.indices.size(); ++place) {
        const std::size_t index =
            source.indices != nullptr ? cgltf_accessor_read_index(source.indices, place) : place;
        if (index >= mesh.vertices.size()) {
            return "a mesh has an index with no vertex";
        }
        mesh.indices[place] = static_cast<uint32_t>(index);
    }
    // A mirror turns the corners of each triangle around, and its front would look inwards.
    if (glm::determinant(axes) < 0.0f) {
        for (std::size_t corner = 0; corner < mesh.indices.size(); corner += 3) {
            std::swap(mesh.indices[corner + 1], mesh.indices[corner + 2]);
        }
    }
    model.meshes.push_back(std::move(mesh));
    return {};
}

// The text of a name in the file. cgltf leaves the JSON escapes in it.
std::string nameOf(char *name) {
    if (name == nullptr) {
        return {};
    }
    cgltf_decode_string(name);
    return name;
}

// The bytes of an image that lies in a `data:` URI. Empty when they cannot be read.
std::vector<uint8_t> decodeUri(const cgltf_data &data, const char *uri) {
    constexpr std::string_view kMark = ";base64,";
    const std::string_view text(uri);
    const std::size_t mark = text.find(kMark);
    if (mark == std::string_view::npos) {
        return {};
    }
    const std::size_t first = mark + kMark.size();
    const std::size_t end = std::min(text.find('=', first), text.size()); // `=` fills up the end
    const std::size_t size = (end - first) * 3 / 4;
    const cgltf_options options{};
    void *decoded = nullptr;
    if (cgltf_load_buffer_base64(&options, size, uri + first, &decoded) != cgltf_result_success) {
        return {};
    }
    const auto *start = static_cast<const uint8_t *>(decoded);
    std::vector<uint8_t> bytes(start, start + size);
    data.memory.free_func(data.memory.user_data, decoded);
    return bytes;
}

std::string readImage(const cgltf_data &data, const cgltf_image &source, ModelMaterial &material) {
    std::vector<uint8_t> bytes;
    if (source.buffer_view != nullptr) {
        const uint8_t *first = cgltf_buffer_view_data(source.buffer_view);
        bytes.assign(first, first + source.buffer_view->size);
    } else if (source.uri != nullptr) {
        bytes = decodeUri(data, source.uri);
    }
    ImageResult result = decodeImage(bytes, "the base colour of " + material.name);
    if (!result.ok) {
        return result.message;
    }
    material.image = std::move(result.image);
    return {};
}

std::string readMaterials(const cgltf_data &data, Model &model) {
    for (const cgltf_material &source : std::span(data.materials, data.materials_count)) {
        // cgltf fills in the defaults of glTF: white, and a roughness of 1.
        const cgltf_pbr_metallic_roughness &values = source.pbr_metallic_roughness;
        ModelMaterial material{
            .name = nameOf(source.name),
            .baseColor = glm::make_vec3(values.base_color_factor),
            .roughness = values.roughness_factor,
            .image = std::nullopt,
        };
        if (!isFinite(material.baseColor) || !std::isfinite(material.roughness)) {
            return "a material has a base colour or a roughness that is no number";
        }
        if (const cgltf_texture *texture = values.base_color_texture.texture) {
            if (texture->image == nullptr) {
                return "a texture has no image";
            }
            std::string reason = readImage(data, *texture->image, material);
            if (!reason.empty()) {
                return reason;
            }
        }
        model.materials.push_back(std::move(material));
    }
    return {};
}

// Needs the materials of the file in `model`.
std::string readNodes(const cgltf_data &data, Model &model) {
    const std::size_t noMaterial = model.materials.size(); // the extra row, when a mesh needs it
    for (const cgltf_node &node : std::span(data.nodes, data.nodes_count)) {
        if (node.mesh == nullptr && node.name == nullptr) {
            continue;
        }
        const std::optional<glm::mat4> transform = transformOf(node);
        if (!transform) {
            return "a node has a transform that is flat or no number";
        }
        const glm::mat4 toWorld = kToWorldAxes * *transform;
        if (node.name != nullptr) {
            model.nodes.push_back({
                .name = nameOf(node.name),
                .transform = toWorld * glm::transpose(kToWorldAxes), // a turn: this is its inverse
            });
        }
        if (node.mesh == nullptr) {
            continue;
        }
        for (const cgltf_primitive &primitive :
             std::span(node.mesh->primitives, node.mesh->primitives_count)) {
            const std::size_t material = primitive.material != nullptr
                                             ? cgltf_material_index(&data, primitive.material)
                                             : noMaterial;
            if (material == model.materials.size()) {
                model.materials.emplace_back();
            }
            // The bones move a mesh with a skin, and glTF ignores the transform of its node.
            const std::string_view reason =
                addMesh(primitive, node.skin != nullptr ? kToWorldAxes : toWorld,
                        static_cast<int>(material), model);
            if (!reason.empty()) {
                return std::string(reason);
            }
        }
    }
    return {};
}

} // namespace

ModelResult loadModel(std::string_view path) {
    // The data of a .glb file stay in `content`.
    const std::optional<std::string> content = readFile(path);
    if (!content) {
        return {
            .ok = false,
            .message = "the model file does not open: " + std::string(path),
            .model = {},
        };
    }
    const cgltf_options options{};
    cgltf_data *parsed = nullptr;
    const cgltf_result result = cgltf_parse(&options, content->data(), content->size(), &parsed);
    const Data data(parsed, &cgltf_free);
    std::string reason(reasonOf(result));
    if (reason.empty()) {
        reason = checkHeader(*data);
    }
    if (reason.empty()) {
        // No path: every buffer lies inside the file.
        reason = reasonOf(cgltf_load_buffers(&options, data.get(), nullptr));
    }
    if (reason.empty()) {
        reason = checkSizes(*data);
    }
    if (reason.empty()) {
        reason = reasonOf(cgltf_validate(data.get()));
    }
    if (reason.empty()) {
        reason = checkMeshes(*data);
    }
    ModelResult loaded{.ok = true, .message = {}, .model = {}};
    if (reason.empty()) {
        reason = readMaterials(*data, loaded.model);
    }
    if (reason.empty()) {
        reason = readNodes(*data, loaded.model);
    }
    if (!reason.empty()) {
        return refused(path, reason);
    }
    return loaded;
}

const ModelNode *findNode(const Model &model, std::string_view name) {
    const auto found = std::ranges::find(model.nodes, name, &ModelNode::name);
    return found != model.nodes.end() ? &*found : nullptr;
}

glm::mat3 normalMatrix(const glm::mat4 &transform) {
    return glm::transpose(glm::inverse(glm::mat3(transform)));
}

} // namespace p341
