#include "mesh-renderer.hpp"

#include "../asset-loader.hpp"
#include "../common/errors.hpp"
#include "../ecs/entity.hpp"
#include "../material/material.hpp"
#include "../mesh/mesh.hpp"

namespace our {

    void MeshRendererComponent::deserialize(const nlohmann::json& data) {
        const std::string context = "the Mesh Renderer of entity '" + getOwner()->name + "'";
        mesh = AssetLoader<Mesh>::get(requireField(data, "mesh", context).get<std::string>());
        material = AssetLoader<Material>::get(requireField(data, "material", context).get<std::string>());
    }
}
