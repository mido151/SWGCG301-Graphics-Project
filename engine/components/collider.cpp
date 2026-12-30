#include "collider.hpp"

#include <cmath>
#include <string>

#include "../common/errors.hpp"

namespace our {

    static glm::vec3 readVec3(const nlohmann::json& data, const char* field) {
        const auto& value = data[field];
        const std::string message = std::string("Collider field '") + field + "' must be an array of 3 numbers. Got: " + value.dump();
        if (!value.is_array() || value.size() != 3) fail(message);
        glm::vec3 result;
        for (int i = 0; i < 3; ++i) {
            if (!value[i].is_number()) fail(message);
            result[i] = value[i].get<float>();
            if (!std::isfinite(result[i])) fail(message);
        }
        return result;
    }

    void ColliderComponent::deserialize(const nlohmann::json& data) {
        const auto& shapeField = requireField(data, "shape", "a Collider component");
        const std::string name = shapeField.is_string() ? shapeField.get<std::string>() : shapeField.dump();
        if (name == "sphere") {
            shape = ColliderShape::Sphere;
            const auto& r = requireField(data, "radius", "a sphere Collider");
            if (!r.is_number() || !std::isfinite(r.get<float>()) || r.get<float>() <= 0.0f)
                fail("Collider field 'radius' must be a number above 0. Got: " + r.dump());
            radius = r.get<float>();
        } else if (name == "box") {
            shape = ColliderShape::Box;
            requireField(data, "halfSize", "a box Collider");
            halfSize = readVec3(data, "halfSize");
            if (halfSize.x <= 0.0f || halfSize.y <= 0.0f || halfSize.z <= 0.0f)
                fail("Collider field 'halfSize' must be above 0 on every axis. Got: " + data["halfSize"].dump());
        } else {
            failUnknownType("collider shape", name, {"box", "sphere"});
        }
        if (data.contains("offset")) offset = readVec3(data, "offset");
        if (data.contains("trigger")) {
            if (!data["trigger"].is_boolean()) fail("Collider field 'trigger' must be true or false. Got: " + data["trigger"].dump());
            trigger = data["trigger"].get<bool>();
        }
    }
}
