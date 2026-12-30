#pragma once
// ---------------------------------------------------------------------------------------------
// collision-system.hpp  (Phase 3, task H3: collision detection and response)
//
// Runs AFTER the camera and movement systems. They move the player first, maybe into a rock.
// Then this system finds every overlap and pushes the player out by the shortest way.
//
// Only the part of the move that goes INTO the rock is undone. The part along its surface stays,
// so the player slides around obstacles instead of getting stuck.
//
// The player is the entity that has both a Free Camera Controller and a (sphere) Collider.
// ---------------------------------------------------------------------------------------------

#include <glm/glm.hpp>

#include "../components/collider.hpp"
#include "../ecs/system.hpp"

namespace our {

    class Entity;

    // A collider placed in the world: position and scale of the entity are already applied.
    struct WorldShape {
        ColliderShape shape = ColliderShape::Sphere;
        glm::vec3 center = {0, 0, 0};
        float radius = 0.0f;               // sphere
        glm::vec3 halfSize = {0, 0, 0};    // box
    };

    // The entity must have a ColliderComponent.
    WorldShape getWorldShape(const Entity& entity);

    // True if the two shapes touch.
    bool overlaps(const WorldShape& a, const WorldShape& b);
    // The same for two entities. False if one of them has no collider. Used for collecting crystals.
    bool overlaps(const Entity& a, const Entity& b);

    // How far a sphere must move so that it no longer overlaps `solid`. (0, 0, 0) = no overlap.
    // keepHeight = true moves it only on x and z (a walking player must not climb over rocks).
    glm::vec3 pushOut(const WorldShape& sphere, const WorldShape& solid, bool keepHeight);

    class CollisionSystem : public System {
    public:
        void onSceneLoaded(Application& app, const nlohmann::json& sceneData) override;
        void update(Application& app, World& world, float deltaTime) override;

        // One collision step, without a window (used by the tests).
        static void resolve(World& world);
    };

    // The entity with a Free Camera Controller and a Collider, or nullptr.
    Entity* findPlayer(const World& world);
}
