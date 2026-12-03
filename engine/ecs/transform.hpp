#pragma once
// ---------------------------------------------------------------------------------------------
// transform.hpp  (Mohamed - task 15: the entity's local transform)
//
// Position, rotation and scale of an entity RELATIVE TO ITS PARENT (or to the world if it has
// no parent). In the scene file:
//     "position": [x, y, z],   default [0, 0, 0]
//     "rotation": [x, y, z],   in DEGREES (easier to write by hand), default [0, 0, 0]
//     "scale":    [x, y, z],   default [1, 1, 1]
// Inside C++ the rotation is stored in RADIANS, because glm works in radians.
// ---------------------------------------------------------------------------------------------

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

namespace our {

    struct Transform {
        glm::vec3 position = glm::vec3(0.0f);
        glm::vec3 rotation = glm::vec3(0.0f);   // Euler angles in radians: x = pitch, y = yaw, z = roll
        glm::vec3 scale    = glm::vec3(1.0f);

        // Builds the 4x4 matrix  M = T * R * S
        // (scale first, then rotate, then move; matrices apply right to left).
        glm::mat4 toMat4() const;

        // Reads position / rotation / scale from an entity's JSON object. Missing fields keep
        // their current values, so an entity with no "scale" keeps scale = 1.
        void deserialize(const nlohmann::json& data);
    };
}
