#pragma once

#include "map/map.h"
#include "render/body.h"
#include "render/camera.h"
#include "render/debug_lines.h"
#include "render/draw2d.h"
#include "render/effects.h"
#include "render/lighting.h"
#include "render/looks.h"
#include "render/material.h"
#include "render/model_file.h"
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
    Camera camera;       // at the eyes of `viewSlot`
    float horizontalFov; // of the world. The weapon in hand keeps `kDefaultHorizontalFov`
    std::span<const DebugLine> lines;
    Quality quality = Quality::High; // Low: the sun casts no shadow
};

// Draws the level, the players, the weapon in hand, the effects, the skill areas and the debug
// lines with OpenGL, then the quads and the texts of a DrawList2d over them. The context must be
// current from the construction to the destruction, and loadGl must have returned true.
class Renderer {
  public:
    Renderer() = default;
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;
    Renderer(Renderer &&) = delete;
    Renderer &operator=(Renderer &&) = delete;
    ~Renderer();

    // Builds everything but the level. `assetDir` (UTF-8) holds the folders `shaders`, `fonts`,
    // `textures`, `models` and `sky`. Call it once.
    RendererStart init(std::string_view assetDir);

    // Builds the level of a match, in place of the last one, and drops the effects and the motion
    // of the players of the last match. Call it for each match, after an init that returned ok and
    // before `draw`.
    void loadLevel(const MapData &map);

    // Starts a frame that shows no world: only the clear colour, for `draw2d` to draw over. The
    // size is the drawable size of the window in pixels. Needs an init that returned ok.
    static void clear(int width, int height);

    // Turns the events of the tick that made `state` into effects, and moves the clips of the
    // players on. Call it once after each tick, before the next one (ADR 7, step 3).
    void tick(std::span<const GameEvent> events, const WorldState &state);

    // Clears the frame and draws into it. The size is the drawable size of the window in pixels.
    // At high quality it first draws the shadow map of the sun, then binds the framebuffer of the
    // frame again. Needs an init that returned ok.
    void draw(const FrameView &view, int width, int height);

    // The font of draw2d. Needs an init that returned ok.
    const Font &font() const { return textFont; }

    // Draws over the frame: all quads, then all texts, each in the order of the list. The size is
    // that of the last draw, above 0.
    void draw2d(const DrawList2d &list, int width, int height);

  private:
    using GlId = unsigned int; // an OpenGL object, 0 = none. No OpenGL header is needed here

    struct Geometry {
        GlId vertexArray = 0;
        GlId buffer = 0;
    };

    // The three textures of a surface (PLAN 10).
    struct SurfaceTextures {
        GlId albedo = 0;
        GlId normal = 0;
        GlId roughness = 0;
    };

    // The locations of the uniforms that change while a frame is drawn. A program does not have all
    // of them: OpenGL ignores a value for the location -1.
    struct WorldUniforms {
        int viewProjection = -1;
        int model = -1;
        int normalMatrix = -1; // of modelProgram only
        int bones = -1;        // of the programs for models
        int tint = -1;
        int shadowOn = -1;
        int eye = -1;
    };

    // The triangles of one ModelMesh in the index buffer of its model.
    struct ModelDraw {
        int firstIndex = 0;
        int indexCount = 0;
        int material = 0; // an index into GpuModel::surfaces
    };

    struct ModelSurface {
        SurfaceTextures textures;
        glm::vec3 baseColor{1.0f}; // linear
    };

    // A model file on the graphics card.
    struct GpuModel {
        Geometry geometry;
        GlId indexBuffer = 0;
        std::vector<ModelDraw> draws;
        std::vector<ModelSurface> surfaces;
    };

    // The upper three rows of a skin matrix, as the columns of a mat3x4 of the shader.
    using BoneRows = glm::mat3x4;

    // The players of one frame, for the shadow pass and the colour pass.
    struct PlayerDraws {
        PlayerModels models;
        std::array<std::array<BoneRows, kMaxBones>, kMaxPlayers> bones{}; // as `models.models`
        std::array<glm::mat4, kMaxPlayers> hands{}; // the same: from Body::hand to the model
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

    struct FlatVertex {
        glm::vec2 position{0.0f}; // in pixels
        glm::vec2 uv{0.0f};       // of the font atlas
        glm::vec4 color{0.0f};
    };

    std::string loadTextures(const std::string &textureDir);
    std::string loadSkyTexture(const std::string &skyDir);
    std::string loadWeapons(const std::string &modelDir);
    std::string loadBodyModel(const std::string &modelDir);
    std::string loadAttachments(const std::string &modelDir);
    GpuModel uploadModel(const Model &model, float anisotropy) const;
    static void deleteModel(const GpuModel &model);
    static int triangleCount(const GpuModel &model);
    static WorldUniforms uniformsOf(GlId program);
    static void bindSurface(const SurfaceTextures &surface);
    void drawShadowMap(const PlayerDraws &players, const WorldState &state) const;
    void drawBatches(bool translucent) const;
    PlayerDraws playerDraws(const FrameView &view) const;
    void drawPlayers(const PlayerDraws &players, const WorldState &state,
                     const WorldUniforms &uniforms) const;
    void drawHeldWeapons(const PlayerDraws &players, const WorldState &state) const;
    static void drawPart(const ModelDraw &part);
    template <typename ColorOf>
    static void drawStill(const GpuModel &model, const glm::mat4 &transform,
                          const WorldUniforms &uniforms, const ColorOf &colorOf);
    void drawWeapon(const FrameView &view, const glm::mat4 &viewProjection) const;
    void drawProjectiles(const ProjectileShapes &projectiles) const;
    void drawAreas(const WorldState &state, bool opaque) const;
    void drawSky(const Camera &camera, const glm::mat4 &projection) const;
    void drawParticles(const ProjectileShapes &projectiles, const FrameView &view);
    void drawLines(std::span<const DebugLine> lines) const;
    static void setLineAttributes();
    void addFlatQuad(const Rect &place, const Rect &uv, glm::vec4 color);
    void addText(const Text2d &text);

    GlId worldProgram = 0;
    GlId modelProgram = 0;       // for the models from a file, with the light of worldProgram
    GlId shadowProgram = 0;      // draws the depth of the level into the shadow map
    GlId shadowModelProgram = 0; // the same for the players
    GlId skyProgram = 0;
    GlId lineProgram = 0;
    GlId flatProgram = 0;
    WorldUniforms worldUniforms;
    WorldUniforms modelUniforms;
    WorldUniforms shadowUniforms;
    WorldUniforms shadowModelUniforms;
    int clipToWorldUniform = -1; // of skyProgram
    LineUniforms lineUniforms;
    int viewSizeUniform = -1; // of flatProgram

    Geometry level;
    Geometry box;       // from (0, 0, 0) to (1, 1, 1)
    Geometry sphere;    // around (0, 0, 0) with the radius 1
    Geometry line;      // filled in each frame that has lines
    Geometry particles; // the particles and the trails, filled in each frame that has some
    Geometry flat;      // filled in each call of draw2d
    std::vector<WorldBatch> batches;
    std::vector<GpuModel> weapons;        // by weapon ID
    std::vector<glm::mat4> weaponsToView; // by weapon ID: weaponViewTransform
    std::vector<glm::vec3> weaponGrips;   // by weapon ID: the place of the node `grip`
    Body body;                            // of every player
    GpuModel bodyModel;                   // the model of `body`
    CharacterModels characters;           // the attachments on `body`
    std::vector<GpuModel> attachments;    // as `characters.models`
    // White, with the flat normal and the roughness 1: a box, a sphere. A material with the grid
    // uses its normal and its roughness. A material of a model uses its normal, and its white when
    // it has no image.
    SurfaceTextures plainSurface;
    std::array<SurfaceTextures, kMaterialCount> materialSurfaces{};
    GlId atlasTexture = 0;
    GlId skyTexture = 0;          // the cube map of `loadSky`
    GlId shadowTexture = 0;       // the depth of the shadow map, `kShadowMapSize` per side
    GlId shadowFramebuffer = 0;   // has only `shadowTexture`
    glm::mat4 shadowMatrix{1.0f}; // of the level: from the world to the shadow map
    Font textFont;

    Effects effects;
    BodyMotions bodyMotions;
    std::vector<LineVertex> particleVertices; // of one frame, with room for all of them
    std::vector<FlatVertex> flatVertices;     // of one call of draw2d. It keeps its memory
};

} // namespace p341
