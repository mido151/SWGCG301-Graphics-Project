#pragma once
// ---------------------------------------------------------------------------------------------
// shader.hpp  (Nour -: ShaderProgram wrapper with uniform setters + location cache)
//
// Owns one OpenGL shader program.
//   our::ShaderProgram shader;
//   shader.attach("assets/shaders/textured.vert", GL_VERTEX_SHADER);
//   shader.attach("assets/shaders/textured.frag", GL_FRAGMENT_SHADER);
//   shader.link();
//   shader.use();
//   shader.set("transform", mvp);
//
// glGetUniformLocation is slow-ish (a string lookup in the driver), so each location is asked
// for once and then kept in a small map (the "location cache").
// ---------------------------------------------------------------------------------------------

#include <string>
#include <unordered_map>

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <nlohmann/json.hpp>

namespace our {

    class ShaderProgram {
        GLuint program = 0;
        std::unordered_map<std::string, GLint> uniformLocations;   // the location cache
        std::string debugName;                                     // file names, used in error messages

    public:
        ShaderProgram();
        ~ShaderProgram();

        // A shader program owns a GPU object, so copying it would delete it twice. Not allowed.
        ShaderProgram(const ShaderProgram&) = delete;
        ShaderProgram& operator=(const ShaderProgram&) = delete;

        // Compiles one stage from a file and attaches it. Throws EngineError with the compile log.
        void attach(const std::string& filePath, GLenum type);

        // Links the attached stages. Throws EngineError with the link log.
        void link();

        void use() const { glUseProgram(program); }
        GLuint getOpenGLName() const { return program; }

        // Cached lookup. Returns -1 (and warns once) if the uniform does not exist or was
        // optimized away by the compiler because the shader never uses it.
        GLint getUniformLocation(const std::string& name);

        // Uniform setters. The program must be in use (call use() first).
        void set(const std::string& name, GLfloat value)          { glUniform1f(getUniformLocation(name), value); }
        void set(const std::string& name, GLint value)            { glUniform1i(getUniformLocation(name), value); }
        void set(const std::string& name, GLuint value)           { glUniform1ui(getUniformLocation(name), value); }
        void set(const std::string& name, bool value)             { glUniform1i(getUniformLocation(name), value ? 1 : 0); }
        void set(const std::string& name, const glm::vec2& value) { glUniform2fv(getUniformLocation(name), 1, glm::value_ptr(value)); }
        void set(const std::string& name, const glm::vec3& value) { glUniform3fv(getUniformLocation(name), 1, glm::value_ptr(value)); }
        void set(const std::string& name, const glm::vec4& value) { glUniform4fv(getUniformLocation(name), 1, glm::value_ptr(value)); }
        void set(const std::string& name, const glm::mat4& value) { glUniformMatrix4fv(getUniformLocation(name), 1, GL_FALSE, glm::value_ptr(value)); }

        // Scene-file form: { "vs": "path.vert", "fs": "path.frag" }
        void deserialize(const nlohmann::json& data, const std::string& assetName);
    };
}