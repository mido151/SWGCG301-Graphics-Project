#pragma once
// ---------------------------------------------------------------------------------------------
// component-factory.hpp  (Mohamed - task 18: component factory / registry by type name)
//
// The scene file names components by a string:  { "type": "Camera", "fovY": 90 }
// C++ cannot create a class from a string by itself, so we keep a registry:
//     "Camera"        -> function that does  new CameraComponent()
//     "Mesh Renderer" -> function that does  new MeshRendererComponent()
//
// HOW TO ADD A NEW COMPONENT TYPE (one line):
//     open component-factory.cpp and add inside registerAllComponents():
//         registerComponent<MyComponent>("My Component");
//
// We register in one function (instead of static "self-registering" objects) because the engine
// is a static library: the linker may silently drop a .cpp file that nothing calls directly,
// and its static registration would never run.
// ---------------------------------------------------------------------------------------------

#include <functional>
#include <map>
#include <string>
#include <type_traits>

#include "component.hpp"

namespace our {

    using ComponentCreator = std::function<Component*()>;

    // Returns the registry (type name -> creator). A function-local static is created on first
    // use, so it is always ready, no matter which file is initialized first.
    std::map<std::string, ComponentCreator>& componentRegistry();

    // Registers component type T under a name used in scene files.
    template<typename T>
    void registerComponent(const std::string& typeName) {
        static_assert(std::is_base_of_v<Component, T>, "T must inherit from our::Component");
        componentRegistry()[typeName] = []() -> Component* { return new T(); };
    }

    // Registers every component type of the engine. Called once at startup (it is safe to
    // call it again: registering the same name twice just replaces the creator).
    void registerAllComponents();

    // Creates a new component from its type name. The caller owns the result.
    // Throws EngineError listing the known types if the name is unknown (e.g. a typo).
    Component* createComponent(const std::string& typeName);
}
