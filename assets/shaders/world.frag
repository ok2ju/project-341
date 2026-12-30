#version 410 core

// One sun with a shadow map, an ambient light that goes from the ground colour to the sky colour,
// and the point lights of the map (PLAN 10).

const int kMaxLights = 16; // equals kMaxLights of src/map/map.h

// Against shadow acne: the place that is compared with the shadow map lies this far in front of
// the face, in units. One texel of the shadow map of arena01 is 2.4 units wide. [tune]
const float kShadowNormalOffset = 3.0;

in vec3 worldPosition;
in vec3 normal;
in vec2 uv;

uniform sampler2D colorTexture;
uniform vec4 tint;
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

// The light of point light `index`. It falls to zero at the radius.
vec3 pointLight(int index, vec3 n) {
    vec3 toLight = lightPositionRadius[index].xyz - worldPosition;
    float range = length(toLight);
    // `reach` is 0 from the radius on. Most lights do not reach a fragment, and this skips the
    // rest of their work. The result is the same (T40).
    if (range >= lightPositionRadius[index].w) {
        return vec3(0.0);
    }
    float reach = 1.0 - min(range / lightPositionRadius[index].w, 1.0);
    float facing = max(dot(n, toLight / max(range, 0.001)), 0.0);
    return lightColor[index] * facing * reach * reach;
}

void main() {
    vec3 n = normalize(normal);
    vec3 light = mix(groundColor, skyColor, n.z * 0.5 + 0.5);
    light += sunColor * max(dot(n, sunDirection), 0.0) * sunShare(n);
    for (int index = 0; index < lightCount; ++index) {
        light += pointLight(index, n);
    }
    vec4 base = texture(colorTexture, uv) * tint;
    outColor = vec4(base.rgb * light, base.a);
}
