#version 410 core

// The level, the projectiles and the skill areas. model.vert is for the models from a file. The
// world has Z up.

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in vec3 inTangent; // zero for a box and a sphere, which have a flat normal
layout(location = 4) in vec3 inBitangent;

uniform mat4 viewProjection;
// Stretches, turns and moves the unit box of a part. The identity for the level. The normals stay
// right, because every face of the box looks along an axis. The fragment shader normalizes them.
uniform mat4 model;

out vec3 worldPosition;
out vec3 normal;
out vec2 uv;
out vec3 tangent;
out vec3 bitangent;

void main() {
    vec4 world = model * vec4(inPosition, 1.0);
    worldPosition = world.xyz;
    normal = mat3(model) * inNormal;
    uv = inUv;
    tangent = mat3(model) * inTangent;
    bitangent = mat3(model) * inBitangent;
    gl_Position = viewProjection * world;
}
