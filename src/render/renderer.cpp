#include "render/renderer.h"

#include "core/log.h"
#include "render/camera.h"
#include "render/color.h"
#include "render/file.h"
#include "render/gl.h"
#include "render/image.h"
#include "render/lighting.h"
#include "render/looks.h"
#include "render/sky.h"

#include <glad/gl.h>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace p341 {

namespace {

// The texture units of the world program and of the sky. The shadow map and the cube map have a
// unit of their own: on macOS a draw fails when two sampler types share one unit.
constexpr int kColorTextureUnit = 0;
constexpr int kShadowTextureUnit = 1;
constexpr int kNormalTextureUnit = 2;
constexpr int kRoughnessTextureUnit = 3;
constexpr int kSkyTextureUnit = 4;

// Anisotropic filtering is core in OpenGL 4.6 only. Both extensions use these two values, and glad
// was generated without extensions.
constexpr GLenum kTextureMaxAnisotropy = 0x84FE;    // GL_TEXTURE_MAX_ANISOTROPY_EXT
constexpr GLenum kMaxTextureMaxAnisotropy = 0x84FF; // GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
constexpr float kAnisotropy = 8.0f;                 // PLAN 10
// Against shadow acne: the depth of a caster in the shadow map grows with the slope of its face,
// and by this many of the smallest depth steps (glPolygonOffset). [tune]
constexpr float kShadowSlopeBias = 2.0f;
constexpr float kShadowDepthBias = 4.0f;

constexpr glm::vec4 kNoTint{1.0f};
constexpr glm::vec4 kZoneTint{1.0f, 1.0f, 1.0f, 0.35f};

constexpr float kAreaAlpha = 0.22f; // of a skill area [tune]

constexpr GLsizei kVerticesPerBox = 36;
// The unit sphere: rings from the bottom to the top, and sectors around the Z axis.
constexpr int kSphereRings = 16;
constexpr int kSphereSectors = 32;
constexpr GLsizei kVerticesPerSphere = kSphereRings * kSphereSectors * 6;
constexpr GLsizei kVerticesPerLine = 2;

// A tracer and the trail of a projectile take two vertices, and every other particle takes one.
constexpr std::size_t kMaxParticleVertices =
    std::size_t{kMaxParticles + kMaxProjectiles} * kVerticesPerLine;

constexpr glm::vec3 kProjectileColor{1.0f, 0.70f, 0.30f};

// The widths of the particles that are drawn as points, in units [tune].
constexpr float kSparkSize = 1.0f;
constexpr float kHitFlashSize = 9.0f;
constexpr float kDeathBurstSize = 3.0f;
constexpr float kSkillSize = 2.5f;
constexpr float kExplosionSize = 4.0f;

float pointSize(ParticleKind kind) {
    switch (kind) {
    case ParticleKind::Spark:
        return kSparkSize;
    case ParticleKind::HitFlash:
        return kHitFlashSize;
    case ParticleKind::DeathBurst:
        return kDeathBurstSize;
    case ParticleKind::Skill:
        return kSkillSize;
    case ParticleKind::Explosion:
        return kExplosionSize;
    case ParticleKind::Tracer:
        break;
    }
    return 0.0f; // a line
}

std::string shaderLog(GLuint shader) {
    GLint length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    std::string text(static_cast<std::size_t>(std::max(length, 1)), '\0');
    GLsizei written = 0; // without the zero at the end
    glGetShaderInfoLog(shader, static_cast<GLsizei>(text.size()), &written, text.data());
    text.resize(static_cast<std::size_t>(written));
    return text;
}

std::string programLog(GLuint program) {
    GLint length = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
    std::string text(static_cast<std::size_t>(std::max(length, 1)), '\0');
    GLsizei written = 0; // without the zero at the end
    glGetProgramInfoLog(program, static_cast<GLsizei>(text.size()), &written, text.data());
    text.resize(static_cast<std::size_t>(written));
    return text;
}

// Compiles the file into a new shader of `program`. Returns the error, or an empty text.
std::string attachShader(GLuint program, GLenum stage, const std::string &path) {
    const std::optional<std::string> source = readFile(path);
    if (!source) {
        return "the shader file does not open: " + path;
    }
    const GLuint shader = glCreateShader(stage);
    const char *text = source->c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    std::string error;
    if (compiled == GL_FALSE) {
        error = "the shader does not compile: " + path + "\n" + shaderLog(shader);
    } else {
        glAttachShader(program, shader);
    }
    glDeleteShader(shader); // an attached shader lives as long as its program
    return error;
}

// Builds `program` from two shader files. Returns the error, or an empty text.
std::string buildProgram(GLuint program, const std::string &vertexPath,
                         const std::string &fragmentPath) {
    if (std::string error = attachShader(program, GL_VERTEX_SHADER, vertexPath); !error.empty()) {
        return error;
    }
    if (std::string error = attachShader(program, GL_FRAGMENT_SHADER, fragmentPath);
        !error.empty()) {
        return error;
    }
    glLinkProgram(program);
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked == GL_FALSE) {
        return "the shaders do not link: " + vertexPath + " and " + fragmentPath + "\n" +
               programLog(program);
    }
    return {};
}

void setVec3(GLuint program, const char *name, glm::vec3 value) {
    glUniform3fv(glGetUniformLocation(program, name), 1, glm::value_ptr(value));
}

// The uniforms of world.frag that never change. Each program that links it needs them.
void setLightConstants(GLuint program) {
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "colorTexture"), kColorTextureUnit);
    glUniform1i(glGetUniformLocation(program, "normalTexture"), kNormalTextureUnit);
    glUniform1i(glGetUniformLocation(program, "roughnessTexture"), kRoughnessTextureUnit);
    glUniform1i(glGetUniformLocation(program, "shadowMap"), kShadowTextureUnit);
    setVec3(program, "sunDirection", glm::normalize(kSunDirection));
    setVec3(program, "sunColor", srgbToLinear(kSunColor));
    setVec3(program, "skyColor", srgbToLinear(kSkyColor));
    setVec3(program, "groundColor", srgbToLinear(kGroundColor));
}

// The uniforms of world.frag that change with the level. The light colours are linear.
void setLevelLight(GLuint program, const glm::mat4 &shadowMatrix, const LightUniforms &lights) {
    glUseProgram(program);
    glUniformMatrix4fv(glGetUniformLocation(program, "shadowMatrix"), 1, GL_FALSE,
                       glm::value_ptr(shadowMatrix));
    glUniform4fv(glGetUniformLocation(program, "lightPositionRadius"), kMaxLights,
                 glm::value_ptr(lights.positionRadius.front()));
    glUniform3fv(glGetUniformLocation(program, "lightColor"), kMaxLights,
                 glm::value_ptr(lights.color.front()));
    glUniform1i(glGetUniformLocation(program, "lightCount"), lights.count);
}

// The attribute `location` of the bound vertex array: `count` floats at `offset` in each vertex.
void setAttribute(GLuint location, GLint count, std::size_t stride, std::size_t offset) {
    glEnableVertexAttribArray(location);
    // NOLINTNEXTLINE(performance-no-int-to-ptr): OpenGL takes the offset as a pointer
    const void *pointer = reinterpret_cast<const void *>(offset);
    glVertexAttribPointer(location, count, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride),
                          pointer);
}

// The same for `count` bytes that the shader reads as integers.
void setByteAttribute(GLuint location, GLint count, std::size_t stride, std::size_t offset) {
    glEnableVertexAttribArray(location);
    // NOLINTNEXTLINE(performance-no-int-to-ptr): OpenGL takes the offset as a pointer
    const void *pointer = reinterpret_cast<const void *>(offset);
    glVertexAttribIPointer(location, count, GL_UNSIGNED_BYTE, static_cast<GLsizei>(stride),
                           pointer);
}

void createGeometry(GLuint &vertexArray, GLuint &buffer) {
    glGenVertexArrays(1, &vertexArray);
    glBindVertexArray(vertexArray);
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
}

void fillWorldGeometry(GLuint &vertexArray, GLuint &buffer, std::span<const WorldVertex> vertices) {
    createGeometry(vertexArray, buffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size_bytes()), vertices.data(),
                 GL_STATIC_DRAW);
    setAttribute(0, 3, sizeof(WorldVertex), offsetof(WorldVertex, position));
    setAttribute(1, 3, sizeof(WorldVertex), offsetof(WorldVertex, normal));
    setAttribute(2, 2, sizeof(WorldVertex), offsetof(WorldVertex, uv));
    setAttribute(3, 3, sizeof(WorldVertex), offsetof(WorldVertex, tangent));
    setAttribute(4, 3, sizeof(WorldVertex), offsetof(WorldVertex, bitangent));
}

// Appends the two triangles of a quad. The corners go counter-clockwise from outside.
void addQuad(std::vector<WorldVertex> &vertices, const std::array<glm::vec3, 4> &corners,
             glm::vec3 normal) {
    for (const std::size_t corner : {0U, 1U, 2U, 0U, 2U, 3U}) {
        vertices.push_back({.position = corners[corner], .normal = normal});
    }
}

// The box from (0, 0, 0) to (1, 1, 1).
std::vector<WorldVertex> unitBox() {
    std::vector<WorldVertex> vertices;
    for (int axis = 0; axis < 3; ++axis) {
        glm::vec3 normal(0.0f);
        glm::vec3 u(0.0f);
        glm::vec3 v(0.0f);
        normal[axis] = 1.0f;
        u[(axis + 1) % 3] = 1.0f;
        v[(axis + 2) % 3] = 1.0f; // cross(u, v) is `normal`
        addQuad(vertices, {normal, normal + u, normal + u + v, normal + v}, normal);
        addQuad(vertices, {glm::vec3(0.0f), v, u + v, u}, -normal);
    }
    return vertices;
}

// A point of the unit sphere. Both shares are 0 to 1: from the bottom to the top and around.
glm::vec3 spherePoint(float up, float around) {
    const float polar = glm::pi<float>() * up;
    const float angle = glm::two_pi<float>() * around;
    return {std::sin(polar) * std::cos(angle), std::sin(polar) * std::sin(angle), -std::cos(polar)};
}

// The sphere around (0, 0, 0) with the radius 1. The normal of a point is the point.
std::vector<WorldVertex> unitSphere() {
    std::vector<WorldVertex> vertices;
    vertices.reserve(static_cast<std::size_t>(kVerticesPerSphere));
    for (int ring = 0; ring < kSphereRings; ++ring) {
        const float low = static_cast<float>(ring) / static_cast<float>(kSphereRings);
        const float high = static_cast<float>(ring + 1) / static_cast<float>(kSphereRings);
        for (int sector = 0; sector < kSphereSectors; ++sector) {
            const float from = static_cast<float>(sector) / static_cast<float>(kSphereSectors);
            const float to = static_cast<float>(sector + 1) / static_cast<float>(kSphereSectors);
            const std::array<glm::vec3, 4> corners = {
                spherePoint(low, from),
                spherePoint(low, to),
                spherePoint(high, to),
                spherePoint(high, from),
            };
            for (const std::size_t corner : {0U, 1U, 2U, 0U, 2U, 3U}) {
                vertices.push_back({.position = corners[corner], .normal = corners[corner]});
            }
        }
    }
    return vertices;
}

// The tint of a colour table, which is sRGB, for the world program.
glm::vec4 linearTint(glm::vec3 color, float alpha) { return {srgbToLinear(color), alpha}; }

// The anisotropy of the textures of surfaces: `kAnisotropy`, less when the driver offers less, and
// 1 when it has none.
float surfaceAnisotropy() {
    GLint count = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &count);
    for (GLint index = 0; index < count; ++index) {
        const std::string_view name =
            reinterpret_cast<const char *>(glGetStringi(GL_EXTENSIONS, static_cast<GLuint>(index)));
        if (name == "GL_EXT_texture_filter_anisotropic" ||
            name == "GL_ARB_texture_filter_anisotropic") {
            GLfloat most = 1.0f;
            glGetFloatv(kMaxTextureMaxAnisotropy, &most);
            return std::min(kAnisotropy, most);
        }
    }
    return 1.0f;
}

// What the texels are. The lookup of an albedo texel gives its linear colour.
enum class TexelKind : uint8_t { Albedo, Data };

// A texture that repeats, with all its mipmaps. `pixels` is RGBA8. Its first row has v = 0: for the
// level that is the bottom row, and for a model file the top row.
GLuint createTexture(int width, int height, std::span<const uint8_t> pixels, TexelKind kind,
                     float anisotropy) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, kind == TexelKind::Albedo ? GL_SRGB8_ALPHA8 : GL_RGBA8, width,
                 height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    if (anisotropy > 1.0f) {
        glTexParameterf(GL_TEXTURE_2D, kTextureMaxAnisotropy, anisotropy);
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}

// The depth texture of the shadow map, bound to the active unit. A lookup compares a depth with
// the 4 nearest texels and gives the share of them that are not nearer to the sun. Outside the
// texture every depth is in the light.
GLuint createShadowTexture() {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, kShadowMapSize, kShadowMapSize, 0,
                 GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    constexpr std::array<float, 4> kFarthest{1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, kFarthest.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    return texture;
}

// The cube map of the sky, bound to the active unit. The images already have the row order and the
// axes of a cube map (render/sky.h). It has no mipmaps: the sky is smooth, and at 1920 x 1080 with
// the default field of view a pixel covers at most about two texels, at a corner of the cube.
GLuint createSkyTexture(std::span<const Image> faces) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texture);
    GLenum target = GL_TEXTURE_CUBE_MAP_POSITIVE_X;
    for (const Image &face : faces) {
        glTexImage2D(target++, 0, GL_RGBA8, face.width, face.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     face.pixels.data());
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    return texture;
}

// A texture of one texel that holds `roughness`.
GLuint createRoughnessTexture(float roughness) {
    constexpr float kTexelMax = 255.0f;
    const auto texel =
        static_cast<uint8_t>(std::lround(glm::clamp(roughness, 0.0f, 1.0f) * kTexelMax));
    const std::array<uint8_t, 4> pixel{texel, texel, texel, texel};
    return createTexture(1, 1, pixel, TexelKind::Data, 1.0f);
}

// The font atlas, one channel, with all its mipmaps.
GLuint createAtlasTexture(const Font &font) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, kFontAtlasSize, kFontAtlasSize, 0, GL_RED,
                 GL_UNSIGNED_BYTE, font.atlas().data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

} // namespace

Renderer::~Renderer() {
    glDeleteProgram(worldProgram);
    glDeleteProgram(modelProgram);
    glDeleteProgram(shadowProgram);
    glDeleteProgram(shadowModelProgram);
    glDeleteProgram(skyProgram);
    glDeleteProgram(lineProgram);
    glDeleteProgram(flatProgram);
    for (const Geometry &geometry : {level, box, sphere, line, particles, flat}) {
        glDeleteVertexArrays(1, &geometry.vertexArray);
        glDeleteBuffers(1, &geometry.buffer);
    }
    for (const GpuModel &weapon : weapons) {
        deleteModel(weapon);
    }
    deleteModel(bodyModel);
    for (const GpuModel &attachment : attachments) {
        deleteModel(attachment);
    }
    // A model with no image and a grid material share two textures with `plainSurface`. OpenGL
    // ignores a name that is gone.
    for (const SurfaceTextures &surface : materialSurfaces) {
        glDeleteTextures(1, &surface.albedo);
        glDeleteTextures(1, &surface.normal);
        glDeleteTextures(1, &surface.roughness);
    }
    glDeleteTextures(1, &plainSurface.albedo);
    glDeleteTextures(1, &plainSurface.normal);
    glDeleteTextures(1, &plainSurface.roughness);
    glDeleteTextures(1, &atlasTexture);
    glDeleteTextures(1, &skyTexture);
    glDeleteTextures(1, &shadowTexture);
    glDeleteFramebuffers(1, &shadowFramebuffer);
}

void Renderer::deleteModel(const GpuModel &model) {
    glDeleteVertexArrays(1, &model.geometry.vertexArray);
    glDeleteBuffers(1, &model.geometry.buffer);
    glDeleteBuffers(1, &model.indexBuffer);
    for (const ModelSurface &surface : model.surfaces) {
        glDeleteTextures(1, &surface.textures.albedo);
        glDeleteTextures(1, &surface.textures.roughness);
    }
}

RendererStart Renderer::init(std::string_view assetDir) {
    if (FontStart start = textFont.load(std::string(assetDir) + "/" + std::string(kFontFile));
        !start.ok) {
        return {.ok = false, .message = std::move(start.message)};
    }
    const std::string shaderDir = std::string(assetDir) + "/shaders/";
    worldProgram = glCreateProgram();
    if (std::string error =
            buildProgram(worldProgram, shaderDir + "world.vert", shaderDir + "world.frag");
        !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    modelProgram = glCreateProgram();
    if (std::string error =
            buildProgram(modelProgram, shaderDir + "model.vert", shaderDir + "world.frag");
        !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    shadowProgram = glCreateProgram();
    if (std::string error =
            buildProgram(shadowProgram, shaderDir + "shadow.vert", shaderDir + "shadow.frag");
        !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    shadowModelProgram = glCreateProgram();
    if (std::string error = buildProgram(shadowModelProgram, shaderDir + "shadow_model.vert",
                                         shaderDir + "shadow.frag");
        !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    skyProgram = glCreateProgram();
    if (std::string error =
            buildProgram(skyProgram, shaderDir + "sky.vert", shaderDir + "sky.frag");
        !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    lineProgram = glCreateProgram();
    if (std::string error =
            buildProgram(lineProgram, shaderDir + "line.vert", shaderDir + "line.frag");
        !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    flatProgram = glCreateProgram();
    if (std::string error =
            buildProgram(flatProgram, shaderDir + "quad.vert", shaderDir + "quad.frag");
        !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    worldUniforms = uniformsOf(worldProgram);
    modelUniforms = uniformsOf(modelProgram);
    shadowUniforms = uniformsOf(shadowProgram);
    shadowModelUniforms = uniformsOf(shadowModelProgram);
    clipToWorldUniform = glGetUniformLocation(skyProgram, "clipToWorld");
    lineUniforms = {
        .viewProjection = glGetUniformLocation(lineProgram, "viewProjection"),
        .pixelsPerUnit = glGetUniformLocation(lineProgram, "pixelsPerUnit"),
    };
    viewSizeUniform = glGetUniformLocation(flatProgram, "viewSize");

    glUseProgram(flatProgram);
    glUniform1i(glGetUniformLocation(flatProgram, "atlas"), 0);
    glUseProgram(skyProgram);
    glUniform1i(glGetUniformLocation(skyProgram, "sky"), kSkyTextureUnit);
    setLightConstants(modelProgram);
    setLightConstants(worldProgram);

    fillWorldGeometry(box.vertexArray, box.buffer, unitBox());
    fillWorldGeometry(sphere.vertexArray, sphere.buffer, unitSphere());

    createGeometry(line.vertexArray, line.buffer);
    setLineAttributes();
    createGeometry(particles.vertexArray, particles.buffer);
    setLineAttributes();
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(kMaxParticleVertices * sizeof(LineVertex)), nullptr,
                 GL_STREAM_DRAW);
    particleVertices.reserve(kMaxParticleVertices);
    createGeometry(flat.vertexArray, flat.buffer);
    setAttribute(0, 2, sizeof(FlatVertex), offsetof(FlatVertex, position));
    setAttribute(1, 2, sizeof(FlatVertex), offsetof(FlatVertex, uv));
    setAttribute(2, 4, sizeof(FlatVertex), offsetof(FlatVertex, color));

    if (std::string error = loadTextures(std::string(assetDir) + "/textures/"); !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    if (std::string error = loadWeapons(std::string(assetDir) + "/models"); !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    if (std::string error = loadBodyModel(std::string(assetDir) + "/models"); !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    if (std::string error = loadAttachments(std::string(assetDir) + "/models"); !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    if (std::string error = loadSkyTexture(std::string(assetDir) + "/sky"); !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    atlasTexture = createAtlasTexture(textFont);

    // The shadow map has a depth texture and no colour buffer.
    glActiveTexture(GL_TEXTURE0 + kShadowTextureUnit);
    shadowTexture = createShadowTexture();
    glActiveTexture(GL_TEXTURE0);
    glGenFramebuffers(1, &shadowFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTexture, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const bool isComplete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0); // no frame is in work yet
    if (!isComplete) {
        return {.ok = false, .message = "OpenGL cannot draw the shadow map"};
    }
    return {.ok = true, .message = {}};
}

// A name that the program does not have gives -1.
Renderer::WorldUniforms Renderer::uniformsOf(GlId program) {
    return {
        .viewProjection = glGetUniformLocation(program, "viewProjection"),
        .model = glGetUniformLocation(program, "model"),
        .normalMatrix = glGetUniformLocation(program, "normalMatrix"),
        .bones = glGetUniformLocation(program, "bones"),
        .tint = glGetUniformLocation(program, "tint"),
        .shadowOn = glGetUniformLocation(program, "shadowOn"),
        .eye = glGetUniformLocation(program, "eye"),
    };
}

// Fills `plainSurface` and `materialSurfaces`. Returns the error, or an empty text.
std::string Renderer::loadTextures(const std::string &textureDir) {
    const float anisotropy = surfaceAnisotropy();
    constexpr std::array<uint8_t, 4> kWhite{255, 255, 255, 255}; // also the roughness 1
    constexpr std::array<uint8_t, 4> kFlatNormal{128, 128, 255, 255};
    plainSurface = {
        .albedo = createTexture(1, 1, kWhite, TexelKind::Albedo, 1.0f),
        .normal = createTexture(1, 1, kFlatNormal, TexelKind::Data, 1.0f),
        .roughness = createTexture(1, 1, kWhite, TexelKind::Data, 1.0f),
    };
    int sets = 0;
    for (std::size_t index = 0; index < materialSurfaces.size(); ++index) {
        const auto material = static_cast<Material>(index);
        const MaterialRow &row = materialRow(material);
        SurfaceTextures &surface = materialSurfaces[index];
        if (row.textureSet.empty()) {
            surface = plainSurface;
            surface.albedo = createTexture(kGridTextureSize, kGridTextureSize,
                                           gridTexture(material), TexelKind::Albedo, anisotropy);
            continue;
        }
        struct Part {
            std::string_view file;
            TexelKind kind;
            GlId &texture;
        };
        const std::string setDir = textureDir + std::string(row.textureSet) + "/";
        const Part parts[] = {
            {.file = kAlbedoFile, .kind = TexelKind::Albedo, .texture = surface.albedo},
            {.file = kNormalFile, .kind = TexelKind::Data, .texture = surface.normal},
            {.file = kRoughnessFile, .kind = TexelKind::Data, .texture = surface.roughness},
        };
        for (const Part &part : parts) {
            const std::string path = setDir + std::string(part.file);
            ImageResult result = loadImage(path);
            if (!result.ok) {
                return std::move(result.message);
            }
            if (result.image.width != result.image.height) {
                return "the image is not square: " + path;
            }
            flipRows(result.image);
            part.texture = createTexture(result.image.width, result.image.height,
                                         result.image.pixels, part.kind, anisotropy);
        }
        ++sets;
    }
    logInfo("textures: sets=" + std::to_string(sets) +
            " anisotropy=" + std::to_string(static_cast<int>(anisotropy)));
    return {};
}

int Renderer::triangleCount(const GpuModel &model) {
    int indices = 0;
    for (const ModelDraw &part : model.draws) {
        indices += part.indexCount;
    }
    return indices / 3;
}

// Fills `weapons`, `weaponsToView` and `weaponGrips`. Needs `plainSurface`. Returns the error, or
// an empty text.
std::string Renderer::loadWeapons(const std::string &modelDir) {
    WeaponModels loaded = loadWeaponModels(modelDir);
    if (!loaded.ok) {
        return std::move(loaded.message);
    }
    const float anisotropy = surfaceAnisotropy();
    int triangles = 0;
    for (std::size_t weapon = 0; weapon < loaded.models.size(); ++weapon) {
        const Model &model = loaded.models[weapon];
        const glm::vec3 muzzle(findNode(model, "muzzle")->transform[3]);
        weapons.push_back(uploadModel(model, anisotropy));
        weaponsToView.push_back(weaponViewTransform(weaponLooks()[weapon], muzzle));
        weaponGrips.emplace_back(findNode(model, "grip")->transform[3]);
        triangles += triangleCount(weapons.back());
    }
    logInfo("weapon models: count=" + std::to_string(weapons.size()) +
            " triangles=" + std::to_string(triangles));
    return {};
}

// Fills `body` and `bodyModel`. Needs `plainSurface`. Returns the error, or an empty text.
std::string Renderer::loadBodyModel(const std::string &modelDir) {
    BodyResult loaded = loadBody(modelDir + "/" + std::string(bodyFiles().front()));
    if (!loaded.ok) {
        return std::move(loaded.message);
    }
    body = std::move(loaded.body);
    bodyModel = uploadModel(body.model, surfaceAnisotropy());
    logInfo("body model: bones=" + std::to_string(body.model.bones.size()) +
            " clips=" + std::to_string(body.model.clips.size()) +
            " triangles=" + std::to_string(triangleCount(bodyModel)));
    return {};
}

// Fills `characters` and `attachments`. Needs `body` and `plainSurface`. Returns the error, or an
// empty text.
std::string Renderer::loadAttachments(const std::string &modelDir) {
    characters = loadCharacterModels(modelDir, body.model);
    if (!characters.ok) {
        return characters.message;
    }
    const float anisotropy = surfaceAnisotropy();
    int triangles = 0;
    for (const Model &model : characters.models) {
        attachments.push_back(uploadModel(model, anisotropy));
        triangles += triangleCount(attachments.back());
    }
    logInfo("attachment models: count=" + std::to_string(attachments.size()) +
            " triangles=" + std::to_string(triangles));
    return {};
}

// Copies `model` to the graphics card. Needs `plainSurface`.
Renderer::GpuModel Renderer::uploadModel(const Model &model, float anisotropy) const {
    GpuModel gpu;
    std::vector<ModelVertex> vertices;
    std::vector<uint32_t> indices;
    for (const ModelMesh &mesh : model.meshes) {
        gpu.draws.push_back({
            .firstIndex = static_cast<int>(indices.size()),
            .indexCount = static_cast<int>(mesh.indices.size()),
            .material = mesh.material,
        });
        const auto firstVertex = static_cast<uint32_t>(vertices.size());
        for (const uint32_t index : mesh.indices) {
            indices.push_back(firstVertex + index);
        }
        vertices.insert(vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
    }
    createGeometry(gpu.geometry.vertexArray, gpu.geometry.buffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(ModelVertex)),
                 vertices.data(), GL_STATIC_DRAW);
    setAttribute(0, 3, sizeof(ModelVertex), offsetof(ModelVertex, position));
    setAttribute(1, 3, sizeof(ModelVertex), offsetof(ModelVertex, normal));
    setAttribute(2, 2, sizeof(ModelVertex), offsetof(ModelVertex, uv));
    setByteAttribute(3, 4, sizeof(ModelVertex), offsetof(ModelVertex, bones));
    setAttribute(4, 4, sizeof(ModelVertex), offsetof(ModelVertex, weights));
    glGenBuffers(1, &gpu.indexBuffer);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.indexBuffer); // the vertex array keeps it
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(indices.size() * sizeof(uint32_t)), indices.data(),
                 GL_STATIC_DRAW);

    for (const ModelMaterial &material : model.materials) {
        ModelSurface &surface = gpu.surfaces.emplace_back();
        surface.baseColor = material.baseColor;
        surface.textures = plainSurface;
        surface.textures.roughness = createRoughnessTexture(material.roughness);
        if (material.image) {
            const Image &image = *material.image;
            surface.textures.albedo = createTexture(image.width, image.height, image.pixels,
                                                    TexelKind::Albedo, anisotropy);
        }
    }
    return gpu;
}

// Fills `skyTexture`. Returns the error, or an empty text.
std::string Renderer::loadSkyTexture(const std::string &skyDir) {
    SkyResult sky = loadSky(skyDir);
    if (!sky.ok) {
        return std::move(sky.message);
    }
    glActiveTexture(GL_TEXTURE0 + kSkyTextureUnit);
    skyTexture = createSkyTexture(sky.faces);
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS); // a lookup at an edge blends texels of both faces
    logInfo("sky: faces=" + std::to_string(sky.faces.size()) +
            " size=" + std::to_string(kSkyFaceSize));
    return {};
}

void Renderer::loadLevel(const MapData &map) {
    // Deleting the name 0 of a first call does nothing.
    glDeleteVertexArrays(1, &level.vertexArray);
    glDeleteBuffers(1, &level.buffer);
    WorldMesh mesh = buildWorldMesh(map);
    fillWorldGeometry(level.vertexArray, level.buffer, mesh.vertices);
    batches = std::move(mesh.batches);
    logInfo("world mesh: batches=" + std::to_string(batches.size()) +
            " triangles=" + std::to_string(mesh.vertices.size() / 3));
    effects = {}; // those of the last match
    bodyMotions = {};

    shadowMatrix = sunShadowMatrix(map.mins, map.maxs);
    LightUniforms lights = lightUniforms(map.lights);
    for (glm::vec3 &color : lights.color) {
        color = srgbToLinear(color);
    }
    setLevelLight(worldProgram, shadowMatrix, lights);
    setLevelLight(modelProgram, shadowMatrix, lights);
}

void Renderer::clear(int width, int height) { clearFrame(width, height); }

// Of the bound vertex array and buffer.
void Renderer::setLineAttributes() {
    setAttribute(0, 3, sizeof(LineVertex), offsetof(LineVertex, position));
    setAttribute(1, 3, sizeof(LineVertex), offsetof(LineVertex, color));
    setAttribute(2, 1, sizeof(LineVertex), offsetof(LineVertex, size));
}

void Renderer::tick(std::span<const GameEvent> events, const WorldState &state) {
    tickEffects(effects, events, state);
    tickBodies(bodyMotions, body, state);
}

void Renderer::draw(const FrameView &view, int width, int height) {
    clearFrame(width, height);
    if (width <= 0 || height <= 0) {
        return; // a minimized window
    }
    // From inside a cloud nothing of the world shows, and neither does the weapon.
    const glm::vec3 eye = view.camera.eye;
    if (const std::optional<glm::vec3> cloud = cloudColorAt(view.current, eye)) {
        glClearColor(cloud->r, cloud->g, cloud->b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }
    const glm::mat4 projection = projectionMatrix(view.horizontalFov, width, height);
    const glm::mat4 viewProjection = projection * viewMatrix(view.camera);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    // The world program reads this unit at both quality levels, so the texture is always there.
    glActiveTexture(GL_TEXTURE0 + kShadowTextureUnit);
    glBindTexture(GL_TEXTURE_2D, shadowTexture);
    glActiveTexture(GL_TEXTURE0);
    const PlayerDraws players = playerDraws(view);
    const bool shadowOn = renderPasses(view.quality).shadow;
    if (shadowOn) {
        drawShadowMap(players, view.current);
        glViewport(0, 0, width, height);
    }
    const auto setFrameLight = [&](GlId program, const WorldUniforms &uniforms) {
        glUseProgram(program);
        glUniform1i(uniforms.shadowOn, shadowOn ? 1 : 0);
        glUniform3fv(uniforms.eye, 1, glm::value_ptr(eye));
    };
    setFrameLight(modelProgram, modelUniforms);
    glUniformMatrix4fv(modelUniforms.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
    drawPlayers(players, view.current, modelUniforms);
    drawHeldWeapons(players, view.current);
    setFrameLight(worldProgram, worldUniforms);
    glUniformMatrix4fv(worldUniforms.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));

    drawBatches(false);
    const ProjectileShapes projectiles = projectileShapes(view.previous, view.current, view.alpha);
    drawProjectiles(projectiles);
    glDisable(GL_CULL_FACE); // a translucent area shows its far side too
    // Just outside a cloud the near plane cuts into its surface, and the players inside would show.
    glEnable(GL_DEPTH_CLAMP);
    drawAreas(view.current, true);
    glDisable(GL_DEPTH_CLAMP);
    drawSky(view.camera, projection);

    // Before the zone and the translucent areas, which tint what is behind them.
    glUseProgram(lineProgram);
    glUniformMatrix4fv(lineUniforms.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
    const float halfHeight = static_cast<float>(height) * 0.5f;
    glUniform1f(lineUniforms.pixelsPerUnit, projection[1][1] * halfHeight);
    drawParticles(projectiles, view);
    glUseProgram(worldProgram);

    // The zone hides nothing: the cover inside it stays visible, and so do its far sides.
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    // The zone shares planes with the floor and the cover. The offset puts it behind them, so that
    // the two do not flicker.
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.0f, 1.0f);
    drawBatches(true);
    glDisable(GL_POLYGON_OFFSET_FILL);
    drawAreas(view.current, false);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // The weapon is in front of everything: a near wall must not cut into it.
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_CULL_FACE);
    // A zoom does not move or enlarge it.
    drawWeapon(view,
               projectionMatrix(kDefaultHorizontalFov, width, height) * viewMatrix(view.camera));

    // The lines show through walls.
    glDisable(GL_DEPTH_TEST);
    glUseProgram(lineProgram);
    drawLines(view.lines);
}

// Binds the textures of a surface for a program with world.frag. Unit 0 is active before and after.
void Renderer::bindSurface(const SurfaceTextures &surface) {
    glActiveTexture(GL_TEXTURE0 + kNormalTextureUnit);
    glBindTexture(GL_TEXTURE_2D, surface.normal);
    glActiveTexture(GL_TEXTURE0 + kRoughnessTextureUnit);
    glBindTexture(GL_TEXTURE_2D, surface.roughness);
    glActiveTexture(GL_TEXTURE0 + kColorTextureUnit);
    glBindTexture(GL_TEXTURE_2D, surface.albedo);
}

// Draws the depth of the casters into the shadow map: the level without the zone, and the players.
// It binds the framebuffer of the frame again and leaves the viewport of the shadow map.
void Renderer::drawShadowMap(const PlayerDraws &players, const WorldState &state) const {
    GLint frame = 0; // not 0 in a screenshot run, which draws into a framebuffer of its own
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &frame);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer);
    glViewport(0, 0, kShadowMapSize, kShadowMapSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(kShadowSlopeBias, kShadowDepthBias);
    glUseProgram(shadowProgram);
    glUniformMatrix4fv(shadowUniforms.viewProjection, 1, GL_FALSE, glm::value_ptr(shadowMatrix));

    glBindVertexArray(level.vertexArray);
    glUniformMatrix4fv(shadowUniforms.model, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
    for (const WorldBatch &batch : batches) {
        if (castsShadow(batch.material)) {
            glDrawArrays(GL_TRIANGLES, batch.firstVertex, batch.vertexCount);
        }
    }
    glUseProgram(shadowModelProgram);
    glUniformMatrix4fv(shadowModelUniforms.viewProjection, 1, GL_FALSE,
                       glm::value_ptr(shadowMatrix));
    drawPlayers(players, state, shadowModelUniforms);

    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(frame));
}

// Draws the batches of the level that are translucent, or those that are not.
void Renderer::drawBatches(bool translucent) const {
    glBindVertexArray(level.vertexArray);
    glUniformMatrix4fv(worldUniforms.model, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
    glUniform4fv(worldUniforms.tint, 1, glm::value_ptr(translucent ? kZoneTint : kNoTint));
    for (const WorldBatch &batch : batches) {
        if ((batch.material == Material::Zone) == translucent) {
            bindSurface(materialSurfaces[static_cast<std::size_t>(batch.material)]);
            glDrawArrays(GL_TRIANGLES, batch.firstVertex, batch.vertexCount);
        }
    }
}

// The place, the colour and the bones of the players that the view shows.
Renderer::PlayerDraws Renderer::playerDraws(const FrameView &view) const {
    PlayerDraws draws{
        .models = playerModels(view.previous, view.current, view.alpha, view.viewSlot),
    };
    const auto count = static_cast<std::size_t>(draws.models.count);
    for (std::size_t index = 0; index < count; ++index) {
        const int slot = draws.models.models[index].slot;
        const BoneMatrices bones = playerBones(body, bodyMotions, view.current, slot, view.alpha);
        draws.hands[index] = bones.bones[static_cast<std::size_t>(body.hand)];
        const BoneMatrices skin = skinMatrices(body.model, bones);
        std::ranges::transform(skin.bones, draws.bones[index].begin(), [](const glm::mat4 &bone) {
            return BoneRows(glm::transpose(bone));
        });
    }
    return draws;
}

// Draws one material of the bound model.
void Renderer::drawPart(const ModelDraw &part) {
    const std::size_t offset = static_cast<std::size_t>(part.firstIndex) * sizeof(uint32_t);
    // NOLINTNEXTLINE(performance-no-int-to-ptr): OpenGL takes the offset as a pointer
    const void *first = reinterpret_cast<const void *>(offset);
    glDrawElements(GL_TRIANGLES, part.indexCount, GL_UNSIGNED_INT, first);
}

// Draws a model with no skeleton. `transform` goes from the model to the world. `colorOf` gives the
// linear colour of a material by its index. The program of `uniforms` is in use.
template <typename ColorOf>
void Renderer::drawStill(const GpuModel &model, const glm::mat4 &transform,
                         const WorldUniforms &uniforms, const ColorOf &colorOf) {
    glUniformMatrix4fv(uniforms.model, 1, GL_FALSE, glm::value_ptr(transform));
    glUniformMatrix3fv(uniforms.normalMatrix, 1, GL_FALSE, glm::value_ptr(normalMatrix(transform)));
    const BoneRows still(1.0f); // each vertex is on bone 0
    glUniformMatrix3x4fv(uniforms.bones, 1, GL_FALSE, glm::value_ptr(still));
    glBindVertexArray(model.geometry.vertexArray);
    for (const ModelDraw &part : model.draws) {
        const auto material = static_cast<std::size_t>(part.material);
        bindSurface(model.surfaces[material].textures);
        glUniform4fv(uniforms.tint, 1, glm::value_ptr(glm::vec4(colorOf(material), 1.0f)));
        drawPart(part);
    }
}

// The bodies and their attachments. The program of `uniforms` is in use: the model program, or its
// shadow program.
void Renderer::drawPlayers(const PlayerDraws &players, const WorldState &state,
                           const WorldUniforms &uniforms) const {
    glBindVertexArray(bodyModel.geometry.vertexArray);
    const auto count = static_cast<std::size_t>(players.models.count);
    for (std::size_t index = 0; index < count; ++index) {
        const PlayerModel &model = players.models.models[index];
        const PlayerState &player = state.players[model.slot];
        const glm::vec3 accent = characterLook(player.character).accent;
        glUniformMatrix4fv(uniforms.model, 1, GL_FALSE, glm::value_ptr(model.transform));
        glUniformMatrix3fv(uniforms.normalMatrix, 1, GL_FALSE,
                           glm::value_ptr(normalMatrix(model.transform)));
        glUniformMatrix3x4fv(uniforms.bones, kMaxBones, GL_FALSE,
                             glm::value_ptr(players.bones[index].front()));
        for (const ModelDraw &part : bodyModel.draws) {
            const auto material = static_cast<std::size_t>(part.material);
            bindSurface(bodyModel.surfaces[material].textures);
            const glm::vec3 color =
                lookColor(body.model.materials[material], accent, model.slot, player);
            glUniform4fv(uniforms.tint, 1, glm::value_ptr(glm::vec4(color, 1.0f)));
            drawPart(part);
        }
    }
    for (std::size_t index = 0; index < count; ++index) {
        const PlayerModel &model = players.models.models[index];
        const PlayerState &player = state.players[model.slot];
        if (player.character >= characters.attachments.size()) {
            continue; // no character
        }
        const glm::vec3 accent = characterLook(player.character).accent;
        for (const PlacedAttachment &placed : characters.attachments[player.character]) {
            const auto file = static_cast<std::size_t>(placed.model);
            const BoneRows &bone = players.bones[index][static_cast<std::size_t>(placed.bone)];
            const glm::mat4 skin(glm::transpose(bone));
            drawStill(attachments[file], model.transform * skin * placed.transform, uniforms,
                      [&](std::size_t material) {
                          return lookColor(characters.models[file].materials[material], accent,
                                           model.slot, player);
                      });
        }
    }
}

// The weapon in the right hand of each player that the view shows. It casts no shadow (PLAN 10).
// The model program is in use.
void Renderer::drawHeldWeapons(const PlayerDraws &players, const WorldState &state) const {
    const auto count = static_cast<std::size_t>(players.models.count);
    for (std::size_t index = 0; index < count; ++index) {
        const PlayerModel &model = players.models.models[index];
        const uint8_t id = weaponInView(state, model.slot);
        if (id == kNone) {
            continue;
        }
        const glm::mat4 held = weaponInHand(players.hands[index], body.heldHand, weaponGrips[id]);
        drawStill(weapons[id], model.transform * held, modelUniforms, [&](std::size_t material) {
            return weaponColor(weapons[id].surfaces[material].baseColor, state.players[model.slot]);
        });
    }
}

// The model of the weapon in the hand of the view slot, with its tint.
void Renderer::drawWeapon(const FrameView &view, const glm::mat4 &viewProjection) const {
    const uint8_t id = weaponInView(view.current, view.viewSlot);
    if (id == kNone) {
        return;
    }
    const GpuModel &weapon = weapons[id];
    const PlayerState &player = view.current.players[static_cast<std::size_t>(view.viewSlot)];
    // The light is in the world.
    const glm::mat4 model = glm::inverse(viewMatrix(view.camera)) * weaponsToView[id];
    glUseProgram(modelProgram);
    glUniformMatrix4fv(modelUniforms.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
    drawStill(weapon, model, modelUniforms, [&](std::size_t material) {
        return weaponColor(weapon.surfaces[material].baseColor, player);
    });
}

void Renderer::drawProjectiles(const ProjectileShapes &projectiles) const {
    glBindVertexArray(box.vertexArray);
    bindSurface(plainSurface);
    glUniform4fv(worldUniforms.tint, 1, glm::value_ptr(linearTint(kProjectileColor, 1.0f)));
    for (int index = 0; index < projectiles.count; ++index) {
        const glm::vec3 corner = projectiles.shapes[static_cast<std::size_t>(index)].pos -
                                 glm::vec3(kProjectileSize * 0.5f);
        const glm::mat4 model =
            glm::scale(glm::translate(glm::mat4(1.0f), corner), glm::vec3(kProjectileSize));
        glUniformMatrix4fv(worldUniforms.model, 1, GL_FALSE, glm::value_ptr(model));
        glDrawArrays(GL_TRIANGLES, 0, kVerticesPerBox);
    }
}

// A sphere or a strip for each skill area that is opaque, or for each that is translucent. A
// translucent one shows its far side too, so a player inside sees it.
void Renderer::drawAreas(const WorldState &state, bool opaque) const {
    const AreaVolumes areas = areaVolumes(state);
    bindSurface(plainSurface);
    for (int index = 0; index < areas.count; ++index) {
        const AreaVolume &area = areas.volumes[static_cast<std::size_t>(index)];
        if (area.isOpaque != opaque) {
            continue;
        }
        const bool isStrip = area.way != glm::vec3(0.0f);
        const glm::mat4 model = isStrip ? stripTransform(area)
                                        : glm::scale(glm::translate(glm::mat4(1.0f), area.center),
                                                     glm::vec3(area.radius));
        glBindVertexArray(isStrip ? box.vertexArray : sphere.vertexArray);
        glUniformMatrix4fv(worldUniforms.model, 1, GL_FALSE, glm::value_ptr(model));
        glUniform4fv(worldUniforms.tint, 1,
                     glm::value_ptr(linearTint(area.color, opaque ? 1.0f : kAreaAlpha)));
        glDrawArrays(GL_TRIANGLES, 0, isStrip ? kVerticesPerBox : kVerticesPerSphere);
    }
}

// Fills each pixel that no face has covered. Draw it after everything opaque, with the depth test
// on. `projection` is that of the world, so a zoom enlarges the sky too.
void Renderer::drawSky(const Camera &camera, const glm::mat4 &projection) const {
    const Camera atOrigin{.eye = glm::vec3(0.0f), .yaw = camera.yaw, .pitch = camera.pitch};
    const glm::mat4 clipToWorld = glm::inverse(projection * viewMatrix(atOrigin));
    glUseProgram(skyProgram);
    glUniformMatrix4fv(clipToWorldUniform, 1, GL_FALSE, glm::value_ptr(clipToWorld));
    glActiveTexture(GL_TEXTURE0 + kSkyTextureUnit);
    glBindTexture(GL_TEXTURE_CUBE_MAP, skyTexture);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(box.vertexArray); // the shader reads none of it, but OpenGL needs one
    glDepthFunc(GL_LEQUAL);             // the sky has the depth of a cleared pixel
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthFunc(GL_LESS);
}

// The tracers and the trails of the projectiles as lines, then the other particles as points. The
// line program is in use.
void Renderer::drawParticles(const ProjectileShapes &projectiles, const FrameView &view) {
    const std::span<const Particle> living = effects.pool.particles();
    if (living.empty() && projectiles.count == 0) {
        return;
    }
    particleVertices.clear();
    for (int index = 0; index < projectiles.count; ++index) {
        const ProjectileShape &shape = projectiles.shapes[static_cast<std::size_t>(index)];
        particleVertices.push_back({.position = shape.pos, .color = kProjectileColor});
        particleVertices.push_back({.position = shape.trailEnd, .color = kProjectileColor});
    }
    for (const Particle &particle : living) {
        if (particle.kind == ParticleKind::Tracer) {
            particleVertices.push_back({.position = particle.pos, .color = particle.color});
            particleVertices.push_back({.position = particle.pos2, .color = particle.color});
        }
    }
    const auto lineVertices = static_cast<GLsizei>(particleVertices.size());
    for (const Particle &particle : living) {
        if (particle.kind == ParticleKind::Tracer) {
            continue;
        }
        if (const std::optional<DrawnPoint> point =
                drawnPoint(particle, view.current, view.camera.eye, view.viewSlot)) {
            particleVertices.push_back({
                .position = point->pos,
                .color = particle.color,
                .size = pointSize(particle.kind) * point->scale,
            });
        }
    }
    const auto pointVertices = static_cast<GLsizei>(particleVertices.size()) - lineVertices;

    glBindVertexArray(particles.vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, particles.buffer);
    glBufferSubData(GL_ARRAY_BUFFER, 0,
                    static_cast<GLsizeiptr>(particleVertices.size() * sizeof(LineVertex)),
                    particleVertices.data());
    glDrawArrays(GL_LINES, 0, lineVertices);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glDrawArrays(GL_POINTS, lineVertices, pointVertices);
    glDisable(GL_PROGRAM_POINT_SIZE);
}

// The line program is in use.
void Renderer::drawLines(std::span<const DebugLine> lines) const {
    if (lines.empty()) {
        return;
    }
    std::vector<LineVertex> vertices;
    vertices.reserve(lines.size() * kVerticesPerLine);
    for (const DebugLine &debugLine : lines) {
        vertices.push_back({.position = debugLine.from, .color = debugLine.color});
        vertices.push_back({.position = debugLine.to, .color = debugLine.color});
    }
    glBindVertexArray(line.vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, line.buffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(LineVertex)),
                 vertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(vertices.size()));
}

void Renderer::draw2d(const DrawList2d &list, int width, int height) {
    flatVertices.clear();
    const glm::vec2 solid = Font::solidUv();
    for (const Quad2d &quad : list.quads) {
        addFlatQuad(quad.rect, {.x = solid.x, .y = solid.y}, quad.color);
    }
    for (const Text2d &text : list.texts) {
        addText(text);
    }
    if (flatVertices.empty()) {
        return;
    }

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(flatProgram);
    glUniform2f(viewSizeUniform, static_cast<float>(width), static_cast<float>(height));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlasTexture);
    glBindVertexArray(flat.vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, flat.buffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(flatVertices.size() * sizeof(FlatVertex)),
                 flatVertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(flatVertices.size()));
    glDisable(GL_BLEND);
}

// Appends the two triangles of a quad.
void Renderer::addFlatQuad(const Rect &place, const Rect &uv, glm::vec4 color) {
    constexpr glm::vec2 kCorners[] = {
        {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f},
    };
    for (const glm::vec2 corner : kCorners) {
        flatVertices.push_back({
            .position = glm::vec2(place.x, place.y) + (corner * glm::vec2(place.w, place.h)),
            .uv = glm::vec2(uv.x, uv.y) + (corner * glm::vec2(uv.w, uv.h)),
            .color = color,
        });
    }
}

void Renderer::addText(const Text2d &text) {
    glm::vec2 pen = text.pos;
    for (const char character : text.text) {
        const Glyph &glyph = textFont.glyph(character);
        addFlatQuad(
            {
                .x = pen.x + (glyph.place.x * text.size),
                .y = pen.y + (glyph.place.y * text.size),
                .w = glyph.place.w * text.size,
                .h = glyph.place.h * text.size,
            },
            glyph.uv, text.color);
        pen.x += glyph.advance * text.size;
    }
}

} // namespace p341
