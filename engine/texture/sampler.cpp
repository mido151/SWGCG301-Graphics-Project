#include "sampler.hpp"

#include <algorithm>
#include <unordered_map>

#include "../common/errors.hpp"

namespace our {

    namespace {
        // The names that may appear as values in the scene file.
        const std::unordered_map<std::string, GLint>& glEnumNames() {
            static const std::unordered_map<std::string, GLint> names = {
                {"GL_NEAREST", GL_NEAREST}, {"GL_LINEAR", GL_LINEAR},
                {"GL_NEAREST_MIPMAP_NEAREST", GL_NEAREST_MIPMAP_NEAREST},
                {"GL_LINEAR_MIPMAP_NEAREST",  GL_LINEAR_MIPMAP_NEAREST},
                {"GL_NEAREST_MIPMAP_LINEAR",  GL_NEAREST_MIPMAP_LINEAR},
                {"GL_LINEAR_MIPMAP_LINEAR",   GL_LINEAR_MIPMAP_LINEAR},
                {"GL_REPEAT", GL_REPEAT}, {"GL_MIRRORED_REPEAT", GL_MIRRORED_REPEAT},
                {"GL_CLAMP_TO_EDGE", GL_CLAMP_TO_EDGE}, {"GL_CLAMP_TO_BORDER", GL_CLAMP_TO_BORDER},
            };
            return names;
        }

        GLint parseEnum(const nlohmann::json& value, const std::string& context) {
            const std::string text = value.get<std::string>();
            auto it = glEnumNames().find(text);
            if (it == glEnumNames().end()) {
                std::vector<std::string> known;
                for (auto& [k, v] : glEnumNames()) known.push_back(k);
                std::sort(known.begin(), known.end());
                failUnknownType("value in " + context, text, known);
            }
            return it->second;
        }
    }

    void Sampler::setAnisotropy(float amount) const {
        // Anisotropy is an extension in OpenGL 3.3 (core only from 4.6), so check first.
        if (!GLAD_GL_ARB_texture_filter_anisotropic && !GLAD_GL_EXT_texture_filter_anisotropic) return;
        GLfloat maxSupported = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maxSupported);
        set(GL_TEXTURE_MAX_ANISOTROPY, std::clamp(amount, 1.0f, maxSupported));
    }

    void Sampler::deserialize(const nlohmann::json& data, const std::string& assetName) {
        if (!data.is_object()) fail("Sampler '" + assetName + "' must be a JSON object.");
        const std::string context = "sampler '" + assetName + "'";

        // Sensible defaults: smooth, mipmapped, repeating.
        set(GL_TEXTURE_MIN_FILTER, parseEnum(data.value("MIN_FILTER", "GL_LINEAR_MIPMAP_LINEAR"), context));
        set(GL_TEXTURE_MAG_FILTER, parseEnum(data.value("MAG_FILTER", "GL_LINEAR"), context));
        set(GL_TEXTURE_WRAP_S,     parseEnum(data.value("WRAP_S", "GL_REPEAT"), context));
        set(GL_TEXTURE_WRAP_T,     parseEnum(data.value("WRAP_T", "GL_REPEAT"), context));
        setAnisotropy(data.value("MAX_ANISOTROPY", 1.0f));

        for (auto& [key, value] : data.items()) {
            if (key != "MIN_FILTER" && key != "MAG_FILTER" && key != "WRAP_S" && key != "WRAP_T" && key != "MAX_ANISOTROPY") {
                warn("Unknown key '" + key + "' in " + context + " (ignored). Known keys: MIN_FILTER, MAG_FILTER, WRAP_S, WRAP_T, MAX_ANISOTROPY");
            }
        }
    }
}