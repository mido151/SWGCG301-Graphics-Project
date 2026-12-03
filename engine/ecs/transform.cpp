#include "transform.hpp"

#include <string>

#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL   // gtx/ headers are "experimental" in GLM and need this switch
#include <glm/gtx/euler_angles.hpp>

#include "../common/errors.hpp"

namespace our {

    glm::mat4 Transform::toMat4() const {
        glm::mat4 translation = glm::translate(glm::mat4(1.0f), position);
        // yawPitchRoll(y, x, z) = rotate around Y, then X, then Z (the usual order for cameras
        // and characters: turn left/right first, then look up/down, then tilt).
        glm::mat4 rotationMatrix = glm::yawPitchRoll(rotation.y, rotation.x, rotation.z);
        glm::mat4 scaling = glm::scale(glm::mat4(1.0f), scale);
        return translation * rotationMatrix * scaling;
    }

    // Reads "key": [x, y, z] if it exists. Gives a clear error if it is not 3 numbers.
    static bool readVec3(const nlohmann::json& data, const char* key, glm::vec3& out) {
        if (!data.contains(key)) return false;
        const auto& value = data[key];
        if (!value.is_array() || value.size() != 3 || !value[0].is_number() ||
            !value[1].is_number() || !value[2].is_number()) {
            fail(std::string("\"") + key + "\" must be an array of 3 numbers, like [0, 1, 0]. Got: " + value.dump());
        }
        out = glm::vec3(value[0].get<float>(), value[1].get<float>(), value[2].get<float>());
        return true;
    }

    void Transform::deserialize(const nlohmann::json& data) {
        readVec3(data, "position", position);
        glm::vec3 degrees;
        if (readVec3(data, "rotation", degrees)) rotation = glm::radians(degrees);
        readVec3(data, "scale", scale);
    }
}
