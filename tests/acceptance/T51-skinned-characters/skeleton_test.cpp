#include "rig.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using rig::Rig;

namespace {

// The same model with the bones of the file in both orders.
struct Order {
    std::string_view name;
    Rig rig;
};
std::vector<Order> orders() {
    return {{"parent_first", rig::wave()}, {"child_first", rig::childFirst(rig::wave())}};
}

void checkPlace(const BonePlace &place, glm::vec3 pos, glm::quat turn, float scale) {
    CHECK_NEAR(place.pos, pos);
    CHECK_MESSAGE(rig::angleBetween(place.turn, turn) <= 0.05f, rig::angleBetween(place.turn, turn)
                                                                    << " degrees off");
    CHECK_NEAR(glm::length(place.turn), 1.0f);
    CHECK_NEAR(place.scale, glm::vec3(scale));
}

std::string member(std::string_view name, glm::vec3 value) {
    return std::format(R"("{}":[{},{},{}])", name, value.x, value.y, value.z);
}

// A place in the axes of glTF.
struct FilePlace {
    glm::vec3 pos;
    glm::quat turn;
    glm::vec3 scale;

    glm::mat4 matrix() const {
        return glm::scale(glm::translate(glm::mat4(1.0f), pos) * glm::mat4_cast(turn), scale);
    }
    std::string members() const {
        return member("translation", pos) + "," + member("scale", scale) +
               std::format(R"(,"rotation":[{},{},{},{}])", turn.x, turn.y, turn.z, turn.w);
    }
    std::vector<rig::Track> tracks(int node) const {
        return {{node, "translation", "LINEAR", {0}, {pos.x, pos.y, pos.z}},
                {node, "rotation", "LINEAR", {0}, {turn.x, turn.y, turn.z, turn.w}},
                {node, "scale", "STEP", {0}, {scale.x, scale.y, scale.z}}};
    }
};

// `bone` does in the axes of the world what `file` does in those of glTF.
void checkMatrix(const glm::mat4 &bone, const glm::mat4 &file) {
    for (const glm::vec3 point : {glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f),
                                  glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f)}) {
        CAPTURE(scene::text(point));
        CHECK_NEAR(rig::moved(bone, point), rig::toWorld(rig::moved(file, rig::toFile(point))));
    }
}

} // namespace

// Criterion A1, and the worry "a pose that jumps at the end of a clip".
TEST_CASE("pose: two bones with one clip are in the right place on a key and between two keys and "
          "after the end of the clip (table: 8 times and both orders of the bones in the file)") {
    struct Row {
        float seconds;
        float rootX;
        float tipTurn; // degrees around X
        float tipScale;
    };
    const Row rows[] = {
        {0.0f, 0.0f, 0.0f, 1.0f},    // the first key
        {0.125f, 1.0f, 22.5f, 1.0f}, // a quarter of the way: the speed of the turn is even
        {0.5f, 4.0f, 90.0f, 2.0f},   // a key
        {1.25f, 2.0f, 45.0f, 2.0f},  // half of the way to the last key, which is further away
        {1.625f, 1.0f, 22.5f, 2.0f}, // three quarters of that way
        {2.0f, 0.0f, 0.0f, 1.0f},    // the last key, equal to the first
        {2.125f, 1.0f, 22.5f, 1.0f}, // after the end: as 0.125
        {5.25f, 2.0f, 45.0f, 2.0f},  // in the third run: as 1.25
    };
    for (const Order &order : orders()) {
        CAPTURE(order.name);
        const Model model = gltf::goodModel(
            gltf::write(std::format("t51_a1_{}.gltf", order.name), rig::textOf(order.rig)));
        REQUIRE(model.bones.size() == 2U);
        const std::size_t root = rig::boneOf(model, "root");
        const std::size_t tip = rig::boneOf(model, "tip");
        REQUIRE(model.clips.size() == 1U);
        const ModelClip &clip = rig::clipOf(model, "wave");
        CHECK_NEAR(clip.seconds, 2.0f);
        CHECK(findBone(model, "tail") == -1);
        CHECK(findClip(model, "tail") == -1);

        for (const Row &row : rows) {
            CAPTURE(row.seconds);
            const Pose pose = clipPose(model, clip, row.seconds);
            // No track turns or scales `root`, and no track moves `tip`: the rest place counts.
            checkPlace(pose.bones[root], {row.rootX, 0.0f, 10.0f},
                       rig::turned(90.0f, {0.0f, 0.0f, 1.0f}), 1.0f);
            checkPlace(pose.bones[tip], {0.0f, 0.0f, 5.0f},
                       rig::turned(row.tipTurn, {1.0f, 0.0f, 0.0f}), row.tipScale);
        }
    }
}

// Criterion A2, and the worry "limbs pulled to the origin". The positions are worked out by hand
// from the comment of rig::wave. Example for vertex 0 at 0.5 seconds: it is 2 above `tip`, the
// scale makes that 4, the turn around X moves it to (0, -4, 0), `tip` adds (0, 0, 5), the turn of
// `root` gives (4, 0, 5), and `root` is at (4, 0, 10).
TEST_CASE("pose: the vertices follow their bones also with half of the weight on each (table: 4 "
          "times and both orders of the bones in the file)") {
    struct Row {
        float seconds;
        glm::vec3 onTip;
        glm::vec3 onRoot;
        glm::vec3 onBoth;
    };
    const Row rows[] = {
        {0.0f, {0.0f, 0.0f, 17.0f}, {1.0f, 0.0f, 12.0f}, {0.0f, 2.0f, 15.0f}}, // the bind pose
        {0.125f, {1.76537f, 0.0f, 16.84776f}, {2.0f, 0.0f, 12.0f}, {1.0f, 2.0f, 15.0f}},
        {0.5f, {8.0f, 0.0f, 15.0f}, {5.0f, 0.0f, 12.0f}, {4.0f, 3.0f, 15.0f}},
        {1.25f, {4.82843f, 0.0f, 17.82843f}, {3.0f, 0.0f, 12.0f}, {2.0f, 3.0f, 15.0f}},
    };
    for (const Order &order : orders()) {
        CAPTURE(order.name);
        const Model model = gltf::goodModel(
            gltf::write(std::format("t51_a2_{}.gltf", order.name), rig::textOf(order.rig)));
        for (const Row &row : rows) {
            CAPTURE(row.seconds);
            const Pose pose = clipPose(model, rig::clipOf(model, "wave"), row.seconds);
            const std::vector<glm::vec3> points =
                rig::skinnedPoints(model, bonesToModel(model, pose));
            REQUIRE(points.size() == 3U);
            CHECK_NEAR(points[0], row.onTip);
            CHECK_NEAR(points[1], row.onRoot);
            CHECK_NEAR(points[2], row.onBoth);
        }
    }
}

// Criterion R1, and the worries "a model that lies on its side" and "is mirrored". The expected
// place of each point is worked out in the axes of glTF and turned once at the end.
TEST_CASE("loadModel: a skeleton and a clip with a place and a turn and a scale on three axes are "
          "turned to Z-up (table: the rest place and a clip)") {
    const FilePlace above{{3, -2, 5}, rig::turned(40.0f, {1, 2, 3}), {1.5f, 1.5f, 1.5f}};
    const FilePlace root{{1, 2, 3}, rig::turned(70.0f, {2, -1, 1}), {1, 2, 3}};
    const FilePlace tip{{-4, 1, 2}, rig::turned(-50.0f, {0, 1, 2}), {2, 1, 0.5f}};
    const FilePlace clipRoot{{0, 6, -1}, rig::turned(110.0f, {1, 1, -2}), {3, 1, 2}};
    const FilePlace clipTip{{2, -3, 7}, rig::turned(25.0f, {-3, 1, 1}), {1, 4, 2}};
    const FilePlace toRoot{{5, 1, -2}, rig::turned(33.0f, {1, -4, 2}), {1, 0.5f, 2}};
    const FilePlace toTip{{-1, 2, 8}, rig::turned(-80.0f, {2, 2, 1}), {2, 3, 1}};

    Rig rig = rig::childFirst(rig::wave());
    // The node of the mesh has a transform of its own. The bones move the mesh, so it has no
    // effect (decision 714).
    rig.nodes = R"({"mesh":0,"skin":0,"translation":[50,60,70],"scale":[2,2,2]},)"
                R"({"name":"root",)" +
                root.members() + R"(,"children":[2]},{"name":"tip",)" + tip.members() +
                R"(},{"name":"frame",)" + above.members() + R"(,"children":[0,1]})";
    rig.roots = "3";
    REQUIRE(rig.bones == std::vector<int>{2, 1});
    rig.toBones = {toTip.matrix(), toRoot.matrix()};
    rig.tracks = clipRoot.tracks(1);
    for (const rig::Track &track : clipTip.tracks(2)) {
        rig.tracks.push_back(track);
    }

    const Model model = gltf::goodModel(gltf::write("t51_r1.gltf", rig::textOf(rig)));
    REQUIRE(model.bones.size() == 2U); // `frame` is no bone
    const std::size_t rootBone = rig::boneOf(model, "root");
    const std::size_t tipBone = rig::boneOf(model, "tip");
    CHECK(rootBone < tipBone);
    CHECK(model.bones[rootBone].parent == -1);
    CHECK(model.bones[tipBone].parent == static_cast<int>(rootBone));
    const ModelClip &clip = rig::clipOf(model, "wave");
    CHECK(clip.seconds == 0.0f); // one key

    Pose rest;
    for (std::size_t bone = 0; bone < model.bones.size(); ++bone) {
        rest.bones[bone] = model.bones[bone].rest;
    }
    struct Row {
        std::string_view name;
        Pose pose;
        glm::mat4 root;
        glm::mat4 tip;
    };
    const glm::mat4 rootAtRest = above.matrix() * root.matrix();
    const glm::mat4 rootInClip = above.matrix() * clipRoot.matrix();
    const Row rows[] = {
        {"rest", rest, rootAtRest, rootAtRest * tip.matrix()},
        {"clip", clipPose(model, clip, 0.0f), rootInClip, rootInClip * clipTip.matrix()},
        {"clip later", clipPose(model, clip, 3.0f), rootInClip, rootInClip * clipTip.matrix()},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const BoneMatrices toModel = bonesToModel(model, row.pose);
        checkMatrix(toModel.bones[rootBone], row.root);
        checkMatrix(toModel.bones[tipBone], row.tip);

        const glm::mat4 rootSkin = row.root * toRoot.matrix();
        const glm::mat4 tipSkin = row.tip * toTip.matrix();
        const std::vector<glm::vec3> points = rig::skinnedPoints(model, toModel);
        REQUIRE(points.size() == 3U);
        const auto at = [&rig](const glm::mat4 &skin, std::size_t vertex) {
            return rig::toWorld(
                rig::moved(skin, {rig.positions[vertex * 3], rig.positions[(vertex * 3) + 1],
                                  rig.positions[(vertex * 3) + 2]}));
        };
        CHECK_NEAR(points[0], at(tipSkin, 0));
        CHECK_NEAR(points[1], at(rootSkin, 1));
        CHECK_NEAR(points[2], (at(rootSkin, 2) + at(tipSkin, 2)) * 0.5f);
    }
}
