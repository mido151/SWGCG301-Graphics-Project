#include "shader.hpp"

#include "../common/errors.hpp"
#include "../diagnostics/gpu-counter.hpp"

namespace our {

    ShaderProgram::ShaderProgram() {
        program = glCreateProgram();
        GPUCounter::programs++;
    }

    ShaderProgram::~ShaderProgram() {
        glDeleteProgram(program);
        GPUCounter::programs--;
    }

    void ShaderProgram::attach(const std::string& filePath, GLenum type) {
        const std::string source = readTextFile(filePath, "a shader");
        const char* sourcePtr = source.c_str();

        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &sourcePtr, nullptr);
        glCompileShader(shader);

        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            GLint length = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
            std::string log(static_cast<size_t>(length > 1 ? length : 1), '\0');
            glGetShaderInfoLog(shader, length, nullptr, log.data());
            glDeleteShader(shader);
            fail("Shader '" + filePath + "' failed to compile:\n" + log);
        }

        glAttachShader(program, shader);
        // The program keeps the attached shader alive until it is linked; we can flag it for
        // deletion now so we never leak it.
        glDeleteShader(shader);
        debugName += (debugName.empty() ? "" : " + ") + filePath;
    }

    void ShaderProgram::link() {
        glLinkProgram(program);
        GLint ok = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            GLint length = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
            std::string log(static_cast<size_t>(length > 1 ? length : 1), '\0');
            glGetProgramInfoLog(program, length, nullptr, log.data());
            fail("Shader program (" + debugName + ") failed to link:\n" + log);
        }
        uniformLocations.clear();   // locations change after a (re)link
    }

    GLint ShaderProgram::getUniformLocation(const std::string& name) {
        auto it = uniformLocations.find(name);
        if (it != uniformLocations.end()) return it->second;   // cache hit: no driver call

        GLint location = glGetUniformLocation(program, name.c_str());
        if (location == -1) {
            // Not fatal: OpenGL simply ignores glUniform*(-1, ...). We warn once because it is
            // usually a typo in the uniform name.
            warn("Uniform '" + name + "' not found in shader (" + debugName + "). Typo, or unused in the shader?");
        }
        uniformLocations[name] = location;
        return location;
    }

    void ShaderProgram::deserialize(const nlohmann::json& data, const std::string& assetName) {
        const std::string context = "shader '" + assetName + "'";
        attach(requireField(data, "vs", context).get<std::string>(), GL_VERTEX_SHADER);
        attach(requireField(data, "fs", context).get<std::string>(), GL_FRAGMENT_SHADER);
        link();
    }
}