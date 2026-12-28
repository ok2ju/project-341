#version 410 core

in vec2 uv;
in vec4 color;

uniform sampler2D atlas; // the coverage of the glyphs in the red channel

out vec4 outColor;

void main() {
    outColor = vec4(color.rgb, color.a * texture(atlas, uv).r);
}
