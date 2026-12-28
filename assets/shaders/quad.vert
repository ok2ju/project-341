#version 410 core

// The quads and the text of the HUD, in pixels. Y grows down from the top left corner.

layout(location = 0) in vec2 inPosition;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec4 inColor;

uniform vec2 viewSize; // in pixels

out vec2 uv;
out vec4 color;

void main() {
    uv = inUv;
    color = inColor;
    vec2 place = inPosition / viewSize * 2.0 - 1.0;
    gl_Position = vec4(place.x, -place.y, 0.0, 1.0);
}
