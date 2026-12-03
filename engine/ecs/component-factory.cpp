#include "component-factory.hpp"

#include <vector>

#include "../common/errors.hpp"

namespace our {

    std::map<std::string, ComponentCreator>& componentRegistry() {
        static std::map<std::string, ComponentCreator> registry;
        return registry;
    }

    void registerAllComponents() {
        // Add one line per component type here, for example:
        //   registerComponent<CameraComponent>("Camera");                 // Hesham (task 37)
        //   registerComponent<MeshRendererComponent>("Mesh Renderer");    // Hesham (task 36)
        //   registerComponent<FreeCameraControllerComponent>("Free Camera Controller");
        //   registerComponent<MovementComponent>("Movement");
    }

    Component* createComponent(const std::string& typeName) {
        auto& registry = componentRegistry();
        auto it = registry.find(typeName);
        if (it == registry.end()) {
            std::vector<std::string> known;
            for (auto& [name, creator] : registry) known.push_back(name);
            failUnknownType("component", typeName, known);
        }
        return it->second();
    }
}
