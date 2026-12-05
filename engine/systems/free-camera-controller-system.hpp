#pragma once

#include <unordered_map>

#include <glm/glm.hpp>

#include "../ecs/system.hpp"

namespace our {

    class Entity;
    class CameraComponent;

    class FreeCameraControllerSystem : public System {
        struct LookState {
            float yawDegrees = 0.0f;
            float pitchDegrees = 0.0f;
            bool initialized = false;
        };

        std::unordered_map<Entity*, LookState> lookStates;

    public:
        void onSceneLoaded(Application& app, const nlohmann::json& sceneData) override;
        void onSceneUnloaded(Application& app) override;
        void update(Application& app, World& world, float deltaTime) override;

        // Applies mouse offsets (pixels) to world yaw/pitch and writes the equivalent local
        // entity rotation. Exposed so the controller math can be tested without a GLFW window.
        static bool applyMouseDelta(Entity& entity, glm::vec2 deltaPixels, float sensitivity,
                                   float& yawDegrees, float& pitchDegrees);

        // Applies keyboard-axis movement: horizontalInput.x = strafe, .y = forward;
        // verticalInput is world up/down. Inputs are signed and normally in [-1, 1].
        static bool applyMovement(Entity& entity, glm::vec2 horizontalInput, float verticalInput,
                                  float yawDegrees, float speed, float deltaTime);

        static float effectiveMovementSpeed(float baseSpeed, float speedupFactor, bool shiftHeld);
        static bool applyScrollZoom(CameraComponent& camera, float scrollY, float sensitivity);
    };
}
