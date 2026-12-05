#pragma once

#include <glm/glm.hpp>

#include "../ecs/component.hpp"

namespace our {

    // Generic local-space linear and angular velocities for an entity.
    // Angular velocity is authored in degrees per second in scene JSON.
    class MovementComponent : public Component {
    public:
        glm::vec3 linearVelocity = glm::vec3(0.0f);
        glm::vec3 angularVelocity = glm::vec3(0.0f);

        void deserialize(const nlohmann::json& data) override;
    };
}
