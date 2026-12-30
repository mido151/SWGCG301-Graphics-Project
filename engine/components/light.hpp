#pragma once
// ---------------------------------------------------------------------------------------------
// light.hpp  (Phase 3, task H1: the Light component)
//
// Marks an entity as a light. The component holds only what a light IS (type, color, how fast it
// fades, cone angles). WHERE it is and where it points come from the entity's transform, so a
// light can be the child of another entity: the lantern follows the player, and the glow of a
// crystal disappears together with the crystal.
//
//   { "type": "Light", "lightType": "spot", "color": [1, 0.8, 0.5],
//     "attenuation": [1, 0.1, 0.05], "coneAngles": [15, 30] }
//
//   directional: far away like the moon. Uses the direction only.
//   point:       shines in every direction. Uses the position and the attenuation.
//   spot:        a cone. Uses position, direction, attenuation and cone angles.
// ---------------------------------------------------------------------------------------------

#include <glm/glm.hpp>

#include "../ecs/component.hpp"

namespace our {

    // The numbers must match the #define lines in assets/shaders/lit.frag.
    enum class LightType { Directional = 0, Point = 1, Spot = 2 };

    class LightComponent : public Component {
    public:
        LightType lightType = LightType::Point;
        glm::vec3 color = {1.0f, 1.0f, 1.0f};         // may be above 1 for a strong light
        glm::vec3 attenuation = {1.0f, 0.0f, 0.0f};   // constant, linear, quadratic
        glm::vec2 coneAngles = {glm::radians(15.0f), glm::radians(30.0f)};   // inner, outer in RADIANS (degrees in JSON)

        void deserialize(const nlohmann::json& data) override;

        // From the owner entity, in world space. The direction is the entity's local -Z axis,
        // the same "forward" that the camera uses.
        glm::vec3 getWorldPosition() const;
        glm::vec3 getWorldDirection() const;
    };
}
