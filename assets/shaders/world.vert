#version 410 core

// The level and the player boxes. The position is in world coordinates, Z up.

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;

uniform mat4 viewProjection;
// Moves and stretches the unit box of a player. (0, 0, 0) and (1, 1, 1) for the level. The normals
// stay right, because every face of the box looks along an axis.
uniform vec3 offset;
uniform vec3 scale;

out vec3 normal;
out vec2 uv;

void main() {
    normal = inNormal;
    uv = inUv;
    gl_Position = viewProjection * vec4(inPosition * scale + offset, 1.0);
}
