#include <cmath>
#include <cstdio>
#include <limits>

#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#include "../engine/common/errors.hpp"
#include "../engine/app/input.hpp"
#include "../engine/components/camera.hpp"
#include "../engine/components/free-camera-controller.hpp"
#include "../engine/ecs/component-factory.hpp"
#include "../engine/ecs/world.hpp"
#include "../engine/systems/free-camera-controller-system.hpp"

using namespace our;

int main() {
    int failures = 0;
    const auto check = [&failures](bool condition, const char* message) {
        std::printf("[%s] %s\n", condition ? "PASS" : "FAIL", message);
        if (!condition) ++failures;
    };

    registerAllComponents();
    {
        World world;
        const auto scene = nlohmann::json::parse(R"scene({"world":[{"name":"camera","components":[
            {"type":"Camera"},
            {"type":"Free Camera Controller","speed":7.5,"rotationSensitivity":0.02,
             "speedupFactor":4,"fovSensitivity":1.5}
        ]}]})scene");
        world.deserialize(scene.at("world"));

        Entity* entity = world.findByName("camera");
        auto* camera = entity ? entity->getComponent<CameraComponent>() : nullptr;
        auto* controller = entity ? entity->getComponent<FreeCameraControllerComponent>() : nullptr;
        check(camera != nullptr && controller != nullptr, "scene factory attaches controller alongside camera");
        check(controller && controller->getOwner() == entity, "controller receives its owning entity");
        check(controller && std::abs(controller->speed - 7.5f) < 1e-6f &&
              std::abs(controller->rotationSensitivity - 0.02f) < 1e-6f &&
              std::abs(controller->speedupFactor - 4.0f) < 1e-6f &&
              std::abs(controller->fovSensitivity - 1.5f) < 1e-6f,
              "controller settings deserialize from the documented scene fields");
    }
    {
        FreeCameraControllerComponent controller;
        bool rejected = false;
        try {
            controller.deserialize({{"speed", -1.0f}});
        } catch (const EngineError&) {
            rejected = true;
        }
        check(rejected && controller.speed == 5.0f, "invalid settings are rejected without partially changing defaults");
    }
    {
        FreeCameraControllerComponent controller;
        bool rejected = false;
        try {
            controller.deserialize({{"rotationSensitivity", "fast"}});
        } catch (const EngineError&) {
            rejected = true;
        }
        check(rejected, "non-numeric settings are rejected with an engine error");
    }
    {
        World world;
        Entity* camera = world.add();
        camera->addComponent<CameraComponent>();

        float yaw = 0.0f;
        float pitch = 0.0f;
        const bool updated = FreeCameraControllerSystem::applyMouseDelta(
            *camera, {10.0f, 0.0f}, 0.01f, yaw, pitch);
        check(updated && std::abs(yaw - glm::degrees(-0.1f)) < 1e-4f,
              "horizontal mouse movement changes yaw using rotation sensitivity");

        FreeCameraControllerSystem::applyMouseDelta(*camera, {0.0f, -1000.0f}, 0.01f, yaw, pitch);
        check(std::abs(pitch - 89.0f) < 1e-4f, "upward mouse movement clamps pitch at +89 degrees");
        FreeCameraControllerSystem::applyMouseDelta(*camera, {0.0f, 1000.0f}, 0.01f, yaw, pitch);
        check(std::abs(pitch + 89.0f) < 1e-4f, "downward mouse movement clamps pitch at -89 degrees");

        const float yawBeforeInvalidDelta = yaw;
        const float pitchBeforeInvalidDelta = pitch;
        const bool invalidUpdated = FreeCameraControllerSystem::applyMouseDelta(
            *camera, {std::numeric_limits<float>::quiet_NaN(), 1.0f}, 0.01f, yaw, pitch);
        check(!invalidUpdated && yaw == yawBeforeInvalidDelta && pitch == pitchBeforeInvalidDelta,
              "invalid mouse offsets are ignored without changing orientation state");
    }
    {
        World world;
        Entity* parent = world.add();
        Entity* camera = world.add();
        camera->parent = parent;
        parent->localTransform.rotation.y = glm::radians(35.0f);
        camera->addComponent<CameraComponent>();

        float yaw = 35.0f;
        float pitch = 0.0f;
        FreeCameraControllerSystem::applyMouseDelta(*camera, {0.0f, 0.0f}, 0.01f, yaw, pitch);
        check(std::abs(camera->localTransform.rotation.y) < 1e-4f,
              "world orientation is converted to local rotation relative to a rotated parent");
        FreeCameraControllerSystem::applyMouseDelta(*camera, {5.0f, 0.0f}, 0.01f, yaw, pitch);
        const glm::quat parentQ = glm::angleAxis(parent->localTransform.rotation.y, glm::vec3(0, 1, 0));
        const glm::quat localQ = glm::angleAxis(camera->localTransform.rotation.y, glm::vec3(0, 1, 0)) *
                                 glm::angleAxis(camera->localTransform.rotation.x, glm::vec3(1, 0, 0));
        const glm::vec3 worldForward = parentQ * localQ * glm::vec3(0, 0, -1);
        check(std::abs(glm::degrees(std::atan2(-worldForward.x, -worldForward.z)) - yaw) < 1e-3f,
              "mouse yaw remains correct in world space beneath a rotated parent");
    }
    {
        World world;
        Entity* camera = world.add();
        const auto resetPosition = [&camera]() { camera->localTransform.position = glm::vec3(0.0f); };

        FreeCameraControllerSystem::applyMovement(*camera, {0.0f, 1.0f}, 0.0f, 0.0f, 5.0f, 1.0f);
        check(glm::length(camera->localTransform.position - glm::vec3(0, 0, -5)) < 1e-4f,
              "W moves forward along the horizontal camera direction");
        resetPosition();
        FreeCameraControllerSystem::applyMovement(*camera, {0.0f, -1.0f}, 0.0f, 0.0f, 5.0f, 1.0f);
        check(glm::length(camera->localTransform.position - glm::vec3(0, 0, 5)) < 1e-4f,
              "S moves backward");
        resetPosition();
        FreeCameraControllerSystem::applyMovement(*camera, {-1.0f, 0.0f}, 0.0f, 0.0f, 5.0f, 1.0f);
        check(glm::length(camera->localTransform.position - glm::vec3(-5, 0, 0)) < 1e-4f,
              "A moves left");
        resetPosition();
        FreeCameraControllerSystem::applyMovement(*camera, {1.0f, 0.0f}, 0.0f, 0.0f, 5.0f, 1.0f);
        check(glm::length(camera->localTransform.position - glm::vec3(5, 0, 0)) < 1e-4f,
              "D moves right");
        resetPosition();
        FreeCameraControllerSystem::applyMovement(*camera, {0.0f, 0.0f}, -1.0f, 90.0f, 5.0f, 1.0f);
        check(glm::length(camera->localTransform.position - glm::vec3(0, -5, 0)) < 1e-4f,
              "Q moves down along world vertical, independent of camera yaw");
        resetPosition();
        FreeCameraControllerSystem::applyMovement(*camera, {0.0f, 0.0f}, 1.0f, -90.0f, 5.0f, 1.0f);
        check(glm::length(camera->localTransform.position - glm::vec3(0, 5, 0)) < 1e-4f,
              "E moves up along world vertical");

        resetPosition();
        FreeCameraControllerSystem::applyMovement(*camera, {1.0f, 1.0f}, 0.0f, 0.0f, 5.0f, 1.0f);
        check(std::abs(glm::length(camera->localTransform.position) - 5.0f) < 1e-4f,
              "diagonal horizontal movement is normalized to the same speed");
        resetPosition();
        FreeCameraControllerSystem::applyMovement(*camera, {0.0f, 1.0f}, 0.0f, 0.0f, 5.0f, 0.5f);
        check(std::abs(glm::length(camera->localTransform.position) - 2.5f) < 1e-4f,
              "movement distance scales with delta time");

        camera->localTransform.rotation = glm::vec3(0.2f, 0.3f, 0.4f);
        camera->localTransform.scale = glm::vec3(2.0f, 3.0f, 4.0f);
        FreeCameraControllerSystem::applyMovement(*camera, {0.0f, 1.0f}, 0.0f, 0.0f, 5.0f, 0.1f);
        check(camera->localTransform.rotation == glm::vec3(0.2f, 0.3f, 0.4f) &&
              camera->localTransform.scale == glm::vec3(2.0f, 3.0f, 4.0f),
              "movement preserves the camera entity rotation and scale");
        check(!FreeCameraControllerSystem::applyMovement(*camera, {0.0f, 1.0f}, 0.0f, 0.0f, 5.0f, -0.1f),
              "negative delta time is ignored");
    }
    {
        World world;
        Entity* parent = world.add();
        Entity* camera = world.add();
        camera->parent = parent;
        parent->localTransform.rotation.y = glm::radians(90.0f);
        parent->localTransform.scale = glm::vec3(2.0f, 1.0f, 3.0f);
        FreeCameraControllerSystem::applyMovement(*camera, {0.0f, 1.0f}, 0.0f, 0.0f, 5.0f, 1.0f);

        const glm::vec3 resultingWorldPosition = glm::vec3(
            parent->getLocalToWorldMatrix() * glm::vec4(camera->localTransform.position, 1.0f));
        check(glm::length(resultingWorldPosition - glm::vec3(0, 0, -5)) < 1e-4f,
              "world-space movement is converted through the rotated and scaled parent transform");
    }
    {
        const float normalSpeed = FreeCameraControllerSystem::effectiveMovementSpeed(5.0f, 3.0f, false);
        const float boostedSpeed = FreeCameraControllerSystem::effectiveMovementSpeed(5.0f, 3.0f, true);
        const float restoredSpeed = FreeCameraControllerSystem::effectiveMovementSpeed(5.0f, 3.0f, false);
        check(normalSpeed == 5.0f && boostedSpeed == 15.0f && restoredSpeed == 5.0f,
              "Shift temporarily multiplies speed and release immediately restores the base speed");
        World world;
        Entity* cameraEntity = world.add();
        const glm::vec3 start(0.0f);
        FreeCameraControllerSystem::applyMovement(*cameraEntity, {0.0f, 1.0f}, 1.0f, 0.0f,
                                                  normalSpeed, 1.0f);
        const glm::vec3 normalDistance = cameraEntity->localTransform.position - start;
        cameraEntity->localTransform.position = start;
        FreeCameraControllerSystem::applyMovement(*cameraEntity, {0.0f, 1.0f}, 1.0f, 0.0f,
                                                  boostedSpeed, 1.0f);
        const glm::vec3 boostedDistance = cameraEntity->localTransform.position - start;
        check(std::abs(glm::length(boostedDistance) / glm::length(normalDistance) - 3.0f) < 1e-4f,
              "boosted speed applies to horizontal and Q/E movement together");
    }
    {
        CameraComponent camera;
        camera.fovY = 60.0f;
        check(FreeCameraControllerSystem::applyScrollZoom(camera, 1.0f, 2.0f) &&
              camera.fovY == 58.0f,
              "scrolling up reduces perspective FOV by the configured sensitivity");
        FreeCameraControllerSystem::applyScrollZoom(camera, -1.0f, 2.0f);
        check(camera.fovY == 60.0f, "scrolling down increases perspective FOV");
        FreeCameraControllerSystem::applyScrollZoom(camera, 1.0f, 0.5f);
        check(camera.fovY == 59.5f, "scroll zoom responds proportionally to FOV sensitivity");
        FreeCameraControllerSystem::applyScrollZoom(camera, 1000.0f, 1.0f);
        check(camera.fovY == 1.0f, "perspective FOV is clamped to a 1-degree minimum");
        FreeCameraControllerSystem::applyScrollZoom(camera, -1000.0f, 1.0f);
        check(camera.fovY == 90.0f, "perspective FOV is clamped to a 90-degree maximum");

        camera.cameraType = CameraType::Orthographic;
        camera.fovY = 60.0f;
        check(!FreeCameraControllerSystem::applyScrollZoom(camera, 4.0f, 1.0f) &&
              camera.fovY == 60.0f,
              "scroll zoom leaves orthographic camera settings unchanged");

        camera.cameraType = CameraType::Perspective;
        const float fovBeforeInvalidScroll = camera.fovY;
        check(!FreeCameraControllerSystem::applyScrollZoom(
                  camera, std::numeric_limits<float>::quiet_NaN(), 1.0f) &&
              camera.fovY == fovBeforeInvalidScroll,
              "invalid scroll values are ignored safely");
    }
    {
        Input input;
        input.setCursorLocked(true);
        check(!input.isCursorLocked(), "cursor lock request is safely ignored without an attached GLFW window");
        input.setCursorLocked(false);
        check(!input.isCursorLocked(), "cursor unlock request is safe without an attached GLFW window");
    }

    std::printf("Free camera controller tests: %d failure(s).\n", failures);
    return failures == 0 ? 0 : 1;
}
