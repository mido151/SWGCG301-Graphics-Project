#pragma once
// ---------------------------------------------------------------------------------------------
// world.hpp  (Mohamed - tasks 17 and 19: World class and deferred entity deletion)
//
// The world is the list of all entities in the current scene. It OWNS them.
//
// Why deferred deletion (task 19)?
//   Systems loop over the entities every frame. If a system deleted an entity in the middle of
//   that loop (for example: the player picks up a crystal), the loop would read freed memory.
//   So systems only MARK an entity:      world->markForRemoval(crystal);
//   and the application deletes all marked entities at the END of the frame:
//                                        world->deleteMarkedEntities();
//   When an entity is deleted, its children are deleted too (they cannot live without a parent).
//
// Scene file "world" section (task 68 - entities and the scene graph):
// "world": [
//   { "name": "camera", "position": [0, 2, 8],
//     "components": [ { "type": "Camera", "fovY": 60 } ] },
//   { "name": "island",
//     "components": [ ... ],
//     "children": [                       <- children are nested inside their parent
//       { "name": "crystal 1", "position": [3, 0, 0], "components": [ ... ] }
//     ] }
// ]
// ---------------------------------------------------------------------------------------------

#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>

#include "entity.hpp"

namespace our {

    class World {
        std::vector<std::unique_ptr<Entity>> entities;   // every entity, in creation order
        std::unordered_set<Entity*> markedForRemoval;    // deleted at the end of the frame

    public:
        World() = default;
        World(const World&) = delete;              // the world owns unique entities: no copies
        World& operator=(const World&) = delete;

        // ---- task 17: add / delete / lookup ----

        // Creates a new empty entity in this world and returns it.
        Entity* add();

        // All entities (systems loop over this). Use entity.get() to get an Entity*.
        const std::vector<std::unique_ptr<Entity>>& getEntities() const { return entities; }

        // Returns the first entity with this name, or nullptr.
        Entity* findByName(const std::string& name) const;

        // True if the entity still belongs to this world (not deleted yet).
        bool contains(const Entity* entity) const;

        // Returns the direct children of an entity (entities whose parent is it).
        std::vector<Entity*> getChildren(const Entity* parent) const;

        // ---- task 19: deferred deletion ----

        // Marks the entity for deletion at the end of the frame. Safe to call during a loop,
        // and safe to call twice.
        void markForRemoval(Entity* entity);

        bool isMarkedForRemoval(const Entity* entity) const {
            return markedForRemoval.count(const_cast<Entity*>(entity)) > 0;
        }

        // Deletes every marked entity and all of their children / grandchildren.
        // Call it once per frame, after all systems have run.
        void deleteMarkedEntities();

        // Deletes every entity now (scene change or exit). Do not call it inside a system loop.
        void clear();

        // ---- task 68: scene graph from the scene file ----

        // Creates the entities listed in a JSON array (and, recursively, their "children")
        // with the given parent (nullptr = top level).
        void deserialize(const nlohmann::json& data, Entity* parent = nullptr);
    };
}
