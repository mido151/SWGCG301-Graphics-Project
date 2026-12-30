#include "free-camera-controller-system.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>

#include "../app/application.hpp"
#include "../components/camera.hpp"
#include "../components/free-camera-controller.hpp"
#include "../ecs/entity.hpp"
#include "../ecs/world.hpp"
#include <GLFW/glfw3.h>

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
            // Compose ancestors from root to leaf to recover the camera's parent world orientation.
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
        (void)sceneData;
        lookStates.clear();
        // Phase 3 (H2): a walking player looks around with a locked mouse. Other scenes free it.
        bool walking = false;
        for (const auto& entity : app.getWorld().getEntities()) {
            const auto* controller = entity->getComponent<FreeCameraControllerComponent>();
            if (controller && controller->walk) walking = true;
        }
        app.getInput().setCursorLocked(walking);
    }

    void FreeCameraControllerSystem::onSceneUnloaded(Application& app) {
        (void)app;
        lookStates.clear();
    }

    void FreeCameraControllerSystem::update(Application& app, World& world, float deltaTime) {
        const bool canMove = std::isfinite(deltaTime) && deltaTime > 0.0f;
        Input& input = app.getInput();
        glm::vec2 moveInput(0.0f);
        float verticalInput = 0.0f;
        if (input.isKeyDown(GLFW_KEY_D)) moveInput.x += 1.0f;
        if (input.isKeyDown(GLFW_KEY_A)) moveInput.x -= 1.0f;
        if (input.isKeyDown(GLFW_KEY_W)) moveInput.y += 1.0f;
        if (input.isKeyDown(GLFW_KEY_S)) moveInput.y -= 1.0f;
        if (input.isKeyDown(GLFW_KEY_E)) verticalInput += 1.0f;
        if (input.isKeyDown(GLFW_KEY_Q)) verticalInput -= 1.0f;
        const bool shiftHeld = input.isKeyDown(GLFW_KEY_LEFT_SHIFT) || input.isKeyDown(GLFW_KEY_RIGHT_SHIFT);
        const glm::vec2 scrollDelta = input.getScrollDelta();

        bool hasFreeCamera = false;
        for (const auto& entity : world.getEntities()) {
            if (entity->getComponent<FreeCameraControllerComponent>() != nullptr &&
                entity->getComponent<CameraComponent>() != nullptr) {
                hasFreeCamera = true;
                break;
            }
        }
        bool cursorModeChanged = false;
        if (hasFreeCamera && input.wasKeyPressed(GLFW_KEY_F1)) {
            input.setCursorLocked(!input.isCursorLocked());
            cursorModeChanged = true;
        }

        const glm::vec2 mouseDelta = cursorModeChanged ? glm::vec2(0.0f) : input.getMouseDelta();
        std::unordered_set<Entity*> activeControllers;
        for (const auto& entityPointer : world.getEntities()) {
            Entity& entity = *entityPointer;
            auto* controller = entity.getComponent<FreeCameraControllerComponent>();
            auto* camera = entity.getComponent<CameraComponent>();
            if (controller == nullptr || camera == nullptr) continue;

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
                // Ignore the first sample for this controller to avoid a startup jump.
            } else {
                applyMouseDelta(entity, mouseDelta, controller->rotationSensitivity,
                                state.yawDegrees, state.pitchDegrees);
            }
            if (canMove) {
                applyMovement(entity, moveInput, controller->walk ? 0.0f : verticalInput, state.yawDegrees,
                              effectiveMovementSpeed(controller->speed, controller->speedupFactor, shiftHeld),
                              deltaTime);
            }
            applyScrollZoom(*camera, scrollDelta.y, controller->fovSensitivity);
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

        // Mouse look is defined in world yaw/pitch, then converted back to local space for a parented camera.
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

    bool FreeCameraControllerSystem::applyMovement(Entity& entity, glm::vec2 horizontalInput,
                                                    float verticalInput, float yawDegrees,
                                                    float speed, float deltaTime) {
        if (!finite(horizontalInput) || !std::isfinite(verticalInput) ||
            !std::isfinite(yawDegrees) || !std::isfinite(speed) || speed < 0.0f ||
            !std::isfinite(deltaTime) || deltaTime <= 0.0f) {
            return false;
        }

        const float yawRadians = glm::radians(yawDegrees);
        const glm::vec3 forward(-std::sin(yawRadians), 0.0f, -std::cos(yawRadians));
        const glm::vec3 right(std::cos(yawRadians), 0.0f, -std::sin(yawRadians));
        glm::vec3 horizontal = right * horizontalInput.x + forward * horizontalInput.y;
        const float horizontalLength = glm::length(horizontal);
        if (horizontalLength > 1.0f) horizontal /= horizontalLength;

        const glm::vec3 worldDisplacement =
            (horizontal + glm::vec3(0.0f, verticalInput, 0.0f)) * speed * deltaTime;
        if (!std::isfinite(worldDisplacement.x) || !std::isfinite(worldDisplacement.y) ||
            !std::isfinite(worldDisplacement.z)) {
            return false;
        }

        glm::vec3 localDisplacement = worldDisplacement;
        if (entity.parent != nullptr) {
            // Transform only the displacement (w=0), removing parent translation while undoing its rotation/scale.
            const glm::mat4 parentWorld = entity.parent->getLocalToWorldMatrix();
            const float determinant = glm::determinant(parentWorld);
            if (!std::isfinite(determinant) || std::abs(determinant) <= 1e-8f) return false;
            localDisplacement = glm::vec3(glm::inverse(parentWorld) * glm::vec4(worldDisplacement, 0.0f));
        }

        if (!std::isfinite(localDisplacement.x) || !std::isfinite(localDisplacement.y) ||
            !std::isfinite(localDisplacement.z)) {
            return false;
        }
        entity.localTransform.position += localDisplacement;
        return true;
    }

    float FreeCameraControllerSystem::effectiveMovementSpeed(float baseSpeed, float speedupFactor,
                                                              bool shiftHeld) {
        if (!std::isfinite(baseSpeed) || baseSpeed < 0.0f || !std::isfinite(speedupFactor) ||
            speedupFactor < 1.0f) {
            return 0.0f;
        }
        const float effectiveSpeed = shiftHeld ? baseSpeed * speedupFactor : baseSpeed;
        return std::isfinite(effectiveSpeed) ? effectiveSpeed : 0.0f;
    }

    bool FreeCameraControllerSystem::applyScrollZoom(CameraComponent& camera, float scrollY,
                                                      float sensitivity) {
        if (camera.cameraType != CameraType::Perspective || !std::isfinite(scrollY) ||
            !std::isfinite(sensitivity) || sensitivity < 0.0f || !std::isfinite(camera.fovY)) {
            return false;
        }
        if (scrollY == 0.0f) return false;

        const float requestedFov = camera.fovY - scrollY * sensitivity;
        if (!std::isfinite(requestedFov)) return false;
        const float newFov = std::clamp(requestedFov, 1.0f, 90.0f);
        camera.fovY = newFov;
        return true;
    }
}
