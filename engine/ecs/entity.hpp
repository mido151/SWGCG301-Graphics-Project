#pragma once
// ---------------------------------------------------------------------------------------------
// entity.hpp  (Mohamed - tasks 15 and 16: Entity class and its methods)
//
// An entity is anything in the world: the camera, a crystal, the ground, the player.
// It holds:
//   - a name                (to find it, and for error messages)
//   - a parent              (nullptr = top level). This builds the scene graph.
//   - a local transform     (relative to the parent)
//   - a list of components  (what the entity IS / DOES)
//
// Entities are created ONLY by World::add(), and deleted ONLY by the World (see world.hpp),
// so we never have a dangling pointer to an entity that someone deleted in the middle of a frame.
// ---------------------------------------------------------------------------------------------

#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "component.hpp"
#include "transform.hpp"

namespace our {

    class World;

    class Entity {
        World* world = nullptr;                              // the world that owns this entity
        std::vector<std::unique_ptr<Component>> components;  // the entity owns its components

        friend class World;
        Entity() = default;   // private: only World::add() can create entities

    public:
        std::string name;
        Entity* parent = nullptr;
        Transform localTransform;

        // Entities own unique components, so copying one would be a bug. Forbid it.
        Entity(const Entity&) = delete;
        Entity& operator=(const Entity&) = delete;

        World* getWorld() const { return world; }

        // ---- task 16: components ----

        // Creates a component of type T, attaches it to this entity and returns it.
        //   auto* camera = entity->addComponent<CameraComponent>();
        template<typename T>
        T* addComponent() {
            static_assert(std::is_base_of_v<Component, T>, "T must inherit from our::Component");
            T* component = new T();
            addComponent(component);
            return component;
        }

        // Attaches an already created component (used by the scene loader through the factory).
        // The entity takes ownership.
        void addComponent(Component* component);

        // Returns the first component of type T (or of a type derived from T), or nullptr.
        //   if (auto* camera = entity->getComponent<CameraComponent>()) { ... }
        template<typename T>
        T* getComponent() const {
            for (const auto& component : components) {
                if (auto* found = dynamic_cast<T*>(component.get())) return found;
            }
            return nullptr;
        }

        // Removes and deletes the first component of type T. Returns false if there was none.
        template<typename T>
        bool removeComponent() {
            for (auto it = components.begin(); it != components.end(); ++it) {
                if (dynamic_cast<T*>(it->get())) { components.erase(it); return true; }
            }
            return false;
        }

        const std::vector<std::unique_ptr<Component>>& getComponents() const { return components; }

        // ---- task 16: transforms ----

        // Matrix that takes a point from this entity's local space to world space:
        //     M_world = M_parent_world * M_local
        // so the child moves, turns and scales with its parent.
        glm::mat4 getLocalToWorldMatrix() const;

        // ---- scene file ----

        // Reads name, transform and the "components" array of one entity object.
        // (The "children" array is handled by World::deserialize, because only the world
        //  can create new entities.)
        void deserialize(const nlohmann::json& data);
    };
}
