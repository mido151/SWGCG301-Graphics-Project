#include "collectible.hpp"

#include "../common/errors.hpp"

namespace our {

    void CollectibleComponent::deserialize(const nlohmann::json& data) {
        if (!data.contains("points")) return;
        if (!data["points"].is_number_integer() || data["points"].get<int>() < 0)
            fail("Collectible field 'points' must be a whole number, 0 or more. Got: " + data["points"].dump());
        points = data["points"].get<int>();
    }
}
