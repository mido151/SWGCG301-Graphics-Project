#include "entity.hpp"

#include "../common/errors.hpp"
#include "component-factory.hpp"

namespace our {

    void Entity::addComponent(Component* component) {
        component->owner = this;
        components.emplace_back(component);
    }

    glm::mat4 Entity::getLocalToWorldMatrix() const {
        // Walk up the parent chain:  M = ... * grandparent * parent * this
        glm::mat4 matrix = localTransform.toMat4();
        for (const Entity* p = parent; p != nullptr; p = p->parent) {
            matrix = p->localTransform.toMat4() * matrix;
        }
        return matrix;
    }

    void Entity::deserialize(const nlohmann::json& data) {
        if (!data.is_object()) fail("Each entity in the scene file must be a JSON object { ... }. Got: " + data.dump());

        if (data.contains("name")) name = data["name"].get<std::string>();
        localTransform.deserialize(data);

        if (!data.contains("components")) return;
        const auto& list = data["components"];
        if (!list.is_array()) fail("\"components\" of entity '" + name + "' must be an array [ ... ].");

        for (const auto& componentData : list) {
            const auto& type = requireField(componentData, "type", "a component of entity '" + name + "'");
            Component* component = createComponent(type.get<std::string>());
            addComponent(component);              // attach first, so deserialize() can use getOwner()
            component->deserialize(componentData);
        }
    }
}
