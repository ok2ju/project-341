#include "map/map.h"

#include "core/log.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <limits>
#include <numeric>
#include <span>
#include <system_error>
#include <utility>

namespace p341 {

namespace {

// The first error of a text.
struct Fault {
    MapErrorKind kind = MapErrorKind::None;
    int line = 0;
    std::string text;
};

// --- The text of a map ---------------------------------------------------------------------------

constexpr std::string_view kSpace = " \t\r\n";

struct Token {
    enum class Kind : uint8_t { End, String, OpenString, Word };
    Kind kind = Kind::End;
    std::string_view text; // a string has no quotes
    int line = 0;
};

// Splits the text into strings in quotes and words between white space. "//" starts a comment.
class Tokenizer {
  public:
    explicit Tokenizer(std::string_view text) : rest(text) {}

    Token next() {
        skipSpaceAndComments();
        if (rest.empty()) {
            return {.kind = Token::Kind::End, .text = {}, .line = line};
        }
        if (rest.front() != '"') {
            const std::string_view word = take(rest.find_first_of(kSpace));
            return {.kind = Token::Kind::Word, .text = word, .line = line};
        }
        rest.remove_prefix(1);
        const std::string_view text = take(rest.find_first_of("\"\n"));
        if (rest.empty() || rest.front() != '"') {
            return {.kind = Token::Kind::OpenString, .text = text, .line = line};
        }
        rest.remove_prefix(1);
        return {.kind = Token::Kind::String, .text = text, .line = line};
    }

  private:
    // Removes the first `count` characters, or all of them, and returns them.
    std::string_view take(std::size_t count) {
        const std::string_view taken = rest.substr(0, count);
        rest.remove_prefix(taken.size());
        return taken;
    }

    void skipSpaceAndComments() {
        while (!rest.empty()) {
            if (rest.starts_with("//")) {
                take(rest.find('\n'));
            } else if (kSpace.find(rest.front()) != std::string_view::npos) {
                line += rest.front() == '\n' ? 1 : 0;
                rest.remove_prefix(1);
            } else {
                return;
            }
        }
    }

    std::string_view rest;
    int line = 1;
};

// Reads the whole of `text` as a number that a float can hold.
std::optional<double> parseNumber(std::string_view text) {
    constexpr auto kMaxFloat = static_cast<double>(std::numeric_limits<float>::max());
    double value = 0.0;
    const std::from_chars_result result =
        std::from_chars(text.data(), text.data() + text.size(), value);
    const bool readsAll = result.ec == std::errc() && result.ptr == text.data() + text.size();
    // The comparison is false for nan.
    if (!readsAll || !(std::abs(value) <= kMaxFloat)) {
        return std::nullopt;
    }
    return value;
}

struct FaceText {
    int line = 0;
    std::array<glm::dvec3, 3> points{};
    std::string_view material;
};

struct BrushText {
    int line = 0; // the line of its "{"
    std::vector<FaceText> faces;
};

struct EntityText {
    int line = 0; // the line of its "{"
    std::vector<std::pair<std::string_view, std::string_view>> keys;
    std::vector<BrushText> brushes;

    std::optional<std::string_view> find(std::string_view key) const {
        for (const auto &[name, value] : keys) {
            if (name == key) {
                return value;
            }
        }
        return std::nullopt;
    }
};

// Reads the entities of a text. Every function returns false after an error and leaves it in
// `fault`.
class Parser {
  public:
    explicit Parser(std::string_view text) : tokenizer(text), token(tokenizer.next()) {}

    bool readEntities(std::vector<EntityText> &entities) {
        while (token.kind != Token::Kind::End) {
            if (!readEntity(entities.emplace_back())) {
                return false;
            }
        }
        return true;
    }

    Fault fault;

  private:
    bool atWord(std::string_view word) const {
        return token.kind == Token::Kind::Word && token.text == word;
    }

    void advance() { token = tokenizer.next(); }

    // Reports the current token, which is not what the format needs here.
    bool reject(std::string_view expected) {
        constexpr std::size_t kMaxShown = 40;
        fault.kind = MapErrorKind::Syntax;
        fault.line = token.line;
        if (token.kind == Token::Kind::End) {
            fault.line = openLine;
            fault.text = R"(the text ends before the "}" of this "{")";
        } else if (token.kind == Token::Kind::OpenString) {
            fault.text = "a string has no closing quote";
        } else {
            fault.text = "expected " + std::string(expected) + ", found \"" +
                         std::string(token.text.substr(0, kMaxShown)) + "\"";
        }
        return false;
    }

    bool expectWord(std::string_view word) {
        if (!atWord(word)) {
            return reject("\"" + std::string(word) + "\"");
        }
        advance();
        return true;
    }

    bool readNumber(double &value) {
        const std::optional<double> number =
            token.kind == Token::Kind::Word ? parseNumber(token.text) : std::nullopt;
        if (!number) {
            return reject("a number");
        }
        value = *number;
        advance();
        return true;
    }

    bool readEntity(EntityText &entity) {
        entity.line = token.line;
        openLine = entity.line;
        if (!expectWord("{")) {
            return false;
        }
        while (!atWord("}")) {
            const bool read =
                atWord("{") ? readBrush(entity.brushes.emplace_back()) : readKey(entity);
            if (!read) {
                return false;
            }
            openLine = entity.line;
        }
        advance();
        return true;
    }

    bool readKey(EntityText &entity) {
        if (token.kind != Token::Kind::String) {
            return reject(R"(a key in quotes, "{" or "}")");
        }
        const std::string_view key = token.text;
        advance();
        if (token.kind != Token::Kind::String) {
            return reject("a value in quotes");
        }
        entity.keys.emplace_back(key, token.text);
        advance();
        return true;
    }

    bool readBrush(BrushText &brush) {
        brush.line = token.line;
        openLine = brush.line;
        advance();
        while (!atWord("}")) {
            if (!readFace(brush.faces.emplace_back())) {
                return false;
            }
        }
        advance();
        return true;
    }

    // ( x y z ) ( x y z ) ( x y z ) NAME [ a b c d ] [ a b c d ] rotation scaleX scaleY
    bool readFace(FaceText &face) {
        face.line = token.line;
        for (glm::dvec3 &point : face.points) {
            if (!expectWord("(") || !readNumber(point.x) || !readNumber(point.y) ||
                !readNumber(point.z) || !expectWord(")")) {
                return false;
            }
        }
        if (token.kind != Token::Kind::Word) {
            return reject("a texture name");
        }
        face.material = token.text;
        advance();
        return readTextureAxis() && readTextureAxis() && skipNumbers(3);
    }

    bool readTextureAxis() { return expectWord("[") && skipNumbers(4) && expectWord("]"); }

    // The texture position has no use yet: the format needs the numbers, and nothing keeps them.
    bool skipNumbers(int count) {
        double unused = 0.0;
        for (int i = 0; i < count; ++i) {
            if (!readNumber(unused)) {
                return false;
            }
        }
        return true;
    }

    Tokenizer tokenizer;
    Token token;
    int openLine = 0; // the line of the innermost open "{"
};

// --- The faces of a brush ------------------------------------------------------------------------

// The faces are built in double, so a vertex far from the origin is still exact.
struct ExactPlane {
    glm::dvec3 normal{0.0};
    double dist = 0.0;
};

using Polygon = std::vector<glm::dvec3>;

constexpr double kWorldLimit = 65536.0;              // no vertex is further out on an axis
constexpr double kBasePolygonSize = 4 * kWorldLimit; // so an open side always passes the limit
constexpr double kOnPlane = 0.001;                   // a point this near to a plane is on it
constexpr double kSameVertex = 0.01;
constexpr double kSameNormal = 1e-6;
constexpr double kCollinear = 1e-6; // sine of the angle below which two directions are parallel
constexpr std::size_t kMinFaceVertices = 3;
constexpr std::size_t kMinBrushFaces = 4;

double distanceTo(const ExactPlane &plane, glm::dvec3 point) {
    return glm::dot(plane.normal, point) - plane.dist;
}

// Returns no plane for three points on one line.
std::optional<ExactPlane> planeOf(const FaceText &face) {
    const glm::dvec3 a = face.points[2] - face.points[0];
    const glm::dvec3 b = face.points[1] - face.points[0];
    const glm::dvec3 cross = glm::cross(a, b);
    const double length = glm::length(cross);
    if (length <= kCollinear * glm::length(a) * glm::length(b)) {
        return std::nullopt;
    }
    const glm::dvec3 normal = cross / length;
    return ExactPlane{.normal = normal, .dist = glm::dot(normal, face.points[0])};
}

// A square on the plane, larger than the world, counter-clockwise when seen from outside.
Polygon basePolygon(const ExactPlane &plane) {
    constexpr double kSteep = 0.7;
    const glm::dvec3 across =
        std::abs(plane.normal.z) < kSteep ? glm::dvec3(0.0, 0.0, 1.0) : glm::dvec3(1.0, 0.0, 0.0);
    const glm::dvec3 u = glm::normalize(glm::cross(across, plane.normal)) * kBasePolygonSize;
    const glm::dvec3 v = glm::cross(plane.normal, u);
    const glm::dvec3 centre = plane.normal * plane.dist;
    return {centre - u - v, centre + u - v, centre + u + v, centre - u + v};
}

// The part of a convex polygon behind the plane.
Polygon clip(const Polygon &polygon, const ExactPlane &plane) {
    Polygon kept;
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        const glm::dvec3 from = polygon[i];
        const glm::dvec3 to = polygon[(i + 1) % polygon.size()];
        const double fromDistance = distanceTo(plane, from);
        const double toDistance = distanceTo(plane, to);
        if (fromDistance <= kOnPlane) {
            kept.push_back(from);
        }
        if (std::min(fromDistance, toDistance) < -kOnPlane &&
            std::max(fromDistance, toDistance) > kOnPlane) {
            kept.push_back(from + (to - from) * (fromDistance / (fromDistance - toDistance)));
        }
    }
    return kept;
}

void removeDuplicates(Polygon &polygon) {
    const auto same = [](glm::dvec3 a, glm::dvec3 b) { return glm::distance(a, b) < kSameVertex; };
    const auto repeated = std::ranges::unique(polygon, same);
    polygon.erase(repeated.begin(), repeated.end());
    while (polygon.size() > 1 && same(polygon.front(), polygon.back())) {
        polygon.pop_back();
    }
}

bool isSamePlane(const ExactPlane &a, const ExactPlane &b) {
    return glm::distance(a.normal, b.normal) < kSameNormal && std::abs(a.dist - b.dist) < kOnPlane;
}

// The face of planes[index]: its plane, cut by all other planes. It has fewer than 3 vertices when
// the plane does not touch the solid, or repeats an earlier plane.
Polygon facePolygon(std::span<const ExactPlane> planes, std::size_t index) {
    Polygon polygon = basePolygon(planes[index]);
    for (std::size_t i = 0; i < planes.size() && !polygon.empty(); ++i) {
        if (i == index) {
            continue;
        }
        if (i < index && isSamePlane(planes[i], planes[index])) {
            return {};
        }
        polygon = clip(polygon, planes[i]);
    }
    removeDuplicates(polygon);
    return polygon;
}

bool isInsideWorld(const Polygon &polygon) {
    return std::ranges::all_of(polygon, [](glm::dvec3 vertex) {
        const glm::dvec3 size = glm::abs(vertex);
        return std::max({size.x, size.y, size.z}) <= kWorldLimit;
    });
}

// Adds one face with its plane and grows the bounds.
void addFace(Brush &brush, const ExactPlane &plane, const Polygon &polygon,
             std::string_view material) {
    Face face{.material = std::string(material), .vertices = {}};
    if (brush.faces.empty()) {
        brush.mins = glm::vec3(polygon.front());
        brush.maxs = brush.mins;
    }
    for (const glm::dvec3 &exact : polygon) {
        const glm::vec3 vertex(exact);
        face.vertices.push_back(vertex);
        brush.mins = glm::min(brush.mins, vertex);
        brush.maxs = glm::max(brush.maxs, vertex);
    }
    brush.planes.push_back(
        {.normal = glm::vec3(plane.normal), .dist = static_cast<float>(plane.dist)});
    brush.faces.push_back(std::move(face));
}

// Adds the plane with this normal that touches the brush, so it never cuts the brush. Skips a
// normal that a plane of the brush already has.
void addTouchingPlane(Brush &brush, std::vector<glm::dvec3> &normals,
                      std::span<const Polygon> polygons, glm::dvec3 normal) {
    if (std::ranges::any_of(normals, [normal](glm::dvec3 other) {
            return glm::distance(other, normal) < kSameNormal;
        })) {
        return;
    }
    double dist = std::numeric_limits<double>::lowest();
    for (const Polygon &polygon : polygons) {
        for (const glm::dvec3 &vertex : polygon) {
            dist = std::max(dist, glm::dot(normal, vertex));
        }
    }
    normals.push_back(normal);
    brush.planes.push_back({.normal = glm::vec3(normal), .dist = static_cast<float>(dist)});
}

// Adds the bevel planes (PLAN 7): the six axis directions and every brush edge × world axis, both
// ways. With them the planes, each pushed out by the box size, bound exactly the positions where
// the box overlaps the brush. `normals` holds the normals of the face planes.
void addBevelPlanes(Brush &brush, std::vector<glm::dvec3> normals,
                    std::span<const Polygon> polygons) {
    constexpr std::array<glm::dvec3, 3> kAxes = {
        glm::dvec3(1.0, 0.0, 0.0),
        glm::dvec3(0.0, 1.0, 0.0),
        glm::dvec3(0.0, 0.0, 1.0),
    };
    for (const glm::dvec3 &axis : kAxes) {
        addTouchingPlane(brush, normals, polygons, axis);
        addTouchingPlane(brush, normals, polygons, -axis);
    }
    for (const Polygon &polygon : polygons) {
        for (std::size_t i = 0; i < polygon.size(); ++i) {
            const glm::dvec3 edge = glm::normalize(polygon[(i + 1) % polygon.size()] - polygon[i]);
            for (const glm::dvec3 &axis : kAxes) {
                const glm::dvec3 cross = glm::cross(edge, axis);
                const double length = glm::length(cross);
                if (length > kCollinear) { // else the edge runs along the axis
                    addTouchingPlane(brush, normals, polygons, cross / length);
                    addTouchingPlane(brush, normals, polygons, -cross / length);
                }
            }
        }
    }
}

bool buildBrush(const BrushText &text, Brush &brush, Fault &fault) {
    std::vector<ExactPlane> planes;
    for (const FaceText &face : text.faces) {
        const std::optional<ExactPlane> plane = planeOf(face);
        if (!plane) {
            fault = {
                .kind = MapErrorKind::Brush,
                .line = face.line,
                .text = "the three points of the face are on one line",
            };
            return false;
        }
        planes.push_back(*plane);
    }
    std::vector<glm::dvec3> normals; // of the planes that add a face
    std::vector<Polygon> polygons;
    for (std::size_t i = 0; i < planes.size(); ++i) {
        Polygon polygon = facePolygon(planes, i);
        if (polygon.size() < kMinFaceVertices) {
            continue;
        }
        if (!isInsideWorld(polygon)) {
            fault = {
                .kind = MapErrorKind::Brush,
                .line = text.line,
                .text = "the brush is open, or reaches further than 65536 units",
            };
            return false;
        }
        addFace(brush, planes[i], polygon, text.faces[i].material);
        normals.push_back(planes[i].normal);
        polygons.push_back(std::move(polygon));
    }
    if (brush.faces.size() < kMinBrushFaces) {
        fault = {
            .kind = MapErrorKind::Brush,
            .line = text.line,
            .text = "the brush has fewer than 4 faces",
        };
        return false;
    }
    addBevelPlanes(brush, std::move(normals), polygons);
    return true;
}

// --- The entities --------------------------------------------------------------------------------

constexpr float kSpawnBoxWidth = 30.0f; // width of the player box (PLAN 5)
constexpr float kMaxColor = 255.0f;

// Turns the entities into MapData and checks the rules of PLAN 7. Every function returns false
// after an error and leaves it in `fault`.
class Builder {
  public:
    bool build(std::span<const EntityText> entities) {
        return std::ranges::all_of(entities,
                                   [this](const EntityText &entity) { return add(entity); }) &&
               finish();
    }

    MapData map;
    Fault fault;

  private:
    struct Target {
        std::string_view name;
        glm::vec3 origin;
    };
    struct PushText {
        int line;
        std::string_view target;
    };

    bool fail(MapErrorKind kind, int line, std::string text) {
        fault = {.kind = kind, .line = line, .text = std::move(text)};
        return false;
    }

    bool add(const EntityText &entity) {
        struct EntityClass {
            std::string_view name;
            bool (Builder::*add)(const EntityText &);
        };
        static constexpr EntityClass kClasses[] = {
            {.name = "worldspawn", .add = &Builder::addWorldspawn},
            {.name = "spawn", .add = &Builder::addSpawn},
            {.name = "zone", .add = &Builder::addZone},
            {.name = "lane", .add = &Builder::addLane},
            {.name = "trigger_push", .add = &Builder::addPushTrigger},
            {.name = "target_position", .add = &Builder::addTarget},
            {.name = "light", .add = &Builder::addLight},
        };

        std::string_view name;
        if (!readText(entity, "classname", name)) {
            return false;
        }
        for (const EntityClass &known : kClasses) {
            if (known.name == name) {
                return (this->*known.add)(entity);
            }
        }
        logWarn("map line " + std::to_string(entity.line) + ": skipped an entity of the class \"" +
                std::string(name) + "\" with " + std::to_string(entity.brushes.size()) +
                " brushes");
        return true;
    }

    // The rules that need the whole file.
    bool finish() {
        if (!hasWorldspawn) {
            return fail(MapErrorKind::WorldspawnCount, 0, "the map has no worldspawn");
        }
        if (!map.lanePoints.empty() && map.lanePoints.size() != 2) {
            return fail(MapErrorKind::LaneCount, lastLaneLine,
                        "the map has " + std::to_string(map.lanePoints.size()) +
                            " lane entities, not 0 or 2");
        }
        for (std::size_t i = 0; i < pushTexts.size(); ++i) {
            if (!aim(map.pushTriggers[i], pushTexts[i])) {
                return false;
            }
        }
        return true;
    }

    bool aim(PushTrigger &trigger, const PushText &text) {
        const auto target = std::ranges::find(targets, text.target, &Target::name);
        if (target == targets.end()) {
            return fail(MapErrorKind::PushTarget, text.line,
                        "no target_position has the targetname \"" + std::string(text.target) +
                            "\"");
        }
        trigger.target = target->origin;
        if (trigger.target.z <= trigger.volume.maxs.z + kPushTargetClearance) {
            return fail(MapErrorKind::PushTargetHeight, text.line,
                        "the target of the trigger_push is not more than 24 units above its top");
        }
        return true;
    }

    bool addWorldspawn(const EntityText &entity) {
        if (hasWorldspawn) {
            return fail(MapErrorKind::WorldspawnCount, entity.line, "a second worldspawn");
        }
        hasWorldspawn = true;
        for (const BrushText &text : entity.brushes) {
            Brush brush;
            if (!buildBrush(text, brush, fault)) {
                return false;
            }
            map.mins = map.brushes.empty() ? brush.mins : glm::min(map.mins, brush.mins);
            map.maxs = map.brushes.empty() ? brush.maxs : glm::max(map.maxs, brush.maxs);
            map.brushes.push_back(std::move(brush));
        }
        return true;
    }

    bool addSpawn(const EntityText &entity) {
        const std::string_view side = entity.find("side").value_or("");
        if (side != "0" && side != "1") {
            return fail(MapErrorKind::SpawnSide, entity.line, "the side of a spawn is not 0 or 1");
        }
        SpawnPoint spawn;
        spawn.side = side == "0" ? 0 : 1;
        if (!readOrigin(entity, spawn.origin) ||
            !readNumbers(entity, "angle", std::span(&spawn.angle, 1))) {
            return false;
        }
        if (std::ranges::count(map.spawns, spawn.side, &SpawnPoint::side) >= kMaxSpawnsPerSide) {
            return fail(MapErrorKind::SpawnCount, entity.line,
                        "more than 5 spawn entities on side " + std::string(side));
        }
        for (const SpawnPoint &other : map.spawns) {
            const glm::vec3 offset = glm::abs(spawn.origin - other.origin);
            if (std::max(offset.x, offset.y) - kSpawnBoxWidth < kMinSpawnGap) {
                return fail(MapErrorKind::SpawnGap, entity.line,
                            "the spawn is too close to an earlier spawn");
            }
        }
        map.spawns.push_back(spawn);
        return true;
    }

    bool addZone(const EntityText &entity) {
        if (map.zone) {
            return fail(MapErrorKind::ZoneCount, entity.line, "a second zone");
        }
        return readVolume(entity, map.zone.emplace());
    }

    bool addLane(const EntityText &entity) {
        lastLaneLine = entity.line;
        return readOrigin(entity, map.lanePoints.emplace_back());
    }

    bool addPushTrigger(const EntityText &entity) {
        PushText text{.line = entity.line, .target = {}};
        if (!readText(entity, "target", text.target)) {
            return false;
        }
        pushTexts.push_back(text);
        return readVolume(entity, map.pushTriggers.emplace_back().volume);
    }

    bool addTarget(const EntityText &entity) {
        Target target{.name = {}, .origin = glm::vec3(0.0f)};
        if (!readText(entity, "targetname", target.name) || !readOrigin(entity, target.origin)) {
            return false;
        }
        targets.push_back(target);
        return true;
    }

    bool addLight(const EntityText &entity) {
        if (map.lights.size() >= static_cast<std::size_t>(kMaxLights)) {
            return fail(MapErrorKind::LightCount, entity.line, "more than 16 light entities");
        }
        PointLight light;
        std::array<float, 3> color{};
        if (!readOrigin(entity, light.origin) || !readNumbers(entity, "color", color) ||
            !readNumbers(entity, "radius", std::span(&light.radius, 1))) {
            return false;
        }
        const bool validColor = std::ranges::all_of(color, [](float part) {
            return part >= 0.0f && part <= kMaxColor && part == std::floor(part);
        });
        if (!validColor) {
            return failKey(entity, "color");
        }
        if (light.radius <= 0.0f) {
            return failKey(entity, "radius");
        }
        light.color = glm::vec3(color[0], color[1], color[2]) / kMaxColor;
        map.lights.push_back(light);
        return true;
    }

    // Reads the one brush of an entity that is a volume.
    bool readVolume(const EntityText &entity, Brush &brush) {
        if (entity.brushes.size() != 1) {
            return fail(MapErrorKind::Key, entity.line,
                        "the entity needs 1 brush and has " +
                            std::to_string(entity.brushes.size()));
        }
        return buildBrush(entity.brushes.front(), brush, fault);
    }

    bool failKey(const EntityText &entity, std::string_view key) {
        return fail(MapErrorKind::Key, entity.line,
                    "the key \"" + std::string(key) + "\" is missing or malformed");
    }

    bool readText(const EntityText &entity, std::string_view key, std::string_view &text) {
        text = entity.find(key).value_or("");
        return !text.empty() || failKey(entity, key);
    }

    bool readOrigin(const EntityText &entity, glm::vec3 &origin) {
        std::array<float, 3> parts{};
        if (!readNumbers(entity, "origin", parts)) {
            return false;
        }
        origin = glm::vec3(parts[0], parts[1], parts[2]);
        return true;
    }

    // Reads exactly as many numbers, separated by white space, as `numbers` holds.
    bool readNumbers(const EntityText &entity, std::string_view key, std::span<float> numbers) {
        const std::string_view text = entity.find(key).value_or("");
        if (text.find("//") != std::string_view::npos) { // the tokenizer would skip the rest
            return failKey(entity, key);
        }
        Tokenizer words(text);
        for (float &number : numbers) {
            const std::optional<double> value = parseNumber(words.next().text);
            if (!value) {
                return failKey(entity, key);
            }
            number = static_cast<float>(*value);
        }
        return words.next().kind == Token::Kind::End || failKey(entity, key);
    }

    bool hasWorldspawn = false;
    int lastLaneLine = 0;
    std::vector<Target> targets;
    std::vector<PushText> pushTexts; // pushTexts[i] belongs to map.pushTriggers[i]
};

// --- The collision grid --------------------------------------------------------------------------

// The cells that the bounds of a brush reach into, from `begin` to `end`, both included.
struct CellRange {
    glm::ivec3 begin{0};
    glm::ivec3 end{0};
};

CellRange cellsOf(const CollisionGrid &grid, const Brush &brush) {
    return {
        .begin = glm::ivec3(glm::floor((brush.mins - grid.origin) / grid.cellSize)),
        .end = glm::ivec3(glm::floor((brush.maxs - grid.origin) / grid.cellSize)),
    };
}

int64_t countOf(glm::ivec3 size) { return static_cast<int64_t>(size.x) * size.y * size.z; }

// Calls visit(cell index) for every cell of the brush.
template <typename Visit>
void visitCells(const CollisionGrid &grid, const Brush &brush, const Visit &visit) {
    const CellRange cells = cellsOf(grid, brush);
    for (int z = cells.begin.z; z <= cells.end.z; ++z) {
        for (int y = cells.begin.y; y <= cells.end.y; ++y) {
            for (int x = cells.begin.x; x <= cells.end.x; ++x) {
                visit(grid.cellIndex({x, y, z}));
            }
        }
    }
}

// False when the grid needs more cells, or more entries in all its lists, than the limits.
bool fitsLimits(const CollisionGrid &grid, const MapData &map) {
    int64_t entries = 0;
    for (const Brush &brush : map.brushes) {
        const CellRange cells = cellsOf(grid, brush);
        entries += countOf(cells.end - cells.begin + 1);
    }
    return countOf(grid.size) <= kMaxGridCells && entries <= kMaxGridEntries;
}

CollisionGrid buildGrid(const MapData &map) {
    CollisionGrid grid;
    if (map.brushes.empty()) {
        return grid;
    }
    grid.origin = map.mins;
    const auto resize = [&grid, &map] {
        grid.size = glm::ivec3(glm::floor((map.maxs - map.mins) / grid.cellSize)) + 1;
    };
    resize();
    // Larger cells for a map that is too large for cells of 128 units (PLAN 7). One cell always
    // ends the loop: its list holds each brush once.
    while (countOf(grid.size) > 1 && !fitsLimits(grid, map)) {
        grid.cellSize += grid.cellSize;
        resize();
    }

    // Count the brushes of each cell, turn the counts into offsets, then fill the lists.
    grid.cellStart.assign(static_cast<std::size_t>(countOf(grid.size)) + 1, 0);
    for (const Brush &brush : map.brushes) {
        visitCells(grid, brush, [&grid](std::size_t cell) { ++grid.cellStart[cell + 1]; });
    }
    std::partial_sum(grid.cellStart.begin(), grid.cellStart.end(), grid.cellStart.begin());
    grid.brushIndices.resize(grid.cellStart.back());
    std::vector<uint32_t> next = grid.cellStart;
    for (std::size_t i = 0; i < map.brushes.size(); ++i) {
        visitCells(grid, map.brushes[i], [&grid, &next, i](std::size_t cell) {
            grid.brushIndices[next[cell]++] = static_cast<int>(i);
        });
    }
    return grid;
}

MapResult errorResult(const Fault &fault) {
    MapResult result;
    result.error = fault.kind;
    result.line = fault.line;
    result.message =
        (fault.line > 0 ? "line " + std::to_string(fault.line) + ": " : std::string()) + fault.text;
    return result;
}

} // namespace

MapResult parseMap(std::string_view text) {
    Parser parser(text);
    std::vector<EntityText> entities;
    if (!parser.readEntities(entities)) {
        return errorResult(parser.fault);
    }
    Builder builder;
    if (!builder.build(entities)) {
        return errorResult(builder.fault);
    }
    MapResult result;
    result.ok = true;
    result.map = std::move(builder.map);
    result.map.grid = buildGrid(result.map);
    return result;
}

MapResult loadMap(std::string_view path) {
    // A narrow path would be read in the ANSI code page on Windows, so it goes through char8_t.
    const std::filesystem::path utf8Path(std::u8string(path.begin(), path.end()));
    std::error_code noSize; // set for a missing file and for a folder
    const std::uintmax_t size = std::filesystem::file_size(utf8Path, noSize);
    std::ifstream file(utf8Path, std::ios::binary);
    std::string text;
    if (!noSize && file.is_open()) {
        text.resize(static_cast<std::size_t>(size));
        file.read(text.data(), static_cast<std::streamsize>(size));
    }
    // A short read must not load as a map with entities missing.
    if (noSize || !file) {
        return errorResult({
            .kind = MapErrorKind::File,
            .line = 0,
            .text = "the map file does not open or read: " + std::string(path),
        });
    }
    return parseMap(text);
}

} // namespace p341
