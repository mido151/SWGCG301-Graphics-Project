#pragma once
// ---------------------------------------------------------------------------------------------
// texture2d.hpp  (Nour - task 21: Texture2D)
//
// Owns one OpenGL 2D texture. Loading an image file into it is done by
// texture_utils::loadImage (texture-utils.hpp). Filtering/wrapping is NOT stored here: that is
// the Sampler's job, so one texture can be read with different settings.
// ---------------------------------------------------------------------------------------------

#include <glad/gl.h>

#include "../diagnostics/gpu-counter.hpp"

namespace our {

    class Texture2D {
        GLuint name = 0;

    public:
        Texture2D()  { glGenTextures(1, &name); GPUCounter::textures++; }
        ~Texture2D() { glDeleteTextures(1, &name); GPUCounter::textures--; }

        Texture2D(const Texture2D&) = delete;              // owns a GPU object: no copies
        Texture2D& operator=(const Texture2D&) = delete;

        void bind() const     { glBindTexture(GL_TEXTURE_2D, name); }
        static void unbind()  { glBindTexture(GL_TEXTURE_2D, 0); }
        GLuint getOpenGLName() const { return name; }
    };
}