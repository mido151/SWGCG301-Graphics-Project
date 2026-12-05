// ---------------------------------------------------------------------------------------------
// ecs-test.cpp  (Mohamed - tests for the ECS core, tasks 14-19 and 68)
//
// A small program with no window: it builds worlds in code and from JSON and checks the results.
// Run it after changing anything in engine/ecs/. It prints PASS/FAIL per check and returns
// 0 only if every check passed.
// ---------------------------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <string>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../engine/common/errors.hpp"
#include "../engine/ecs/component-factory.hpp"
#include "../engine/ecs/world.hpp"
#include "../engine/components/movement.hpp"
#include "../engine/systems/movement-system.hpp"

using namespace our;

static int failures = 0;
static void check(bool condition, const char* what) {
    std::printf("[%s] %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition) ++failures;
}
static bool near(const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b) < 1e-4f; }

// Two tiny components only used by this test.
struct HealthComponent : Component {
    int health = 100;
    void deserialize(const nlohmann::json& data) override { health = data.value("health", health); }
};
struct TagComponent : Component {
    std::string tag;
    void deserialize(const nlohmann::json& data) override { tag = data.value("tag", tag); }
};

int main() {
    registerAllComponents();
    registerComponent<HealthComponent>("Health");
    registerComponent<TagComponent>("Tag");

    // ---- task 40: optional generic movement component and frame-rate scaled updates ----
    {
        World world;
        world.deserialize(nlohmann::json::parse(R"([
            { "name": "moving parent", "position": [1, 0, 0],
              "components": [{ "type": "Movement", "linearVelocity": [2, 0, 0], "angularVelocity": [0, 90, 0] }],
              "children": [{ "name": "child", "position": [0, 0, -1] }] },
            { "name": "stationary", "components": [{ "type": "Movement" }] }
        ])"));
        Entity* parent = world.findByName("moving parent");
        Entity* child = world.findByName("child");
        auto* movement = parent ? parent->getComponent<MovementComponent>() : nullptr;
        check(movement && movement->getOwner() == parent, "Movement component is factory registered and owned by its entity");
        check(movement && near(movement->linearVelocity, {2, 0, 0}) && near(movement->angularVelocity, {0, 90, 0}),
              "Movement velocity vectors deserialize from JSON");
        const glm::vec3 childBefore = glm::vec3(child->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1));
        check(MovementSystem::applyMovement(*parent, 0.5f), "MovementSystem applies a valid time step");
        check(near(parent->localTransform.position, {2, 0, 0}) &&
              std::abs(parent->localTransform.rotation.y - glm::radians(45.0f)) < 1e-4f,
              "linear and angular velocities are scaled by delta time");
        const glm::vec3 childAfter = glm::vec3(child->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1));
        check(glm::length(childAfter - childBefore) > 0.1f, "moving a parent changes its child's world transform");
        const glm::vec3 savedPosition = parent->localTransform.position;
        check(!MovementSystem::applyMovement(*parent, 0.0f) &&
              !MovementSystem::applyMovement(*parent, -1.0f) &&
              parent->localTransform.position == savedPosition,
              "zero or negative delta time is ignored safely");
        Entity* stationary = world.findByName("stationary");
        check(stationary && stationary->getComponent<MovementComponent>() &&
              MovementSystem::applyMovement(*stationary, 0.25f) &&
              stationary->localTransform.position == glm::vec3(0.0f),
              "omitted velocity fields default to no movement");

        MovementComponent invalidMovement;
        bool rejected = false;
        try {
            invalidMovement.deserialize(nlohmann::json::parse(R"({"linearVelocity":[1, 2]})"));
        } catch (const EngineError&) {
            rejected = true;
        }
        check(rejected, "malformed Movement velocity arrays are rejected");
    }

    // ---- task 15 / 16: entities and components ----
    {
        World world;
        Entity* player = world.add();
        player->name = "player";
        auto* health = player->addComponent<HealthComponent>();
        check(health->getOwner() == player, "addComponent sets the owner");
        check(player->getComponent<HealthComponent>() == health, "getComponent finds the component");
        check(player->getComponent<TagComponent>() == nullptr, "getComponent returns nullptr when missing");
        check(player->getComponent<Component>() == health, "getComponent<Component> finds any component");
        check(player->removeComponent<HealthComponent>() && player->getComponents().empty(), "removeComponent deletes it");
        check(player->getWorld() == &world, "entity knows its world");
    }

    // ---- task 16: local-to-world matrix through a parent chain ----
    {
        World world;
        Entity* parent = world.add();
        parent->localTransform.position = {10, 0, 0};
        parent->localTransform.rotation = {0, glm::radians(90.0f), 0};   // turn 90 degrees left
        parent->localTransform.scale = {2, 2, 2};

        Entity* child = world.add();
        child->parent = parent;
        child->localTransform.position = {1, 0, 0};

        // The child's origin: scaled by 2 -> (2,0,0), rotated 90 deg around Y -> (0,0,-2), moved -> (10,0,-2)
        glm::vec3 childOrigin = glm::vec3(child->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1));
        check(near(childOrigin, {10, 0, -2}), "child follows parent position, rotation and scale");

        parent->localTransform.position = {0, 5, 0};
        childOrigin = glm::vec3(child->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1));
        check(near(childOrigin, {0, 5, -2}), "moving the parent moves the child");
    }

    // ---- task 17: lookup ----
    {
        World world;
        Entity* a = world.add(); a->name = "a";
        Entity* b = world.add(); b->name = "b"; b->parent = a;
        check(world.findByName("b") == b && world.findByName("zzz") == nullptr, "findByName");
        check(world.getChildren(a).size() == 1 && world.getChildren(a)[0] == b, "getChildren");
    }

    // ---- task 19: deferred deletion (children are deleted with their parent) ----
    {
        World world;
        Entity* root = world.add();       root->name = "root";
        Entity* child = world.add();      child->name = "child";      child->parent = root;
        Entity* grandchild = world.add(); grandchild->name = "grand"; grandchild->parent = child;
        Entity* other = world.add();      other->name = "other";

        // Mark during a loop over the entities: must be safe.
        for (const auto& e : world.getEntities()) {
            if (e->name == "root") world.markForRemoval(e.get());
        }
        world.markForRemoval(root);   // marking twice is fine
        check(world.getEntities().size() == 4, "marking does not delete immediately");
        check(world.isMarkedForRemoval(root), "isMarkedForRemoval");

        world.deleteMarkedEntities();
        check(world.getEntities().size() == 1 && world.contains(other), "root, child and grandchild deleted; other kept");
        check(!world.contains(child) && !world.contains(grandchild), "descendants removed");
        world.deleteMarkedEntities();   // nothing marked: does nothing
        check(world.getEntities().size() == 1, "deleting with nothing marked is a no-op");
    }

    // ---- task 18 + 68: factory and the scene graph from JSON ----
    {
        nlohmann::json scene = nlohmann::json::parse(R"([
            { "name": "island", "position": [0, 0, 0], "scale": [2, 2, 2],
              "components": [ { "type": "Tag", "tag": "ground" } ],
              "children": [
                  { "name": "crystal", "position": [1, 0, 0], "rotation": [0, 90, 0],
                    "components": [ { "type": "Health", "health": 5 }, { "type": "Tag", "tag": "pickup" } ] }
              ] },
            { "name": "camera", "position": [0, 2, 8] }
        ])");
        World world;
        world.deserialize(scene);
        Entity* island = world.findByName("island");
        Entity* crystal = world.findByName("crystal");
        check(world.getEntities().size() == 3, "3 entities loaded from JSON");
        check(crystal && crystal->parent == island, "children get the right parent");
        check(world.findByName("camera")->parent == nullptr, "top-level entity has no parent");
        check(crystal->getComponent<HealthComponent>()->health == 5, "component fields deserialized");
        check(crystal->getComponent<TagComponent>()->tag == "pickup", "second component deserialized");
        check(std::abs(crystal->localTransform.rotation.y - glm::radians(90.0f)) < 1e-5f, "rotation read in degrees, stored in radians");
        glm::vec3 p = glm::vec3(crystal->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1));
        check(near(p, {2, 0, 0}), "JSON child position includes the parent's scale");
    }

    // ---- clear error messages ----
    {
        World world;
        bool threw = false;
        try { world.deserialize(nlohmann::json::parse(R"([ { "name": "x", "components": [ { "type": "Helth" } ] } ])")); }
        catch (const EngineError& e) { threw = std::string(e.what()).find("Helth") != std::string::npos; }
        check(threw, "unknown component type gives a clear error");

        threw = false;
        try { world.deserialize(nlohmann::json::parse(R"([ { "name": "y", "position": [1, 2] } ])")); }
        catch (const EngineError&) { threw = true; }
        check(threw, "bad position (2 numbers) gives a clear error");

        threw = false;
        try { world.deserialize(nlohmann::json::parse(R"([ { "components": [ { "health": 3 } ] } ])")); }
        catch (const EngineError&) { threw = true; }
        check(threw, "component without \"type\" gives a clear error");
    }

    std::printf("\n%s (%d failed)\n", failures == 0 ? "ALL ECS TESTS PASSED" : "SOME ECS TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
