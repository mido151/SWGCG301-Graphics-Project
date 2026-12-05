#pragma once
// ---------------------------------------------------------------------------------------------
// asset-loader.hpp  (Nour - tasks 26, 27, 28)
//
// AssetLoader<T> keeps every loaded asset of type T in a map: name -> asset.
// There is one map per type (one for shaders, one for textures, ...). The map is a static
// member, so the whole program shares it: that is the "singleton" part.
//
//   our::AssetLoader<our::Texture2D>::get("crystal")   -> Texture2D*
//   our::AssetLoader<our::Mesh>::get("ground")         -> Mesh*
//
// The loader OWNS the assets (unique_ptr). Components and materials only keep raw pointers.
// clearAllAssets() deletes everything, which frees all GPU memory (task 28). Call it:
//   - when switching scenes (before loading the next scene's assets), and
//   - on exit, BEFORE the OpenGL context is destroyed (before glfwTerminate()).
//
// Scene file "assets" section handled here:
// "assets": {
//   "shaders":  { "<name>": { "vs": "...", "fs": "..." } },
//   "textures": { "<name>": "path.png" },
//   "samplers": { "<name>": { "MIN_FILTER": "...", ... } },
//   "meshes":   { "<name>": "path.obj"  or  { "type": "plane" } },
//   "materials": { ... }   <- Rahma's Material loader (task 35), defined in material/material.cpp
// }
// ---------------------------------------------------------------------------------------------

#include <memory>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "common/errors.hpp"

// The maps below hold unique_ptr<T>, and deleting a T needs its full class. So this header
// includes every asset type: any .cpp can include asset-loader.hpp alone and it compiles.
#include "shader/shader.hpp"
#include "texture/texture2d.hpp"
#include "texture/sampler.hpp"
#include "mesh/mesh.hpp"
#include "material/material.hpp"

namespace our {

    // Gives each asset type a readable name for error messages, e.g. "texture".
    template<typename T> const char* assetKindName();

    template<typename T>
    class AssetLoader {
        // inline static = defined right here in the header, one copy for the whole program.
        inline static std::unordered_map<std::string, std::unique_ptr<T>> assets;

    public:
        // Loads every entry of one section, e.g. the "textures" object. Defined per type in asset-loader.cpp.
        static void deserialize(const nlohmann::json& section);

        // Adds (or replaces) an asset. The loader takes ownership.
        static void add(const std::string& name, T* asset) {
            assets[name] = std::unique_ptr<T>(asset);
        }

        // Returns the asset or throws a clear error listing what IS loaded (task 71).
        static T* get(const std::string& name) {
            auto it = assets.find(name);
            if (it == assets.end()) {
                std::string loaded;
                for (auto& [key, value] : assets) loaded += (loaded.empty() ? "" : ", ") + key;
                fail(std::string("The ") + assetKindName<T>() + " '" + name + "' was not found. " +
                     "Loaded " + assetKindName<T>() + "s: " + (loaded.empty() ? "(none)" : loaded) +
                     "\n  Add it to the \"assets\" section of the scene file, or fix the name.");
            }
            return it->second.get();
        }

        static bool has(const std::string& name) { return assets.count(name) > 0; }

        // Deletes every asset of this type (their destructors free the GPU objects).
        static void clear() { assets.clear(); }

        static const std::unordered_map<std::string, std::unique_ptr<T>>& getAll() { return assets; }
    };

    // Declare the per-type versions (defined in asset-loader.cpp) so every .cpp that includes
    // this header uses them.
    template<> const char* assetKindName<ShaderProgram>();
    template<> const char* assetKindName<Texture2D>();
    template<> const char* assetKindName<Sampler>();
    template<> const char* assetKindName<Mesh>();
    template<> const char* assetKindName<Material>();
    template<> void AssetLoader<ShaderProgram>::deserialize(const nlohmann::json& section);
    template<> void AssetLoader<Texture2D>::deserialize(const nlohmann::json& section);
    template<> void AssetLoader<Sampler>::deserialize(const nlohmann::json& section);
    template<> void AssetLoader<Mesh>::deserialize(const nlohmann::json& section);
    template<> void AssetLoader<Material>::deserialize(const nlohmann::json& section);   // Rahma, task 35

    // Task 26: reads the whole "assets" object of a scene file and loads each section.
    void deserializeAllAssets(const nlohmann::json& assetsSection);

    // Task 28: frees every asset of every type.
    void clearAllAssets();
}