#version 410 core

// The shadow map of the sun: only the depth of the models of the players. The bones are those of
// model.vert.

layout(location = 0) in vec3 inPosition;
layout(location = 3) in uvec4 inBones;
layout(location = 4) in vec4 inWeights;

const int MAX_BONES = 65; // kMaxBones

uniform mat4 viewProjection; // the shadow matrix
uniform mat4 model;
uniform mat3x4 bones[MAX_BONES];

void main() {
    mat3x4 bone = inWeights.x * bones[inBones.x] + inWeights.y * bones[inBones.y] +
                  inWeights.z * bones[inBones.z] + inWeights.w * bones[inBones.w];
    gl_Position = viewProjection * model * vec4(vec4(inPosition, 1.0) * bone, 1.0);
}
