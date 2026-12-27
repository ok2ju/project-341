#include "render/renderer.h"

#include "core/log.h"
#include "render/camera.h"
#include "render/gl.h"

#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <utility>

namespace p341 {

namespace {

// The light, until T39 sets the final values. Each colour part is 0 to 1.
constexpr glm::vec3 kSunDirection{0.4f, 0.25f, 0.88f}; // to the sun, normalized at the upload
constexpr glm::vec3 kSunColor{0.62f, 0.59f, 0.52f};
constexpr glm::vec3 kSkyColor{0.46f, 0.50f, 0.56f};
constexpr glm::vec3 kGroundColor{0.26f, 0.25f, 0.24f};

constexpr glm::vec4 kNoTint{1.0f};
constexpr glm::vec4 kZoneTint{1.0f, 1.0f, 1.0f, 0.35f};
constexpr glm::vec4 kPlayerTint{0.80f, 0.32f, 0.72f, 1.0f}; // until T14 draws the team colours

constexpr GLsizei kVerticesPerBox = 36;
constexpr GLsizei kVerticesPerLine = 2;

struct LineVertex {
    glm::vec3 position;
    glm::vec3 color;
};

std::optional<std::string> readTextFile(const std::string &path) {
    // A narrow path would be read in the ANSI code page on Windows, so it goes through char8_t.
    std::ifstream file(std::filesystem::path(std::u8string(path.begin(), path.end())),
                       std::ios::binary);
    if (!file.is_open()) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(file), {});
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
    const std::optional<std::string> source = readTextFile(path);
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

// Builds `program` from <path>.vert and <path>.frag. Returns the error, or an empty text.
std::string buildProgram(GLuint program, const std::string &path) {
    if (std::string error = attachShader(program, GL_VERTEX_SHADER, path + ".vert");
        !error.empty()) {
        return error;
    }
    if (std::string error = attachShader(program, GL_FRAGMENT_SHADER, path + ".frag");
        !error.empty()) {
        return error;
    }
    glLinkProgram(program);
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked == GL_FALSE) {
        return "the shaders do not link: " + path + "\n" + programLog(program);
    }
    return {};
}

void setVec3(GLuint program, const char *name, glm::vec3 value) {
    glUniform3fv(glGetUniformLocation(program, name), 1, glm::value_ptr(value));
}

// The attribute `location` of the bound vertex array: `count` floats at `offset` in each vertex.
void setAttribute(GLuint location, GLint count, std::size_t stride, std::size_t offset) {
    glEnableVertexAttribArray(location);
    // NOLINTNEXTLINE(performance-no-int-to-ptr): OpenGL takes the offset as a pointer
    const void *pointer = reinterpret_cast<const void *>(offset);
    glVertexAttribPointer(location, count, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride),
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

// A square RGBA8 texture that repeats, with all its mipmaps.
GLuint createTexture(int size, std::span<const uint8_t> pixels) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}

} // namespace

Renderer::~Renderer() {
    glDeleteProgram(worldProgram);
    glDeleteProgram(lineProgram);
    for (const Geometry &geometry : {level, playerBox, line}) {
        glDeleteVertexArrays(1, &geometry.vertexArray);
        glDeleteBuffers(1, &geometry.buffer);
    }
    glDeleteTextures(kMaterialCount, materialTextures.data());
    glDeleteTextures(1, &whiteTexture);
}

RendererStart Renderer::init(const MapData &map, std::string_view assetDir) {
    const std::string shaderDir = std::string(assetDir) + "/shaders/";
    worldProgram = glCreateProgram();
    if (std::string error = buildProgram(worldProgram, shaderDir + "world"); !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    lineProgram = glCreateProgram();
    if (std::string error = buildProgram(lineProgram, shaderDir + "line"); !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    worldUniforms = {
        .viewProjection = glGetUniformLocation(worldProgram, "viewProjection"),
        .offset = glGetUniformLocation(worldProgram, "offset"),
        .scale = glGetUniformLocation(worldProgram, "scale"),
        .tint = glGetUniformLocation(worldProgram, "tint"),
    };
    lineViewProjection = glGetUniformLocation(lineProgram, "viewProjection");

    glUseProgram(worldProgram);
    glUniform1i(glGetUniformLocation(worldProgram, "colorTexture"), 0);
    setVec3(worldProgram, "sunDirection", glm::normalize(kSunDirection));
    setVec3(worldProgram, "sunColor", kSunColor);
    setVec3(worldProgram, "skyColor", kSkyColor);
    setVec3(worldProgram, "groundColor", kGroundColor);

    WorldMesh mesh = buildWorldMesh(map);
    fillWorldGeometry(level.vertexArray, level.buffer, mesh.vertices);
    batches = std::move(mesh.batches);
    logInfo("world mesh: batches=" + std::to_string(batches.size()) +
            " triangles=" + std::to_string(mesh.vertices.size() / 3));
    fillWorldGeometry(playerBox.vertexArray, playerBox.buffer, unitBox());

    createGeometry(line.vertexArray, line.buffer);
    setAttribute(0, 3, sizeof(LineVertex), offsetof(LineVertex, position));
    setAttribute(1, 3, sizeof(LineVertex), offsetof(LineVertex, color));

    for (int index = 0; index < kMaterialCount; ++index) {
        materialTextures[static_cast<std::size_t>(index)] =
            createTexture(kGridTextureSize, gridTexture(static_cast<Material>(index)));
    }
    constexpr std::array<uint8_t, 4> kWhite{255, 255, 255, 255};
    whiteTexture = createTexture(1, kWhite);
    return {.ok = true, .message = {}};
}

void Renderer::draw(const FrameView &view, int width, int height) {
    clearFrame(width, height);
    if (width <= 0 || height <= 0) {
        return; // a minimized window
    }
    const Camera camera =
        viewCamera(view.previous, view.current, view.alpha, view.viewSlot, view.yaw, view.pitch);
    const glm::mat4 viewProjection =
        projectionMatrix(kDefaultHorizontalFov, width, height) * viewMatrix(camera);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glUseProgram(worldProgram);
    glActiveTexture(GL_TEXTURE0);
    glUniformMatrix4fv(worldUniforms.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));

    drawBatches(false);
    drawPlayers(view);

    // The zone hides nothing: the cover inside it stays visible, and so do its far sides.
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    // The zone shares planes with the floor and the cover. The offset puts it behind them, so that
    // the two do not flicker.
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.0f, 1.0f);
    drawBatches(true);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // The lines show through walls.
    glDisable(GL_DEPTH_TEST);
    drawLines(view.lines, viewProjection);
}

// Draws the batches of the level that are translucent, or those that are not.
void Renderer::drawBatches(bool translucent) const {
    glBindVertexArray(level.vertexArray);
    glUniform3fv(worldUniforms.offset, 1, glm::value_ptr(glm::vec3(0.0f)));
    glUniform3fv(worldUniforms.scale, 1, glm::value_ptr(glm::vec3(1.0f)));
    glUniform4fv(worldUniforms.tint, 1, glm::value_ptr(translucent ? kZoneTint : kNoTint));
    for (const WorldBatch &batch : batches) {
        if ((batch.material == Material::Zone) == translucent) {
            glBindTexture(GL_TEXTURE_2D,
                          materialTextures[static_cast<std::size_t>(batch.material)]);
            glDrawArrays(GL_TRIANGLES, batch.firstVertex, batch.vertexCount);
        }
    }
}

void Renderer::drawPlayers(const FrameView &view) const {
    const PlayerBoxes players = playerBoxes(view.previous, view.current, view.alpha, view.viewSlot);
    glBindVertexArray(playerBox.vertexArray);
    glBindTexture(GL_TEXTURE_2D, whiteTexture);
    glUniform4fv(worldUniforms.tint, 1, glm::value_ptr(kPlayerTint));
    for (int index = 0; index < players.count; ++index) {
        const PlayerBox &box = players.boxes[static_cast<std::size_t>(index)];
        glUniform3fv(worldUniforms.offset, 1, glm::value_ptr(box.mins));
        glUniform3fv(worldUniforms.scale, 1, glm::value_ptr(box.maxs - box.mins));
        glDrawArrays(GL_TRIANGLES, 0, kVerticesPerBox);
    }
}

void Renderer::drawLines(std::span<const DebugLine> lines, const glm::mat4 &viewProjection) const {
    if (lines.empty()) {
        return;
    }
    std::vector<LineVertex> vertices;
    vertices.reserve(lines.size() * kVerticesPerLine);
    for (const DebugLine &debugLine : lines) {
        vertices.push_back({.position = debugLine.from, .color = debugLine.color});
        vertices.push_back({.position = debugLine.to, .color = debugLine.color});
    }
    glUseProgram(lineProgram);
    glUniformMatrix4fv(lineViewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
    glBindVertexArray(line.vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, line.buffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(LineVertex)),
                 vertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(vertices.size()));
}

} // namespace p341
