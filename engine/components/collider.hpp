#pragma once
// ---------------------------------------------------------------------------------------------
// collider.hpp  (Phase 3, task H3: the Collider component)
//
// The simple shape used for collision instead of the real mesh. Testing two spheres is one
// distance check; testing two meshes would be thousands of triangle checks.
//
//   { "type": "Collider", "shape": "sphere", "radius": 0.8, "offset": [0, 0.5, 0], "trigger": false }
//   { "type": "Collider", "shape": "box", "halfSize": [1, 1, 1] }
//
//   trigger: true  -> does NOT block the player, it only reports a touch (crystals use this).
//   offset:        -> moves the shape away from the entity's origin, along the WORLD axes.
//
// Sizes and offset are multiplied by the entity's scale. Boxes always stay parallel to the world
// axes, and the offset does not turn with the entity. So when the player looks up or down, their
// collider stays at their body.
// ---------------------------------------------------------------------------------------------

#include <glm/glm.hpp>

#include "../ecs/component.hpp"

namespace our {

    enum class ColliderShape { Sphere, Box };

    class ColliderComponent : public Component {
    public:
        ColliderShape shape = ColliderShape::Sphere;
        float radius = 0.5f;                      // sphere only
        glm::vec3 halfSize = {0.5f, 0.5f, 0.5f};  // box only: from the center to each face
        glm::vec3 offset = {0.0f, 0.0f, 0.0f};
        bool trigger = false;

        void deserialize(const nlohmann::json& data) override;
    };
}
