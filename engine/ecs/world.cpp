#include "world.hpp"

#include <algorithm>

#include "../common/errors.hpp"

namespace our {

    Entity* World::add() {
        Entity* entity = new Entity();   // the constructor is private; World is a friend
        entity->world = this;
        entities.emplace_back(entity);
        return entity;
    }

    Entity* World::findByName(const std::string& name) const {
        for (const auto& entity : entities) {
            if (entity->name == name) return entity.get();
        }
        return nullptr;
    }

    bool World::contains(const Entity* entity) const {
        for (const auto& e : entities) {
            if (e.get() == entity) return true;
        }
        return false;
    }

    std::vector<Entity*> World::getChildren(const Entity* parent) const {
        std::vector<Entity*> children;
        for (const auto& entity : entities) {
            if (entity->parent == parent) children.push_back(entity.get());
        }
        return children;
    }

    void World::markForRemoval(Entity* entity) {
        if (entity != nullptr && entity->world == this) markedForRemoval.insert(entity);
    }

    void World::deleteMarkedEntities() {
        if (markedForRemoval.empty()) return;

        // 1) Also mark every descendant of a marked entity. We repeat until nothing new is added,
        //    which handles any depth (children, grandchildren, ...).
        bool addedSomething = true;
        while (addedSomething) {
            addedSomething = false;
            for (const auto& entity : entities) {
                if (entity->parent != nullptr && markedForRemoval.count(entity->parent) &&
                    !markedForRemoval.count(entity.get())) {
                    markedForRemoval.insert(entity.get());
                    addedSomething = true;
                }
            }
        }

        // 2) Remove them from the list. Erasing a unique_ptr deletes the entity and its components.
        entities.erase(std::remove_if(entities.begin(), entities.end(),
                                      [this](const std::unique_ptr<Entity>& entity) {
                                          return markedForRemoval.count(entity.get()) > 0;
                                      }),
                       entities.end());
        markedForRemoval.clear();
    }

    void World::clear() {
        markedForRemoval.clear();
        entities.clear();
    }

    void World::deserialize(const nlohmann::json& data, Entity* parent) {
        if (!data.is_array()) {
            fail("The \"world\" section (and every \"children\" list) must be an array [ ... ] of entities. Got: " + data.dump());
        }
        for (const auto& entityData : data) {
            Entity* entity = add();
            entity->parent = parent;
            entity->deserialize(entityData);
            // The scene graph: children are nested inside their parent's JSON object.
            if (entityData.contains("children")) deserialize(entityData["children"], entity);
        }
    }
}
