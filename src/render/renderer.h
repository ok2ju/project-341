#pragma once

#include "map/map.h"
#include "render/camera.h"
#include "render/debug_lines.h"
#include "render/effects.h"
#include "render/material.h"
#include "render/models.h"
#include "render/world_mesh.h"
#include "sim/game_event.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

struct RendererStart {
    bool ok = false;
    std::string message; // empty when ok
};

// What one frame shows (ADR 7, step 4). It is valid for one call of Renderer::draw.
struct FrameView {
    const WorldState &previous;
    const WorldState &current;
    float alpha;
    int viewSlot;
    float yaw; // of the camera, in degrees
    float pitch;
    std::span<const DebugLine> lines;
};

// Draws the level, the players, the weapon in hand, the effects and the debug lines with OpenGL.
// The context must be current from the construction to the destruction, and loadGl must have
// returned true.
class Renderer {
  public:
    Renderer() = default;
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;
    Renderer(Renderer &&) = delete;
    Renderer &operator=(Renderer &&) = delete;
    ~Renderer();

    // Builds everything that the level needs. `assetDir` (UTF-8) holds the folder `shaders`. Call
    // it once.
    RendererStart init(const MapData &map, std::string_view assetDir);

    // Turns the events of the tick that made `state` into effects. Call it once after each tick,
    // before the next one (ADR 7, step 3).
    void tick(std::span<const GameEvent> events, const WorldState &state);

    // Clears the frame and draws into it. The size is the drawable size of the window in pixels.
    // Needs an init that returned ok.
    void draw(const FrameView &view, int width, int height);

  private:
    using GlId = unsigned int; // an OpenGL object, 0 = none. No OpenGL header is needed here

    struct Geometry {
        GlId vertexArray = 0;
        GlId buffer = 0;
    };

    // The locations of the uniforms that change while a frame is drawn.
    struct WorldUniforms {
        int viewProjection = -1;
        int model = -1;
        int tint = -1;
    };

    struct LineUniforms {
        int viewProjection = -1;
        int pixelsPerUnit = -1;
    };

    struct LineVertex {
        glm::vec3 position{0.0f};
        glm::vec3 color{0.0f};
        float size = 0.0f; // of a point, in units. Not used by lines
    };

    void drawBatches(bool translucent) const;
    void drawBox(const BoxPart &part, const glm::mat4 &space) const;
    void drawPlayers(const FrameView &view) const;
    void drawWeapon(const FrameView &view, const Camera &camera) const;
    void drawParticles(glm::vec3 eye, int viewSlot);
    void drawLines(std::span<const DebugLine> lines) const;
    static void setLineAttributes();

    GlId worldProgram = 0;
    GlId lineProgram = 0;
    WorldUniforms worldUniforms;
    LineUniforms lineUniforms;

    Geometry level;
    Geometry box;       // from (0, 0, 0) to (1, 1, 1)
    Geometry line;      // filled in each frame that has lines
    Geometry particles; // room for the full pool, filled in each frame that has particles
    std::vector<WorldBatch> batches;
    std::array<GlId, kMaterialCount> materialTextures{};
    GlId whiteTexture = 0;

    Effects effects;
    std::vector<LineVertex> particleVertices; // of one frame, with room for the full pool
};

} // namespace p341
