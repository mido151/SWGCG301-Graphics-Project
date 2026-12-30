#include "collision-system.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "../app/application.hpp"
#include "../common/errors.hpp"
#include "../components/free-camera-controller.hpp"
#include "../ecs/entity.hpp"
#include "../ecs/world.hpp"

namespace our {

    WorldShape getWorldShape(const Entity& entity) {
        const auto* collider = entity.getComponent<ColliderComponent>();
        const glm::mat4 matrix = entity.getLocalToWorldMatrix();
        // The length of each axis of the matrix is the scale along that axis.
        const glm::vec3 scale(glm::length(glm::vec3(matrix[0])), glm::length(glm::vec3(matrix[1])),
                              glm::length(glm::vec3(matrix[2])));

        WorldShape result;
        result.shape = collider->shape;
        result.center = glm::vec3(matrix[3]) + collider->offset * scale;
        result.radius = collider->radius * std::max({scale.x, scale.y, scale.z});   // a sphere cannot stretch
        result.halfSize = collider->halfSize * scale;
        return result;
    }

    // The point of the box that is nearest to p (p itself if p is inside).
    static glm::vec3 closestPointInBox(const glm::vec3& p, const WorldShape& box) {
        return glm::clamp(p, box.center - box.halfSize, box.center + box.halfSize);
    }

    bool overlaps(const WorldShape& a, const WorldShape& b) {
        if (a.shape == ColliderShape::Box && b.shape == ColliderShape::Box) {
            const glm::vec3 distance = glm::abs(a.center - b.center);
            const glm::vec3 reach = a.halfSize + b.halfSize;
            return distance.x < reach.x && distance.y < reach.y && distance.z < reach.z;
        }
        if (a.shape == ColliderShape::Box) return overlaps(b, a);   // now a is a sphere

        const glm::vec3 nearest = b.shape == ColliderShape::Sphere ? b.center : closestPointInBox(a.center, b);
        const float reach = a.radius + (b.shape == ColliderShape::Sphere ? b.radius : 0.0f);
        const glm::vec3 difference = a.center - nearest;
        return glm::dot(difference, difference) < reach * reach;   // compare squares: no square root needed
    }

    bool overlaps(const Entity& a, const Entity& b) {
        if (!a.getComponent<ColliderComponent>() || !b.getComponent<ColliderComponent>()) return false;
        return overlaps(getWorldShape(a), getWorldShape(b));
    }

    glm::vec3 pushOut(const WorldShape& sphere, const WorldShape& solid, bool keepHeight) {
        if (!overlaps(sphere, solid)) return glm::vec3(0.0f);

        const bool box = solid.shape == ColliderShape::Box;
        const glm::vec3 nearest = box ? closestPointInBox(sphere.center, solid) : solid.center;
        float reach = sphere.radius + (box ? 0.0f : solid.radius);
        glm::vec3 away = sphere.center - nearest;

        if (keepHeight) {
            // The height difference stays as it is, so (Pythagoras) this is the distance that is
            // needed on the ground:  ground^2 + height^2 = reach^2
            reach = std::sqrt(std::max(reach * reach - away.y * away.y, 0.0f));
            away.y = 0.0f;
        }

        const float distance = glm::length(away);
        if (distance > 1e-5f) return away / distance * (reach - distance);

        // No direction: the center is exactly on the other center, or inside the box.
        if (!box) return glm::vec3(reach, 0.0f, 0.0f);   // any direction is equally good

        // Inside a box: leave through the nearest face.
        glm::vec3 best(0.0f);
        float bestLength = std::numeric_limits<float>::max();
        for (int axis = 0; axis < 3; ++axis) {
            if (axis == 1 && keepHeight) continue;
            const float fromCenter = sphere.center[axis] - solid.center[axis];
            const float length = solid.halfSize[axis] - std::abs(fromCenter) + reach;
            if (length < bestLength) {
                bestLength = length;
                best = glm::vec3(0.0f);
                best[axis] = fromCenter < 0.0f ? -length : length;
            }
        }
        return best;
    }

    Entity* findPlayer(const World& world) {
        for (const auto& entity : world.getEntities())
            if (entity->getComponent<FreeCameraControllerComponent>() && entity->getComponent<ColliderComponent>())
                return entity.get();
        return nullptr;
    }

    void CollisionSystem::onSceneLoaded(Application& app, const nlohmann::json& sceneData) {
        (void)sceneData;
        const Entity* player = findPlayer(app.getWorld());
        if (player && player->getComponent<ColliderComponent>()->shape != ColliderShape::Sphere)
            fail("The Collider of the player ('" + player->name + "') must be a sphere.");
    }

    void CollisionSystem::update(Application& app, World& world, float deltaTime) {
        (void)app; (void)deltaTime;
        resolve(world);
    }

    void CollisionSystem::resolve(World& world) {
        Entity* player = findPlayer(world);
        if (!player) return;
        const bool walk = player->getComponent<FreeCameraControllerComponent>()->walk;

        // Being pushed out of one rock can push the player into the next one, so repeat a few
        // times and stop as soon as nothing overlaps.
        for (int pass = 0; pass < 4; ++pass) {
            bool moved = false;
            for (const auto& other : world.getEntities()) {
                const auto* collider = other->getComponent<ColliderComponent>();
                if (!collider || collider->trigger || other.get() == player || world.isMarkedForRemoval(other.get())) continue;

                glm::vec3 push = pushOut(getWorldShape(*player), getWorldShape(*other), walk);
                if (push == glm::vec3(0.0f)) continue;
                // The push is in world space, but the position is relative to the parent.
                if (player->parent)
                    push = glm::vec3(glm::inverse(player->parent->getLocalToWorldMatrix()) * glm::vec4(push, 0.0f));
                player->localTransform.position += push;
                moved = true;
            }
            if (!moved) break;
        }
    }
}
