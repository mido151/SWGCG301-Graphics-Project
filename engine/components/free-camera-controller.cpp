#include "free-camera-controller.hpp"

#include <cmath>
#include <string>

#include "../common/errors.hpp"

namespace our {

    namespace {
        float readControllerNumber(const nlohmann::json& data, const char* field, float currentValue) {
            if (!data.contains(field)) return currentValue;
            if (!data[field].is_number()) {
                fail(std::string("Free Camera Controller field '") + field + "' must be a number. Got: " + data[field].dump());
            }

            const float value = data[field].get<float>();
            if (!std::isfinite(value)) {
                fail(std::string("Free Camera Controller field '") + field + "' must be finite.");
            }
            return value;
        }
    }

    void FreeCameraControllerComponent::deserialize(const nlohmann::json& data) {
        if (!data.is_object()) {
            fail("A Free Camera Controller component must be a JSON object. Got: " + data.dump());
        }

        const float newSpeed = readControllerNumber(data, "speed", speed);
        const float newRotationSensitivity = readControllerNumber(data, "rotationSensitivity", rotationSensitivity);
        const float newSpeedupFactor = readControllerNumber(data, "speedupFactor", speedupFactor);
        const float newFovSensitivity = readControllerNumber(data, "fovSensitivity", fovSensitivity);

        bool newWalk = walk;
        if (data.contains("walk")) {
            if (!data["walk"].is_boolean()) fail("Free Camera Controller field 'walk' must be true or false. Got: " + data["walk"].dump());
            newWalk = data["walk"].get<bool>();
        }

        if (newSpeed < 0.0f) fail("Free Camera Controller field 'speed' cannot be negative.");
        if (newRotationSensitivity < 0.0f) fail("Free Camera Controller field 'rotationSensitivity' cannot be negative.");
        if (newSpeedupFactor < 1.0f) fail("Free Camera Controller field 'speedupFactor' must be at least 1.");
        if (newFovSensitivity < 0.0f) fail("Free Camera Controller field 'fovSensitivity' cannot be negative.");

        speed = newSpeed;
        rotationSensitivity = newRotationSensitivity;
        speedupFactor = newSpeedupFactor;
        fovSensitivity = newFovSensitivity;
        walk = newWalk;
    }
}
