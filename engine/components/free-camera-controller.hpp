#pragma once

#include "../ecs/component.hpp"

namespace our {

    // Configuration for the later free-camera input system. This component deliberately does
    // not read input or modify its owner's transform; those controls are implemented separately.
    class FreeCameraControllerComponent : public Component {
    public:
        float speed = 5.0f;
        float rotationSensitivity = 0.01f;
        float speedupFactor = 3.0f;
        float fovSensitivity = 1.0f;

        void deserialize(const nlohmann::json& data) override;
    };
}
