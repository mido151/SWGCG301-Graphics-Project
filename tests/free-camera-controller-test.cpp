#include <cmath>
#include <cstdio>

#include <nlohmann/json.hpp>

#include "../engine/common/errors.hpp"
#include "../engine/components/camera.hpp"
#include "../engine/components/free-camera-controller.hpp"
#include "../engine/ecs/component-factory.hpp"
#include "../engine/ecs/world.hpp"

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

    std::printf("Free camera controller tests: %d failure(s).\n", failures);
    return failures == 0 ? 0 : 1;
}
