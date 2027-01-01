#version 410 core

// One sun with a shadow map, an ambient light that goes from the ground colour to the sky colour,
// and the point lights of the map (PLAN 10). Every colour in here is linear, up to the last line
// of main.

const int kMaxLights = 16; // equals kMaxLights of src/map/map.h

// Against shadow acne: the place that is compared with the shadow map lies this far in front of
// the face, in units. One texel of the shadow map of arena01 is 2.4 units wide. [tune]
const float kShadowNormalOffset = 3.0;

in vec3 worldPosition;
in vec3 normal;
in vec2 uv;
in vec3 tangent;   // where u grows. Zero for a box, a sphere and a model
in vec3 bitangent; // where v grows. Zero for a box, a sphere and a model

uniform sampler2D colorTexture;     // sRGB: a lookup gives the linear colour
uniform sampler2D normalTexture;    // in tangent space, green is up
uniform sampler2D roughnessTexture; // in red
uniform vec4 tint;
uniform vec3 eye; // of the camera, in the world
uniform vec3 sunDirection; // points to the sun
uniform vec3 sunColor;
uniform vec3 skyColor;
uniform vec3 groundColor;

uniform bool shadowOn;             // false: the sun lights every face that looks at it
uniform sampler2DShadow shadowMap; // the depth of the nearest caster, as the sun sees it
uniform mat4 shadowMatrix;         // from the world to the clip space of the shadow map

uniform int lightCount; // 0 to kMaxLights
uniform vec4 lightPositionRadius[kMaxLights]; // xyz: the origin, w: the radius
uniform vec3 lightColor[kMaxLights];

out vec4 outColor;

// The share of the sun light that reaches this fragment: 0 in the shadow, 1 in the light and
// outside the shadow map.
float sunShare(vec3 n) {
    vec4 clip = shadowMatrix * vec4(worldPosition + n * kShadowNormalOffset, 1.0);
    vec3 place = clip.xyz * 0.5 + 0.5; // the projection is orthographic: clip.w is 1
    float lit = texture(shadowMap, place);
    bool inside = all(greaterThanEqual(place, vec3(0.0))) && all(lessThanEqual(place, vec3(1.0)));
    return shadowOn && inside ? lit : 1.0;
}

// The normal of the surface: that of the face, bent by the normal texture. The texel
// (128, 128, 255) leaves it as it is.
vec3 surfaceNormal(vec3 faceNormal) {
    vec3 t = (texture(normalTexture, uv).xyz * 255.0 - 128.0) / 127.0;
    return normalize(tangent * t.x + bitangent * t.y + faceNormal * t.z);
}

// The share of the light that the angle to the lamp leaves. A face that looks away from the lamp
// gets none: the normal texture must not bend it back into the light.
float angleShare(vec3 faceNormal, vec3 n, vec3 toLight) {
    return dot(faceNormal, toLight) > 0.0 ? max(dot(n, toLight), 0.0) : 0.0;
}

// The light of one lamp on this fragment.
struct Light {
    vec3 diffuse;  // times the colour of the surface
    vec3 specular; // the surface does not colour it
};

// `reaching` is the light that reaches the surface, `toLight` and `toEye` are unit vectors, and
// `power` is n of PLAN 10.
Light lampLight(vec3 reaching, vec3 n, vec3 toLight, vec3 toEye, float power) {
    vec3 between = toLight + toEye;
    // The lower limits keep a zero vector and pow(0, 0) out: GLSL does not define them.
    float facing = max(dot(n, between) / max(length(between), 0.0001), 0.0001);
    return Light(reaching, reaching * 0.04 * (power + 2.0) / 8.0 * pow(facing, power));
}

// The light of point light `index`. It falls to zero at the radius.
Light pointLight(int index, vec3 faceNormal, vec3 n, vec3 toEye, float power) {
    vec3 toLight = lightPositionRadius[index].xyz - worldPosition;
    float range = length(toLight);
    // `reach` is 0 from the radius on. Most lights do not reach a fragment, and this skips the
    // rest of their work. The result is the same (T40).
    if (range >= lightPositionRadius[index].w) {
        return Light(vec3(0.0), vec3(0.0));
    }
    float reach = 1.0 - min(range / lightPositionRadius[index].w, 1.0);
    vec3 direction = toLight / max(range, 0.001);
    float angle = angleShare(faceNormal, n, direction);
    return lampLight(lightColor[index] * angle * reach * reach, n, direction, toEye, power);
}

// The transfer function of sRGB, as linearToSrgb of src/render/color.cpp.
vec3 linearToSrgb(vec3 color) {
    return mix(1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055, color * 12.92,
               lessThanEqual(color, vec3(0.0031308)));
}

void main() {
    vec3 faceNormal = normalize(normal);
    vec3 n = surfaceNormal(faceNormal);
    vec3 toEye = normalize(eye - worldPosition);
    float roughness = texture(roughnessTexture, uv).r;
    float a = max(roughness * roughness, 0.01);
    float power = 2.0 / (a * a) - 2.0;

    vec3 light = mix(groundColor, skyColor, n.z * 0.5 + 0.5); // the ambient light has no specular
    vec3 sun = sunColor * angleShare(faceNormal, n, sunDirection) * sunShare(faceNormal);
    Light sunLight = lampLight(sun, n, sunDirection, toEye, power);
    light += sunLight.diffuse;
    vec3 specular = sunLight.specular;
    for (int index = 0; index < lightCount; ++index) {
        Light point = pointLight(index, faceNormal, n, toEye, power);
        light += point.diffuse;
        specular += point.specular;
    }
    vec4 base = texture(colorTexture, uv) * tint;
    outColor = vec4(linearToSrgb(clamp(base.rgb * light + specular, 0.0, 1.0)), base.a);
}
