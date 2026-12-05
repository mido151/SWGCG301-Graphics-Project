#include "movement-system.hpp"

#include <cmath>

#include "../components/movement.hpp"
#include "../ecs/entity.hpp"
#include "../ecs/world.hpp"

namespace our {

    namespace {
        bool finiteVector(const glm::vec3& value) {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        }
    }

    void MovementSystem::update(Application& app, World& world, float deltaTime) {
        (void)app;
        if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return;

        for (const auto& entity : world.getEntities()) {
            if (entity->getComponent<MovementComponent>()) applyMovement(*entity, deltaTime);
        }
    }

    bool MovementSystem::applyMovement(Entity& entity, float deltaTime) {
        const auto* movement = entity.getComponent<MovementComponent>();
        if (!movement || !std::isfinite(deltaTime) || deltaTime <= 0.0f ||
            !finiteVector(movement->linearVelocity) || !finiteVector(movement->angularVelocity)) return false;

        // Velocities are local-space rates; parent transforms then carry this entity through the hierarchy.
        entity.localTransform.position += movement->linearVelocity * deltaTime;
        // Integrate degrees/second as radians because Transform stores Euler angles in radians.
        entity.localTransform.rotation += glm::radians(movement->angularVelocity) * deltaTime;
        return true;
    }
}
