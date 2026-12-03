#pragma once
// ---------------------------------------------------------------------------------------------
// material.hpp  (Rahma - tasks 32, 33, 34, 35: materials)
//
// A material says HOW a mesh looks: which shader draws it, with which pipeline state and
// which uniforms (tint color, texture, ...). Many objects can share one material.
//
//   Material          (32) abstract base: shader + pipeline state + "transparent" flag
//   TintedMaterial    (33) one solid color:            uniform vec4 tint
//   TexturedMaterial  (34) a texture times a color:    + sampler2D tex, alphaThreshold
//
// The forward renderer draws an object like this:
//     material->setup();                         // pipeline state, shader, uniforms, textures
//     material->shader->set("transform", MVP);   // per-object matrix
//     mesh->draw();
//
// Materials are assets (task 35): AssetLoader<Material> keeps them by name, and the scene
// file's "materials" section creates them through a small factory keyed by "type".
//   "materials": {
//       "red":   { "type": "tinted",   "shader": "tinted",   "tint": [1, 0, 0, 1], "pipelineState": { ... } },
//       "glass": { "type": "textured", "shader": "textured", "texture": "glass", "sampler": "default",
//                  "transparent": true, "pipelineState": { "blending": { "enabled": true } } }
//   }
// Materials only keep RAW pointers to shaders/textures/samplers; the AssetLoaders own those.
// That is why clearAllAssets() deletes the materials first.
// ---------------------------------------------------------------------------------------------

#include <functional>
#include <map>
#include <string>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "pipeline-state.hpp"

namespace our {

    class ShaderProgram; class Texture2D; class Sampler;

    // ---- task 32 ----
    class Material {
    public:
        PipelineState pipelineState;
        ShaderProgram* shader = nullptr;   // NOT owned (AssetLoader<ShaderProgram> owns it)
        bool transparent = false;          // true = drawn after the sky, sorted far to near

        virtual ~Material() = default;

        // Applies the pipeline state, activates the shader and sends this material's uniforms.
        // Derived materials call Material::setup() first and then add their own uniforms.
        virtual void setup() const;

        // Reads "shader", "transparent" and "pipelineState". `name` is used in error messages.
        virtual void deserialize(const nlohmann::json& data, const std::string& name);
    };

    // ---- task 33 ----
    class TintedMaterial : public Material {
    public:
        glm::vec4 tint = {1, 1, 1, 1};

        void setup() const override;
        void deserialize(const nlohmann::json& data, const std::string& name) override;
    };

    // ---- task 34 ----
    class TexturedMaterial : public TintedMaterial {
    public:
        Texture2D* texture = nullptr;   // NOT owned
        Sampler* sampler = nullptr;     // NOT owned; null = the texture's own defaults
        float alphaThreshold = 0.0f;    // pixels with alpha below this are discarded (leaves, fences)

        void setup() const override;
        void deserialize(const nlohmann::json& data, const std::string& name) override;
    };

    // ---- task 35: factory by type name ----
    // "tinted" -> new TintedMaterial, "textured" -> new TexturedMaterial.
    // To add a material type later (e.g. a lit material in Phase 3), add ONE line in
    // registerAllMaterials() in material.cpp.
    using MaterialCreator = std::function<Material*()>;
    std::map<std::string, MaterialCreator>& materialRegistry();

    // Creates an EMPTY material of that type (call deserialize on it). Unknown type -> clear error.
    Material* createMaterial(const std::string& typeName, const std::string& materialName);

    // Reads one material entry ("type" is required) and returns the finished material.
    Material* deserializeMaterial(const nlohmann::json& data, const std::string& name);
}
