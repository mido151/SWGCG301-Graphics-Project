#pragma once
// ---------------------------------------------------------------------------------------------
// mesh-renderer.hpp  -- MINIMAL VERSION written by Rahma so the forward renderer (tasks 41-48)
// can be built and tested. Hesham owns this component (task 36): replace or extend this file
// freely, but please keep the names MeshRendererComponent, mesh and material.
//
// "This entity is drawn with this mesh and this material." Both are asset names:
//   { "type": "Mesh Renderer", "mesh": "crystal", "material": "crystal" }
// ---------------------------------------------------------------------------------------------

#include "../ecs/component.hpp"

namespace our {

    class Mesh; class Material;

    class MeshRendererComponent : public Component {
    public:
        Mesh* mesh = nullptr;           // NOT owned: AssetLoader<Mesh> owns it
        Material* material = nullptr;   // NOT owned: AssetLoader<Material> owns it

        void deserialize(const nlohmann::json& data) override;
    };
}
