#pragma once

#include "../ecs/system.hpp"

namespace our {

    class Entity;

    // Applies MovementComponent velocities to each owning entity's local transform.
    class MovementSystem : public System {
    public:
        void update(Application& app, World& world, float deltaTime) override;

        // Shared deterministic step, exposed for unit tests and non-interactive tools.
        static bool applyMovement(Entity& entity, float deltaTime);
    };
}
