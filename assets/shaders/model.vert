#version 410 core

// A model from a file (PLAN 10). The world has Z up. The program links it with world.frag, so the
// light of a model is the light of the level.

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;

uniform mat4 viewProjection;
uniform mat4 model;        // from the model to the world
uniform mat3 normalMatrix; // of `model`. The fragment shader normalizes the result

out vec3 worldPosition;
out vec3 normal;
out vec2 uv;
out vec3 tangent; // zero: a model has the flat normal texture
out vec3 bitangent;

void main() {
    vec4 world = model * vec4(inPosition, 1.0);
    worldPosition = world.xyz;
    normal = normalMatrix * inNormal;
    uv = inUv;
    tangent = vec3(0.0);
    bitangent = vec3(0.0);
    gl_Position = viewProjection * world;
}
