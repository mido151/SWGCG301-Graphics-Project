#pragma once

#include "../ecs/component.hpp"

namespace our {

    // Configuration consumed by FreeCameraControllerSystem. Input handling and transform updates
    // stay in the system so this component remains the controller's scene-configurable data.
    class FreeCameraControllerComponent : public Component {
    public:
        float speed = 5.0f;
        float rotationSensitivity = 0.01f;
        float speedupFactor = 3.0f;
        float fovSensitivity = 1.0f;

        void deserialize(const nlohmann::json& data) override;
    };
}
