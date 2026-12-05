#include "free-camera-controller-system.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>

#include "../app/application.hpp"
#include "../components/camera.hpp"
#include "../components/free-camera-controller.hpp"
#include "../ecs/entity.hpp"
#include "../ecs/world.hpp"

namespace our {

    namespace {
        glm::quat localOrientation(const Transform& transform) {
            return glm::angleAxis(transform.rotation.y, glm::vec3(0.0f, 1.0f, 0.0f)) *
                   glm::angleAxis(transform.rotation.x, glm::vec3(1.0f, 0.0f, 0.0f)) *
                   glm::angleAxis(transform.rotation.z, glm::vec3(0.0f, 0.0f, 1.0f));
        }

        glm::quat parentWorldOrientation(const Entity& entity) {
            std::vector<const Entity*> ancestors;
            for (const Entity* parent = entity.parent; parent != nullptr; parent = parent->parent) {
                ancestors.push_back(parent);
            }

            glm::quat orientation(1.0f, 0.0f, 0.0f, 0.0f);
            for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it) {
                orientation = orientation * localOrientation((*it)->localTransform);
            }
            return glm::normalize(orientation);
        }

        bool finite(glm::vec2 value) {
            return std::isfinite(value.x) && std::isfinite(value.y);
        }
    }

    void FreeCameraControllerSystem::onSceneLoaded(Application& app, const nlohmann::json& sceneData) {
        (void)app;
        (void)sceneData;
        lookStates.clear();
    }

    void FreeCameraControllerSystem::onSceneUnloaded(Application& app) {
        (void)app;
        lookStates.clear();
    }

    void FreeCameraControllerSystem::update(Application& app, World& world, float deltaTime) {
        (void)deltaTime;
        const glm::vec2 mouseDelta = app.getInput().getMouseDelta();
        std::unordered_set<Entity*> activeControllers;
        for (const auto& entityPointer : world.getEntities()) {
            Entity& entity = *entityPointer;
            auto* controller = entity.getComponent<FreeCameraControllerComponent>();
            if (controller == nullptr || entity.getComponent<CameraComponent>() == nullptr) continue;

            activeControllers.insert(&entity);
            LookState& state = lookStates[&entity];
            if (!state.initialized) {
                const glm::vec3 forward = glm::normalize(parentWorldOrientation(entity) *
                                                        localOrientation(entity.localTransform) *
                                                        glm::vec3(0.0f, 0.0f, -1.0f));
                state.yawDegrees = glm::degrees(std::atan2(-forward.x, -forward.z));
                const float initialPitch = glm::degrees(std::asin(std::clamp(forward.y, -1.0f, 1.0f)));
                state.pitchDegrees = std::clamp(initialPitch, -89.0f, 89.0f);
                state.initialized = true;
                if (state.pitchDegrees != initialPitch) {
                    applyMouseDelta(entity, glm::vec2(0.0f), controller->rotationSensitivity,
                                    state.yawDegrees, state.pitchDegrees);
                }
                continue; // Ignore the first sample for this controller to avoid a startup jump.
            }

            applyMouseDelta(entity, mouseDelta, controller->rotationSensitivity,
                            state.yawDegrees, state.pitchDegrees);
        }
        for (auto it = lookStates.begin(); it != lookStates.end();) {
            if (activeControllers.count(it->first) == 0) it = lookStates.erase(it);
            else ++it;
        }
    }

    bool FreeCameraControllerSystem::applyMouseDelta(Entity& entity, glm::vec2 deltaPixels,
                                                      float sensitivity, float& yawDegrees,
                                                      float& pitchDegrees) {
        if (!finite(deltaPixels) || !std::isfinite(sensitivity) || sensitivity < 0.0f ||
            !std::isfinite(yawDegrees) || !std::isfinite(pitchDegrees)) {
            return false;
        }

        const float radiansToDegrees = 180.0f / glm::pi<float>();
        const float newYawDegrees = yawDegrees - deltaPixels.x * sensitivity * radiansToDegrees;
        const float newPitchDegrees = std::clamp(
            pitchDegrees - deltaPixels.y * sensitivity * radiansToDegrees, -89.0f, 89.0f);
        if (!std::isfinite(newYawDegrees) || !std::isfinite(newPitchDegrees)) return false;

        const glm::quat worldOrientation =
            glm::angleAxis(glm::radians(newYawDegrees), glm::vec3(0.0f, 1.0f, 0.0f)) *
            glm::angleAxis(glm::radians(newPitchDegrees), glm::vec3(1.0f, 0.0f, 0.0f));
        const glm::quat local = glm::normalize(glm::inverse(parentWorldOrientation(entity)) * worldOrientation);
        const glm::mat4 localMatrix = glm::mat4_cast(local);

        float localYaw, localPitch, localRoll;
        glm::extractEulerAngleYXZ(localMatrix, localYaw, localPitch, localRoll);
        entity.localTransform.rotation = glm::vec3(localPitch, localYaw, localRoll);
        yawDegrees = newYawDegrees;
        pitchDegrees = newPitchDegrees;
        return true;
    }
}
