#include "component-factory.hpp"

#include <vector>

#include "../common/errors.hpp"
#include "../components/camera.hpp"          // minimal versions by Rahma, owned by Hesham (tasks 36-38)
#include "../components/collectible.hpp"
#include "../components/collider.hpp"
#include "../components/free-camera-controller.hpp"
#include "../components/light.hpp"
#include "../components/mesh-renderer.hpp"
#include "../components/movement.hpp"

namespace our {

    std::map<std::string, ComponentCreator>& componentRegistry() {
        static std::map<std::string, ComponentCreator> registry;
        return registry;
    }

    void registerAllComponents() {
        // Add one line per component type here, for example:
        registerComponent<CameraComponent>("Camera");                 // Hesham (task 37)
        registerComponent<MeshRendererComponent>("Mesh Renderer");    // Hesham (task 36)
        registerComponent<FreeCameraControllerComponent>("Free Camera Controller"); // Hesham (task 39)
        registerComponent<MovementComponent>("Movement"); // Hesham (task 40)
        registerComponent<LightComponent>("Light");                   // Phase 3, H1
        registerComponent<ColliderComponent>("Collider");             // Phase 3, H3
        registerComponent<CollectibleComponent>("Collectible");       // Phase 3, M2
    }

    Component* createComponent(const std::string& typeName) {
        auto& registry = componentRegistry();
        auto it = registry.find(typeName);
        if (it == registry.end()) {
            if (registry.empty()) {
                fail("Unknown component '" + typeName + "'. No component types are registered yet.\n"
                     "  Add them in registerAllComponents() in engine/ecs/component-factory.cpp.");
            }
            std::vector<std::string> known;
            for (auto& [name, creator] : registry) known.push_back(name);
            failUnknownType("component", typeName, known);
        }
        return it->second();
    }
}
