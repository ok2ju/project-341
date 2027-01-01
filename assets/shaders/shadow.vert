#version 410 core

// The shadow map of the sun: only the depth of the level. shadow_model.vert is for
// the players.

layout(location = 0) in vec3 inPosition;

uniform mat4 viewProjection; // the shadow matrix
uniform mat4 model;

void main() {
    gl_Position = viewProjection * model * vec4(inPosition, 1.0);
}
