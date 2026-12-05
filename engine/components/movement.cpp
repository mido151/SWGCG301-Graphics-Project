#include "movement.hpp"

#include <cmath>
#include <string>

#include "../common/errors.hpp"

namespace our {

    namespace {
        glm::vec3 readVelocity(const nlohmann::json& data, const char* field, glm::vec3 current) {
            if (!data.contains(field)) return current;
            const auto& value = data[field];
            if (!value.is_array() || value.size() != 3) {
                fail(std::string("Movement field '") + field + "' must be an array of three finite numbers.");
            }

            glm::vec3 velocity;
            for (int i = 0; i < 3; ++i) {
                if (!value[i].is_number()) {
                    fail(std::string("Movement field '") + field + "' must be an array of three finite numbers.");
                }
                velocity[i] = value[i].get<float>();
                if (!std::isfinite(velocity[i])) {
                    fail(std::string("Movement field '") + field + "' must contain only finite numbers.");
                }
            }
            return velocity;
        }
    }

    void MovementComponent::deserialize(const nlohmann::json& data) {
        if (!data.is_object()) fail("A Movement component must be a JSON object.");
        const glm::vec3 newLinear = readVelocity(data, "linearVelocity", linearVelocity);
        const glm::vec3 newAngular = readVelocity(data, "angularVelocity", angularVelocity);
        linearVelocity = newLinear;
        angularVelocity = newAngular;
    }
}
