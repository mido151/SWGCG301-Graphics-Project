#include "material.hpp"

#include <memory>
#include <vector>

#include "../asset-loader.hpp"
#include "../common/errors.hpp"
#include "../shader/shader.hpp"
#include "../texture/sampler.hpp"
#include "../texture/texture-utils.hpp"
#include "../texture/texture2d.hpp"

namespace our {

    // ---------------------------------------------------------------- task 32: Material

    void Material::setup() const {
        pipelineState.setup();
        shader->use();
    }

    void Material::deserialize(const nlohmann::json& data, const std::string& name) {
        const std::string context = "material '" + name + "'";
        shader = AssetLoader<ShaderProgram>::get(requireField(data, "shader", context).get<std::string>());

        if (data.contains("transparent")) {
            if (!data["transparent"].is_boolean()) fail("\"transparent\" in " + context + " must be true or false.");
            transparent = data["transparent"].get<bool>();
        }
        if (data.contains("pipelineState")) pipelineState.deserialize(data["pipelineState"], context);

        // A transparent material without blending is drawn in the transparent pass but looks
        // opaque. That is almost always a mistake in the scene file, so say it (not fatal).
        if (transparent && !pipelineState.blending.enabled)
            warn(context + " is \"transparent\" but blending is not enabled, so it will look opaque.");
    }

    // ---------------------------------------------------------------- task 33: TintedMaterial

    static glm::vec4 readColor(const nlohmann::json& value, const std::string& context) {
        if (!value.is_array() || value.size() != 4 || !value[0].is_number() || !value[1].is_number() ||
            !value[2].is_number() || !value[3].is_number())
            fail("\"tint\" in " + context + " must be 4 numbers (r, g, b, a from 0 to 1), like [1, 0.5, 0, 1]. Got: " + value.dump());
        return {value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>()};
    }

    void TintedMaterial::setup() const {
        Material::setup();
        shader->set("tint", tint);
    }

    void TintedMaterial::deserialize(const nlohmann::json& data, const std::string& name) {
        Material::deserialize(data, name);
        if (data.contains("tint")) tint = readColor(data["tint"], "material '" + name + "'");
    }

    // ---------------------------------------------------------------- task 34: TexturedMaterial

    void TexturedMaterial::setup() const {
        TintedMaterial::setup();   // pipeline state, shader, tint
        shader->set("alphaThreshold", alphaThreshold);

        // Texture unit 0: bind the texture AND the sampler to the same unit, then tell the
        // shader's sampler2D "tex" to read from unit 0.
        glActiveTexture(GL_TEXTURE0);
        texture->bind();
        if (sampler) sampler->bind(0); else Sampler::unbind(0);
        shader->set("tex", 0);
    }

    void TexturedMaterial::deserialize(const nlohmann::json& data, const std::string& name) {
        TintedMaterial::deserialize(data, name);
        const std::string context = "material '" + name + "'";
        texture = AssetLoader<Texture2D>::get(requireField(data, "texture", context).get<std::string>());
        if (data.contains("sampler")) sampler = AssetLoader<Sampler>::get(data["sampler"].get<std::string>());
        alphaThreshold = data.value("alphaThreshold", 0.0f);
    }

    // ---------------------------------------------------------------- Phase 3, R1 and R3: LitMaterial

    // In the order of LitMaterial::Map: the field in the scene file, the uniform in lit.frag, and
    // whether a missing map is white or black.
    struct MapInfo { const char* field; const char* uniform; bool defaultIsWhite; };
    static const MapInfo LIT_MAPS[LitMaterial::MAP_COUNT] = {
        {"albedo",           "material.albedo",           true},
        {"specular",         "material.specular",         false},
        {"roughness",        "material.roughness",        true},
        {"ambientOcclusion", "material.ambientOcclusion", true},
        {"emission",         "material.emission",         false},
    };

    // R3: the 1x1 textures are created when a material first needs them. The asset loader owns
    // them, so clearAllAssets() frees them like every other texture.
    static Texture2D* defaultMap(bool white) {
        const std::string name = white ? "(default white)" : "(default black)";
        if (!AssetLoader<Texture2D>::has(name)) {
            const unsigned char c = white ? 255 : 0;
            AssetLoader<Texture2D>::add(name, texture_utils::solidColor(c, c, c));
        }
        return AssetLoader<Texture2D>::get(name);
    }

    void LitMaterial::setup() const {
        Material::setup();
        for (int unit = 0; unit < MAP_COUNT; ++unit) {
            glActiveTexture(GL_TEXTURE0 + unit);
            maps[unit]->bind();
            if (sampler) sampler->bind(unit); else Sampler::unbind(unit);
            shader->set(LIT_MAPS[unit].uniform, unit);
        }
        glActiveTexture(GL_TEXTURE0);   // the rest of the engine works on unit 0
    }

    void LitMaterial::deserialize(const nlohmann::json& data, const std::string& name) {
        Material::deserialize(data, name);
        for (int i = 0; i < MAP_COUNT; ++i) {
            const char* field = LIT_MAPS[i].field;
            maps[i] = data.contains(field) ? AssetLoader<Texture2D>::get(data[field].get<std::string>())
                                           : defaultMap(LIT_MAPS[i].defaultIsWhite);
        }
        if (data.contains("sampler")) sampler = AssetLoader<Sampler>::get(data["sampler"].get<std::string>());
    }

    // ---------------------------------------------------------------- task 35: factory + loader

    std::map<std::string, MaterialCreator>& materialRegistry() {
        // Add one line per material type here.
        static std::map<std::string, MaterialCreator> registry = {
            {"tinted",   []() -> Material* { return new TintedMaterial(); }},
            {"textured", []() -> Material* { return new TexturedMaterial(); }},
            {"lit",      []() -> Material* { return new LitMaterial(); }},          // Phase 3, R1
        };
        return registry;
    }

    Material* createMaterial(const std::string& typeName, const std::string& materialName) {
        auto& registry = materialRegistry();
        auto it = registry.find(typeName);
        if (it == registry.end()) {
            std::string known;
            for (auto& [name, creator] : registry) known += (known.empty() ? "" : ", ") + name;
            fail("Unknown material type '" + typeName + "' in material '" + materialName + "'. Known types: " + known);
        }
        return it->second();
    }

    Material* deserializeMaterial(const nlohmann::json& data, const std::string& name) {
        if (!data.is_object()) fail("Material '" + name + "' must be an object { \"type\": ..., ... }. Got: " + data.dump());
        const std::string type = requireField(data, "type", "material '" + name + "'").get<std::string>();
        std::unique_ptr<Material> material(createMaterial(type, name));   // freed if deserialize throws
        material->deserialize(data, name);
        return material.release();
    }

    template<> const char* assetKindName<Material>() { return "material"; }

    template<>
    void AssetLoader<Material>::deserialize(const nlohmann::json& section) {
        if (!section.is_object()) fail("The \"materials\" section must be an object { \"name\": { ... } }.");
        for (auto& [name, data] : section.items()) add(name, deserializeMaterial(data, name));
    }
}
