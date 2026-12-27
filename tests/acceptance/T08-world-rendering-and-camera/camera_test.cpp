#include <doctest/doctest.h>

#include "render/camera.h"
#include "sim/view.h"

#include "scene.h"

#include <glm/glm.hpp>

#include <cmath>

using namespace p341;

// Criterion R3. The numbers are those of PLAN 5.
TEST_CASE("view: the view vectors and the eye heights follow PLAN 5") {
    struct Row {
        float yaw;
        float pitch;
        glm::vec3 forward;
        glm::vec3 right;
    };
    const Row rows[] = {
        {0.0f, 0.0f, {1.0f, 0.0f, 0.0f}, {0.0f, -1.0f, 0.0f}},
        {90.0f, 0.0f, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}},
        {0.0f, 30.0f, {std::sqrt(3.0f) * 0.5f, 0.0f, 0.5f}, {0.0f, -1.0f, 0.0f}},
    };
    for (const Row &row : rows) {
        CAPTURE(row.yaw);
        CAPTURE(row.pitch);
        CHECK_NEAR(viewForward(row.yaw, row.pitch), row.forward);
        CHECK_NEAR(viewRight(row.yaw), row.right);
    }

    CHECK(eyeHeight(false) == 26.0f);
    CHECK(eyeHeight(true) == 12.0f);
    CHECK(kEyeHeight == eyeHeight(false));
    CHECK(kCrouchEyeHeight == eyeHeight(true));
}

// Criterion R4, and the worry "the view matrix mixes the axes".
TEST_CASE(
    "view matrix: forward goes to -Z and right to +X and up to +Y and the eye to the origin") {
    const glm::vec3 eye(100.0f, -200.0f, 50.0f);
    for (const float yaw : {0.0f, 90.0f, -135.0f}) {
        for (const float pitch : {0.0f, 45.0f, -89.0f}) {
            CAPTURE(yaw);
            CAPTURE(pitch);
            const glm::vec3 forward = scene::forwardOf(yaw, pitch);
            const glm::vec3 right = scene::rightOf(yaw);
            const glm::vec3 up = glm::cross(right, forward);

            const glm::mat4 view = viewMatrix(Camera{.eye = eye, .yaw = yaw, .pitch = pitch});

            CHECK_NEAR(glm::vec3(view * glm::vec4(eye, 1.0f)), glm::vec3(0.0f));
            CHECK_NEAR(glm::vec3(view * glm::vec4(forward, 0.0f)), glm::vec3(0.0f, 0.0f, -1.0f));
            CHECK_NEAR(glm::vec3(view * glm::vec4(right, 0.0f)), glm::vec3(1.0f, 0.0f, 0.0f));
            CHECK_NEAR(glm::vec3(view * glm::vec4(up, 0.0f)), glm::vec3(0.0f, 1.0f, 0.0f));
        }
    }
}

// Criterion R5, and the worry "the field of view changes with the window shape".
TEST_CASE("projection: the vertical angle is the same for every window shape") {
    const float vertical = verticalFov(kDefaultHorizontalFov);
    CAPTURE(vertical);
    CHECK(scene::isNear(vertical, 67.67f, 0.01f)); // PLAN 4: 100 degrees at 16:9

    // A point in view space, `distance` in front of the eye, on the edge of the view.
    const float distance = 100.0f;
    const float tanHalfWidth = std::tan(glm::radians(kDefaultHorizontalFov * 0.5f));
    const float tanHalfHeight = tanHalfWidth * 9.0f / 16.0f;
    const glm::vec4 rightEdge(tanHalfWidth * distance, 0.0f, -distance, 1.0f);
    const glm::vec4 topEdge(0.0f, tanHalfHeight * distance, -distance, 1.0f);

    const glm::vec4 right = projectionMatrix(kDefaultHorizontalFov, 1920, 1080) * rightEdge;
    REQUIRE(right.w > 0.0f);
    CHECK_NEAR(right.x / right.w, 1.0f);

    struct Size {
        int width;
        int height;
    };
    const Size sizes[] = {{1920, 1080}, {1280, 1024}, {2560, 1080}};
    for (const Size &size : sizes) {
        CAPTURE(size.width);
        CAPTURE(size.height);
        const glm::mat4 projection =
            projectionMatrix(kDefaultHorizontalFov, size.width, size.height);

        const glm::vec4 top = projection * topEdge;
        REQUIRE(top.w > 0.0f);
        CHECK_NEAR(top.y / top.w, 1.0f);

        // OpenGL clip space: the near plane is at -1 and the far plane at 1.
        const glm::vec4 nearPoint = projection * glm::vec4(0.0f, 0.0f, -kNearPlane, 1.0f);
        const glm::vec4 farPoint = projection * glm::vec4(0.0f, 0.0f, -kFarPlane, 1.0f);
        REQUIRE(nearPoint.w > 0.0f);
        REQUIRE(farPoint.w > 0.0f);
        CHECK_NEAR(nearPoint.z / nearPoint.w, -1.0f);
        CHECK_NEAR(farPoint.z / farPoint.w, 1.0f);
    }
}
