#version 410 core

// The debug lines and the particles, in world coordinates.

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in float inSize; // of a point, in units. Not used by lines

uniform mat4 viewProjection;
uniform float pixelsPerUnit; // at the distance 1

out vec3 color;

void main() {
    color = inColor;
    gl_Position = viewProjection * vec4(inPosition, 1.0);
    gl_PointSize = max(inSize * pixelsPerUnit / max(gl_Position.w, 1.0), 1.0);
}
