#include "light.hpp"

#include <cmath>
#include <string>

#include "../common/errors.hpp"
#include "../ecs/entity.hpp"

namespace our {

    // Reads `count` finite numbers that are not negative.
    static void readNumbers(const nlohmann::json& data, const char* field, float* out, int count) {
        const auto& value = data[field];
        const std::string message = std::string("Light field '") + field + "' must be an array of " +
                                    std::to_string(count) + " numbers that are not negative. Got: " + value.dump();
        if (!value.is_array() || value.size() != size_t(count)) fail(message);
        for (int i = 0; i < count; ++i) {
            if (!value[i].is_number()) fail(message);
            out[i] = value[i].get<float>();
            if (!std::isfinite(out[i]) || out[i] < 0.0f) fail(message);
        }
    }

    void LightComponent::deserialize(const nlohmann::json& data) {
        const auto& typeField = requireField(data, "lightType", "a Light component");
        const std::string type = typeField.is_string() ? typeField.get<std::string>() : typeField.dump();
        if (type == "directional")  lightType = LightType::Directional;
        else if (type == "point")   lightType = LightType::Point;
        else if (type == "spot")    lightType = LightType::Spot;
        else failUnknownType("light type", type, {"directional", "point", "spot"});

        if (data.contains("color")) readNumbers(data, "color", &color.x, 3);
        if (data.contains("attenuation")) {
            readNumbers(data, "attenuation", &attenuation.x, 3);
            // The shader divides by constant + linear * d + quadratic * d * d.
            if (attenuation.x + attenuation.y + attenuation.z <= 0.0f)
                fail("Light field 'attenuation' cannot be all zeros (the shader divides by it).");
        }
        if (data.contains("coneAngles")) {
            glm::vec2 degrees;
            readNumbers(data, "coneAngles", &degrees.x, 2);
            // inner < outer, because smoothstep in the shader is undefined when both are equal.
            if (degrees.x >= degrees.y || degrees.y > 90.0f)
                fail("Light field 'coneAngles' must be [inner, outer] in degrees with inner < outer <= 90. Got: " +
                     data["coneAngles"].dump());
            coneAngles = glm::radians(degrees);
        }
    }

    glm::vec3 LightComponent::getWorldPosition() const {
        return glm::vec3(getOwner()->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1));   // w = 1: a point
    }

    glm::vec3 LightComponent::getWorldDirection() const {
        return glm::normalize(glm::vec3(getOwner()->getLocalToWorldMatrix() * glm::vec4(0, 0, -1, 0)));   // w = 0: a direction
    }
}
