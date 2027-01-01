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
#include <numeric>
#include <span>
#include <utility>

namespace p341 {

namespace {

// No size or place in a file is larger, so no sum or product of them overflows.
constexpr cgltf_size kMaxBytes = cgltf_size{1} << 30U;

// Each draw copies all vertices of its primitive, also those that no triangle uses. Without this
// limit, a small file with many nodes could fill the memory.
constexpr std::size_t kMaxModelVertices = 1'000'000;

// Many tracks can use the same keys of the file, and each of them gets a copy.
constexpr std::size_t kMaxModelKeys = 1'000'000;

// Weights in a file are rounded. The loader divides them by their sum.
constexpr float kWeightTolerance = 0.01f;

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

glm::vec3 toWorldAxes(glm::vec3 point) { return {point.x, -point.z, point.y}; }

// `transform` of glTF between two spaces that both change to the axes of the world.
glm::mat4 toWorldAxes(const glm::mat4 &transform) {
    return kToWorldAxes * transform * glm::transpose(kToWorldAxes); // a turn: this is its inverse
}

// The text of a name in the file. cgltf leaves the JSON escapes in it.
std::string nameOf(const char *name) {
    if (name == nullptr) {
        return {};
    }
    std::string text(name);
    text.resize(cgltf_decode_string(text.data()));
    return text;
}

// The skin of the file, or nullptr.
const cgltf_skin *skinOf(const cgltf_data &data) {
    return data.skins_count > 0 ? data.skins : nullptr;
}

// The index of `node` in the skin, or -1.
int jointOf(const cgltf_skin &skin, const cgltf_node *node) {
    const std::span joints(skin.joints, skin.joints_count);
    const auto found = std::ranges::find(joints, node);
    return found != joints.end() ? static_cast<int>(found - joints.begin()) : -1;
}

int depthOf(const cgltf_node *node) {
    int depth = 0;
    for (; node->parent != nullptr; node = node->parent) { // cgltf_validate refuses a ring
        ++depth;
    }
    return depth;
}

// Adds the bone of `node`. Its `fromModel` stays the identity.
std::string_view addBone(const cgltf_skin &skin, const cgltf_node &node, int parent, Model &model) {
    if (node.has_matrix != 0) {
        return "a bone has a matrix in place of a place, a turn and a scale";
    }
    glm::mat4 base{1.0f};
    if (parent < 0 && node.parent != nullptr) {
        for (const cgltf_node *above = node.parent; above != nullptr; above = above->parent) {
            if (jointOf(skin, above) >= 0) {
                return "a node between two bones is no bone";
            }
        }
        const std::optional<glm::mat4> above = transformOf(*node.parent);
        if (!above) {
            return "a node above the bones has a transform that is flat or no number";
        }
        base = toWorldAxes(*above);
    }
    const glm::quat turn(node.rotation[3], node.rotation[0], -node.rotation[2], node.rotation[1]);
    if (!transformOf(node) || !(glm::length(turn) > 0.0f)) {
        return "a bone has a rest place that is flat or no number";
    }
    model.bones.push_back({
        .name = nameOf(node.name),
        .parent = parent,
        .rest =
            {
                .pos = toWorldAxes(glm::make_vec3(node.translation)),
                .turn = glm::normalize(turn),
                .scale = {node.scale[0], node.scale[2], node.scale[1]},
            },
        .base = base,
    });
    return {};
}

// Fills `bones` of the model. `boneOf` gets the index of the bone for each joint of the skin.
std::string readBones(const cgltf_data &data, Model &model, std::vector<uint8_t> &boneOf) {
    const cgltf_skin *skin = skinOf(data);
    if (skin == nullptr) {
        return {};
    }
    if (data.skins_count > 1) {
        return "it has more than one skin";
    }
    if (skin->joints_count == 0 || skin->joints_count > static_cast<cgltf_size>(kMaxBones)) {
        return "it has " + std::to_string(skin->joints_count) + " bones, and the limit is " +
               std::to_string(kMaxBones);
    }
    // No bind matrices: each of them is the identity.
    const cgltf_accessor *binds = skin->inverse_bind_matrices;
    if (binds != nullptr && (!isReadable(*binds, cgltf_type_mat4) || binds->is_sparse != 0 ||
                             binds->count < skin->joints_count)) {
        return "it has not one bind matrix for each bone";
    }
    // A parent is nearer to the root than its children.
    std::vector<std::size_t> order(skin->joints_count);
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::stable_sort(order, {},
                             [&](std::size_t joint) { return depthOf(skin->joints[joint]); });
    boneOf.resize(order.size());
    for (const std::size_t joint : order) {
        const cgltf_node &node = *skin->joints[joint];
        const int parentJoint = jointOf(*skin, node.parent);
        const int parent =
            parentJoint >= 0 ? int{boneOf[static_cast<std::size_t>(parentJoint)]} : -1;
        boneOf[joint] = static_cast<uint8_t>(model.bones.size());
        const std::string_view reason = addBone(*skin, node, parent, model);
        if (!reason.empty()) {
            return std::string(reason);
        }
        if (binds != nullptr) {
            glm::mat4 bind{1.0f};
            cgltf_accessor_read_float(binds, joint, glm::value_ptr(bind),
                                      cgltf_num_components(cgltf_type_mat4));
            if (!isFinite(glm::vec3(bind[0])) || !isFinite(glm::vec3(bind[1])) ||
                !isFinite(glm::vec3(bind[2])) || !isFinite(glm::vec3(bind[3]))) {
                return "a bind matrix is no number";
            }
            // An exporter inverts the matrix, so its last row can have a rounding error.
            constexpr float kRowTolerance = 1e-4f;
            const glm::vec4 row = glm::row(bind, 3);
            if (!(glm::distance(row, glm::vec4(0, 0, 0, 1)) <= kRowTolerance)) { // also no number
                return "a bind matrix has a last row that is not 0 0 0 1";
            }
            bind = glm::row(bind, 3, glm::vec4(0, 0, 0, 1));
            model.bones.back().fromModel = toWorldAxes(bind);
        }
    }
    return {};
}

// A value of a track in the axes of the world. Nothing when it is no number or no turn.
std::optional<glm::vec4> keyValue(BoneValue value, glm::vec4 key) {
    if (!isFinite(glm::vec3(key)) || !std::isfinite(key.w)) {
        return std::nullopt;
    }
    switch (value) {
    case BoneValue::Pos:
        return glm::vec4(toWorldAxes(glm::vec3(key)), 0.0f);
    case BoneValue::Scale:
        return glm::vec4(key.x, key.z, key.y, 0.0f);
    case BoneValue::Turn:
        break;
    }
    const float length = glm::length(key);
    if (!std::isfinite(length) || length <= 0.0f) {
        return std::nullopt;
    }
    return glm::vec4(key.x, -key.z, key.y, key.w) / length;
}

// Adds the track of one channel to `clip`. `bone` is the bone that it moves.
std::string_view addTrack(const cgltf_animation_channel &channel, int bone, ModelClip &clip) {
    BoneTrack track{.bone = bone};
    switch (channel.target_path) {
    case cgltf_animation_path_type_translation:
        track.value = BoneValue::Pos;
        break;
    case cgltf_animation_path_type_rotation:
        track.value = BoneValue::Turn;
        break;
    case cgltf_animation_path_type_scale:
        track.value = BoneValue::Scale;
        break;
    default:
        return "a clip moves something other than the place, the turn or the scale of a bone";
    }
    const cgltf_animation_sampler &sampler = *channel.sampler;
    if (sampler.interpolation == cgltf_interpolation_type_cubic_spline) {
        return "a clip has a cubic track";
    }
    track.steps = sampler.interpolation == cgltf_interpolation_type_step;
    const cgltf_accessor &times = *sampler.input;
    const cgltf_accessor &values = *sampler.output;
    const bool isTurn = track.value == BoneValue::Turn;
    if (!isReadable(times, cgltf_type_scalar) || times.is_sparse != 0 ||
        !isReadable(values, isTurn ? cgltf_type_vec4 : cgltf_type_vec3) || values.is_sparse != 0) {
        return "a clip has a track that cannot be read";
    }
    if (times.count == 0 || times.count != values.count) {
        return "a clip has a track with not one value for each time";
    }
    float last = -1.0f;
    for (cgltf_size index = 0; index < times.count; ++index) {
        float time = 0.0f;
        glm::vec4 key{0.0f};
        cgltf_accessor_read_float(&times, index, &time, 1);
        cgltf_accessor_read_float(&values, index, glm::value_ptr(key), isTurn ? 4 : 3);
        if (!std::isfinite(time) || time < 0.0f || time <= last) {
            return "a clip has times that do not grow from 0";
        }
        const std::optional<glm::vec4> value = keyValue(track.value, key);
        if (!value) {
            return "a clip has a value that is no number, or a turn of length 0";
        }
        track.times.push_back(time);
        track.values.push_back(*value);
        last = time;
    }
    clip.seconds = std::max(clip.seconds, last);
    clip.tracks.push_back(std::move(track));
    return {};
}

// Fills `clips` of a model with a skin.
std::string readClips(const cgltf_data &data, std::span<const uint8_t> boneOf, Model &model) {
    const cgltf_skin *skin = skinOf(data);
    if (skin == nullptr) {
        return {};
    }
    std::size_t keys = 0;
    for (const cgltf_animation &source : std::span(data.animations, data.animations_count)) {
        ModelClip &clip = model.clips.emplace_back();
        clip.name = nameOf(source.name);
        for (const cgltf_animation_channel &channel :
             std::span(source.channels, source.channels_count)) {
            const int joint = jointOf(*skin, channel.target_node);
            if (joint < 0) {
                return "a clip moves a node that is no bone";
            }
            keys += channel.sampler->input->count;
            if (keys > kMaxModelKeys) {
                return "its clips have more than " + std::to_string(kMaxModelKeys) + " keys";
            }
            const std::string_view reason =
                addTrack(channel, boneOf[static_cast<std::size_t>(joint)], clip);
            if (!reason.empty()) {
                return std::string(reason);
            }
        }
    }
    return {};
}

// Fills `bones` and `weights` of the vertices of `mesh`, which come from `primitive`.
std::string_view readWeights(const cgltf_primitive &primitive, std::span<const uint8_t> boneOf,
                             ModelMesh &mesh) {
    const auto find = [&](cgltf_attribute_type type, int set) {
        return cgltf_find_accessor(&primitive, type, set);
    };
    const cgltf_accessor *joints = find(cgltf_attribute_type_joints, 0);
    const cgltf_accessor *weights = find(cgltf_attribute_type_weights, 0);
    // cgltf reads a bone that is a float as 0.
    if (joints != nullptr && joints->component_type != cgltf_component_type_r_8u &&
        joints->component_type != cgltf_component_type_r_16u) {
        return "a mesh has bones of the wrong type";
    }
    for (const cgltf_accessor *accessor : {joints, weights}) {
        if (accessor == nullptr || !isReadable(*accessor, cgltf_type_vec4) ||
            accessor->is_sparse != 0 || accessor->count != mesh.vertices.size()) {
            return "a mesh has not one set of bones and weights for each vertex";
        }
    }
    if (find(cgltf_attribute_type_joints, 1) != nullptr ||
        find(cgltf_attribute_type_weights, 1) != nullptr) {
        return "a vertex has more than 4 weights";
    }
    for (std::size_t index = 0; index < mesh.vertices.size(); ++index) {
        ModelVertex &vertex = mesh.vertices[index];
        glm::uvec4 joint{0};
        glm::vec4 weight{0.0f};
        cgltf_accessor_read_uint(joints, index, glm::value_ptr(joint), 4);
        cgltf_accessor_read_float(weights, index, glm::value_ptr(weight), 4);
        const float sum = weight.x + weight.y + weight.z + weight.w;
        if (!(std::abs(sum - 1.0f) <= kWeightTolerance)) { // also for no number
            return "a vertex has weights that do not add up to 1";
        }
        for (int part = 0; part < 4; ++part) {
            if (weight[part] < 0.0f) {
                return "a vertex has a weight below 0";
            }
            if (weight[part] > 0.0f && joint[part] >= boneOf.size()) {
                return "a vertex has a weight on a bone that does not exist";
            }
            vertex.bones[part] = weight[part] > 0.0f ? boneOf[joint[part]] : uint8_t{0};
        }
        vertex.weights = weight / sum;
    }
    return {};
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

// Adds the primitives of the mesh of `node`, which goes to the world with `toWorld`.
std::string readMeshes(const cgltf_data &data, const cgltf_node &node, const glm::mat4 &toWorld,
                       std::span<const uint8_t> boneOf, Model &model) {
    if (node.skin == nullptr && skinOf(data) != nullptr) {
        return "it has a skin, and a mesh does not use it";
    }
    for (const cgltf_primitive &primitive :
         std::span(node.mesh->primitives, node.mesh->primitives_count)) {
        const std::size_t material = primitive.material != nullptr
                                         ? cgltf_material_index(&data, primitive.material)
                                         : data.materials_count;
        if (material == model.materials.size()) {
            model.materials.emplace_back();
        }
        // The bones move a mesh with a skin, and glTF ignores the transform of its node.
        std::string_view reason = addMesh(primitive, node.skin != nullptr ? kToWorldAxes : toWorld,
                                          static_cast<int>(material), model);
        if (reason.empty() && node.skin != nullptr) {
            reason = readWeights(primitive, boneOf, model.meshes.back());
        }
        if (!reason.empty()) {
            return std::string(reason);
        }
    }
    return {};
}

// Needs the materials of the file in `model`. `boneOf` is that of readBones.
std::string readNodes(const cgltf_data &data, std::span<const uint8_t> boneOf, Model &model) {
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
                .transform = toWorldAxes(*transform),
            });
        }
        if (node.mesh == nullptr) {
            continue;
        }
        std::string reason = readMeshes(data, node, toWorld, boneOf, model);
        if (!reason.empty()) {
            return reason;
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
    std::vector<uint8_t> boneOf;
    if (reason.empty()) {
        reason = readMaterials(*data, loaded.model);
    }
    if (reason.empty()) {
        reason = readBones(*data, loaded.model, boneOf);
    }
    if (reason.empty()) {
        reason = readClips(*data, boneOf, loaded.model);
    }
    if (reason.empty()) {
        reason = readNodes(*data, boneOf, loaded.model);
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

int findBone(const Model &model, std::string_view name) {
    const auto found = std::ranges::find(model.bones, name, &ModelBone::name);
    return found != model.bones.end() ? static_cast<int>(found - model.bones.begin()) : -1;
}

int findClip(const Model &model, std::string_view name) {
    const auto found = std::ranges::find(model.clips, name, &ModelClip::name);
    return found != model.clips.end() ? static_cast<int>(found - model.clips.begin()) : -1;
}

glm::mat3 normalMatrix(const glm::mat4 &transform) {
    return glm::transpose(glm::inverse(glm::mat3(transform)));
}

} // namespace p341
