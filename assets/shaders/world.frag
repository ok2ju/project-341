#version 410 core

// One sun, and an ambient light that goes from the ground colour to the sky colour.

in vec3 normal;
in vec2 uv;

uniform sampler2D colorTexture;
uniform vec4 tint;
uniform vec3 sunDirection; // points to the sun
uniform vec3 sunColor;
uniform vec3 skyColor;
uniform vec3 groundColor;

out vec4 outColor;

void main() {
    vec3 n = normalize(normal);
    vec3 light = mix(groundColor, skyColor, n.z * 0.5 + 0.5);
    light += sunColor * max(dot(n, sunDirection), 0.0);
    vec4 base = texture(colorTexture, uv) * tint;
    outColor = vec4(base.rgb * light, base.a);
}
