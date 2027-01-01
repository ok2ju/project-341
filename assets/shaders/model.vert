#version 410 core

// A model from a file (PLAN 10). The world has Z up. The program links it with world.frag, so the
// light of a model is the light of the level. The bones move each vertex. A model with no skeleton
// has all vertices on bone 0, and that is then the identity.

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in uvec4 inBones;
layout(location = 4) in vec4 inWeights;

const int MAX_BONES = 65; // kMaxBones

uniform mat4 viewProjection;
uniform mat4 model;        // from the model to the world
uniform mat3 normalMatrix; // of `model`. The fragment shader normalizes the result
// From the bind pose to the posed model. The columns are the upper three rows of the matrix, so a
// point is on the left of the product. 780 components: OpenGL 4.1 promises 1024.
uniform mat3x4 bones[MAX_BONES];

out vec3 worldPosition;
out vec3 normal;
out vec2 uv;
out vec3 tangent; // zero: a model has the flat normal texture
out vec3 bitangent;

void main() {
    mat3x4 bone = inWeights.x * bones[inBones.x] + inWeights.y * bones[inBones.y] +
                  inWeights.z * bones[inBones.z] + inWeights.w * bones[inBones.w];
    vec4 world = model * vec4(vec4(inPosition, 1.0) * bone, 1.0);
    worldPosition = world.xyz;
    normal = normalMatrix * (vec4(inNormal, 0.0) * bone);
    uv = inUv;
    tangent = vec3(0.0);
    bitangent = vec3(0.0);
    gl_Position = viewProjection * world;
}
