#version 410 core

in vec3 direction;

uniform samplerCube sky; // sRGB, as the frame takes it: no conversion

out vec4 outColor;

void main() {
    outColor = vec4(texture(sky, direction).rgb, 1.0);
}
