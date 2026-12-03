#pragma once
// ---------------------------------------------------------------------------------------------
// sampler.hpp  (Nour - task 22: Sampler with filtering, wrapping, anisotropy)
//
// A sampler object holds HOW a texture is read: filtering (blurry/pixelated, mipmaps),
// wrapping (repeat/clamp) and anisotropic filtering (sharper textures at grazing angles,
// e.g. the ground far away). Bind it to the same texture unit as the texture.
//
// Scene-file form (every key is optional):
// { "MIN_FILTER": "GL_LINEAR_MIPMAP_LINEAR", "MAG_FILTER": "GL_LINEAR",
//   "WRAP_S": "GL_REPEAT", "WRAP_T": "GL_REPEAT", "MAX_ANISOTROPY": 16 }
// ---------------------------------------------------------------------------------------------

#include <string>

#include <glad/gl.h>
#include <nlohmann/json.hpp>

#include "../diagnostics/gpu-counter.hpp"

namespace our {

    class Sampler {
        GLuint name = 0;

    public:
        Sampler()  { glGenSamplers(1, &name); GPUCounter::samplers++; }
        ~Sampler() { glDeleteSamplers(1, &name); GPUCounter::samplers--; }

        Sampler(const Sampler&) = delete;
        Sampler& operator=(const Sampler&) = delete;

        void bind(GLuint textureUnit) const  { glBindSampler(textureUnit, name); }
        static void unbind(GLuint textureUnit) { glBindSampler(textureUnit, 0); }

        void set(GLenum parameter, GLint value)   const { glSamplerParameteri(name, parameter, value); }
        void set(GLenum parameter, GLfloat value) const { glSamplerParameterf(name, parameter, value); }

        // Sets anisotropy, clamped to what the GPU supports. Does nothing if unsupported.
        void setAnisotropy(float amount) const;

        void deserialize(const nlohmann::json& data, const std::string& assetName);
    };
}