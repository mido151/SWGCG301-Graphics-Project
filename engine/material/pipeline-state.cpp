#include "pipeline-state.hpp"

#include <map>

#include "../common/errors.hpp"

namespace our {

    // ---------------------------------------------------------------- task 30: setup()

    void PipelineState::setup() const {
        // Face culling. glCullFace/glFrontFace are set even when disabled, so the next object
        // that enables culling never sees a stale value.
        if (faceCulling.enabled) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
        glCullFace(faceCulling.culledFace);
        glFrontFace(faceCulling.frontFace);

        // Depth testing.
        if (depthTesting.enabled) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
        glDepthFunc(depthTesting.function);

        // Blending: final = equation(source * sourceFactor, destination * destinationFactor).
        if (blending.enabled) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        glBlendEquation(blending.equation);
        glBlendFunc(blending.sourceFactor, blending.destinationFactor);
        glBlendColor(blending.constantColor.r, blending.constantColor.g,
                     blending.constantColor.b, blending.constantColor.a);

        // Write masks. NOTE: glClear also obeys these masks, so the renderer turns them back on
        // before clearing (task 48).
        glColorMask(colorMask.r, colorMask.g, colorMask.b, colorMask.a);
        glDepthMask(depthMask);
    }

    // ---------------------------------------------------------------- task 31: deserialize()

    GLenum parseGLEnum(const nlohmann::json& value, const std::string& field, const std::string& context) {
        // Only the names that make sense in a pipeline state.
        static const std::map<std::string, GLenum> names = {
            // faces and winding
            {"GL_FRONT", GL_FRONT}, {"GL_BACK", GL_BACK}, {"GL_FRONT_AND_BACK", GL_FRONT_AND_BACK},
            {"GL_CW", GL_CW}, {"GL_CCW", GL_CCW},
            // depth functions
            {"GL_NEVER", GL_NEVER}, {"GL_LESS", GL_LESS}, {"GL_EQUAL", GL_EQUAL}, {"GL_LEQUAL", GL_LEQUAL},
            {"GL_GREATER", GL_GREATER}, {"GL_NOTEQUAL", GL_NOTEQUAL}, {"GL_GEQUAL", GL_GEQUAL}, {"GL_ALWAYS", GL_ALWAYS},
            // blend equations
            {"GL_FUNC_ADD", GL_FUNC_ADD}, {"GL_FUNC_SUBTRACT", GL_FUNC_SUBTRACT},
            {"GL_FUNC_REVERSE_SUBTRACT", GL_FUNC_REVERSE_SUBTRACT}, {"GL_MIN", GL_MIN}, {"GL_MAX", GL_MAX},
            // blend factors
            {"GL_ZERO", GL_ZERO}, {"GL_ONE", GL_ONE},
            {"GL_SRC_COLOR", GL_SRC_COLOR}, {"GL_ONE_MINUS_SRC_COLOR", GL_ONE_MINUS_SRC_COLOR},
            {"GL_DST_COLOR", GL_DST_COLOR}, {"GL_ONE_MINUS_DST_COLOR", GL_ONE_MINUS_DST_COLOR},
            {"GL_SRC_ALPHA", GL_SRC_ALPHA}, {"GL_ONE_MINUS_SRC_ALPHA", GL_ONE_MINUS_SRC_ALPHA},
            {"GL_DST_ALPHA", GL_DST_ALPHA}, {"GL_ONE_MINUS_DST_ALPHA", GL_ONE_MINUS_DST_ALPHA},
            {"GL_CONSTANT_COLOR", GL_CONSTANT_COLOR}, {"GL_ONE_MINUS_CONSTANT_COLOR", GL_ONE_MINUS_CONSTANT_COLOR},
            {"GL_CONSTANT_ALPHA", GL_CONSTANT_ALPHA}, {"GL_ONE_MINUS_CONSTANT_ALPHA", GL_ONE_MINUS_CONSTANT_ALPHA},
            {"GL_SRC_ALPHA_SATURATE", GL_SRC_ALPHA_SATURATE},
        };
        if (!value.is_string()) fail("\"" + field + "\" in " + context + " must be a string like \"GL_BACK\". Got: " + value.dump());
        auto it = names.find(value.get<std::string>());
        if (it == names.end()) {
            std::string known;
            for (auto& [name, e] : names) known += (known.empty() ? "" : ", ") + name;
            fail("Unknown value '" + value.get<std::string>() + "' for \"" + field + "\" in " + context +
                 ".\n  Allowed values: " + known);
        }
        return it->second;
    }

    // Small readers that give a clear message when the type is wrong.
    static void readBool(const nlohmann::json& data, const char* key, bool& out, const std::string& context) {
        if (!data.contains(key)) return;
        if (!data[key].is_boolean()) fail(std::string("\"") + key + "\" in " + context + " must be true or false. Got: " + data[key].dump());
        out = data[key].get<bool>();
    }

    static void readEnum(const nlohmann::json& data, const char* key, GLenum& out, const std::string& context) {
        if (data.contains(key)) out = parseGLEnum(data[key], key, context);
    }

    static const nlohmann::json& readObject(const nlohmann::json& data, const char* key, const std::string& context) {
        const auto& value = data[key];
        if (!value.is_object()) fail(std::string("\"") + key + "\" in " + context + " must be an object { ... }. Got: " + value.dump());
        return value;
    }

    void PipelineState::deserialize(const nlohmann::json& data, const std::string& context) {
        if (!data.is_object()) fail("\"pipelineState\" of " + context + " must be an object { ... }. Got: " + data.dump());

        if (data.contains("faceCulling")) {
            const auto& d = readObject(data, "faceCulling", context);
            readBool(d, "enabled", faceCulling.enabled, context + " > faceCulling");
            readEnum(d, "culledFace", faceCulling.culledFace, context + " > faceCulling");
            readEnum(d, "frontFace", faceCulling.frontFace, context + " > faceCulling");
        }

        if (data.contains("depthTesting")) {
            const auto& d = readObject(data, "depthTesting", context);
            readBool(d, "enabled", depthTesting.enabled, context + " > depthTesting");
            readEnum(d, "function", depthTesting.function, context + " > depthTesting");
        }

        if (data.contains("blending")) {
            const auto& d = readObject(data, "blending", context);
            readBool(d, "enabled", blending.enabled, context + " > blending");
            readEnum(d, "equation", blending.equation, context + " > blending");
            readEnum(d, "sourceFactor", blending.sourceFactor, context + " > blending");
            readEnum(d, "destinationFactor", blending.destinationFactor, context + " > blending");
            if (d.contains("constantColor")) {
                const auto& c = d["constantColor"];
                if (!c.is_array() || c.size() != 4) fail("\"constantColor\" in " + context + " must be 4 numbers, like [1, 1, 1, 0.5]. Got: " + c.dump());
                blending.constantColor = {c[0].get<float>(), c[1].get<float>(), c[2].get<float>(), c[3].get<float>()};
            }
        }

        if (data.contains("colorMask")) {
            const auto& m = data["colorMask"];
            if (!m.is_array() || m.size() != 4 || !m[0].is_boolean() || !m[1].is_boolean() || !m[2].is_boolean() || !m[3].is_boolean())
                fail("\"colorMask\" in " + context + " must be 4 booleans, like [true, true, true, true]. Got: " + m.dump());
            colorMask = {m[0].get<bool>(), m[1].get<bool>(), m[2].get<bool>(), m[3].get<bool>()};
        }

        readBool(data, "depthMask", depthMask, context);
    }
}
