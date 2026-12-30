#version 410 core

// The level and the boxes of the players and the weapon. The world has Z up.

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;

uniform mat4 viewProjection;
// Stretches, turns and moves the unit box of a part. The identity for the level. The normals stay
// right, because every face of the box looks along an axis. The fragment shader normalizes them.
uniform mat4 model;

out vec3 worldPosition;
out vec3 normal;
out vec2 uv;

void main() {
    vec4 world = model * vec4(inPosition, 1.0);
    worldPosition = world.xyz;
    normal = mat3(model) * inNormal;
    uv = inUv;
    gl_Position = viewProjection * world;
}
