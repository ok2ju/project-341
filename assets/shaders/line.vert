#version 410 core

// The debug lines, in world coordinates.

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;

uniform mat4 viewProjection;

out vec3 color;

void main() {
    color = inColor;
    gl_Position = viewProjection * vec4(inPosition, 1.0);
}
