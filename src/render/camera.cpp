#include "render/camera.h"

#include "sim/view.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstddef>

namespace p341 {

namespace {

constexpr float kReferenceAspect = 16.0f / 9.0f; // of PLAN 4
constexpr glm::vec3 kWorldUp{0.0f, 0.0f, 1.0f};
constexpr float kFullTurn = 360.0f; // degrees

bool isLiving(const PlayerState &player) { return player.active && player.alive; }

glm::vec3 eyeOf(const PlayerState &player) {
    return player.origin + glm::vec3(0.0f, 0.0f, eyeHeight(player.crouched));
}

} // namespace

glm::vec3 blendPosition(glm::vec3 previous, glm::vec3 current, float alpha) {
    return previous + ((current - previous) * alpha);
}

Camera viewCamera(const WorldState &previous, const WorldState &current, float alpha, int viewSlot,
                  float yaw, float pitch) {
    const PlayerState &from = previous.players[static_cast<std::size_t>(viewSlot)];
    const PlayerState &to = current.players[static_cast<std::size_t>(viewSlot)];
    const ViewAngles view = recoiledView({.yaw = yaw, .pitch = pitch}, to.recoilOffset);
    return {
        .eye = blendPosition(eyeOf(from), eyeOf(to), alpha),
        .yaw = view.yaw,
        .pitch = view.pitch,
    };
}

Camera spectatorCamera(const WorldState &previous, const WorldState &current, float alpha,
                       int viewSlot) {
    const PlayerState &from = previous.players[static_cast<std::size_t>(viewSlot)];
    const PlayerState &to = current.players[static_cast<std::size_t>(viewSlot)];
    const ViewAngles fromView =
        recoiledView({.yaw = from.yaw, .pitch = from.pitch}, from.recoilOffset);
    const ViewAngles toView = recoiledView({.yaw = to.yaw, .pitch = to.pitch}, to.recoilOffset);
    const float turn = std::remainder(toView.yaw - fromView.yaw, kFullTurn); // the shorter way
    return {
        .eye = blendPosition(eyeOf(from), eyeOf(to), alpha),
        .yaw = fromView.yaw + (turn * alpha),
        .pitch = fromView.pitch + ((toView.pitch - fromView.pitch) * alpha),
    };
}

PlayerBoxes playerBoxes(const WorldState &previous, const WorldState &current, float alpha,
                        int viewSlot) {
    PlayerBoxes result;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState &from = previous.players[static_cast<std::size_t>(slot)];
        const PlayerState &to = current.players[static_cast<std::size_t>(slot)];
        if (slot == viewSlot || !isLiving(to)) {
            continue;
        }
        const glm::vec3 origin =
            isLiving(from) ? blendPosition(from.origin, to.origin, alpha) : to.origin;
        result.boxes[static_cast<std::size_t>(result.count)] = {
            .mins = origin + kPlayerMins,
            .maxs = origin + playerMaxs(to.crouched),
            .slot = static_cast<uint8_t>(slot),
        };
        ++result.count;
    }
    return result;
}

float verticalFov(float horizontalFov) {
    const float tanHalfWidth = std::tan(glm::radians(horizontalFov) / 2.0f);
    const float angle = 2.0f * std::atan(tanHalfWidth / kReferenceAspect);
    return glm::degrees(angle);
}

glm::mat4 viewMatrix(const Camera &camera) {
    // The rotation is built around the origin: far from it, `eye + forward` would round the
    // direction.
    const glm::mat4 rotation =
        glm::lookAt(glm::vec3(0.0f), viewForward(camera.yaw, camera.pitch), kWorldUp);
    return glm::translate(rotation, -camera.eye);
}

glm::mat4 projectionMatrix(float horizontalFov, int width, int height) {
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    return glm::perspectiveRH_NO(glm::radians(verticalFov(horizontalFov)), aspect, kNearPlane,
                                 kFarPlane);
}

} // namespace p341
