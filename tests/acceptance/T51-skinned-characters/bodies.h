#pragma once

// Helpers for the tests of T51 that use the body models of the game: the files, a player in each
// state, and the bones and the vertices of a posed body. A body has the axes of a player with yaw
// 0: +X in front, +Y to the left, +Z up, and the player origin at (0, 0, 0).

#include "rig.h"

#include "render/body.h"
#include "sim/limits.h"
#include "sim/trace.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bodies {

// The tolerances of plan.md for a body model.
inline constexpr float kUnits = 0.05f;
inline constexpr float kDegrees = 0.5f;

// --- The files -----------------------------------------------------------------------------------

inline std::string pathOf(std::string_view file) {
    return std::string(P341_ASSET_DIR "/models/") + std::string(file);
}

// Every body model, read with loadModel, so a fault of loadBody does not reach the tests of the
// files.
inline const std::vector<p341::Model> &models() {
    static const std::vector<p341::Model> all = [] {
        std::vector<p341::Model> read;
        for (const std::string_view file : p341::bodyFiles()) {
            read.push_back(gltf::goodModel(pathOf(file)));
        }
        return read;
    }();
    REQUIRE(!all.empty());
    return all;
}

inline p341::Body goodBody(std::string_view file) {
    CAPTURE(file);
    p341::BodyResult result = p341::loadBody(pathOf(file));
    INFO(result.message);
    REQUIRE(result.ok);
    CHECK(result.message.empty());
    return result.body;
}

// Every body model, read with loadBody.
inline const std::vector<p341::Body> &all() {
    static const std::vector<p341::Body> bodies = [] {
        std::vector<p341::Body> read;
        for (const std::string_view file : p341::bodyFiles()) {
            read.push_back(goodBody(file));
        }
        return read;
    }();
    REQUIRE(!bodies.empty());
    return bodies;
}

// --- The states ----------------------------------------------------------------------------------

struct StateRow {
    p341::BodyState state;
    std::string_view name;
    bool isCrouched = false;
    float direction = 0.0f; // of a run: degrees to the left of the view
};
inline constexpr std::array<StateRow, p341::kBodyStateCount> kStates{{
    {p341::BodyState::Idle, "Idle"},
    {p341::BodyState::RunForward, "RunForward"},
    {p341::BodyState::RunBack, "RunBack", false, 180.0f},
    {p341::BodyState::RunLeft, "RunLeft", false, 90.0f},
    {p341::BodyState::RunRight, "RunRight", false, -90.0f},
    {p341::BodyState::Air, "Air"},
    {p341::BodyState::CrouchIdle, "CrouchIdle", true},
    {p341::BodyState::CrouchMove, "CrouchMove", true},
}};

inline std::string_view nameOf(p341::BodyState state) {
    for (const StateRow &row : kStates) {
        if (row.state == state) {
            return row.name;
        }
    }
    return "?";
}

// A velocity of `speed`, `direction` degrees to the left of the view.
inline glm::vec3 velocityOf(float yaw, float direction, float speed) {
    return scene::forwardOf(yaw + direction, 0.0f) * speed;
}

// Ten living players that stand still, far from each other.
inline p341::WorldState tenPlayers() {
    p341::WorldState state;
    state.phase = p341::MatchPhase::Playing;
    for (int slot = 0; slot < p341::kMaxPlayers; ++slot) {
        p341::PlayerState &player = scene::playerOf(state, slot);
        player.active = true;
        player.alive = true;
        player.grounded = true;
        player.health = 100;
        player.origin = {static_cast<float>(slot) * 200.0f, 0.0f, 24.0f};
    }
    return state;
}

// Gives `player` the stance and the velocity of `row`, at the speed that its clip was made for.
inline void setState(p341::PlayerState &player, const StateRow &row) {
    const float clipSpeed = p341::clipRow(row.state).speed;
    player.crouched = row.isCrouched;
    player.grounded = row.state != p341::BodyState::Air;
    player.velocity =
        clipSpeed > 0.0f ? velocityOf(player.yaw, row.direction, clipSpeed) : glm::vec3(0.0f);
}

// The largest difference of two sets of bones.
struct Difference {
    float units = 0.0f;
    float degrees = 0.0f;
};
inline Difference differenceOf(const p341::Model &model, const p341::BoneMatrices &a,
                               const p341::BoneMatrices &b) {
    REQUIRE(!model.bones.empty());
    Difference result;
    for (std::size_t bone = 0; bone < model.bones.size(); ++bone) {
        result.units = std::max(
            result.units, glm::distance(glm::vec3(a.bones[bone][3]), glm::vec3(b.bones[bone][3])));
        result.degrees = std::max(
            result.degrees, rig::angleBetween(glm::mat3(a.bones[bone]), glm::mat3(b.bones[bone])));
    }
    return result;
}

inline bool isSame(const p341::Model &model, const p341::BoneMatrices &a,
                   const p341::BoneMatrices &b) {
    const Difference difference = differenceOf(model, a, b);
    return difference.units <= kUnits && difference.degrees <= kDegrees;
}

inline glm::vec3 placeOf(const p341::Model &model, const p341::BoneMatrices &bones,
                         std::string_view name) {
    return glm::vec3(bones.bones[rig::boneOf(model, name)][3]);
}

inline glm::mat3 turnOf(const p341::Model &model, const p341::BoneMatrices &bones,
                        std::string_view name) {
    return glm::mat3(bones.bones[rig::boneOf(model, name)]);
}

// The turn that raises a view along +X by `pitch` degrees.
inline glm::mat3 raised(float pitch) {
    return glm::mat3_cast(rig::turned(pitch, {0.0f, -1.0f, 0.0f}));
}

// --- The vertices --------------------------------------------------------------------------------

struct Bounds {
    glm::vec3 mins{1e9f};
    glm::vec3 maxs{-1e9f};

    void add(glm::vec3 point) {
        mins = glm::min(mins, point);
        maxs = glm::max(maxs, point);
    }
    glm::vec3 centre() const { return (mins + maxs) * 0.5f; }
};

inline bool isInside(glm::vec3 point, glm::vec3 mins, glm::vec3 maxs) {
    return glm::all(glm::greaterThanEqual(point, mins)) &&
           glm::all(glm::lessThanEqual(point, maxs));
}

// The vertices that the bone `name` moves most.
inline std::vector<p341::ModelVertex> verticesOf(const p341::Model &model, std::string_view name) {
    const std::size_t bone = rig::boneOf(model, name);
    std::vector<p341::ModelVertex> vertices;
    for (const p341::ModelMesh &mesh : model.meshes) {
        for (const p341::ModelVertex &vertex : mesh.vertices) {
            int most = 0;
            for (int part = 1; part < 4; ++part) {
                most = vertex.weights[part] > vertex.weights[most] ? part : most;
            }
            if (vertex.bones[most] == bone) {
                vertices.push_back(vertex);
            }
        }
    }
    CAPTURE(name);
    REQUIRE(!vertices.empty());
    return vertices;
}

inline Bounds boundsOf(const std::vector<p341::ModelVertex> &vertices,
                       const p341::BoneMatrices &skin) {
    Bounds bounds;
    for (const p341::ModelVertex &vertex : vertices) {
        bounds.add(rig::skinned(vertex, skin));
    }
    return bounds;
}

} // namespace bodies
