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
        // Phase 3 (H2): true = a walking player. Q and E do nothing, so the height never changes,
        // and the mouse is locked to the window when the scene starts (F1 frees it).
        bool walk = false;

        void deserialize(const nlohmann::json& data) override;
    };
}
