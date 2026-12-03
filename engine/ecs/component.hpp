#pragma once
// ---------------------------------------------------------------------------------------------
// component.hpp  (Mohamed - task 14: Component abstract base class)
//
// A component is one piece of data attached to an entity, for example:
//   - MeshRendererComponent: which mesh and material to draw   (Hesham)
//   - CameraComponent:       field of view, near and far planes (Hesham)
// An entity is just a name + transform + a list of components. Systems (like the forward
// renderer) loop over the entities and look for the components they care about.
//
// Every component type:
//   1. inherits from Component,
//   2. overrides deserialize() to read its own fields from the scene file,
//   3. is registered once by name in registerAllComponents() (component-factory.cpp),
//      so the scene file can create it with  { "type": "<name>", ... }.
// ---------------------------------------------------------------------------------------------

#include <nlohmann/json.hpp>

namespace our {

    class Entity;   // forward declaration: entity.hpp includes this file

    class Component {
        // The entity that owns this component. Set by Entity::addComponent, never by hand.
        Entity* owner = nullptr;
        friend class Entity;

    public:
        // Virtual destructor: components are deleted through a Component* pointer,
        // so the derived destructor must run too.
        virtual ~Component() = default;

        // Returns the entity this component is attached to.
        Entity* getOwner() const { return owner; }

        // Reads this component's fields from its JSON object in the scene file.
        // The base version reads nothing; derived components override it.
        virtual void deserialize(const nlohmann::json& data) { (void)data; }
    };
}
