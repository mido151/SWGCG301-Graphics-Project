#pragma once
// collectible.hpp  (Phase 3, task M2: the Collectible component)
//
// Marks an entity that the player can collect by touching it. The entity also needs a Collider
// with "trigger": true, because that shape is what the player touches.
//
//   { "type": "Collectible", "points": 1 }

#include "../ecs/component.hpp"

namespace our {

    class CollectibleComponent : public Component {
    public:
        int points = 1;

        void deserialize(const nlohmann::json& data) override;
    };
}
