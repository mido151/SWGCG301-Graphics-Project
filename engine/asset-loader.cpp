#include "asset-loader.hpp"

#include <cstdio>

#include "shader/shader.hpp"
#include "texture/texture2d.hpp"
#include "texture/texture-utils.hpp"
#include "texture/sampler.hpp"
#include "mesh/mesh.hpp"
#include "mesh/mesh-utils.hpp"
#include "material/material.hpp"

namespace our {

    template<> const char* assetKindName<ShaderProgram>() { return "shader"; }
    template<> const char* assetKindName<Texture2D>()     { return "texture"; }
    template<> const char* assetKindName<Sampler>()       { return "sampler"; }
    template<> const char* assetKindName<Mesh>()         { return "mesh"; }

    // ---- one deserialize() per asset type ----------------------------------------------------

    template<>
    void AssetLoader<ShaderProgram>::deserialize(const nlohmann::json& section) {
        for (auto& [name, data] : section.items()) {
            auto shader = std::make_unique<ShaderProgram>();
            shader->deserialize(data, name);
            add(name, shader.release());   // unique_ptr first, so nothing leaks if deserialize throws
        }
    }

    template<>
    void AssetLoader<Texture2D>::deserialize(const nlohmann::json& section) {
        for (auto& [name, data] : section.items()) {
            // Short form "name": "file.png", or long form { "file": "...", "mipmap": false }.
            if (data.is_string()) {
                add(name, texture_utils::loadImage(data.get<std::string>()));
            } else {
                const std::string file = requireField(data, "file", "texture '" + name + "'").get<std::string>();
                add(name, texture_utils::loadImage(file, data.value("mipmap", true)));
            }
        }
    }

    template<>
    void AssetLoader<Sampler>::deserialize(const nlohmann::json& section) {
        for (auto& [name, data] : section.items()) {
            auto sampler = std::make_unique<Sampler>();
            sampler->deserialize(data, name);
            add(name, sampler.release());
        }
    }

    template<>
    void AssetLoader<Mesh>::deserialize(const nlohmann::json& section) {
        for (auto& [name, data] : section.items()) {
            add(name, mesh_utils::deserialize(data, name));
        }
    }

    // ---- all assets ---------------------------------------------------------------------------

    void deserializeAllAssets(const nlohmann::json& assetsSection) {
        if (!assetsSection.is_object()) fail("The \"assets\" section of the scene must be a JSON object.");

        // Order matters for materials only (they point at shaders/textures/samplers), so the
        // basic types are loaded first.
        for (auto& [section, data] : assetsSection.items()) {
            if (section == "shaders")        AssetLoader<ShaderProgram>::deserialize(data);
            else if (section == "textures")  AssetLoader<Texture2D>::deserialize(data);
            else if (section == "samplers")  AssetLoader<Sampler>::deserialize(data);
            else if (section == "meshes")    AssetLoader<Mesh>::deserialize(data);
            else if (section == "materials") { /* loaded below, after everything it depends on */ }
            else failUnknownType("asset section", section, {"materials", "meshes", "samplers", "shaders", "textures"});
        }

        // Materials last (Rahma, task 35): they point at shaders, textures and samplers by name.
        if (assetsSection.contains("materials"))
            AssetLoader<Material>::deserialize(assetsSection["materials"]);
    }

    void clearAllAssets() {
        // Materials first, because they point at the assets below.
        AssetLoader<Material>::clear();
        AssetLoader<ShaderProgram>::clear();
        AssetLoader<Texture2D>::clear();
        AssetLoader<Sampler>::clear();
        AssetLoader<Mesh>::clear();
    }
}