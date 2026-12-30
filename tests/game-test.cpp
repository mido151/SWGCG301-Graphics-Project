// ---------------------------------------------------------------------------------------------
// game-test.cpp  (Phase 3: tests for the Light component, collision and the game rules)
//
//   H1 / H5: a Light is read from JSON; position and direction come from the entity
//   H3 / H5: sphere and box overlaps, pushing the player out, sliding, triggers
//   M2 / M3: collecting crystals, score, win, lose, the vignette near the end
//
// Needs no window. Prints PASS/FAIL per check, returns 0 only if all pass.
// ---------------------------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <string>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../engine/common/errors.hpp"
#include "../engine/components/collider.hpp"
#include "../engine/components/free-camera-controller.hpp"
#include "../engine/components/light.hpp"
#include "../engine/ecs/component-factory.hpp"
#include "../engine/ecs/world.hpp"
#include "../engine/systems/collision-system.hpp"
#include "../engine/systems/game-system.hpp"

using namespace our;
using json = nlohmann::json;

static int failures = 0;
static void check(bool condition, const std::string& what) {
    std::printf("[%s] %s\n", condition ? "PASS" : "FAIL", what.c_str());
    if (!condition) ++failures;
}
static bool near(glm::vec3 a, glm::vec3 b, float e = 1e-3f) { return glm::length(a - b) < e; }
static bool near(float a, float b, float e = 1e-3f) { return std::abs(a - b) < e; }

template<typename F>
static bool throwsWith(F code, const std::string& expected) {
    try { code(); } catch (const EngineError& e) { return std::string(e.what()).find(expected) != std::string::npos; }
    return false;
}

static WorldShape sphere(glm::vec3 c, float r) { WorldShape s; s.center = c; s.radius = r; return s; }
static WorldShape box(glm::vec3 c, glm::vec3 h) { WorldShape s; s.shape = ColliderShape::Box; s.center = c; s.halfSize = h; return s; }

static void testLight() {
    std::printf("\n---- H1: Light component ----\n");
    World world;
    world.deserialize(json::parse(R"([
        { "name": "holder", "position": [10, 0, 0], "rotation": [0, 90, 0], "scale": [2, 2, 2], "children": [
            { "name": "lamp", "position": [0, 1, 0], "components": [
                { "type": "Light", "lightType": "spot", "color": [1, 0.5, 2], "attenuation": [1, 0.1, 0.05], "coneAngles": [15, 30] } ] } ] } ])"));
    auto* light = world.findByName("lamp")->getComponent<LightComponent>();
    check(light->lightType == LightType::Spot && near(light->color, {1, 0.5f, 2}) && near(light->attenuation, {1, 0.1f, 0.05f}),
          "type, color and attenuation are read from JSON");
    check(near(light->coneAngles.x, glm::radians(15.0f)) && near(light->coneAngles.y, glm::radians(30.0f)), "cone angles become radians");
    check(near(light->getWorldPosition(), {10, 2, 0}), "position comes from the entity and its parent");
    check(near(light->getWorldDirection(), {-1, 0, 0}), "direction is local -Z turned by the parent, with length 1");

    LightComponent l;
    check(throwsWith([&] { l.deserialize({{"lightType", "laser"}}); }, "Unknown light type 'laser'"), "unknown light type: clear error");
    check(throwsWith([&] { l.deserialize({{"lightType", "point"}, {"attenuation", {0, 0, 0}}}); }, "all zeros"), "attenuation of zeros is refused");
    check(throwsWith([&] { l.deserialize({{"lightType", "spot"}, {"coneAngles", {30, 15}}}); }, "inner < outer"), "inner cone bigger than outer is refused");
}

static void testShapes() {
    std::printf("\n---- H3: overlaps and push out ----\n");
    check(overlaps(sphere({0, 0, 0}, 1), sphere({1.5f, 0, 0}, 1)) && !overlaps(sphere({0, 0, 0}, 1), sphere({2.5f, 0, 0}, 1)), "sphere - sphere");
    WorldShape b = box({0, 0, 0}, {1, 1, 1});
    check(overlaps(sphere({1.4f, 0, 0}, 0.5f), b) && !overlaps(sphere({1.6f, 0, 0}, 0.5f), b), "sphere - box, from the side");
    check(!overlaps(sphere({1.4f, 1.4f, 0}, 0.5f), b), "sphere - box, near an edge but not touching");
    check(overlaps(b, sphere({1.4f, 0, 0}, 0.5f)), "box - sphere gives the same answer");
    check(overlaps(b, box({1.9f, 0, 0}, {1, 1, 1})) && !overlaps(b, box({2.1f, 0, 0}, {1, 1, 1})), "box - box");

    check(near(pushOut(sphere({1.5f, 0, 0}, 1), sphere({0, 0, 0}, 1), false), {0.5f, 0, 0}), "sphere is pushed away along the line between the centers");
    check(near(pushOut(sphere({5, 0, 0}, 1), sphere({0, 0, 0}, 1), false), {0, 0, 0}), "no overlap, no push");
    glm::vec3 push = pushOut(sphere({0.5f, 1.0f, 0}, 1), sphere({0, 0, 0}, 1), true);
    check(push.y == 0.0f && near(glm::length(glm::vec3(0.5f, 1.0f, 0) + push), 2.0f), "keepHeight: moves only on the ground, exactly far enough");
    check(near(pushOut(sphere({0.8f, 0, 0.1f}, 0.5f), b, true), {0.7f, 0, 0}), "center inside a box: leaves through the nearest face");
    push = pushOut(sphere({0, 0, 0}, 1), sphere({0, 0, 0}, 1), true);
    check(near(glm::length(push), 2.0f), "same center: still pushed out, no NaN");
}

static const char* PLAYER = R"({ "name": "player", "position": [0, 1.7, 0], "components": [
    { "type": "Camera" }, { "type": "Free Camera Controller", "walk": true },
    { "type": "Collider", "shape": "sphere", "radius": 0.5, "offset": [0, -1, 0] } ] })";

static void testCollision() {
    std::printf("\n---- H2, H3: walking player and sliding ----\n");
    World world;
    world.deserialize(json::array({json::parse(PLAYER), json::parse(R"({ "name": "wall", "position": [3, 1, 0], "components": [
        { "type": "Collider", "shape": "box", "halfSize": [1, 1, 10] } ] })"), json::parse(R"({ "name": "crystal", "position": [0, 0.5, -3], "components": [
        { "type": "Collider", "shape": "sphere", "radius": 0.5, "trigger": true } ] })")}));
    Entity* player = world.findByName("player");
    check(player->getComponent<FreeCameraControllerComponent>()->walk, "\"walk\": true is read from JSON");
    check(findPlayer(world) == player, "the player is the entity with a controller and a collider");

    player->localTransform.rotation.x = glm::radians(-80.0f);
    check(near(getWorldShape(*player).center, {0, 0.7f, 0}), "the player's collider does not move when they look down");

    // Walk diagonally into the wall for 1 second.
    for (int i = 0; i < 60; ++i) {
        player->localTransform.position += glm::vec3(5.0f, 0.0f, 3.0f) / 60.0f;
        CollisionSystem::resolve(world);
    }
    glm::vec3 p = player->localTransform.position;
    check(near(p.x, 1.5f), "the player stops at the wall");
    check(near(p.z, 3.0f), "and slides along it");
    check(p.y == 1.7f, "the height does not change");

    player->localTransform.position = {0, 1.7f, -3};
    CollisionSystem::resolve(world);
    check(near(player->localTransform.position, {0, 1.7f, -3}), "a trigger does not push the player");
    check(overlaps(*player, *world.findByName("crystal")), "but overlaps() reports the touch");

    // Between two rocks that both touch the player.
    World gap;
    gap.deserialize(json::array({json::parse(PLAYER), json::parse(R"({ "position": [0.9, 0.7, 0], "scale": [2, 1, 1], "components": [ { "type": "Collider", "shape": "sphere", "radius": 0.5 } ] })"),
        json::parse(R"({ "position": [-0.3, 0.7, 1.2], "components": [ { "type": "Collider", "shape": "sphere", "radius": 1 } ] })")}));
    CollisionSystem::resolve(gap);
    bool free = true;
    Entity* gapPlayer = gap.findByName("player");
    for (const auto& e : gap.getEntities())
        if (e.get() != gapPlayer && glm::length(pushOut(getWorldShape(*gapPlayer), getWorldShape(*e), true)) > 0.05f) free = false;
    check(free, "pushed out of two rocks at once (the scale of the entity is used)");

    ColliderComponent c;
    check(throwsWith([&] { c.deserialize({{"shape", "cone"}}); }, "Unknown collider shape 'cone'"), "unknown shape: clear error");
    check(throwsWith([&] { c.deserialize({{"shape", "sphere"}, {"radius", -1}}); }, "above 0"), "negative radius is refused");
}

static json level(float time) {
    json scene;
    scene["game"] = {{"timeLimit", time}, {"warningTime", 10}, {"winScene", "win.json"}, {"loseScene", "lose.json"}};
    auto crystal = [](const char* name, float x, int points) {
        return json{{"name", name}, {"position", {x, 0, 0}},
                    {"components", {{{"type", "Collider"}, {"shape", "sphere"}, {"radius", 0.5}, {"offset", {0, 0.5, 0}}, {"trigger", true}},
                                    {{"type", "Collectible"}, {"points", points}}}},
                    {"children", {{{"name", std::string(name) + " glow"}, {"components", {{{"type", "Light"}, {"lightType", "point"}}}}}}}};
    };
    scene["world"] = json::array({json::parse(PLAYER), crystal("a", 5, 1), crystal("b", 10, 3)});
    return scene;
}

static void testGame() {
    std::printf("\n---- M2, M3: game rules ----\n");
    json scene = level(20);
    World world;
    world.deserialize(scene["world"]);
    GameSystem game;
    game.start(world, scene);
    check(game.getStatus() == GameStatus::Playing && game.getTotal() == 2, "the level starts and counts 2 crystals");
    check(game.step(world, 1.0f) == GameStatus::Playing && game.getCollected() == 0 && near(game.getTimeLeft(), 19), "time runs, nothing collected yet");

    Entity* player = world.findByName("player");
    player->localTransform.position.x = 5;
    game.step(world, 1.0f);
    check(game.getCollected() == 1 && game.getScore() == 1, "touching a crystal collects it");
    game.step(world, 0.0f);
    check(game.getCollected() == 1, "the same crystal is not counted twice before it is deleted");
    world.deleteMarkedEntities();
    check(!world.findByName("a") && !world.findByName("a glow"), "the crystal and its glow are gone after the frame");

    check(near(game.vignetteStrength(0.4f), 0.4f), "no extra darkness while there is enough time");
    game.step(world, 13.0f);   // 5 s left of a 10 s warning
    check(near(game.vignetteStrength(0.4f), 0.7f), "half of the warning time left: halfway to full darkness");

    player->localTransform.position.x = 10;
    check(game.step(world, 100.0f) == GameStatus::Won && game.getScore() == 4, "the last crystal wins, even at the last moment");
    check(game.step(world, 1.0f) == GameStatus::Won, "nothing changes after winning");

    World second;
    second.deserialize(scene["world"]);
    game.start(second, scene);
    check(game.getStatus() == GameStatus::Playing && game.getCollected() == 0 && near(game.getTimeLeft(), 20), "playing again starts from zero");
    check(game.step(second, 21.0f) == GameStatus::Lost && near(game.vignetteStrength(0.4f), 1.0f), "time at zero loses, with full darkness");

    game.start(second, json::object());
    check(game.getStatus() == GameStatus::NoLevel && game.step(second, 1.0f) == GameStatus::NoLevel, "a scene without \"game\" has no rules");
    World empty;
    check(throwsWith([&] { game.start(empty, scene); }, "cannot be won"), "a level without crystals: clear error");
}

int main() {
    registerAllComponents();
    try {
        testLight();
        testShapes();
        testCollision();
        testGame();
    } catch (const std::exception& e) {
        std::printf("[FAIL] unexpected error: %s\n", e.what());
        ++failures;
    }
    std::printf("\n%s (%d failed)\n", failures == 0 ? "ALL GAME TESTS PASSED" : "SOME GAME TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
